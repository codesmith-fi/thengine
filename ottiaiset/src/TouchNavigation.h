#pragma once

// SDL-independent gesture routing; the aquarium and its test use the same
// toolbar layout and contacts. A contact owns either a button or the view.
#include "thengine/Input.h"
#include "thengine/primitives/Vector2.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <optional>
#include <span>
#include <vector>

namespace ottiaiset {
using thengine::Vector2;
enum class Tool { Pause, Speed, View, Orbit, Follow, Pick, Panel, LineUp, Home, Clear, NewWorld, Fullscreen,
                  Feed, FavoriteA, FavoriteB, Breed, Collect, Terrarium, Lineage, Wish, PreviousPage, NextPage, Release, ToggleHud, Rename, Habitat, Chaos, AddLight, RemoveLight, LightColor, HabitatOrbit, HabitatPan, Flare, Count };
struct ToolRect { float x, y, w, h; };
inline constexpr int kWorldToolCount = static_cast<int>(Tool::Wish) + 1;
inline constexpr int kToolCount = static_cast<int>(Tool::Count);
inline constexpr std::array kGalleryTools{Tool::Terrarium, Tool::PreviousPage, Tool::NextPage, Tool::Rename, Tool::Release, Tool::Habitat, Tool::Lineage, Tool::Fullscreen};
inline constexpr std::array kHabitatTools{Tool::Terrarium, Tool::Habitat, Tool::Lineage, Tool::Chaos, Tool::HabitatOrbit, Tool::HabitatPan, Tool::AddLight, Tool::RemoveLight, Tool::LightColor, Tool::Flare, Tool::ToggleHud, Tool::Fullscreen};
inline constexpr std::array kLineageTools{Tool::Lineage, Tool::Fullscreen};
inline float toolScale(float w, float h) { return std::min(w / 1200.0f, h / 900.0f); }
inline float toolbarHeight(float w, float h, bool gallery = false) { return (gallery ? 80 : 144) * toolScale(w, h); }
inline ToolRect hudRect(float w, float h) {
    const float u = toolScale(w, h);
    const float gap = 12*u, bh = std::min(h*0.25f, std::max(36.0f, 52*u));
    const float bw = std::min(w-2*gap, std::max(105.0f, 154*u));
    return {w - bw - gap, h - bh - std::max(12.0f, 44*u), bw, bh};
}
// Keep the only hidden-HUD exit away from mobile Chrome's bottom fullscreen hint.
inline ToolRect cinemaRestoreRect(float w,float h) {
    auto r=hudRect(w,h);
    r.y=12*toolScale(w,h);
    return r;
}
inline std::span<const Tool> galleryTools(bool habitat, bool lineage = false) {
    if (lineage) return kLineageTools;
    return habitat ? std::span<const Tool>(kHabitatTools) : std::span<const Tool>(kGalleryTools);
}
inline ToolRect toolRect(Tool tool, float w, float h, bool gallery = false, bool habitat = false, bool lineage = false) {
    if (!gallery && tool == Tool::ToggleHud) return hudRect(w,h);
    const float u = toolScale(w, h), gap = 8 * u, bh = 64 * u;
    int i = static_cast<int>(tool), columns = 10;
    if (gallery) {
        const auto tools = galleryTools(habitat, lineage);
        const auto it = std::find(tools.begin(), tools.end(), tool);
        if (it == tools.end()) return {};
        i = static_cast<int>(it - tools.begin());
        columns = static_cast<int>(tools.size());
    } else if (i >= kWorldToolCount) return {};
    const float bw = (w - (columns + 1) * gap) / columns;
    return {gap + (i % columns) * (bw + gap), gap + (i / columns) * (bh + gap), bw, bh};
}
inline bool contains(ToolRect r, Vector2 p) {
    return r.w > 0 && r.h > 0 && p.x >= r.x && p.x <= r.x + r.w && p.y >= r.y && p.y <= r.y + r.h;
}
inline std::optional<Tool> toolAt(Vector2 p, float w, float h, bool gallery = false, bool hudHidden = false, bool habitat = false, bool lineage = false) {
    if (gallery) {
        if(habitat&&hudHidden) return contains(cinemaRestoreRect(w,h),p)?std::optional<Tool>{Tool::ToggleHud}:std::nullopt;
        for (auto tool : galleryTools(habitat, lineage)) if (contains(toolRect(tool, w, h, true, habitat, lineage), p)) return tool;
    } else {
        if (contains(hudRect(w,h), p)) return Tool::ToggleHud;
        if (hudHidden) return {};
        for (int i = 0; i < kWorldToolCount; ++i) {
            const auto tool = static_cast<Tool>(i);
            if (contains(toolRect(tool, w, h), p)) return tool;
        }
    }
    return {};
}
inline bool inToolbar(Vector2 p, float w, float h, bool gallery = false, bool hudHidden = false, bool habitat = false) {
    if(habitat&&hudHidden)return contains(cinemaRestoreRect(w,h),p);
    if (!gallery && contains(hudRect(w,h), p)) return true;
    return (gallery || !hudHidden) && p.y >= 0 && p.y < toolbarHeight(w, h, gallery);
}

// Six large selectable compartments per page; same geometry for rendering and hit tests.
inline constexpr std::size_t kSpecimensPerPage = 6;
struct GalleryLayout {
    ToolRect heading, details;
    std::array<ToolRect, kSpecimensPerPage> cards{};
    int geneColumns = 6;
};
inline GalleryLayout galleryLayout(float w, float h) {
    GalleryLayout layout;
    const float u = toolScale(w, h), gap = 16 * u;
    const int columns = w >= h ? 3 : 2;
    const int rows = static_cast<int>(kSpecimensPerPage) / columns;
    layout.geneColumns = w >= h ? 6 : 3;
    const float footer = (w >= h ? 148 : 214) * u;
    layout.heading = {gap, toolbarHeight(w, h, true) + gap, w - 2*gap, 50*u};
    layout.details = {gap, h - footer - gap, w - 2*gap, footer};
    const float top = layout.heading.y + layout.heading.h + gap;
    const float cw = (w - (columns + 1) * gap) / columns;
    const float ch = (layout.details.y - top - rows * gap) / rows;
    for (std::size_t i = 0; i < kSpecimensPerPage; ++i) {
        layout.cards[i] = {gap + static_cast<float>(i % columns) * (cw + gap),
                           top + static_cast<float>(i / columns) * (ch + gap), cw, ch};
    }
    return layout;
}
inline std::optional<std::size_t> galleryCardAt(Vector2 p, float w, float h) {
    const auto layout = galleryLayout(w, h);
    for (std::size_t i = 0; i < layout.cards.size(); ++i)
        if (contains(layout.cards[i], p)) return i;
    return {};
}

// Shared geometry for mouse and touch: child, parents, grandparents.
inline std::array<ToolRect,7> lineageCards(float w,float h) {
    std::array<ToolRect,7> cards{};
    const float u=toolScale(w,h), top=toolbarHeight(w,h,true)+64*u;
    const float row=std::min(112*u,(h*.50f-top)/3.f);
    const float gap=10*u;
    for (int level=0;level<3;++level) {
        const int n=1<<level, first=n-1;
        const float span=w/n, cw=std::min(span-gap*2,320*u);
        for(int i=0;i<n;++i) cards[first+i]={span*(i+.5f)-cw*.5f,top+level*row,cw,row-gap};
    }
    return cards;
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
    bool m_gallery = false, m_hudHidden = false, m_habitat = false, m_lineage = false;
public:
    void reset() { m_contacts.clear(); m_previousWorldCount = 0; }
    Navigation update(std::span<const thengine::TouchPoint> touches, float w, float h, bool focused, std::span<const ToolRect> panels = {}, bool gallery = false, bool hudHidden = false, bool habitat = false, bool lineage = false) {
        Navigation out;
        if (!focused || w <= 0 || h <= 0) { reset(); return out; }
        if (w != m_width || h != m_height || gallery != m_gallery || hudHidden != m_hudHidden || habitat != m_habitat || lineage != m_lineage) { reset(); m_width = w; m_height = h; m_gallery = gallery; m_hudHidden = hudHidden; m_habitat = habitat; m_lineage = lineage; }
        const auto blocked = [&](Vector2 p) {
            return inToolbar(p, w, h, gallery, hudHidden, habitat) || std::any_of(panels.begin(), panels.end(), [&](ToolRect r) { return contains(r, p); });
        };
        for (auto& c : m_contacts) { c.prev = c.pos; c.wasDown = c.down; c.seen = false; }
        const float slop = std::max(3.0f, 9.0f * toolScale(w, h));
        for (const auto& t : touches) {
            auto it = std::find_if(m_contacts.begin(), m_contacts.end(), [&](const Contact& c) {
                return c.device == t.deviceId && c.finger == t.fingerId && !c.seen;
            });
            if (t.justPressed && it == m_contacts.end()) {
                const Vector2 p{t.startX * w, t.startY * h};
                m_contacts.push_back({t.deviceId, t.fingerId, p, p, p, toolAt(p, w, h, gallery, hudHidden, habitat, lineage), blocked(p)});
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
            if (c.tool && toolAt(c.pos, w, h, gallery, hudHidden, habitat, lineage) == c.tool) out.tool = c.tool;
            else if (!c.blocked && !c.multi && !blocked(c.pos)) { out.pick = true; out.pickAt = c.pos; }
        }
        std::erase_if(m_contacts, [](const Contact& c) { return !c.seen || !c.down || c.canceled; });
        m_previousWorldCount = n;
        return out;
    }
};
} // namespace ottiaiset
