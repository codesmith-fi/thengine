#pragma once
// Game-space gesture routing, independent of the renderer and SDL.
#include "World.h"
#include "thengine/Input.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <vector>

namespace linkotahti {
enum class TouchScreen { Title, Playing, Paused, Over, Puzzle };
inline constexpr Vec touchMove{110, 600}, touchReel{1170, 600};
inline constexpr Vec touchPause{1180, 100}, touchMenu{100, 100}, touchRestart{1180, 100}, touchGoo{1180, 185};
inline constexpr Vec touchConfirm{640, 490};
inline constexpr float touchRadius = 85.0f;

struct TouchActions {
    Vec move, aim;
    bool moving = false, reel = false, aiming = false, launch = false;
    bool pause = false, menu = false, restart = false, goo = false, confirm = false;
    int selection = -1;
};

class TouchControls {
    enum class TouchRole { Move, Reel, Aim, Pause, Menu, Restart, Goo, Confirm, Arcade, Puzzle };
    struct TouchBinding { std::uint64_t device, finger; TouchRole role; float aimAngle, aimPower; };
    std::vector<TouchBinding> m_touchBindings;
    [[nodiscard]] static Vec touchWorld(float x, float y, int width, int height) {
        const float w = static_cast<float>(std::max(1, width));
        const float h = static_cast<float>(std::max(1, height));
        const float scale = std::min(w / linkotahti::kWidth, h / linkotahti::kHeight);
        return {(x - 0.5f) * w / scale + linkotahti::kWidth * 0.5f,
                (y - 0.5f) * h / scale + linkotahti::kHeight * 0.5f};
    }
    static bool touchHit(Vec p, Vec center, float hw = 85, float hh = 35) {
        return std::abs(p.x - center.x) <= hw && std::abs(p.y - center.y) <= hh;
    }
    static std::optional<TouchRole> touchRole(Vec p, TouchScreen screen, bool gooAvailable) {
        switch (screen) {
        case TouchScreen::Title:
            if (touchHit(p, {640, 450.0f}, 220, 28)) return TouchRole::Arcade;
            if (touchHit(p, {640, 510.0f}, 220, 28)) return TouchRole::Puzzle;
            break;
        case TouchScreen::Playing:
            if ((p - touchMove).length() <= touchRadius) return TouchRole::Move;
            if ((p - touchReel).length() <= touchRadius) return TouchRole::Reel;
            if (touchHit(p, touchPause)) return TouchRole::Pause;
            break;
        case TouchScreen::Puzzle:
            if (touchHit(p, touchMenu)) return TouchRole::Menu;
            if (touchHit(p, touchRestart)) return TouchRole::Restart;
            if (gooAvailable && touchHit(p, touchGoo)) return TouchRole::Goo;
            if (p.x >= 0 && p.x <= linkotahti::kWidth && p.y >= 0 && p.y <= linkotahti::kHeight)
                return TouchRole::Aim;
            break;
        case TouchScreen::Paused:
        case TouchScreen::Over:
            if (touchHit(p, touchMenu)) return TouchRole::Menu;
            if (touchHit(p, touchConfirm, 145, 40)) return TouchRole::Confirm;
            break;
        }
        return std::nullopt;
    }
public:
    void reset() { m_touchBindings.clear(); }
    TouchActions update(std::span<const thengine::TouchPoint> fingers, TouchScreen screen,
                        int width, int height, bool gooAvailable, bool focused,
                        float& aimAngle, float& aimPower) {
        TouchActions m_touch;
        for (const auto& finger : fingers) {
            auto bound = std::find_if(m_touchBindings.begin(), m_touchBindings.end(), [&](const TouchBinding& b) {
                return b.device == finger.deviceId && b.finger == finger.fingerId;
            });
            if (finger.justPressed && bound == m_touchBindings.end()) {
                if (auto role = touchRole(touchWorld(finger.startX, finger.startY, width, height), screen, gooAvailable)) {
                    // Each role has a single owner; extra fingers cannot steal it.
                    if (std::none_of(m_touchBindings.begin(), m_touchBindings.end(),
                                     [&](const TouchBinding& b) { return b.role == *role; })) {
                        m_touchBindings.push_back({finger.deviceId, finger.fingerId, *role, aimAngle, aimPower});
                        bound = std::prev(m_touchBindings.end());
                    }
                }
            }
            if (bound == m_touchBindings.end()) continue;
            const auto role = bound->role;
            // Browsers may keep a pointer captured beyond the canvas edge.
            // Cancel that gesture even if SDL subsequently reports a normal UP.
            if (finger.canceled || finger.leftWindow || !focused) {
                if (role == TouchRole::Aim) {
                    aimAngle = bound->aimAngle;
                    aimPower = bound->aimPower;
                }
                m_touchBindings.erase(bound);
                continue;
            }
            const Vec p = touchWorld(finger.x, finger.y, width, height);
            const bool released = finger.justReleased && !finger.canceled;
            if (role == TouchRole::Move && finger.down) {
                m_touch.moving = true;
                m_touch.move = (p - touchMove) * (1.0f / touchRadius);
                if (m_touch.move.length() > 1) m_touch.move = m_touch.move.normalized();
            } else if (role == TouchRole::Reel && finger.down) {
                m_touch.reel = true;
            } else if (role == TouchRole::Aim && (finger.down || released)) {
                if (!m_touch.launch) {
                    m_touch.aiming = true;
                    m_touch.aim = p;
                    m_touch.launch = released;
                }
            } else if (released && touchRole(p, screen, gooAvailable) == role) {
                switch (role) {
                case TouchRole::Pause: m_touch.pause = true; break;
                case TouchRole::Menu: m_touch.menu = true; break;
                case TouchRole::Restart: m_touch.restart = true; break;
                case TouchRole::Goo: m_touch.goo = true; break;
                case TouchRole::Confirm: m_touch.confirm = true; break;
                case TouchRole::Arcade: m_touch.selection = 0; break;
                case TouchRole::Puzzle: m_touch.selection = 1; break;
                default: break;
                }
            }
            if (!finger.down) m_touchBindings.erase(bound);
        }
        return m_touch;
    }

};
} // namespace linkotahti
