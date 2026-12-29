#pragma once

#include "thengine/vfs/PakFormat.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace thengine::vfs {

enum class MountMode : uint8_t {
    LooseOnly = 0,  // Read only from mounted loose directories
    LooseFirst = 1, // Check loose directories before PAK archives (Debug default)
    PakOnly = 2,    // Read ONLY from mounted PAK archives (Release default)
};

enum class SeekOrigin : int {
    Begin = 0,
    Current = 1,
    End = 2,
};

/**
 * Physical byte slice inside a host file (either a loose file with offset=0
 * or an uncompressed entry inside a .pak archive). Enables O(1) zero-copy
 * streaming/seeking for decoders such as stb_vorbis_open_file_section.
 */
struct PhysicalFileSlice {
    std::string hostPath;
    uint64_t offset = 0;
    uint64_t length = 0;
};

/**
 * Read-only random-access stream over a virtual file.
 * Supports loose files, uncompressed PAK slices (direct O(1) seek),
 * and compressed PAK entries (buffered in memory on open).
 */
class VirtualFileStream {
public:
    virtual ~VirtualFileStream() = default;

    VirtualFileStream(const VirtualFileStream&) = delete;
    VirtualFileStream& operator=(const VirtualFileStream&) = delete;

    [[nodiscard]] virtual bool isValid() const noexcept = 0;
    [[nodiscard]] virtual uint64_t size() const noexcept = 0;
    [[nodiscard]] virtual int64_t tell() const noexcept = 0;
    virtual bool seek(int64_t offset, SeekOrigin origin = SeekOrigin::Begin) = 0;
    virtual std::size_t read(void* dst, std::size_t bytes) = 0;

    /**
     * Returns the underlying host file slice when this stream is backed by
     * a contiguous uncompressed range on disk; std::nullopt for compressed
     * or memory-backed streams.
     */
    [[nodiscard]] virtual std::optional<PhysicalFileSlice> getPhysicalSlice() const {
        return std::nullopt;
    }

protected:
    VirtualFileStream() = default;
};

struct MountResult {
    bool ok = false;
    uint32_t mountId = 0;
    std::size_t entryCount = 0;
    std::string error;
};

struct ReadStats {
    uint64_t diskBytesRead = 0;
    uint64_t readOperations = 0;
};

/**
 * Read-only Virtual File System for game and engine assets ("assets/...").
 * Writable user data (saves, settings, logs) must remain outside VFS via
 * Game::getWritablePrefPath().
 *
 * Thread-safe for concurrent reads and streaming once mounts are configured.
 */
class VirtualFileSystem {
public:
    VirtualFileSystem();
    ~VirtualFileSystem();

    VirtualFileSystem(const VirtualFileSystem&) = delete;
    VirtualFileSystem& operator=(const VirtualFileSystem&) = delete;

    /** Process-wide default VFS used by engine loaders. */
    static VirtualFileSystem& global();

    void setMode(MountMode mode) noexcept;
    [[nodiscard]] MountMode getMode() const noexcept;

    /**
     * Mount a THPK archive. Higher priority wins on overlapping virtual paths;
     * for equal priority, later mounts win.
     */
    MountResult mountPak(const std::string& pakPath, int priority = 0);

    /**
     * Mount a host directory under a virtual prefix (e.g. prefix="assets",
     * hostDir="/path/to/assets"). Reads are strictly confined inside hostDir.
     */
    MountResult mountDirectory(const std::string& virtualPrefix,
                               const std::string& hostDir,
                               int priority = 0);

    /**
     * Mount all *.pak files in a directory in deterministic lexicographical order.
     * Returns the number of successfully mounted archives.
     */
    std::size_t mountPaksInDirectory(const std::string& dirPath,
                                     int basePriority = 0,
                                     std::vector<std::string>* errorsOut = nullptr);

    /**
     * Mount an explicit list of required .pak filenames from dirPath in order.
     * Returns true only if every listed pack exists and mounts without error.
     */
    bool mountRequiredPaks(const std::string& dirPath,
                           const std::vector<std::string>& packNames,
                           int basePriority = 0,
                           std::vector<std::string>* errorsOut = nullptr);

    bool unmount(uint32_t mountId);
    void unmountAll();

    [[nodiscard]] bool hasMountedPaks() const;
    [[nodiscard]] bool hasMountedDirectories() const;

    [[nodiscard]] bool exists(std::string_view virtualPath) const;

    [[nodiscard]] bool readBytes(std::string_view virtualPath,
                                 std::vector<uint8_t>& out,
                                 std::string* errorOut = nullptr) const;

    [[nodiscard]] bool readText(std::string_view virtualPath,
                                std::string& out,
                                std::string* errorOut = nullptr) const;

    [[nodiscard]] std::unique_ptr<VirtualFileStream> openStream(
        std::string_view virtualPath,
        std::string* errorOut = nullptr) const;

    /**
     * List virtual file paths under virtualDir (empty string = root).
     * Results are deduplicated and sorted lexicographically.
     */
    [[nodiscard]] std::vector<std::string> listFiles(
        std::string_view virtualDir = "",
        bool recursive = false) const;

    /** Verify all entries (CRC32 + decompression) in a PAK file on disk. */
    [[nodiscard]] static bool verifyPakFile(const std::string& pakPath,
                                            std::string* errorOut = nullptr);

    /** Inspect index entries of a PAK file on disk without mounting it. */
    [[nodiscard]] static bool listPakEntries(const std::string& pakPath,
                                             std::vector<PakEntryInfo>& entriesOut,
                                             std::string* errorOut = nullptr);

    [[nodiscard]] ReadStats getReadStats() const noexcept;
    void resetReadStats() noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace thengine::vfs
