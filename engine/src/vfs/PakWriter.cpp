#include "thengine/vfs/PakWriter.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>

#ifdef THENGINE_HAS_ZSTD
#include <zstd.h>
#endif

namespace thengine::vfs {

namespace {

void writeU16LE(uint8_t* p, uint16_t v) noexcept {
    p[0] = static_cast<uint8_t>(v & 0xFFu);
    p[1] = static_cast<uint8_t>((v >> 8u) & 0xFFu);
}

void writeU32LE(uint8_t* p, uint32_t v) noexcept {
    p[0] = static_cast<uint8_t>(v & 0xFFu);
    p[1] = static_cast<uint8_t>((v >> 8u) & 0xFFu);
    p[2] = static_cast<uint8_t>((v >> 16u) & 0xFFu);
    p[3] = static_cast<uint8_t>((v >> 24u) & 0xFFu);
}

void writeU64LE(uint8_t* p, uint64_t v) noexcept {
    writeU32LE(p, static_cast<uint32_t>(v & 0xFFFFFFFFull));
    writeU32LE(p + 4, static_cast<uint32_t>((v >> 32u) & 0xFFFFFFFFull));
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

bool readWholeHostFile(const std::string& hostPath,
                       std::vector<uint8_t>& out,
                       std::string* errorOut) {
    std::ifstream in(toFsPath(hostPath), std::ios::binary | std::ios::ate);
    if (!in.is_open()) {
        setErr(errorOut, "Failed to open source file: " + hostPath);
        return false;
    }
    const std::streampos endPos = in.tellg();
    if (endPos < 0) {
        setErr(errorOut, "Failed to determine size of source file: " + hostPath);
        return false;
    }
    const auto size = static_cast<std::size_t>(endPos);
    in.seekg(0, std::ios::beg);
    out.resize(size);
    if (size > 0 && !in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(size))) {
        setErr(errorOut, "Failed to read source file: " + hostPath);
        return false;
    }
    return true;
}

} // namespace

bool PakWriter::addFile(const std::string& virtualPath,
                        const std::string& sourceFilePath,
                        CompressionPolicy policy,
                        bool allowOverride,
                        std::string* errorOut) {
    auto normalized = normalizeVirtualPath(virtualPath);
    if (!normalized) {
        setErr(errorOut, "Invalid virtual path: '" + virtualPath + "'");
        return false;
    }
    if (normalized->size() > std::numeric_limits<uint16_t>::max()) {
        setErr(errorOut, "Virtual path exceeds maximum length (65535): '" + *normalized + "'");
        return false;
    }

    for (auto& existing : m_inputs) {
        if (existing.virtualPath == *normalized) {
            if (!allowOverride) {
                setErr(errorOut, "Duplicate virtual path in PAK: '" + *normalized + "'");
                return false;
            }
            existing.sourceFilePath = sourceFilePath;
            existing.memoryData.clear();
            existing.fromMemory = false;
            existing.policy = policy;
            return true;
        }
    }

    InputEntry entry{};
    entry.virtualPath = std::move(*normalized);
    entry.sourceFilePath = sourceFilePath;
    entry.fromMemory = false;
    entry.policy = policy;
    m_inputs.push_back(std::move(entry));
    return true;
}

bool PakWriter::addMemory(const std::string& virtualPath,
                          std::vector<uint8_t> data,
                          CompressionPolicy policy,
                          bool allowOverride,
                          std::string* errorOut) {
    auto normalized = normalizeVirtualPath(virtualPath);
    if (!normalized) {
        setErr(errorOut, "Invalid virtual path: '" + virtualPath + "'");
        return false;
    }
    if (normalized->size() > std::numeric_limits<uint16_t>::max()) {
        setErr(errorOut, "Virtual path exceeds maximum length (65535): '" + *normalized + "'");
        return false;
    }

    for (auto& existing : m_inputs) {
        if (existing.virtualPath == *normalized) {
            if (!allowOverride) {
                setErr(errorOut, "Duplicate virtual path in PAK: '" + *normalized + "'");
                return false;
            }
            existing.sourceFilePath.clear();
            existing.memoryData = std::move(data);
            existing.fromMemory = true;
            existing.policy = policy;
            return true;
        }
    }

    InputEntry entry{};
    entry.virtualPath = std::move(*normalized);
    entry.memoryData = std::move(data);
    entry.fromMemory = true;
    entry.policy = policy;
    m_inputs.push_back(std::move(entry));
    return true;
}

void PakWriter::clear() {
    m_inputs.clear();
}

bool PakWriter::writeToFile(const std::string& outputPath,
                            const PakWriteOptions& options,
                            PakWriteStats* statsOut,
                            std::string* errorOut) const {
    // Deterministic order: sort indices by normalized virtual path.
    std::vector<std::size_t> order(m_inputs.size());
    for (std::size_t i = 0; i < order.size(); ++i) {
        order[i] = i;
    }
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        return m_inputs[a].virtualPath < m_inputs[b].virtualPath;
    });

    const std::filesystem::path finalPath = toFsPath(outputPath);
    std::error_code ec;
    if (finalPath.has_parent_path()) {
        std::filesystem::create_directories(finalPath.parent_path(), ec);
        if (ec) {
            setErr(errorOut, "Failed to create output directory for: " + outputPath +
                                 " (" + ec.message() + ")");
            return false;
        }
    }

    const std::filesystem::path tempPath = toFsPath(outputPath + ".tmp");
    std::ofstream out(tempPath, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        setErr(errorOut, "Failed to open temporary output file: " + outputPath + ".tmp");
        return false;
    }

    auto failAndCleanup = [&](const std::string& msg) -> bool {
        out.close();
        std::error_code rmEc;
        std::filesystem::remove(tempPath, rmEc);
        setErr(errorOut, msg);
        return false;
    };

    // Reserve placeholder header bytes.
    uint8_t headerBuf[kPakHeaderSize]{};
    if (!out.write(reinterpret_cast<const char*>(headerBuf), kPakHeaderSize)) {
        return failAndCleanup("Failed to write header placeholder: " + outputPath);
    }

    uint64_t cursor = kPakHeaderSize;
    std::vector<PakEntryInfo> builtEntries;
    builtEntries.reserve(order.size());

    PakWriteStats stats{};
    stats.entryCount = order.size();

    static constexpr uint8_t kZeroPad[kPakDataAlignment]{};

    for (std::size_t idx : order) {
        const InputEntry& inp = m_inputs[idx];

        std::vector<uint8_t> raw;
        const std::vector<uint8_t>* rawPtr = &inp.memoryData;
        if (!inp.fromMemory) {
            if (!readWholeHostFile(inp.sourceFilePath, raw, errorOut)) {
                return failAndCleanup(errorOut ? *errorOut : "Failed to read input file");
            }
            rawPtr = &raw;
        }

        const uint32_t crc = computeCrc32(rawPtr->data(), rawPtr->size());

        // Align entry data start to kPakDataAlignment bytes with zero padding.
        const uint64_t rem = cursor % kPakDataAlignment;
        if (rem != 0) {
            const uint64_t pad = kPakDataAlignment - rem;
            if (!out.write(reinterpret_cast<const char*>(kZeroPad),
                           static_cast<std::streamsize>(pad))) {
                return failAndCleanup("Failed to write alignment padding: " + outputPath);
            }
            cursor += pad;
        }

        CompressionPolicy effectivePolicy = inp.policy;
        if (effectivePolicy == CompressionPolicy::Auto) {
            effectivePolicy = options.defaultCompression;
        }

        bool tryZstd = false;
        if (effectivePolicy == CompressionPolicy::Zstd) {
            tryZstd = true;
        } else if (effectivePolicy == CompressionPolicy::Auto) {
            tryZstd = !isDefaultUncompressedExtension(inp.virtualPath);
        }

        CompressionMethod method = CompressionMethod::None;
        std::vector<uint8_t> compressed;
        const uint8_t* payloadData = rawPtr->data();
        uint64_t payloadSize = rawPtr->size();

#ifdef THENGINE_HAS_ZSTD
        if (tryZstd && !rawPtr->empty()) {
            const std::size_t bound = ZSTD_compressBound(rawPtr->size());
            compressed.resize(bound);
            const std::size_t compSize = ZSTD_compress(
                compressed.data(), compressed.size(),
                rawPtr->data(), rawPtr->size(),
                options.zstdLevel);
            if (!ZSTD_isError(compSize) && compSize < rawPtr->size()) {
                compressed.resize(compSize);
                method = CompressionMethod::Zstd;
                payloadData = compressed.data();
                payloadSize = compSize;
                ++stats.compressedEntries;
            }
        }
#else
        (void)tryZstd;
#endif

        const uint64_t dataOffset = (payloadSize > 0) ? cursor : 0;
        if (payloadSize > 0) {
            if (!out.write(reinterpret_cast<const char*>(payloadData),
                           static_cast<std::streamsize>(payloadSize))) {
                return failAndCleanup("Failed to write entry payload: " + inp.virtualPath);
            }
            cursor += payloadSize;
        }

        PakEntryInfo info{};
        info.path = inp.virtualPath;
        info.compression = method;
        info.flags = isStreamableAudioExtension(inp.virtualPath) ? PakEntryFlag_Streamable
                                                                 : PakEntryFlag_None;
        info.dataOffset = dataOffset;
        info.storedSize = payloadSize;
        info.uncompressedSize = rawPtr->size();
        info.crc32 = crc;

        stats.totalUncompressedBytes += info.uncompressedSize;
        stats.totalStoredBytes += info.storedSize;
        builtEntries.push_back(std::move(info));
    }

    // Align index start to kPakDataAlignment.
    {
        const uint64_t rem = cursor % kPakDataAlignment;
        if (rem != 0) {
            const uint64_t pad = kPakDataAlignment - rem;
            if (!out.write(reinterpret_cast<const char*>(kZeroPad),
                           static_cast<std::streamsize>(pad))) {
                return failAndCleanup("Failed to write index padding: " + outputPath);
            }
            cursor += pad;
        }
    }

    const uint64_t indexOffset = cursor;

    // Build string table and entry table in memory to compute indexCrc32.
    std::string stringTable;
    std::vector<uint32_t> pathOffsets;
    pathOffsets.reserve(builtEntries.size());
    for (const auto& e : builtEntries) {
        if (stringTable.size() > std::numeric_limits<uint32_t>::max()) {
            return failAndCleanup("PAK string table exceeds 4 GiB limit");
        }
        pathOffsets.push_back(static_cast<uint32_t>(stringTable.size()));
        stringTable.append(e.path);
    }

    const uint64_t entryTableBytes =
        static_cast<uint64_t>(builtEntries.size()) * static_cast<uint64_t>(kPakEntrySize);
    const uint64_t indexSize = entryTableBytes + stringTable.size();

    std::vector<uint8_t> indexBuf(static_cast<std::size_t>(indexSize), 0);
    for (std::size_t i = 0; i < builtEntries.size(); ++i) {
        const auto& e = builtEntries[i];
        uint8_t* dst = indexBuf.data() + i * kPakEntrySize;
        writeU32LE(dst + 0, pathOffsets[i]);
        writeU16LE(dst + 4, static_cast<uint16_t>(e.path.size()));
        dst[6] = static_cast<uint8_t>(e.compression);
        dst[7] = e.flags;
        writeU64LE(dst + 8, e.dataOffset);
        writeU64LE(dst + 16, e.storedSize);
        writeU64LE(dst + 24, e.uncompressedSize);
        writeU32LE(dst + 32, e.crc32);
        writeU32LE(dst + 36, 0);
    }
    if (!stringTable.empty()) {
        std::memcpy(indexBuf.data() + entryTableBytes, stringTable.data(), stringTable.size());
    }

    const uint32_t indexCrc = computeCrc32(indexBuf.data(), indexBuf.size());

    if (!indexBuf.empty()) {
        if (!out.write(reinterpret_cast<const char*>(indexBuf.data()),
                       static_cast<std::streamsize>(indexBuf.size()))) {
            return failAndCleanup("Failed to write PAK index: " + outputPath);
        }
        cursor += indexBuf.size();
    }

    // Rewrite finalized header at offset 0.
    std::memcpy(headerBuf, kPakMagic, 4);
    writeU32LE(headerBuf + 4, kPakFormatVersion);
    writeU32LE(headerBuf + 8, 0); // flags
    writeU32LE(headerBuf + 12, static_cast<uint32_t>(builtEntries.size()));
    writeU64LE(headerBuf + 16, indexOffset);
    writeU64LE(headerBuf + 24, indexSize);
    writeU32LE(headerBuf + 32, indexCrc);

    out.seekp(0, std::ios::beg);
    if (!out.write(reinterpret_cast<const char*>(headerBuf), kPakHeaderSize)) {
        return failAndCleanup("Failed to finalize PAK header: " + outputPath);
    }
    out.flush();
    if (!out) {
        return failAndCleanup("Failed to flush PAK file: " + outputPath);
    }
    out.close();

    // Atomically replace final destination.
    std::filesystem::rename(tempPath, finalPath, ec);
    if (ec) {
        // On Windows, rename over an existing file can fail; remove and retry.
        std::error_code rmEc;
        std::filesystem::remove(finalPath, rmEc);
        ec.clear();
        std::filesystem::rename(tempPath, finalPath, ec);
        if (ec) {
            std::filesystem::remove(tempPath, rmEc);
            setErr(errorOut, "Failed to move temporary PAK to '" + outputPath + "': " +
                                 ec.message());
            return false;
        }
    }

    stats.archiveBytes = cursor;
    if (statsOut) {
        *statsOut = stats;
    }
    return true;
}

} // namespace thengine::vfs
