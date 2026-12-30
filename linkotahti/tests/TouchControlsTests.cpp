#include "TouchControls.h"
#include <array>
#include <cstdio>
#include <cstdlib>

using namespace linkotahti;
using thengine::TouchPoint;

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Line %d: %s\n", __LINE__, #expr); std::exit(1); } } while (false)

static TouchPoint finger(unsigned id, Vec at) {
    TouchPoint p;
    p.deviceId = 1; p.fingerId = id;
    p.x = p.startX = at.x / kWidth;
    p.y = p.startY = at.y / kHeight;
    p.down = p.justPressed = true;
    return p;
}
static void release(TouchPoint& p, bool canceled = false) {
    p.down = p.justPressed = false;
    p.justReleased = true;
    p.canceled = canceled;
}

int main() {
    TouchControls controls;
    float angle = 1, power = .5f;
    auto update = [&](std::span<const TouchPoint> contacts, TouchScreen screen, bool focused = true) {
        return controls.update(contacts, screen, 1280, 720, true, focused, angle, power);
    };

    // Independent fingers: moving does not steal the reel, releasing reel does not stop moving.
    std::array contacts{finger(1, touchMove), finger(2, touchReel)};
    auto a = update(contacts, TouchScreen::Playing);
    CHECK(a.moving && a.reel);
    contacts[0].justPressed = contacts[1].justPressed = false;
    contacts[0].x += 40 / kWidth;
    release(contacts[1]);
    a = update(contacts, TouchScreen::Playing);
    CHECK(a.moving && a.move.x > .4f && !a.reel);
    release(contacts[0], true);
    a = update(contacts, TouchScreen::Playing);
    CHECK(!a.moving && !a.reel);

    // Tap a menu, then a screen reset must not repurpose the old contact as an aim.
    auto menu = finger(3, {640, 510});
    CHECK(update({&menu, 1}, TouchScreen::Title).selection == -1);
    release(menu);
    CHECK(update({&menu, 1}, TouchScreen::Title).selection == 1);
    controls.reset();
    CHECK(!update({&menu, 1}, TouchScreen::Puzzle).launch);

    // Aim plus a second finger toggling Goo; only the aim contact may throw.
    contacts = {finger(4, {600, 400}), finger(5, touchGoo)};
    a = update(contacts, TouchScreen::Puzzle);
    CHECK(a.aiming && !a.launch && !a.goo);
    contacts[0].justPressed = false;
    contacts[0].x += 100 / kWidth;
    release(contacts[1]);
    a = update(contacts, TouchScreen::Puzzle);
    CHECK(a.aiming && !a.launch && a.goo && a.aim.x > 690);
    release(contacts[0]);
    a = update(contacts, TouchScreen::Puzzle);
    CHECK(a.launch && !a.goo);

    // Canvas exit, pointer cancel and focus loss restore the original aim and never launch.
    for (int reason = 0; reason < 3; ++reason) {
        angle = 1; power = .5f;
        auto aim = finger(6, {600, 400});
        CHECK(update({&aim, 1}, TouchScreen::Puzzle).aiming);
        angle = 2; power = .9f;
        release(aim, reason == 0);
        aim.leftWindow = reason == 1;
        a = update({&aim, 1}, TouchScreen::Puzzle, reason != 2);
        CHECK(!a.aiming && !a.launch && angle == 1 && power == .5f);
        aim.canceled = aim.leftWindow = false;
        CHECK(!update({&aim, 1}, TouchScreen::Puzzle).launch);
    }

    // Fast tap between frames (both edges together) launches exactly once.
    auto tap = finger(7, {600, 400});
    tap.down = false; tap.justReleased = true;
    CHECK(update({&tap, 1}, TouchScreen::Puzzle).launch);
    CHECK(!update({}, TouchScreen::Puzzle).launch);
}
