#pragma once

#include "thengine/vfs/PakFormat.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace thengine::vfs::detail {

/**
 * Internal validated reader for a single THPK v1 archive.
 * Reads only header + index on open; individual entries are read on demand
 * by seeking directly to entry.dataOffset.
 */
class PakArchive {
public:
    bool open(const std::string& pakPath,
              uint64_t* bytesReadOut = nullptr,
              std::string* errorOut = nullptr);

    [[nodiscard]] bool isOpen() const noexcept { return m_isOpen; }
    [[nodiscard]] const std::string& path() const noexcept { return m_pakPath; }
    [[nodiscard]] const PakHeader& header() const noexcept { return m_header; }
    [[nodiscard]] const std::vector<PakEntryInfo>& entries() const noexcept { return m_entries; }

    [[nodiscard]] const PakEntryInfo* findEntry(std::string_view normalizedPath) const;

    /**
     * Read and validate a single entry (decompressing if Zstd, verifying CRC32).
     * Opens its own read handle so concurrent reads are thread-safe.
     */
    bool readEntry(const PakEntryInfo& entry,
                   std::vector<uint8_t>& out,
                   uint64_t* bytesReadOut = nullptr,
                   std::string* errorOut = nullptr) const;

private:
    bool m_isOpen = false;
    std::string m_pakPath;
    uint64_t m_fileSize = 0;
    PakHeader m_header{};
    std::vector<PakEntryInfo> m_entries;
    std::unordered_map<std::string, std::size_t> m_lookup;
};

} // namespace thengine::vfs::detail
