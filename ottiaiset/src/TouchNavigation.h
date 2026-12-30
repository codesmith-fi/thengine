#pragma once

// SDL-independent gesture routing; the aquarium and its test use the same
// toolbar layout and contacts. A contact owns either a button or the view.
#include "thengine/Input.h"
#include "thengine/primitives/Vector2.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <span>
#include <vector>

namespace ottiaiset {
using thengine::Vector2;
enum class Tool { Pause, Speed, View, Orbit, Follow, Pick, Panel, LineUp, Home, Clear, NewWorld, Fullscreen, Feed, FavoriteA, FavoriteB, Breed, Count };
struct ToolRect { float x, y, w, h; };
inline constexpr int kToolCount = static_cast<int>(Tool::Count);
inline float toolScale(float w, float h) { return std::min(w / 1200.0f, h / 900.0f); }
inline float toolbarHeight(float w, float h) { return 144 * toolScale(w, h); }
inline ToolRect toolRect(Tool tool, float w, float h) {
    const float u = toolScale(w, h), gap = 8 * u, bh = 64 * u, bw = (w - 9 * gap) / 8;
    const int i = static_cast<int>(tool);
    return {gap + (i % 8) * (bw + gap), gap + (i / 8) * (bh + gap), bw, bh};
}
inline bool contains(ToolRect r, Vector2 p) {
    return p.x >= r.x && p.x <= r.x + r.w && p.y >= r.y && p.y <= r.y + r.h;
}
inline std::optional<Tool> toolAt(Vector2 p, float w, float h) {
    for (int i = 0; i < kToolCount; ++i) {
        const auto tool = static_cast<Tool>(i);
        const auto r = toolRect(tool, w, h);
        if (p.x >= r.x && p.x <= r.x + r.w && p.y >= r.y && p.y <= r.y + r.h) return tool;
    }
    return {};
}
inline bool inToolbar(Vector2 p, float w, float h) {
    return p.y >= 0 && p.y < toolbarHeight(w, h);
}

struct Navigation {
    Vector2 drag{}, centre{}, pickAt{};
    float zoom = 1.0f, twist = 0.0f;
    bool pick = false, twoFinger = false, active = false;
    std::optional<Tool> tool;
};

class TouchNavigation {
    struct Contact {
        std::uint64_t device, finger;
        Vector2 start, prev, pos;
        std::optional<Tool> tool;
        bool blocked = false, moved = false, multi = false;
        bool down = false, wasDown = false, seen = false, canceled = false;
    };
    std::vector<Contact> m_contacts;
    float m_width = 0, m_height = 0;
    int m_previousWorldCount = 0;
public:
    void reset() { m_contacts.clear(); m_previousWorldCount = 0; }
    Navigation update(std::span<const thengine::TouchPoint> touches, float w, float h, bool focused, std::span<const ToolRect> panels = {}) {
        Navigation out;
        if (!focused || w <= 0 || h <= 0) { reset(); return out; }
        if (w != m_width || h != m_height) { reset(); m_width = w; m_height = h; }
        const auto blocked = [&](Vector2 p) {
            return inToolbar(p, w, h) || std::any_of(panels.begin(), panels.end(), [&](ToolRect r) { return contains(r, p); });
        };
        for (auto& c : m_contacts) { c.prev = c.pos; c.wasDown = c.down; c.seen = false; }
        const float slop = std::max(3.0f, 9.0f * toolScale(w, h));
        for (const auto& t : touches) {
            auto it = std::find_if(m_contacts.begin(), m_contacts.end(), [&](const Contact& c) {
                return c.device == t.deviceId && c.finger == t.fingerId && !c.seen;
            });
            if (t.justPressed && it == m_contacts.end()) {
                const Vector2 p{t.startX * w, t.startY * h};
                m_contacts.push_back({t.deviceId, t.fingerId, p, p, p, toolAt(p, w, h), blocked(p)});
                it = std::prev(m_contacts.end());
            }
            if (it == m_contacts.end()) continue;
            auto& c = *it;
            c.seen = true;
            c.pos = {t.x * w, t.y * h};
            c.moved |= (c.pos - c.start).length() > slop;
            c.canceled = t.canceled || t.leftWindow;
            c.down = t.down && !c.canceled;
            out.active = true; // also consume the release frame
        }
        int worldContacts = 0;
        std::vector<Contact*> active;
        for (auto& c : m_contacts) {
            if (!c.seen || c.canceled || c.blocked) continue;
            ++worldContacts;
            if (c.down) active.push_back(&c);
        }
        if (worldContacts > 1) for (auto& c : m_contacts) if (!c.blocked) c.multi = true;
        const int n = static_cast<int>(active.size());
        if (n == 1 && m_previousWorldCount == 1 && active[0]->wasDown &&
            (active[0]->moved || active[0]->multi)) {
            out.drag = active[0]->pos - active[0]->prev;
            out.centre = active[0]->pos;
        } else if (n == 2 && m_previousWorldCount == 2 && active[0]->wasDown && active[1]->wasDown) {
            const auto& a = *active[0]; const auto& b = *active[1];
            const Vector2 before = b.prev - a.prev, after = b.pos - a.pos;
            out.twoFinger = true;
            out.centre = (a.pos + b.pos) * 0.5f;
            out.drag = out.centre - (a.prev + b.prev) * 0.5f;
            if (before.length() > slop && after.length() > slop) {
                out.zoom = std::clamp(after.length() / before.length(), 0.5f, 2.0f);
                out.twist = std::atan2(before.x * after.y - before.y * after.x,
                                       before.x * after.x + before.y * after.y);
            }
        }
        for (const auto& c : m_contacts) {
            if (!c.seen || c.canceled || c.down || c.moved) continue;
            if (c.tool && toolAt(c.pos, w, h) == c.tool) out.tool = c.tool;
            else if (!c.blocked && !c.multi && !blocked(c.pos)) { out.pick = true; out.pickAt = c.pos; }
        }
        std::erase_if(m_contacts, [](const Contact& c) { return !c.seen || !c.down || c.canceled; });
        m_previousWorldCount = n;
        return out;
    }
};
} // namespace ottiaiset
