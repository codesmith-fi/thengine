#pragma once

#include "thengine/vfs/VirtualFileSystem.h"

#include <SDL3/SDL_filesystem.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

namespace thengine::vfs::detail {

inline std::filesystem::path utf8ToFsPath(const std::string& utf8Path) {
    return std::filesystem::path(
        std::u8string_view(reinterpret_cast<const char8_t*>(utf8Path.data()), utf8Path.size()));
}

inline bool readLooseFileBytes(const std::string& hostPath, std::vector<uint8_t>& out) {
    out.clear();
    std::ifstream file(utf8ToFsPath(hostPath), std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        return false;
    }
    const std::streampos endPos = file.tellg();
    if (endPos < 0) {
        return false;
    }
    const auto size = static_cast<std::size_t>(endPos);
    file.seekg(0, std::ios::beg);
    out.resize(size);
    if (size > 0 && !file.read(reinterpret_cast<char*>(out.data()),
                               static_cast<std::streamsize>(size))) {
        out.clear();
        return false;
    }
    return true;
}

/**
 * Read an asset through VirtualFileSystem::global().
 * In MountMode::PakOnly (Release), NEVER falls back to loose files on disk.
 * In LooseFirst / LooseOnly (Debug / tests), falls back to cwd / SDL_GetBasePath()
 * for backward compatibility when no explicit directory mount covers the path.
 */
inline bool readAssetBytes(const std::string& path,
                           std::vector<uint8_t>& out,
                           std::string* errorOut = nullptr) {
    auto& vfs = VirtualFileSystem::global();
    std::string vfsErr;
    if (vfs.readBytes(path, out, &vfsErr)) {
        return true;
    }

    if (vfs.getMode() == MountMode::PakOnly) {
        if (errorOut) {
            *errorOut = vfsErr;
        }
        return false;
    }

    // Legacy / Debug fallback: direct path (cwd or absolute test path), then SDL_GetBasePath.
    if (readLooseFileBytes(path, out)) {
        return true;
    }
    if (const char* base = SDL_GetBasePath()) {
        if (readLooseFileBytes(std::string(base) + path, out)) {
            return true;
        }
    }

    if (errorOut) {
        *errorOut = vfsErr.empty() ? ("Failed to read asset: " + path) : vfsErr;
    }
    return false;
}

/** Fallback loose stream for Debug/legacy when VFS has no explicit directory mount. */
class LooseFallbackStream final : public VirtualFileStream {
public:
    explicit LooseFallbackStream(std::string hostPath) : m_hostPath(std::move(hostPath)) {
        std::error_code ec;
        const auto fsPath = utf8ToFsPath(m_hostPath);
        if (!std::filesystem::is_regular_file(fsPath, ec) || ec) {
            return;
        }
        m_size = std::filesystem::file_size(fsPath, ec);
        if (ec) {
            return;
        }
        m_file.open(fsPath, std::ios::binary);
        m_valid = m_file.is_open();
    }

    bool isValid() const noexcept override { return m_valid; }
    uint64_t size() const noexcept override { return m_size; }
    int64_t tell() const noexcept override { return static_cast<int64_t>(m_pos); }

    bool seek(int64_t offset, SeekOrigin origin) override {
        if (!m_valid) return false;
        int64_t target = 0;
        switch (origin) {
            case SeekOrigin::Begin: target = offset; break;
            case SeekOrigin::Current: target = static_cast<int64_t>(m_pos) + offset; break;
            case SeekOrigin::End: target = static_cast<int64_t>(m_size) + offset; break;
        }
        if (target < 0 || static_cast<uint64_t>(target) > m_size) return false;
        m_file.clear();
        m_file.seekg(static_cast<std::streamoff>(target), std::ios::beg);
        if (!m_file) return false;
        m_pos = static_cast<uint64_t>(target);
        return true;
    }

    std::size_t read(void* dst, std::size_t bytes) override {
        if (!m_valid || !dst || bytes == 0 || m_pos >= m_size) return 0;
        const std::size_t toRead =
            static_cast<std::size_t>(std::min<uint64_t>(m_size - m_pos, bytes));
        m_file.read(reinterpret_cast<char*>(dst), static_cast<std::streamsize>(toRead));
        const auto got = static_cast<std::size_t>(m_file.gcount());
        m_pos += got;
        return got;
    }

    std::optional<PhysicalFileSlice> getPhysicalSlice() const override {
        if (!m_valid) return std::nullopt;
        return PhysicalFileSlice{m_hostPath, 0, m_size};
    }

private:
    std::string m_hostPath;
    uint64_t m_size = 0;
    uint64_t m_pos = 0;
    bool m_valid = false;
    std::ifstream m_file;
};

inline std::unique_ptr<VirtualFileStream> openAssetStream(const std::string& path,
                                                          std::string* errorOut = nullptr) {
    auto& vfs = VirtualFileSystem::global();
    std::string vfsErr;
    if (auto s = vfs.openStream(path, &vfsErr)) {
        return s;
    }

    if (vfs.getMode() == MountMode::PakOnly) {
        if (errorOut) {
            *errorOut = vfsErr;
        }
        return nullptr;
    }

    auto s = std::make_unique<LooseFallbackStream>(path);
    if (s->isValid()) {
        return s;
    }
    if (const char* base = SDL_GetBasePath()) {
        auto s2 = std::make_unique<LooseFallbackStream>(std::string(base) + path);
        if (s2->isValid()) {
            return s2;
        }
    }

    if (errorOut) {
        *errorOut = vfsErr.empty() ? ("Failed to open asset stream: " + path) : vfsErr;
    }
    return nullptr;
}

/**
 * Open a C FILE* positioned at slice.offset (UTF-8 safe on Windows & POSIX).
 * Caller owns the returned FILE* (or passes close_on_free=1 to stb_vorbis_open_file_section).
 */
inline std::FILE* openPhysicalSliceAsCFile(const PhysicalFileSlice& slice) {
    std::FILE* f = nullptr;
#ifdef _WIN32
    const auto wpath = utf8ToFsPath(slice.hostPath).wstring();
    f = _wfopen(wpath.c_str(), L"rb");
#else
    f = std::fopen(slice.hostPath.c_str(), "rb");
#endif
    if (!f) {
        return nullptr;
    }
#ifdef _WIN32
    if (_fseeki64(f, static_cast<long long>(slice.offset), SEEK_SET) != 0) {
        std::fclose(f);
        return nullptr;
    }
#else
    if (fseeko(f, static_cast<off_t>(slice.offset), SEEK_SET) != 0) {
        std::fclose(f);
        return nullptr;
    }
#endif
    return f;
}

} // namespace thengine::vfs::detail
