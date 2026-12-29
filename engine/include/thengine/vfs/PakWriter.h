#pragma once

#include "thengine/vfs/PakFormat.h"

#include <cstdint>
#include <string>
#include <vector>

namespace thengine::vfs {

enum class CompressionPolicy : uint8_t {
    Auto = 0, // Zstd for compressible files, None for streaming/already-compressed
    None = 1, // Always store uncompressed
    Zstd = 2, // Always attempt Zstd (falls back to None if not smaller)
};

struct PakWriteOptions {
    int zstdLevel = 6; // Fixed level for reproducible builds
    CompressionPolicy defaultCompression = CompressionPolicy::Auto;
};

struct PakWriteStats {
    size_t entryCount = 0;
    uint64_t totalUncompressedBytes = 0;
    uint64_t totalStoredBytes = 0;
    uint64_t archiveBytes = 0;
    size_t compressedEntries = 0;
};

/**
 * Deterministic THPK v1 archive writer.
 * Entries are sorted by normalized virtual path before serialization so
 * identical input sets always produce byte-for-byte identical archives.
 */
class PakWriter {
public:
    PakWriter() = default;
    ~PakWriter() = default;

    /**
     * Queue a file from disk under a normalized virtual path.
     * Fails if the virtual path is invalid or already added (unless allowOverride is true).
     */
    bool addFile(const std::string& virtualPath,
                 const std::string& sourceFilePath,
                 CompressionPolicy policy = CompressionPolicy::Auto,
                 bool allowOverride = false,
                 std::string* errorOut = nullptr);

    /**
     * Queue raw in-memory bytes under a normalized virtual path.
     */
    bool addMemory(const std::string& virtualPath,
                   std::vector<uint8_t> data,
                   CompressionPolicy policy = CompressionPolicy::Auto,
                   bool allowOverride = false,
                   std::string* errorOut = nullptr);

    /** Remove all queued entries. */
    void clear();

    [[nodiscard]] size_t entryCount() const noexcept { return m_inputs.size(); }

    /**
     * Write the complete deterministic THPK archive to outputPath.
     * Writes to a temporary sibling file first and renames atomically on success.
     */
    bool writeToFile(const std::string& outputPath,
                     const PakWriteOptions& options = {},
                     PakWriteStats* statsOut = nullptr,
                     std::string* errorOut = nullptr) const;

private:
    struct InputEntry {
        std::string virtualPath;
        std::string sourceFilePath;
        std::vector<uint8_t> memoryData;
        bool fromMemory = false;
        CompressionPolicy policy = CompressionPolicy::Auto;
    };

    std::vector<InputEntry> m_inputs;
};

} // namespace thengine::vfs
