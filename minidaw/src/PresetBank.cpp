#include "PresetBank.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace minidaw {
namespace {

constexpr std::size_t kNameLength = 64;
constexpr std::size_t kSongInstruments = 32;

// Preset names become instrument names, so both follow the same rules.
void checkName(const std::string& name) {
    if (name.empty() || name.size() > kNameLength || name.find('#') != std::string::npos)
        throw std::invalid_argument("A name needs 1 to 64 bytes and cannot contain '#'.");
}

bool taken(const Json& items, const std::string& name) {
    return std::ranges::any_of(items, [&](const Json& item) { return item.at("name") == name; });
}

// The name, or the name with the first free number. Long names are cut between characters.
template <class Used>
std::string freeName(const std::string& name, const Used& used) {
    auto result = name;
    for (unsigned n = 2; used(result); ++n) {
        const auto suffix = " " + std::to_string(n);
        auto length = std::min(name.size(), kNameLength - suffix.size());
        while (length && length < name.size() && (static_cast<unsigned char>(name[length]) & 0xc0) == 0x80) --length;
        result = name.substr(0, length) + suffix;
    }
    return result;
}

Json& presets(Json& bank, std::size_t group) { return bank.at("groups").at(group).at("presets"); }

} // namespace

Json newPresetBank() {
    return {{"formatVersion", 1}, {"kind", "minidawPresetBank"}, {"groups", Json::array()}};
}

Json readPresetBank(const std::filesystem::path& path) {
    auto bank = readDocument(path);
    if (!bank.is_object() || bank.value("kind", std::string()) != "minidawPresetBank")
        throw std::invalid_argument("This file is not a MiniDAW preset bank.");
    if (bank.at("formatVersion") != 1) throw std::invalid_argument("Unsupported preset bank version.");
    const auto invalid = [] { throw std::invalid_argument("The preset bank is damaged."); };
    if (!bank.at("groups").is_array()) invalid();
    for (const auto& group : bank.at("groups")) {
        if (!group.at("name").is_string() || !group.at("presets").is_array()) invalid();
        for (const auto& preset : group.at("presets"))
            if (!preset.at("name").is_string() || !preset.value("type", Json(kSynthPreset)).is_string() ||
                !preset.at("instrument").is_object()) invalid();
    }
    return bank;
}

std::size_t addPresetGroup(Json& bank, const std::string& name) {
    checkName(name);
    auto& groups = bank.at("groups");
    if (name == "All" || taken(groups, name)) throw std::invalid_argument("That group name is already in use.");
    groups.push_back({{"name", name}, {"presets", Json::array()}});
    return groups.size() - 1;
}

void renamePresetGroup(Json& bank, std::size_t group, const std::string& name) {
    checkName(name);
    auto& groups = bank.at("groups");
    if (groups.at(group).at("name") == name) return;
    if (name == "All" || taken(groups, name)) throw std::invalid_argument("That group name is already in use.");
    groups.at(group)["name"] = name;
}

void removePresetGroup(Json& bank, std::size_t group) {
    (void)bank.at("groups").at(group);
    bank.at("groups").erase(group);
}

std::size_t addPreset(Json& bank, std::size_t group, const std::string& name, const Json& instrument,
                      const std::string& type) {
    checkName(name);
    if (type == kSynthPreset) (void)decodeInstrument(instrument);
    auto& list = presets(bank, group);
    const auto unique = freeName(name, [&](const std::string& value) { return taken(list, value); });
    list.push_back({{"name", unique}, {"type", type}, {"instrument", instrument}});
    return list.size() - 1;
}

std::size_t presetGroup(Json& bank, const std::string& name) {
    const auto& groups = bank.at("groups");
    for (std::size_t i = 0; i < groups.size(); ++i)
        if (groups.at(i).at("name") == name) return i;
    return addPresetGroup(bank, name);
}

void renamePreset(Json& bank, std::size_t group, std::size_t preset, const std::string& name) {
    checkName(name);
    auto& list = presets(bank, group);
    if (list.at(preset).at("name") == name) return;
    if (taken(list, name)) throw std::invalid_argument("That preset name is already in use in this group.");
    list.at(preset)["name"] = name;
}

void removePreset(Json& bank, std::size_t group, std::size_t preset) {
    auto& list = presets(bank, group);
    (void)list.at(preset);
    list.erase(preset);
}

std::size_t movePreset(Json& bank, std::size_t group, std::size_t preset, std::size_t target) {
    if (group == target) return preset;
    auto moved = presets(bank, group).at(preset);
    auto& list = presets(bank, target);
    moved["name"] = freeName(moved.at("name").get<std::string>(),
                             [&](const std::string& value) { return taken(list, value); });
    list.push_back(std::move(moved));
    removePreset(bank, group, preset);
    return list.size() - 1;
}

bool usablePreset(const Json& preset) { return preset.value("type", std::string(kSynthPreset)) == kSynthPreset; }

bool presetMatches(const Json& preset, const std::string& search) {
    const auto name = preset.at("name").get<std::string>();
    return search.empty() || !std::ranges::search(name, search, [](unsigned char a, unsigned char b) {
        return std::tolower(a) == std::tolower(b);
    }).empty();
}

std::string usePreset(Json& project, std::size_t track, const Json& preset) {
    if (!usablePreset(preset)) throw std::invalid_argument("This version cannot use this type of instrument.");
    const auto& patch = preset.at("instrument");
    (void)decodeInstrument(patch);
    const auto wanted = preset.at("name").get<std::string>();
    checkName(wanted);
    auto& instruments = project.at("instruments");
    auto& chosen = project.at("tracks").at(track)["instrument"];
    const auto name = freeName(wanted, [&](const std::string& value) {
        return instruments.contains(value) && instruments.at(value) != patch;
    });
    if (!instruments.contains(name)) {
        if (instruments.size() >= kSongInstruments)
            throw std::invalid_argument("The song already has 32 instruments.");
        instruments[name] = patch;
    }
    chosen = name;
    return name;
}

void dropUnusedPreset(Json& project, const Json& bank, const std::string& name) {
    auto& instruments = project.at("instruments");
    if (!instruments.contains(name) ||
        std::ranges::any_of(project.at("tracks"), [&](const Json& track) { return track.at("instrument") == name; }))
        return;
    for (const auto& group : bank.at("groups"))
        for (const auto& preset : group.at("presets")) {
            // The song numbers an instrument when its name is taken.
            const auto wanted = preset.at("name").get<std::string>();
            const bool named = name == wanted || (name.starts_with(wanted + " ") &&
                name.find_first_not_of("0123456789", wanted.size() + 1) == std::string::npos);
            if (named && usablePreset(preset) && preset.at("instrument") == instruments.at(name)) {
                instruments.erase(name);
                return;
            }
        }
}

} // namespace minidaw
