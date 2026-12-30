#pragma once

#include "Terrarium.h"
#include <filesystem>

namespace ottiaiset {

// Browser storage uses an origin-local key; native storage uses the game's
// preference directory. Failed reads never authorize overwriting old data.
class TerrariumStorage {
public:
    enum class State { Ready, Unavailable, Invalid, UnsupportedVersion, MigrationFailed };
    State load(Terrarium& collection, const std::filesystem::path& directory);
    bool save(const Terrarium& collection) const;
private:
    bool backup(const std::string& data, int version) const;
    std::filesystem::path m_path;
    bool m_canWrite = false;
};

} // namespace ottiaiset
