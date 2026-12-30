#pragma once

// A collection of protected specimen snapshots, independent of the wild world.
#include "Ecosystem.h"
#include <array>
#include <string>
#include <string_view>

namespace ottiaiset {

struct Specimen {
    std::uint64_t seed = 0;
    Critter critter;
    double collectedAt = 0.0;
    bool wet = false;
    std::uint64_t collectionId = 0; // stable inside the collection, unlike a page index
};

class Terrarium {
public:
    static constexpr std::size_t kCapacity = 64;
    static constexpr std::size_t kMaxSaveBytes = 65536;
    static constexpr int kSaveVersion = 2;
    enum class AddStatus { Added, Duplicate, Full, Invalid };
    struct AddResult { AddStatus status; std::size_t index = 0; };

    [[nodiscard]] std::size_t size() const { return m_count; }
    [[nodiscard]] const Specimen& at(std::size_t index) const { return m_specimens[index]; }
    AddResult collect(const Specimen& specimen);
    bool remove(std::size_t index);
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
};

} // namespace ottiaiset
