#pragma once

// Two optional, live creature IDs; independent of selection and simulation.
#include <array>
#include <cstddef>
#include <cstdint>

namespace ottiaiset {
class FavoritePair {
public:
    enum class Change { Added, Removed, Duplicate, NoSelection };
    [[nodiscard]] std::uint32_t get(std::size_t slot) const { return m_ids[slot]; }
    [[nodiscard]] int slotOf(std::uint32_t id) const {
        if (id == 0) return -1;
        return id == m_ids[0] ? 0 : (id == m_ids[1] ? 1 : -1);
    }
    [[nodiscard]] bool ready() const { return m_ids[0] != 0 && m_ids[1] != 0; }
    Change toggle(std::size_t slot, std::uint32_t id) {
        if (!id) return Change::NoSelection;
        if (m_ids[slot] == id) { m_ids[slot] = 0; return Change::Removed; }
        if (slotOf(id) >= 0) return Change::Duplicate;
        m_ids[slot] = id;
        return Change::Added;
    }
    template <class IsAlive> bool prune(IsAlive alive) {
        bool changed = false;
        for (auto& id : m_ids) if (id && !alive(id)) { id = 0; changed = true; }
        return changed;
    }
    void clear() { m_ids = {}; }
private:
    std::array<std::uint32_t, 2> m_ids{};
};
} // namespace ottiaiset
