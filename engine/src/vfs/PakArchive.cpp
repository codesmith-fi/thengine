#include "vfs/PakArchive.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>

#ifdef THENGINE_HAS_ZSTD
#include <zstd.h>
#endif

namespace thengine::vfs::detail {

namespace {

uint16_t readU16LE(const uint8_t* p) noexcept {
    return static_cast<uint16_t>(p[0]) |
           (static_cast<uint16_t>(p[1]) << 8u);
}

uint32_t readU32LE(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8u) |
           (static_cast<uint32_t>(p[2]) << 16u) |
           (static_cast<uint32_t>(p[3]) << 24u);
}

uint64_t readU64LE(const uint8_t* p) noexcept {
    return static_cast<uint64_t>(readU32LE(p)) |
           (static_cast<uint64_t>(readU32LE(p + 4)) << 32u);
}

bool rangeFits(uint64_t offset, uint64_t size, uint64_t limit) noexcept {
    return offset <= limit && size <= (limit - offset);
}

std::filesystem::path toFsPath(const std::string& utf8Path) {
    return std::filesystem::path(
        std::u8string_view(reinterpret_cast<const char8_t*>(utf8Path.data()), utf8Path.size()));
}

void setErr(std::string* out, const std::string& msg) {
    if (out) {
        *out = msg;
    }
}

} // namespace

bool PakArchive::open(const std::string& pakPath,
                      uint64_t* bytesReadOut,
                      std::string* errorOut) {
    m_isOpen = false;
    m_pakPath.clear();
    m_fileSize = 0;
    m_header = {};
    m_entries.clear();
    m_lookup.clear();

    const auto fsPath = toFsPath(pakPath);
    std::error_code ec;
    if (!std::filesystem::is_regular_file(fsPath, ec) || ec) {
        setErr(errorOut, "PAK file not found or not a regular file: " + pakPath);
        return false;
    }

    const uint64_t fileSize = std::filesystem::file_size(fsPath, ec);
    if (ec || fileSize < kPakHeaderSize) {
        setErr(errorOut, "PAK file is too small or truncated (< header size): " + pakPath);
        return false;
    }

    std::ifstream file(fsPath, std::ios::binary);
    if (!file.is_open()) {
        setErr(errorOut, "Failed to open PAK file: " + pakPath);
        return false;
    }

    uint8_t hdrBuf[kPakHeaderSize]{};
    if (!file.read(reinterpret_cast<char*>(hdrBuf), kPakHeaderSize)) {
        setErr(errorOut, "Failed to read PAK header: " + pakPath);
        return false;
    }
    if (bytesReadOut) {
        *bytesReadOut += kPakHeaderSize;
    }

    if (std::memcmp(hdrBuf, kPakMagic, 4) != 0) {
        setErr(errorOut, "Invalid PAK magic in: " + pakPath);
        return false;
    }

    PakHeader hdr{};
    hdr.version = readU32LE(hdrBuf + 4);
    hdr.flags = readU32LE(hdrBuf + 8);
    hdr.entryCount = readU32LE(hdrBuf + 12);
    hdr.indexOffset = readU64LE(hdrBuf + 16);
    hdr.indexSize = readU64LE(hdrBuf + 24);
    hdr.indexCrc32 = readU32LE(hdrBuf + 32);

    if (hdr.version != kPakFormatVersion) {
        setErr(errorOut, "Unsupported PAK version " + std::to_string(hdr.version) +
                             " in: " + pakPath);
        return false;
    }

    if (hdr.indexOffset < kPakHeaderSize || !rangeFits(hdr.indexOffset, hdr.indexSize, fileSize)) {
        setErr(errorOut, "PAK index offset/size out of bounds in: " + pakPath);
        return false;
    }

    // Guard against absurdly large index blocks (> 256 MiB).
    constexpr uint64_t kMaxIndexBytes = 256ull * 1024ull * 1024ull;
    if (hdr.indexSize > kMaxIndexBytes) {
        setErr(errorOut, "PAK index size exceeds safety limit in: " + pakPath);
        return false;
    }

    const uint64_t entryTableBytes =
        static_cast<uint64_t>(hdr.entryCount) * static_cast<uint64_t>(kPakEntrySize);
    if (entryTableBytes > hdr.indexSize) {
        setErr(errorOut, "PAK entryCount exceeds indexSize in: " + pakPath);
        return false;
    }

    std::vector<uint8_t> indexBuf(static_cast<std::size_t>(hdr.indexSize));
    if (hdr.indexSize > 0) {
        file.seekg(static_cast<std::streamoff>(hdr.indexOffset), std::ios::beg);
        if (!file.read(reinterpret_cast<char*>(indexBuf.data()),
                       static_cast<std::streamsize>(hdr.indexSize))) {
            setErr(errorOut, "Truncated PAK index in: " + pakPath);
            return false;
        }
        if (bytesReadOut) {
            *bytesReadOut += hdr.indexSize;
        }
    }

    const uint32_t actualIndexCrc = computeCrc32(indexBuf.data(), indexBuf.size());
    if (actualIndexCrc != hdr.indexCrc32) {
        setErr(errorOut, "PAK index CRC32 mismatch (corrupted archive): " + pakPath);
        return false;
    }

    const uint64_t stringTableSize = hdr.indexSize - entryTableBytes;
    const uint8_t* stringTablePtr = indexBuf.data() + entryTableBytes;

    std::vector<PakEntryInfo> entries;
    entries.reserve(hdr.entryCount);
    std::unordered_map<std::string, std::size_t> lookup;
    lookup.reserve(hdr.entryCount);

    for (uint32_t i = 0; i < hdr.entryCount; ++i) {
        const uint8_t* e = indexBuf.data() + static_cast<std::size_t>(i) * kPakEntrySize;
        const uint32_t pathOffset = readU32LE(e + 0);
        const uint16_t pathLength = readU16LE(e + 4);
        const uint8_t compressionRaw = e[6];
        const uint8_t entryFlags = e[7];
        const uint64_t dataOffset = readU64LE(e + 8);
        const uint64_t storedSize = readU64LE(e + 16);
        const uint64_t uncompressedSize = readU64LE(e + 24);
        const uint32_t crc32 = readU32LE(e + 32);

        if (pathLength == 0 || !rangeFits(pathOffset, pathLength, stringTableSize)) {
            setErr(errorOut, "PAK entry path out of string table bounds in: " + pakPath);
            return false;
        }

        std::string_view rawPath(
            reinterpret_cast<const char*>(stringTablePtr + pathOffset), pathLength);
        auto normalized = normalizeVirtualPath(rawPath);
        if (!normalized || *normalized != rawPath) {
            setErr(errorOut, "PAK contains invalid or non-normalized path '" +
                                 std::string(rawPath) + "' in: " + pakPath);
            return false;
        }

        if (compressionRaw != static_cast<uint8_t>(CompressionMethod::None) &&
            compressionRaw != static_cast<uint8_t>(CompressionMethod::Zstd)) {
            setErr(errorOut, "PAK entry uses unknown compression method in: " + pakPath);
            return false;
        }

        const auto compression = static_cast<CompressionMethod>(compressionRaw);
        if (compression == CompressionMethod::None && storedSize != uncompressedSize) {
            setErr(errorOut, "Uncompressed PAK entry has mismatched stored/uncompressed size: " +
                                 *normalized);
            return false;
        }

        if (storedSize > 0) {
            if (dataOffset < kPakHeaderSize || !rangeFits(dataOffset, storedSize, hdr.indexOffset)) {
                setErr(errorOut, "PAK entry data range out of bounds for '" + *normalized +
                                     "' in: " + pakPath);
                return false;
            }
        }

        if (lookup.find(*normalized) != lookup.end()) {
            setErr(errorOut, "Duplicate entry path '" + *normalized + "' in PAK: " + pakPath);
            return false;
        }

        PakEntryInfo info{};
        info.path = std::move(*normalized);
        info.compression = compression;
        info.flags = entryFlags;
        info.dataOffset = dataOffset;
        info.storedSize = storedSize;
        info.uncompressedSize = uncompressedSize;
        info.crc32 = crc32;

        lookup.emplace(info.path, entries.size());
        entries.push_back(std::move(info));
    }

    m_isOpen = true;
    m_pakPath = pakPath;
    m_fileSize = fileSize;
    m_header = hdr;
    m_entries = std::move(entries);
    m_lookup = std::move(lookup);
    return true;
}

const PakEntryInfo* PakArchive::findEntry(std::string_view normalizedPath) const {
    if (!m_isOpen) {
        return nullptr;
    }
    auto it = m_lookup.find(std::string(normalizedPath));
    if (it == m_lookup.end()) {
        return nullptr;
    }
    return &m_entries[it->second];
}

bool PakArchive::readEntry(const PakEntryInfo& entry,
                           std::vector<uint8_t>& out,
                           uint64_t* bytesReadOut,
                           std::string* errorOut) const {
    out.clear();
    if (!m_isOpen) {
        setErr(errorOut, "PAK archive is not open");
        return false;
    }

    if (entry.uncompressedSize == 0) {
        const uint32_t crc = computeCrc32(nullptr, 0);
        if (crc != entry.crc32) {
            setErr(errorOut, "CRC32 mismatch for empty entry: " + entry.path);
            return false;
        }
        return true;
    }

    if (entry.storedSize > static_cast<uint64_t>(std::numeric_limits<std::size_t>::max()) ||
        entry.uncompressedSize > static_cast<uint64_t>(std::numeric_limits<std::size_t>::max())) {
        setErr(errorOut, "PAK entry size exceeds addressable memory: " + entry.path);
        return false;
    }

    std::ifstream file(toFsPath(m_pakPath), std::ios::binary);
    if (!file.is_open()) {
        setErr(errorOut, "Failed to open PAK file for read: " + m_pakPath);
        return false;
    }

    file.seekg(static_cast<std::streamoff>(entry.dataOffset), std::ios::beg);
    if (!file) {
        setErr(errorOut, "Failed to seek to PAK entry '" + entry.path + "'");
        return false;
    }

    if (entry.compression == CompressionMethod::None) {
        out.resize(static_cast<std::size_t>(entry.uncompressedSize));
        if (!file.read(reinterpret_cast<char*>(out.data()),
                       static_cast<std::streamsize>(entry.uncompressedSize))) {
            out.clear();
            setErr(errorOut, "Truncated read for PAK entry '" + entry.path + "'");
            return false;
        }
        if (bytesReadOut) {
            *bytesReadOut += entry.uncompressedSize;
        }
    } else if (entry.compression == CompressionMethod::Zstd) {
#ifdef THENGINE_HAS_ZSTD
        std::vector<uint8_t> compressed(static_cast<std::size_t>(entry.storedSize));
        if (!file.read(reinterpret_cast<char*>(compressed.data()),
                       static_cast<std::streamsize>(entry.storedSize))) {
            setErr(errorOut, "Truncated compressed read for PAK entry '" + entry.path + "'");
            return false;
        }
        if (bytesReadOut) {
            *bytesReadOut += entry.storedSize;
        }

        out.resize(static_cast<std::size_t>(entry.uncompressedSize));
        const std::size_t decompressed = ZSTD_decompress(
            out.data(), out.size(), compressed.data(), compressed.size());
        if (ZSTD_isError(decompressed)) {
            out.clear();
            setErr(errorOut, std::string("Zstd decompression failed for '") + entry.path +
                                 "': " + ZSTD_getErrorName(decompressed));
            return false;
        }
        if (decompressed != entry.uncompressedSize) {
            out.clear();
            setErr(errorOut, "Decompressed size mismatch for PAK entry '" + entry.path + "'");
            return false;
        }
#else
        setErr(errorOut, "PAK entry '" + entry.path +
                             "' uses Zstd compression, but Zstd support is disabled");
        return false;
#endif
    } else {
        setErr(errorOut, "Unsupported compression method for PAK entry '" + entry.path + "'");
        return false;
    }

    const uint32_t actualCrc = computeCrc32(out.data(), out.size());
    if (actualCrc != entry.crc32) {
        out.clear();
        setErr(errorOut, "CRC32 mismatch (corrupted payload) for PAK entry '" + entry.path + "'");
        return false;
    }

    return true;
}

} // namespace thengine::vfs::detail
