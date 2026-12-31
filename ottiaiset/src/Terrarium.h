#pragma once

// A collection of protected specimen snapshots, independent of the wild world.
#include "Ecosystem.h"
#include <array>
#include <string>
#include <string_view>

namespace ottiaiset {

// The bundled font covers printable ASCII and Latin (including Finnish).
// Fixed capacity keeps names safe to copy and display without allocation.
class SpecimenName {
public:
    static constexpr std::size_t kMaxCharacters = 24;
    static constexpr std::size_t kMaxBytes = 2 * kMaxCharacters;
    [[nodiscard]] std::string_view view() const { return {m_data.data(), m_size}; }
    [[nodiscard]] const char* c_str() const { return m_data.data(); }
    [[nodiscard]] bool empty() const { return m_size == 0; }
    bool assign(std::string_view name);
    bool append(std::string_view text);
    void popBack();
    void clear() { m_size = 0; m_data[0] = 0; }
private:
    std::array<char, kMaxBytes+1> m_data{};
    std::size_t m_size = 0;
};

struct Specimen {
    std::uint64_t seed = 0;
    Critter critter;
    double collectedAt = 0.0;
    bool wet = false;
    std::uint64_t collectionId = 0; // stable inside the collection, unlike a page index
    SpecimenName name;
    Ancestors ancestors{};
};

// Persistent cosmetic settings. Friendly fire and camera state are deliberately
// not saved; every fresh habitat begins in protected observation mode.
struct TerrariumLighting {
    static constexpr std::size_t kMaxLights=4, kColorCount=5;
    std::size_t count=2, nextColor=2;
    std::array<std::size_t,kMaxLights> colors{0,1,2,3};
    bool flares=true;
    [[nodiscard]] bool valid() const {
        return count<=kMaxLights && nextColor<kColorCount &&
            std::all_of(colors.begin(),colors.end(),[](std::size_t c){return c<kColorCount;});
    }
    bool operator==(const TerrariumLighting&) const = default;
};

class Terrarium {
public:
    static constexpr std::size_t kCapacity = 64;
    static constexpr std::size_t kMaxSaveBytes = 262144;
    static constexpr int kSaveVersion = 5;
    enum class AddStatus { Added, Duplicate, Full, Invalid };
    struct AddResult { AddStatus status; std::size_t index = 0; };

    [[nodiscard]] std::size_t size() const { return m_count; }
    [[nodiscard]] const Specimen& at(std::size_t index) const { return m_specimens[index]; }
    [[nodiscard]] std::optional<std::size_t> find(std::uint64_t seed, const Critter& critter) const;
    AddResult collect(const Specimen& specimen);
    bool rename(std::size_t index, std::string_view name);
    bool remove(std::size_t index);
    [[nodiscard]] const TerrariumLighting& lighting() const { return m_lighting; }
    bool setLighting(const TerrariumLighting& lighting) {
        if(!lighting.valid() || lighting==m_lighting) return false;
        m_lighting=lighting; return true;
    }
    [[nodiscard]] std::string serialize() const;
    enum class DecodeStatus { Loaded, Invalid, UnsupportedVersion };
    struct DecodeResult {
        DecodeStatus status;
        int sourceVersion = 0;
        explicit operator bool() const { return status == DecodeStatus::Loaded; }
    };
    // Transactional: old schemas migrate to the current in-memory model;
    // malformed or newer saves never change the collection.
    DecodeResult deserialize(std::string_view data);

private:
    std::array<Specimen, kCapacity> m_specimens{};
    std::size_t m_count = 0;
    std::uint64_t m_nextId = 1;
    TerrariumLighting m_lighting;
};

} // namespace ottiaiset
