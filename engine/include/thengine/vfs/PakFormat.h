#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace thengine::vfs {

inline constexpr char kPakMagic[4] = {'T', 'H', 'P', 'K'};
inline constexpr uint32_t kPakFormatVersion = 1;
inline constexpr uint32_t kPakHeaderSize = 36;
inline constexpr uint32_t kPakEntrySize = 40;
inline constexpr uint32_t kPakDataAlignment = 8;

enum class CompressionMethod : uint8_t {
    None = 0,
    Zstd = 1,
};

enum PakEntryFlags : uint8_t {
    PakEntryFlag_None = 0,
    PakEntryFlag_Streamable = 1 << 0,
};

struct PakHeader {
    uint32_t version = kPakFormatVersion;
    uint32_t flags = 0;
    uint32_t entryCount = 0;
    uint64_t indexOffset = 0;
    uint64_t indexSize = 0;
    uint32_t indexCrc32 = 0;
};

struct PakEntryInfo {
    std::string path;
    CompressionMethod compression = CompressionMethod::None;
    uint8_t flags = PakEntryFlag_None;
    uint64_t dataOffset = 0;
    uint64_t storedSize = 0;
    uint64_t uncompressedSize = 0;
    uint32_t crc32 = 0;
};

/** IEEE 802.3 CRC32 (little-endian polynomial 0xEDB88320). */
[[nodiscard]] uint32_t computeCrc32(const uint8_t* data, std::size_t size,
                                    uint32_t seed = 0) noexcept;

/**
 * Normalize a virtual asset path (e.g. "assets/shaders/basic.vert.spv").
 * - Converts '\\' to '/'.
 * - Strips leading "./" segments and collapses repeated '/'.
 * - Preserves case.
 * - Rejects empty paths, NUL bytes, leading '/', drive prefixes ("C:"),
 *   and any ".." path traversal segment.
 * Returns std::nullopt if the path is invalid or unsafe.
 */
[[nodiscard]] std::optional<std::string> normalizeVirtualPath(std::string_view rawPath);

/**
 * Normalize a virtual directory prefix (may be empty for root).
 * Same safety rules as normalizeVirtualPath, strips trailing '/'.
 */
[[nodiscard]] std::optional<std::string> normalizeVirtualDirectory(std::string_view rawDir);

/** True if this file extension should default to Stored (uncompressed) for streaming or already-compressed formats. */
[[nodiscard]] bool isDefaultUncompressedExtension(std::string_view virtualPath) noexcept;

/** True if this file extension is a streaming audio format (e.g. .ogg, .wav). */
[[nodiscard]] bool isStreamableAudioExtension(std::string_view virtualPath) noexcept;

/** Returns true if Zstd support was compiled into thengine_pak. */
[[nodiscard]] bool isZstdSupported() noexcept;

} // namespace thengine::vfs
