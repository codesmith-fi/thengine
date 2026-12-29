#include "thengine/vfs/PakFormat.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <vector>

namespace thengine::vfs {

namespace {

constexpr std::array<uint32_t, 256> makeCrc32Table() noexcept {
    std::array<uint32_t, 256> table{};
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t c = i;
        for (int k = 0; k < 8; ++k) {
            c = (c & 1u) ? (0xEDB88320u ^ (c >> 1u)) : (c >> 1u);
        }
        table[i] = c;
    }
    return table;
}

inline constexpr std::array<uint32_t, 256> kCrc32Table = makeCrc32Table();

std::string toLowerExtension(std::string_view path) {
    const auto slash = path.find_last_of("/\\");
    const auto dot = path.find_last_of('.');
    if (dot == std::string_view::npos || (slash != std::string_view::npos && dot < slash)) {
        return {};
    }
    std::string ext;
    ext.reserve(path.size() - dot);
    for (std::size_t i = dot; i < path.size(); ++i) {
        ext.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(path[i]))));
    }
    return ext;
}

std::optional<std::string> normalizeImpl(std::string_view raw, bool allowEmpty) {
    if (raw.empty()) {
        return allowEmpty ? std::optional<std::string>(std::string{}) : std::nullopt;
    }

    // Reject NUL bytes anywhere in the path.
    if (raw.find('\0') != std::string_view::npos) {
        return std::nullopt;
    }

    // Reject absolute Unix/UNC paths.
    if (raw[0] == '/' || raw[0] == '\\') {
        return std::nullopt;
    }

    // Reject Windows drive letters like "C:" or "c:/...".
    if (raw.size() >= 2 && std::isalpha(static_cast<unsigned char>(raw[0])) && raw[1] == ':') {
        return std::nullopt;
    }

    std::vector<std::string_view> segments;
    std::size_t pos = 0;
    while (pos < raw.size()) {
        std::size_t next = raw.find_first_of("/\\", pos);
        if (next == std::string_view::npos) {
            next = raw.size();
        }
        std::string_view seg = raw.substr(pos, next - pos);
        pos = next + 1;

        if (seg.empty() || seg == ".") {
            continue;
        }
        if (seg == "..") {
            return std::nullopt;
        }
        // Reject colons inside segments (Windows ADS / drive injection).
        if (seg.find(':') != std::string_view::npos) {
            return std::nullopt;
        }
        segments.push_back(seg);
    }

    if (segments.empty()) {
        return allowEmpty ? std::optional<std::string>(std::string{}) : std::nullopt;
    }

    std::string result;
    std::size_t totalLen = segments.size() - 1;
    for (const auto& s : segments) {
        totalLen += s.size();
    }
    result.reserve(totalLen);
    for (std::size_t i = 0; i < segments.size(); ++i) {
        if (i > 0) {
            result.push_back('/');
        }
        result.append(segments[i]);
    }
    return result;
}

} // namespace

uint32_t computeCrc32(const uint8_t* data, std::size_t size, uint32_t seed) noexcept {
    uint32_t crc = ~seed;
    if (data) {
        for (std::size_t i = 0; i < size; ++i) {
            crc = kCrc32Table[(crc ^ data[i]) & 0xFFu] ^ (crc >> 8u);
        }
    }
    return ~crc;
}

std::optional<std::string> normalizeVirtualPath(std::string_view rawPath) {
    // Disallow trailing slash on a file path.
    if (!rawPath.empty() && (rawPath.back() == '/' || rawPath.back() == '\\')) {
        return std::nullopt;
    }
    return normalizeImpl(rawPath, false);
}

std::optional<std::string> normalizeVirtualDirectory(std::string_view rawDir) {
    return normalizeImpl(rawDir, true);
}

bool isStreamableAudioExtension(std::string_view virtualPath) noexcept {
    const std::string ext = toLowerExtension(virtualPath);
    return ext == ".ogg" || ext == ".wav" || ext == ".mp3" || ext == ".flac";
}

bool isDefaultUncompressedExtension(std::string_view virtualPath) noexcept {
    if (isStreamableAudioExtension(virtualPath)) {
        return true;
    }
    const std::string ext = toLowerExtension(virtualPath);
    return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".webp" ||
           ext == ".zip" || ext == ".gz" || ext == ".zst" || ext == ".mp4" ||
           ext == ".webm";
}

bool isZstdSupported() noexcept {
#ifdef THENGINE_HAS_ZSTD
    return true;
#else
    return false;
#endif
}

} // namespace thengine::vfs
