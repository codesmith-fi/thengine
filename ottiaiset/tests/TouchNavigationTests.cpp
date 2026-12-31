#include "TouchNavigation.h"
#include "ScreenStates.h"
#include <array>
#include <cstdio>
#include <cstdlib>

using namespace ottiaiset;
using thengine::TouchPoint;
#define CHECK(e) do { if (!(e)) { std::fprintf(stderr, "Line %d: %s\n", __LINE__, #e); std::exit(1); } } while (false)

constexpr float W = 1600, H = 900;
TouchPoint point(unsigned id, float x, float y) {
    TouchPoint t;
    t.deviceId = 1; t.fingerId = id;
    t.x = t.startX = x / W; t.y = t.startY = y / H;
    t.down = t.justPressed = true;
    return t;
}
void move(TouchPoint& t, float x, float y) {
    t.x = x / W; t.y = y / H; t.justPressed = false;
}
void release(TouchPoint& t) {
    t.down = t.justPressed = false; t.justReleased = true;
}
int main() {
    // Exactly one scene gets update, render and HUD on each screen switch.
    AquariumScreens screens;
    std::array<int,3> updates{}, draws{}, huds{}, enters{};
    int sceneOrder=-1;
    for(int i=0;i<3;++i) {
        screens.add(static_cast<Screen>(i),[&,i](float){++updates[i];},[&,i]{++draws[i];sceneOrder=i;},
            [&,i]{CHECK(sceneOrder==i);++huds[i];},[&,i]{++enters[i];});
    }
    for(auto screen:{Screen::World,Screen::Collection,Screen::Habitat,Screen::Collection,Screen::World}) {
        screens.activate(screen);
        CHECK(screens.current()==screen);
        CHECK(screens.update(.01f));
        screens.render();
    }
    CHECK((updates==std::array<int,3>{2,2,1}));
    CHECK(draws==updates && huds==updates && enters==updates);
    screens.activate(Screen::World); CHECK(enters[0]==2);
    TouchNavigation nav;
    auto update = [&](std::span<const TouchPoint> t, bool focus = true) {
        return nav.update(t, W, H, focus);
    };
    // A tap selects, a drag never selects even if it comes back to the start.
    auto a = point(1, 600, 400);
    CHECK(!update({&a, 1}).pick);
    release(a);
    CHECK(update({&a, 1}).pick);
    a = point(2, 600, 400);
    update({&a, 1});
    move(a, 700, 400);
    CHECK(update({&a, 1}).drag.x > 90);
    move(a, 600, 400);
    update({&a, 1});
    release(a);
    CHECK(!update({&a, 1}).pick);

    // Independent fingers pinch and rotate. Adding/removing a finger rebases.
    std::array pair{point(3, 500, 300), point(4, 700, 300)};
    auto x = update(pair);
    CHECK(x.zoom == 1 && x.drag.length() == 0);
    move(pair[0], 400, 300); move(pair[1], 800, 300);
    x = update(pair);
    CHECK(x.twoFinger && x.zoom > 1.9f && !x.pick);
    move(pair[0], 600, 100); move(pair[1], 600, 500);
    x = update(pair);
    CHECK(x.twoFinger && x.twist > 1.5f);
    release(pair[1]);
    x = update(pair);
    CHECK(!x.pick && x.drag.length() == 0 && x.zoom == 1);
    release(pair[0]);
    CHECK(!update(pair).pick);

    auto r = toolRect(Tool::Speed, W, H);
    a = point(5, r.x + r.w / 2, r.y + r.h / 2);
    CHECK(!update({&a, 1}).tool);
    release(a);
    x = update({&a, 1});
    CHECK(x.tool == Tool::Speed && !x.pick && x.drag.length() == 0);
    a = point(6, r.x + r.w / 2, r.y + r.h / 2);
    update({&a, 1});
    move(a, 400, 300); release(a);
    x = update({&a, 1});
    CHECK(!x.tool && !x.pick);

    // A canceled/out-of-window or focus-lost tap must never activate a tool or pick.
    for (int reason = 0; reason < 3; ++reason) {
        a = point(7, r.x + r.w / 2, r.y + r.h / 2);
        update({&a, 1});
        release(a);
        a.canceled = reason == 0; a.leftWindow = reason == 1;
        CHECK(!update({&a, 1}, reason != 2).tool);
    }
    a = point(8, 600, 400);
    a.down = false; a.justReleased = true;
    CHECK(update({&a, 1}).pick); // tap entirely between frames

    // Fullscreen exit hints at the bottom cannot cover any controls.
    CHECK(inToolbar({W / 2, 1}, W, H));
    CHECK(!inToolbar({W / 2, H - 1}, W, H));
    const auto hud=hudRect(W,H);
    CHECK(toolAt({hud.x+hud.w/2,hud.y+hud.h/2},W,H,false,true)==Tool::ToggleHud);
    CHECK(!inToolbar({W/2,1},W,H,false,true));
    for(auto tool:kHabitatTools) {
        const auto rect=toolRect(tool,W,H,true,true);
        CHECK(toolAt({rect.x+rect.w/2,rect.y+rect.h/2},W,H,true,false,true)==tool);
    }
    // Cinema Mode hides all toolbar hit targets, except the dedicated restore
    // button. No invisible Friendly Fire buttons or world-pick fallthrough.
    const auto cinema=toolRect(Tool::ToggleHud,W,H,true,true);
    const auto fire=toolRect(Tool::Chaos,W,H,true,true);
    const auto restoreRect=cinemaRestoreRect(W,H);
    const Vector2 restore{restoreRect.x+restoreRect.w/2,restoreRect.y+restoreRect.h/2};
    CHECK(toolAt({cinema.x+cinema.w/2,cinema.y+cinema.h/2},W,H,true,false,true)==Tool::ToggleHud);
    CHECK(!toolAt({fire.x+fire.w/2,fire.y+fire.h/2},W,H,true,true,true));
    CHECK(!inToolbar({fire.x+fire.w/2,fire.y+fire.h/2},W,H,true,true,true));
    CHECK(toolAt(restore,W,H,true,true,true)==Tool::ToggleHud);
    CHECK(inToolbar(restore,W,H,true,true,true));
    auto cinemaUpdate=[&](std::span<const TouchPoint> t,bool hidden=true){
        return nav.update(t,W,H,true,{},true,hidden,true);
    };
    a=point(44,restore.x,restore.y);
    CHECK(!cinemaUpdate({&a,1}).tool); release(a);
    auto cinemaResult=cinemaUpdate({&a,1});
    CHECK(cinemaResult.tool==Tool::ToggleHud && !cinemaResult.pick);
    a=point(45,restore.x,restore.y);
    cinemaUpdate({&a,1});release(a);a.canceled=true;
    CHECK(!cinemaUpdate({&a,1}).tool);
    a=point(46,600,400);cinemaUpdate({&a,1});move(a,700,400);
    CHECK(cinemaUpdate({&a,1}).drag.x>90);
    release(a);CHECK(!cinemaUpdate({&a,1}).tool);
    a=point(47,fire.x+fire.w/2,fire.y+fire.h/2);
    cinemaUpdate({&a,1},false);release(a);
    CHECK(!cinemaUpdate({&a,1}).tool); // no held contact through a mode switch
    for (int i = 0; i < kWorldToolCount; ++i) {
        r = toolRect(static_cast<Tool>(i), W, H);
        CHECK(r.y + r.h <= toolbarHeight(W, H));
    }

    // Feed is a normal tap-only tool; feeding taps cannot fall through panels.
    r = toolRect(Tool::Feed, W, H);
    a = point(9, r.x + r.w / 2, r.y + r.h / 2);
    update({&a, 1}); release(a);
    CHECK(update({&a, 1}).tool == Tool::Feed);
    std::array panels{ToolRect{500, 300, 200, 200}};
    a = point(10, 600, 400);
    nav.update({&a, 1}, W, H, true, panels); release(a);
    CHECK(!nav.update({&a, 1}, W, H, true, panels).pick);
    a = point(11, 800, 400);
    nav.update({&a, 1}, W, H, true, panels); release(a);
    CHECK(nav.update({&a, 1}, W, H, true, panels).pick);

    for(const auto size:{Vector2{W,H},Vector2{400,800},Vector2{900,400}}) {
        for(auto tool:kLineageTools) {
            const auto r=toolRect(tool,size.x,size.y,true,false,true);
            CHECK(toolAt({r.x+r.w/2,r.y+r.h/2},size.x,size.y,true,false,false,true)==tool);
        }
        const auto cards=lineageCards(size.x,size.y);
        for(const auto r:cards) CHECK(r.w>0 && r.h>0 && r.x>=0 && r.x+r.w<=size.x && r.y+r.h<size.y);
    }
    // Favorite slots use distinct controls and cannot activate on cancelled touches.
    for (auto tool : {Tool::FavoriteA, Tool::FavoriteB, Tool::Breed, Tool::Collect, Tool::Terrarium, Tool::Lineage, Tool::Wish}) {
        r = toolRect(tool, W, H);
        a = point(12, r.x + r.w / 2, r.y + r.h / 2);
        CHECK(!update({&a, 1}).tool); release(a);
        x = update({&a, 1}); CHECK(x.tool == tool && !x.pick);
        a = point(13, r.x + r.w / 2, r.y + r.h / 2);
        update({&a, 1}); release(a); a.canceled = true;
        CHECK(!update({&a, 1}).tool);
    }

    // Portrait layout remains inside window; all buttons are independently hit-testable.
    for (int i = 0; i < kWorldToolCount; ++i) {
        const auto tool = static_cast<Tool>(i);
        r = toolRect(tool, 400, 800);
        CHECK(r.x >= 0 && r.y >= 0 && r.x + r.w <= 400 && r.y + r.h <= 800);
        CHECK(toolAt({r.x + r.w / 2, r.y + r.h / 2}, 400, 800) == tool);
    }
    // The collection controls are modal and use different hit geometry.
    for (const auto size : {Vector2{W, H}, Vector2{400, 800}, Vector2{900, 400}}) {
        const auto layout = galleryLayout(size.x, size.y);
        for (auto tool : kGalleryTools) {
            r = toolRect(tool, size.x, size.y, true);
            CHECK(r.w > 0 && r.h > 0 && r.x >= 0 && r.x + r.w <= size.x);
            CHECK(toolAt({r.x + r.w/2, r.y + r.h/2}, size.x, size.y, true) == tool);
        }
        for (std::size_t n = 0; n < layout.cards.size(); ++n) {
            r = layout.cards[n];
            CHECK(r.w > 0 && r.h > 0 && r.y >= layout.heading.y + layout.heading.h && r.y + r.h < layout.details.y);
            CHECK(galleryCardAt({r.x+r.w/2, r.y+r.h/2}, size.x, size.y) == n);
        }
        CHECK(!galleryCardAt({layout.details.x + 1, layout.details.y + 1}, size.x, size.y));
    }
    auto galleryUpdate = [&](std::span<const TouchPoint> t, bool gallery = true) {
        return nav.update(t, W, H, true, {}, gallery);
    };
    for (auto tool : {Tool::Terrarium, Tool::PreviousPage, Tool::NextPage, Tool::Release}) {
        r = toolRect(tool, W, H, true);
        a = point(14, r.x+r.w/2, r.y+r.h/2);
        CHECK(!galleryUpdate({&a, 1}).tool);
        release(a); x = galleryUpdate({&a, 1}); CHECK(x.tool == tool && !x.pick);
        a = point(15, r.x+r.w/2, r.y+r.h/2);
        galleryUpdate({&a, 1}); release(a); a.canceled = true;
        CHECK(!galleryUpdate({&a, 1}).tool);
    }
    r = galleryLayout(W, H).cards[0];
    a = point(16, r.x+r.w/2, r.y+r.h/2);
    galleryUpdate({&a, 1}); release(a);
    x = galleryUpdate({&a, 1}); CHECK(x.pick && galleryCardAt(x.pickAt, W, H) == 0);
    // A held contact may not leak through a mode change.
    a = point(17, 600, 400); galleryUpdate({&a, 1}); release(a);
    CHECK(!galleryUpdate({&a, 1}, false).pick);
}
