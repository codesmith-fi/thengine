#include "TerrariumStorage.h"
#include <fstream>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

// ASCII only: the versioned record needs no JS/WASM string helper.
EM_JS(int, readTerrariumBytes, (char* buffer, int capacity, int legacy), {
    const read = Module[legacy ? 'readLegacyTerrarium' : 'readTerrarium'];
    if (typeof read !== 'function') return -1;
    const value = read();
    if (typeof value === 'undefined') return -3;
    if (typeof value !== 'string') return -1;
    if (value.length > capacity) return -2;
    for (let i = 0; i < value.length; ++i) {
        const c = value.charCodeAt(i);
        if (c > 127) return -2;
        HEAPU8[buffer + i] = c;
    }
    return value.length;
});
EM_JS(int, writeTerrariumBytes, (const char* buffer, int count, int backupVersion), {
    const value = new TextDecoder().decode(HEAPU8.subarray(buffer, buffer + count));
    const write = Module[backupVersion ? 'backupTerrarium' : 'writeTerrarium'];
    if (typeof write !== 'function') return 0;
    return (backupVersion ? write(backupVersion, value) : write(value)) ? 1 : 0;
});
#endif

namespace ottiaiset {
namespace {
enum class Read { Found, Missing, Unavailable, Invalid };
#ifndef __EMSCRIPTEN__
Read readFile(const std::filesystem::path& path, std::string& data) {
    std::error_code ec;
    const bool exists = std::filesystem::exists(path, ec);
    if (ec) return Read::Unavailable;
    if (!exists) return Read::Missing;
    const auto bytes = std::filesystem::file_size(path, ec);
    if (ec) return Read::Unavailable;
    if (bytes > Terrarium::kMaxSaveBytes || bytes == 0) return Read::Invalid;
    data.resize(static_cast<std::size_t>(bytes));
    std::ifstream in(path, std::ios::binary);
    return in.read(data.data(), static_cast<std::streamsize>(bytes)) ? Read::Found : Read::Unavailable;
}

bool atomicWrite(const std::filesystem::path& path, const std::string& data) {
    // Commit by rename, never truncate the existing collection on failure.
    auto temporary = path;
    temporary += ".tmp";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        out.write(data.data(), static_cast<std::streamsize>(data.size()));
        out.close();
        if (!out) {
            std::error_code ignore;
            std::filesystem::remove(temporary, ignore);
            return false;
        }
    }
    std::error_code ec;
    std::filesystem::rename(temporary, path, ec);
    if (!ec) return true;
    std::error_code ignore;
    std::filesystem::remove(temporary, ignore);
    return false;
}
#endif
}

TerrariumStorage::State TerrariumStorage::load(Terrarium& collection, const std::filesystem::path& directory) {
    m_canWrite = false;
    std::string data;
    bool legacy = false;
#ifdef __EMSCRIPTEN__
    (void)directory;
    const auto read = [&](bool old) {
        data.resize(Terrarium::kMaxSaveBytes);
        const int count = readTerrariumBytes(data.data(), static_cast<int>(data.size()), old ? 1 : 0);
        if (count == -3) return Read::Missing;
        if (count == -1) return Read::Unavailable;
        if (count <= 0) return Read::Invalid;
        data.resize(static_cast<std::size_t>(count));
        return Read::Found;
    };
    Read result = read(false);
    if (result == Read::Missing) { legacy = true; result = read(true); }
#else
    if (directory.empty()) return State::Unavailable;
    // Stable filename across all future schema versions.
    m_path = directory / "terrarium.txt";
    Read result = readFile(m_path, data);
    if (result == Read::Missing) {
        legacy = true;
        result = readFile(directory / "terrarium-v1.txt", data);
    }
#endif
    if (result == Read::Unavailable) return State::Unavailable;
    if (result == Read::Invalid) return State::Invalid;
    if (result == Read::Missing) { m_canWrite = true; return State::Ready; }

    const auto decoded = collection.deserialize(data);
    if (decoded.status == Terrarium::DecodeStatus::UnsupportedVersion) return State::UnsupportedVersion;
    if (!decoded) return State::Invalid;
    if (decoded.sourceVersion < Terrarium::kSaveVersion && !legacy) {
        // Never overwrite an older stable save before preserving its exact
        // bytes. A legacy filename/key is itself the retained original.
        if (!backup(data, decoded.sourceVersion)) return State::MigrationFailed;
    }
    m_canWrite = true;
    if ((legacy || decoded.sourceVersion < Terrarium::kSaveVersion) && !save(collection))
        return State::MigrationFailed;
    return State::Ready;
}

bool TerrariumStorage::backup(const std::string& data, int version) const {
#ifdef __EMSCRIPTEN__
    return writeTerrariumBytes(data.data(), static_cast<int>(data.size()), version) != 0;
#else
    // Keep distinct earlier originals rather than replacing an older backup.
    for (int attempt = 0; attempt < 8; ++attempt) {
        auto path = m_path;
        path += ".backup-v" + std::to_string(version);
        if (attempt) path += "." + std::to_string(attempt);
        std::string existing;
        const auto result = readFile(path, existing);
        if (result == Read::Missing) return atomicWrite(path, data);
        if (result == Read::Found && existing == data) return true;
        if (result == Read::Unavailable) return false;
    }
    return false;
#endif
}

bool TerrariumStorage::save(const Terrarium& collection) const {
    if (!m_canWrite) return false;
    const std::string data = collection.serialize();
    if (data.size() > Terrarium::kMaxSaveBytes) return false;
#ifdef __EMSCRIPTEN__
    return writeTerrariumBytes(data.data(), static_cast<int>(data.size()), 0) != 0;
#else
    return atomicWrite(m_path, data);
#endif
}

} // namespace ottiaiset
