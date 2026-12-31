// Öttiäiset: a sandbox where critters in water and on land evolve by natural
// selection, with optional feeding, assisted breeding and specimen collecting.
#include "CritterArt.h"
#include "Ecosystem.h"
#include "View3D.h"
#include "TouchNavigation.h"
#include "TerrariumStorage.h"
#include "ScreenStates.h"
#include "BreedingWishes.h"

#include "thengine/ContentManager.h"
#include "thengine/Game.h"
#include "thengine/Input.h"
#include "thengine/Renderer.h"
#include "thengine/graphics/PostProcessBloom.h"
#include "thengine/graphics/SpriteBatch.h"
#include "thengine/graphics/SpriteFont.h"
#include "thengine/graphics/VectorBatch.h"
#include "thengine/view/Camera2D.h"

#include <array>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <random>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#ifdef __EMSCRIPTEN__
EM_JS(int, beginWebName, (const char* ptr, int bytes), {
    return Module['beginSpecimenName'] && Module['beginSpecimenName'](new TextDecoder().decode(HEAPU8.subarray(ptr,ptr+bytes))) ? 1 : 0;
});
EM_JS(int, pollWebName, (char* ptr, int capacity), {
    const value = Module['takeSpecimenName']();
    if (value === undefined) return -1;
    if (value === null) return -2;
    const bytes = new TextEncoder().encode(value);
    if (bytes.length > capacity) return -3;
    HEAPU8.set(bytes,ptr);
    return bytes.length;
});
#endif

namespace te = thengine;
namespace ot = ottiaiset;
using te::Vector2;

namespace {

constexpr std::array<int, 6> kSpeeds{1, 2, 4, 8, 16, 64};
constexpr ot::Orbit kLineUpView{0.0f, 25.0f, 0.0f, 0.75f, 720.0f};
constexpr std::array<const char*, ot::kGeneCount> kEnglishGenes{
    "Size", "Slenderness", "Muscle", "Leg pairs", "Joints", "Leg length", "Step rate", "Fins",
    "Gills", "Sense", "Diet", "Fear", "Habitat", "Fertility", "Care", "Wander", "Hue"};
constexpr float kDrawScale = 1.5f; // critters are drawn larger than they are
const te::Color kWhite{235, 240, 255}, kDim{145, 160, 190}, kWater{90, 180, 255}, kLand{170, 220, 90},
    kHunter{255, 90, 80}, kPanel{6, 10, 20, 215}, kEdge{90, 120, 170, 160};

constexpr te::Color kFavoriteColors[] = {{255, 115, 210}, {120, 255, 190}};

struct Options {
    std::uint64_t seed = 0; // 0: a new one each time
    float warp = 0.0f;      // world seconds to run before showing
    int speed = 0;          // index into kSpeeds
    bool follow = false;    // start by following a hunter
    bool flat = false;      // start in the 2D view
    bool lineUp = false;    // start with the line-up
    float distance = 0.0f;  // 3D camera distance
};

class Sandbox : public te::Game {
public:
    explicit Sandbox(Options options)
        : te::Game("Öttiäiset - A simulation of totally irresponsible natural selection", 1600, 900), m_options(options), m_speed(options.speed) {
#ifdef __EMSCRIPTEN__
        setFramerateLimit(60);
        // Avoid mobile DPR multiplying the swapchain and depth buffer sizes.
        setHighPixelDensity(false);
#else
        setFramerateLimit(120);
#endif
    }

protected:
    void onPreWindowCreate() override { te::Input::setTouchMouseEmulation(false); }

    void onLoadContent() override {
        te::Renderer& r = getRenderer();
        m_content = std::make_unique<te::ContentManager>(r);
        m_batch = std::make_unique<te::SpriteBatch>(r);
        m_vectors = std::make_unique<te::VectorBatch>(r);
        m_bloom = std::make_unique<te::PostProcessBloom>(r);
        m_bloom->setIntensity(0.55f);
        m_bloom->setThreshold(0.6f);
        m_font = m_content->loadFont("assets/fonts/DejaVuSansMono.ttf", 32.0f, 1024, 1024);
        // Without its shaders the sandbox stays flat.
        m_has3d = m_view.load(r);
        m_3d = m_has3d && !m_options.flat;
        m_lineUp.reserve(12);
#ifdef __EMSCRIPTEN__
        m_storageState = m_terrariumStorage.load(m_terrarium, {});
#else
        m_storageState = m_terrariumStorage.load(m_terrarium, getWritablePrefPath("codesmith", "ottiaiset"));
#endif
        m_terrariumSaved = m_storageState == ot::TerrariumStorage::State::Ready;
        newWorld(m_options.seed);
        for (float t = 0.0f; t < m_options.warp; t += ot::kTick) m_world.step();
        if (m_options.follow) pickCritter(true);
        if (m_options.distance > 0.0f) m_orbit.distance = m_options.distance;
        if (m_options.lineUp && m_has3d) showLineUp();
        setupScreens();
    }

    bool onUpdate(float dt) override {
        using te::Input;
        using te::Key;
        if (!m_font) {
            std::fprintf(stderr, "Öttiäiset: assets are missing\n");
#ifdef __EMSCRIPTEN__
            EM_ASM({ if (Module['reportStartupError']) Module['reportStartupError'](); });
#endif
            return false;
        }
        if (m_renaming) {
            m_width = static_cast<float>(std::max(1,getWindowWidth()));
            m_height = static_cast<float>(std::max(1,getWindowHeight()));
            readNavigation();
            updateRename();
            return true;
        }
        if (Input::isKeyJustPressed(Key::Q)) return false;
        if (Input::isKeyJustPressed(Key::F11)) setFullscreen(!isFullscreen());
        if (!inTerrarium()) {
            if (Input::isKeyJustPressed(Key::Space)) m_paused = !m_paused;
            for (std::size_t i = 0; i < kSpeeds.size(); ++i) {
                const Key key = static_cast<Key>(static_cast<int>(Key::Digit1) + static_cast<int>(i));
                if (Input::isKeyJustPressed(key)) {
                    m_speed = static_cast<int>(i);
                    m_paused = false;
                }
            }
            if (Input::isKeyJustPressed(Key::R)) newWorld(0);
            if (Input::isKeyJustPressed(Key::V) && m_has3d) {
                m_3d = !m_3d;
                m_lineUp.clear();
            }
            if (Input::isKeyJustPressed(Key::L) && m_has3d) {
                if (m_lineUp.empty()) showLineUp();
                else m_lineUp.clear();
            }
            if (Input::isKeyJustPressed(Key::G)) m_panel = (m_panel + 1) % 3;
            if (Input::isKeyJustPressed(Key::Tab)) pickCritter(Input::isKeyPressed(Key::LeftShift));
            if (Input::isKeyJustPressed(Key::F)) m_follow = !m_follow;
            if (Input::isKeyJustPressed(Key::Escape) && !m_hudHidden) { m_selected = 0; m_feeding = false; }
            if (Input::isKeyJustPressed(Key::C)) resetCamera();
        }
        m_width = static_cast<float>(std::max(1, getWindowWidth()));
        m_height = static_cast<float>(std::max(1, getWindowHeight()));
        readNavigation();
        if (m_navigation.tool) applyTool(*m_navigation.tool);
        if (m_renaming) return true;
        if (inHabitat() && (m_cinemaMode||Input::isKeyJustPressed(Key::H))) {
            if(Input::isKeyJustPressed(Key::H)||Input::isKeyJustPressed(Key::Escape)) applyTool(ot::Tool::ToggleHud);
            else if(Input::isKeyJustPressed(Key::O)) applyTool(ot::Tool::HabitatOrbit);
            else if(Input::isKeyJustPressed(Key::P)) applyTool(ot::Tool::HabitatPan);
        } else if (inLineage()) {
            if (Input::isKeyJustPressed(Key::Escape) || Input::isKeyJustPressed(Key::J)) applyTool(ot::Tool::Lineage);
        } else if (Input::isKeyJustPressed(Key::J)) applyTool(ot::Tool::Lineage);
        else if (Input::isKeyJustPressed(Key::T)) applyTool(ot::Tool::Terrarium);
        else if (inTerrarium()) {
            if (Input::isKeyJustPressed(Key::Escape)) applyTool(ot::Tool::Terrarium);
            else if (Input::isKeyJustPressed(Key::V)) applyTool(ot::Tool::Habitat);
            else if (inHabitat() && Input::isKeyJustPressed(Key::O)) applyTool(ot::Tool::HabitatOrbit);
            else if (inHabitat() && Input::isKeyJustPressed(Key::P)) applyTool(ot::Tool::HabitatPan);
            else if (!inHabitat() && Input::isKeyJustPressed(Key::N)) applyTool(ot::Tool::Rename);
            else if (Input::isKeyJustPressed(Key::Left)) applyTool(ot::Tool::PreviousPage);
            else if (Input::isKeyJustPressed(Key::Right)) applyTool(ot::Tool::NextPage);
            else if (Input::isKeyJustPressed(Key::Delete)) applyTool(ot::Tool::Release);
        } else if (Input::isKeyJustPressed(Key::H) || (m_hudHidden && Input::isKeyJustPressed(Key::Escape))) {
            applyTool(ot::Tool::ToggleHud);
        } else if (!m_hudHidden) {
            if (Input::isKeyJustPressed(Key::B)) applyTool(ot::Tool::Feed);
            if (Input::isKeyJustPressed(Key::Z)) applyTool(ot::Tool::FavoriteA);
            if (Input::isKeyJustPressed(Key::X)) applyTool(ot::Tool::FavoriteB);
            if (Input::isKeyJustPressed(Key::Y)) applyTool(ot::Tool::Breed);
            if (Input::isKeyJustPressed(Key::K)) applyTool(ot::Tool::Collect);
            if (Input::isKeyJustPressed(Key::W)) applyTool(ot::Tool::Wish);
        }

        m_time += dt;
        const bool running=m_screens.update(dt);
        if (Input::isMouseButtonJustReleased(te::MouseButton::Left)) m_mouseClickValid = false;
        return running;
    }

    void onRender(float /*dt*/) override {
        te::Renderer& r = getRenderer();
        int w = 0, h = 0;
        r.getActiveTargetPixelSize(w, h);
        if (w <= 0 || h <= 0 || !m_font) return;
        m_width = static_cast<float>(w);
        m_height = static_cast<float>(h);
        m_screens.render();
    }

private:
    [[nodiscard]] bool inTerrarium() const { return m_screens.current()!=ot::Screen::World; }
    [[nodiscard]] bool inHabitat() const { return m_screens.current()==ot::Screen::Habitat; }
    [[nodiscard]] bool inLineage() const { return m_screens.current()==ot::Screen::Lineage; }
    [[nodiscard]] bool navigationHudHidden() const { return inHabitat()?m_cinemaMode:!inTerrarium()&&m_hudHidden; }
    void setupScreens() {
        using ot::Screen;
        m_screens.add(Screen::World,[this](float dt){updateWorld(dt);},
            [this]{renderWorld();},[this]{renderHud(Screen::World);});
        m_screens.add(Screen::Collection,[this](float){galleryInput();},
            [this]{getRenderer().clear(7,15,23,255);},[this]{renderHud(Screen::Collection);});
        m_screens.add(Screen::Habitat,[this](float dt){habitatInput(dt);},
            [this]{renderHabitat();},[this]{renderHud(Screen::Habitat);},[this]{
                if (m_resumeHabitat) {m_resumeHabitat=false;return;}
                m_habitat.reset(m_terrarium);
                m_habitatOrbit={0,0,.65f,.85f,habitatFitDistance(),0};
                m_autoOrbit=false;
                m_cinemaMode=false;
                m_friendlyConfirmUntil=0;
            });
        m_screens.add(Screen::Lineage,[this](float){lineageInput();},
            [this]{getRenderer().clear(7,15,23,255);},[this]{renderHud(Screen::Lineage);});
        m_screens.activate(Screen::World);
    }

    void updateWorld(float dt) {
        if (!m_paused) {
            m_clock += std::min(dt, 0.05f) * static_cast<float>(kSpeeds[static_cast<std::size_t>(m_speed)]);
            // A slow machine falls behind the wanted speed, not behind the screen.
            #ifdef __EMSCRIPTEN__
            // Fast-forward must yield to the browser even on a slow phone.
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(8);
#endif
            for (int steps = 0; m_clock >= ot::kTick && steps < 120; ++steps) {
#ifdef __EMSCRIPTEN__
                if (steps > 0 && std::chrono::steady_clock::now() >= deadline) break;
#endif
                m_world.step();
                m_clock -= ot::kTick;
            }
            m_clock = std::min(m_clock, ot::kTick);
        }
        if (m_favorites.prune([&](std::uint32_t id) { return m_world.find(id) >= 0; }))
            favoriteNotice("A favorite died; its slot is now free");
        if (m_3d) look3d();
        else look();
    }

    void renderWorld() {
        auto& r=getRenderer();
        const float scale = viewScale();
        const auto clampCentre=[](float v,float extent,float span) { return extent*2>=span?span*.5f:std::clamp(v,extent,span-extent); };
        m_centre={clampCentre(m_centre.x,m_width/(2*scale),ot::kWorldWidth),clampCentre(m_centre.y,m_height/(2*scale),ot::kWorldHeight)};
        m_camera.setZoom(scale);
        m_camera.setPosition(m_centre);

        if (m_3d) {
            r.clear(26, 40, 66, 255);
            const float aspect = m_width / m_height;
            if (m_lineUp.empty()) {
                constrainCamera();
                static_cast<void>(m_view.aim(m_orbit, aspect));
                m_view.draw(m_world, m_paused ? 0.0f : m_clock, m_time, m_selected, m_favorites, !m_hudHidden);
            } else {
                static_cast<void>(m_view.aim(kLineUpView, aspect));
                m_view.drawLineUp(m_lineUp, m_time);
            }
        } else {
            m_bloom->begin();
            r.clear(4, 6, 12, 255);
            m_vectors->begin(m_camera);
            drawWorld();
            m_vectors->end();
            m_bloom->end();
        }

    }

    void renderHabitat() {
        getRenderer().clear(7,15,23,255);
        static_cast<void>(m_view.aim(m_habitatOrbit,m_width/m_height));
        m_view.drawHabitat(m_habitat,m_width/m_height,m_time);
    }

    void renderHud(ot::Screen screenMode) {
        // The display panels, in pixels, sharp on top.
        te::Camera2D screen;
        screen.setPosition({m_width / 2, m_height / 2});
        m_u = m_height / 900.0f;
        m_textCount = 0;
        m_vectors->begin(screen);
        if(screenMode==ot::Screen::Habitat&&m_cinemaMode) {
            drawHudButton();
            m_vectors->end(); drawQueuedText();
            return;
        }
        if (screenMode!=ot::Screen::World) {
            if(screenMode==ot::Screen::Lineage) drawLineage();
            else if(screenMode==ot::Screen::Habitat) drawHabitatText(); else drawTerrarium();
        } else if (!m_hudHidden) {
            if (m_3d && !m_lineUp.empty()) drawLineUpText();
            else { drawStatus(); drawPanel(); drawSelected(); }
        }
        if (screenMode!=ot::Screen::World) drawTerrariumToolbar();
        else {
            if (!m_hudHidden) drawToolbar();
            drawHudButton();
        }
        m_vectors->end();
        drawQueuedText();

        // Complete the collection's geometry AND text before submitting the
        // modal. Renderer preserves the order of the queued vector/sprite batches.
        // On Web the HTML dialog is the modal, so no duplicate canvas dialog.
        if (screenMode==ot::Screen::Collection&&m_renaming&&!m_webRename) {
            m_textCount=0;
            m_vectors->begin(screen);
            drawRename();
            m_vectors->end();
            drawQueuedText();
        }
    }

    void drawQueuedText() {
        m_batch->begin();
        for (std::size_t i = 0; i < m_textCount; ++i) {
            const Text& t = m_texts[i];
            const float s = t.size * m_u / m_font->getSize();
            m_batch->drawString(m_font, t.chars, t.pos, t.color, 0.0f, {0, 0}, {s, s});
        }
        m_batch->end();
    }

    void resetCamera() {
        m_zoom = 1.0f;
        m_follow = false;
        m_centre = {ot::kWorldWidth / 2, ot::kWorldHeight / 2};
        m_orbit = {};
        m_orbit.distance = 2100.0f;
    }

    std::array<ot::ToolRect, 4> feedBlockedPanels() const {
        const float u = m_height / 900.0f, top = ot::toolbarHeight(m_width, m_height);
        return {{{12 * u, top + 12 * u, 330 * u, 132 * u},
                 {m_width - 352 * u, top + 12 * u, m_panel == 2 ? 0.0f : 340 * u, 526 * u},
                 {12 * u, top + 156 * u, m_world.find(m_selected) < 0 ? 0.0f : 330 * u, 506 * u},
                 {0, m_height - 36 * u, m_width, 36 * u}}};
    }

    void readNavigation() {
        using te::Input;
        using te::MouseButton;
        const auto panels = feedBlockedPanels();
        const std::span<const ot::ToolRect> blocked = m_feeding && !inTerrarium() ? std::span<const ot::ToolRect>(panels) : std::span<const ot::ToolRect>{};
        m_navigation = m_touch.update(Input::getTouches(), m_width, m_height, hasWindowFocus(), blocked, inTerrarium(), navigationHudHidden(), inHabitat(), inLineage());
        m_suppressMouse = m_navigation.active;
        Vector2 mouse;
        Input::getMousePosition(&mouse.x, &mouse.y);
        if (m_suppressMouse || !hasWindowFocus()) {
            m_mouseToolbar = false;
            m_mouseTool.reset();
            m_mouseToolMoved = false;
            m_mouseClickValid = false;
            m_suppressMouse = true;
            return;
        }
        const bool panel = std::any_of(blocked.begin(), blocked.end(), [&](ot::ToolRect r) { return ot::contains(r, mouse); });
        if (Input::isMouseButtonJustPressed(MouseButton::Left)) {
            m_mouseToolbar = ot::inToolbar(mouse, m_width, m_height, inTerrarium(), navigationHudHidden(), inHabitat());
            m_mouseTool = ot::toolAt(mouse, m_width, m_height, inTerrarium(), navigationHudHidden(), inHabitat(), inLineage());
            m_mouseToolMoved = false;
            m_mouseClickValid = !m_mouseToolbar && !panel;
            m_pressed = mouse;
        }
        if ((mouse - m_pressed).length() > 6.0f || (Input::isMouseButtonJustReleased(MouseButton::Left) && (panel || ot::inToolbar(mouse, m_width, m_height, inTerrarium(), navigationHudHidden(), inHabitat())))) m_mouseClickValid = false;
        if (m_mouseToolbar) {
            m_mouseToolMoved |= (mouse - m_pressed).length() > std::max(3.0f, 9.0f * ot::toolScale(m_width, m_height));
            m_suppressMouse = true;
            if (Input::isMouseButtonJustReleased(MouseButton::Left)) {
                if (!m_mouseToolMoved && m_mouseTool && m_mouseTool == ot::toolAt(mouse, m_width, m_height, inTerrarium(), navigationHudHidden(), inHabitat(), inLineage()))
                    m_navigation.tool = m_mouseTool;
                m_mouseToolbar = false;
                m_mouseTool.reset();
            }
        }
    }

    void applyTool(ot::Tool tool) {
        using ot::Tool;
        switch (tool) {
        case Tool::Pause: m_paused = !m_paused; break;
        case Tool::Speed: m_speed = (m_speed + 1) % static_cast<int>(kSpeeds.size()); m_paused = false; break;
        case Tool::View: if (m_has3d) { m_3d = !m_3d; m_lineUp.clear(); } break;
        case Tool::Orbit: if (m_3d) m_touchOrbit = !m_touchOrbit; break;
        case Tool::Follow:
            if (m_world.find(m_selected) < 0) pickCritter(false);
            else m_follow = !m_follow;
            break;
        case Tool::Pick: pickCritter(false); break;
        case Tool::Panel: m_panel = (m_panel + 1) % 3; break;
        case Tool::LineUp: if (m_has3d) { if (m_lineUp.empty()) showLineUp(); else m_lineUp.clear(); } break;
        case Tool::Home: resetCamera(); break;
        case Tool::Clear: m_selected = 0; m_follow = false; break;
        case Tool::NewWorld: newWorld(0); break;
        case Tool::Fullscreen: setFullscreen(!isFullscreen()); break;
        case Tool::Feed: if (m_lineUp.empty()) { m_feeding = !m_feeding; m_feedMessageUntil = 0; } break;
        case Tool::FavoriteA: chooseFavorite(0); break;
        case Tool::FavoriteB: chooseFavorite(1); break;
        case Tool::Breed: breedFavorites(); break;
        case Tool::Wish:
            if(!inTerrarium()&&m_lineUp.empty()) {
                m_wishes.cycle();
                m_favoriteMessageUntil=0;
                m_feeding=false;
            }
            break;
        case Tool::Collect: collectSelected(); break;
        case Tool::Terrarium: toggleTerrarium(); break;
        case Tool::Lineage: toggleLineage(); break;
        case Tool::PreviousPage: changeGalleryPage(-1); break;
        case Tool::NextPage: changeGalleryPage(1); break;
        case Tool::Release: if(!inHabitat()) releaseSpecimen(); break;
        case Tool::Rename: if(inTerrarium()&&!inHabitat()) beginRename(); break;
        case Tool::Habitat:
            if(inTerrarium()&&m_has3d&&m_view.hasHabitat()) {
                m_screens.activate(inHabitat()?ot::Screen::Collection:ot::Screen::Habitat);
            }
            break;
        case Tool::Chaos:
            if(inHabitat()) {
                if(m_habitat.chaos()) {m_habitat.toggleChaos();m_friendlyConfirmUntil=0;}
                else if(m_friendlyConfirmUntil>m_time) {m_habitat.toggleChaos();m_friendlyConfirmUntil=0;}
                else m_friendlyConfirmUntil=m_time+12;
            }
            break;
        case Tool::Flare: if(inHabitat()&&m_view.hasFlares()) {m_habitat.toggleFlares();saveLighting();} break;
        case Tool::HabitatOrbit:
            if(inHabitat()) { m_autoOrbit=!m_autoOrbit; if(m_autoOrbit) {m_habitatOrbit.x=m_habitatOrbit.z=0; m_habitatOrbit.pitch=.85f; m_habitatOrbit.distance=habitatFitDistance(); } }
            break;
        case Tool::HabitatPan: if(inHabitat()) m_habitatPan=!m_habitatPan; break;
        case Tool::AddLight: if(inHabitat()) {m_habitat.addLight();saveLighting();} break;
        case Tool::RemoveLight: if(inHabitat()) {m_habitat.removeLight();saveLighting();} break;
        case Tool::LightColor: if(inHabitat()) {m_habitat.cycleLight();saveLighting();} break;
        case Tool::ToggleHud:
            if(inHabitat()) {
                if(m_cinemaMode) m_cinemaMode=false;
                else if(m_habitat.chaos()) galleryNotice("Turn off Friendly Fire before entering Cinema Mode.");
                else {
                    m_cinemaMode=true;
                    m_friendlyConfirmUntil=0; // discard an unconfirmed destructive action
                    m_autoOrbit=true;
                    m_habitatOrbit.x=m_habitatOrbit.z=0;
                    m_habitatOrbit.pitch=.85f;
                    m_habitatOrbit.distance=habitatFitDistance();
                }
            } else if (!inTerrarium()) { m_hudHidden = !m_hudHidden; m_feeding = false; }
            break;
        default: break;
        }
        // A toolbar action and view motion in the same frame must not leak
        // into a newly selected view or world.
        m_navigation.drag = {};
        m_navigation.zoom = 1.0f;
        m_navigation.twist = 0;
        m_navigation.pick = false;
        m_mouseClickValid = false;
        m_mouseToolbar = false;
        m_mouseTool.reset();
        m_dragging = false;
        m_touch.reset();
    }

    void favoriteNotice(const char* message) {
        m_favoriteMessage = message;
        m_favoriteMessageUntil = m_time + 2.5f;
    }

    void chooseFavorite(std::size_t slot) {
        if (!m_lineUp.empty()) return;
        m_feeding = false;
        if (m_world.find(m_selected) < 0) {
            const auto id = m_favorites.get(slot);
            if (m_world.find(id) >= 0) {
                m_selected = id;
                m_follow = true;
                favoriteNotice("Following favorite");
            } else favoriteNotice("Inspect a critter first, then choose Fav A or Fav B");
            return;
        }
        using Change = ot::FavoritePair::Change;
        switch (m_favorites.toggle(slot, m_selected)) {
        case Change::Added: favoriteNotice(m_favorites.ready() ? "Favorite pair selected" : "Favorite selected"); break;
        case Change::Removed: favoriteNotice("Favorite removed"); break;
        case Change::Duplicate: favoriteNotice("This critter is already in the other slot"); break;
        default: break;
        }
    }

    void breedFavorites() {
        if (!m_lineUp.empty()) return;
        m_feeding = false;
        const auto result = m_world.breedFavorites(m_favorites.get(0), m_favorites.get(1));
        using Status = ot::BreedStatus;
        switch (result.status) {
        case Status::Success:
            m_selected = result.childId;
            m_follow = true;
            if (const int index=m_world.find(result.childId);index>=0&&m_wishes.record(m_world.critters()[static_cast<std::size_t>(index)]))
                favoriteNotice("Wish fulfilled! Collect your ridiculously specific offspring (K).");
            else favoriteNotice("Offspring born! Following your new critter");
            // Avoid losing a newborn to fast-forward before it can be inspected.
            m_speed = 0;
            m_clock = 0;
            break;
        case Status::MissingParents: favoriteNotice("Choose two living favorites first"); break;
        case Status::SameParent: favoriteNotice("Choose two different favorites"); break;
        case Status::PopulationFull: favoriteNotice("Population limit reached"); break;
        case Status::TooYoung: favoriteNotice("Both favorites must be at least 6 seconds old"); break;
        case Status::LowEnergy: favoriteNotice("Both favorites need at least 40% energy"); break;
        case Status::LowOxygen: favoriteNotice("Both favorites need at least 35% oxygen"); break;
        case Status::CoolingDown: favoriteNotice("Parents need 5 world seconds between assisted births"); break;
        }
    }

    [[nodiscard]] std::size_t galleryPages() const {
        return std::max<std::size_t>(1, (m_terrarium.size() + ot::kSpecimensPerPage - 1) / ot::kSpecimensPerPage);
    }

    void selectSpecimen(std::size_t index) {
        if (index >= m_terrarium.size()) return;
        m_gallerySelected = index;
        m_galleryPage = index / ot::kSpecimensPerPage;
        m_releaseConfirmUntil = 0;
    }

    void galleryNotice(const char* message) {
        m_galleryNotice = message;
        m_galleryNoticeUntil = m_time + 4.0f;
    }

    void collectSelected() {
        if (inTerrarium() || !m_lineUp.empty()) return;
        const int index = m_world.find(m_selected);
        if (index < 0) { favoriteNotice("Inspect a living critter first"); return; }
        m_feeding = false;
        const auto& c = m_world.critters()[static_cast<std::size_t>(index)];
        const auto result = m_terrarium.collect({m_seed, c, m_world.time(), m_world.terrain().water(c.pos),0,{},m_world.ancestors(c)});
        using Status = ot::Terrarium::AddStatus;
        switch (result.status) {
        case Status::Added:
            m_collectedId = c.id; m_collectedUntil = m_time + 2.5f;
            selectSpecimen(result.index);
            m_terrariumSaved = m_terrariumStorage.save(m_terrarium);
            favoriteNotice(m_terrariumSaved ? "Collected! Open Terrarium to view your specimen" :
                           "Collected for this session; local save unavailable");
            break;
        case Status::Duplicate:
            selectSpecimen(result.index);
            favoriteNotice("This specimen is already in your terrarium");
            break;
        case Status::Full: favoriteNotice("Terrarium full; remove a specimen to make room"); break;
        case Status::Invalid: favoriteNotice("This specimen cannot be collected"); break;
        }
    }

    void toggleTerrarium() {
        m_screens.activate(inTerrarium()?ot::Screen::World:ot::Screen::Collection);
        m_feeding = false;
        m_releaseConfirmUntil = 0;
        m_galleryNoticeUntil = 0;
        if (inTerrarium() && !m_gallerySelected && m_terrarium.size() > 0) selectSpecimen(0);
    }

    void changeGalleryPage(int delta) {
        if (!inTerrarium() || inHabitat()) return;
        const auto next = static_cast<std::size_t>(std::clamp(static_cast<int>(m_galleryPage) + delta,
                         0, static_cast<int>(galleryPages() - 1)));
        if (next != m_galleryPage) {
            m_galleryPage = next;
            m_gallerySelected.reset();
            m_releaseConfirmUntil = 0;
        }
    }

    void releaseSpecimen() {
        if (!inTerrarium() || !m_gallerySelected || *m_gallerySelected >= m_terrarium.size()) return;
        if (m_time >= m_releaseConfirmUntil) {
            m_releaseConfirmUntil = m_time + 5.0f;
            galleryNotice("Remove this specimen from your collection? Press Remove again.");
            return;
        }
        const auto index = *m_gallerySelected;
        if (!m_terrarium.remove(index)) return;
        m_gallerySelected.reset();
        m_releaseConfirmUntil = 0;
        m_galleryPage = std::min(m_galleryPage, galleryPages() - 1);
        m_terrariumSaved = m_terrariumStorage.save(m_terrarium);
        galleryNotice(m_terrariumSaved ? "Specimen removed" : "Specimen removed for this session; save failed");
    }

    void toggleLineage() {
        using ot::Screen;
        if(inLineage()) {
            m_resumeHabitat=m_lineageReturn==Screen::Habitat;
            m_screens.activate(m_lineageReturn);
            return;
        }
        m_lineageName.clear();
        if(inTerrarium()) {
            if(!m_gallerySelected||*m_gallerySelected>=m_terrarium.size()) return;
            const auto& s=m_terrarium.at(*m_gallerySelected);
            m_lineageNodes[0]=ot::birthRecord(s.critter);
            std::copy(s.ancestors.begin(),s.ancestors.end(),m_lineageNodes.begin()+1);
            m_lineageName=s.name;
            m_lineageSeed=s.seed;
        } else {
            const int i=m_world.find(m_selected);
            if(i<0||!m_lineUp.empty()) return;
            const auto& c=m_world.critters()[static_cast<std::size_t>(i)];
            m_lineageNodes[0]=ot::birthRecord(c);
            m_lineageSeed=m_seed;
            const auto ancestors=m_world.ancestors(c);
            std::copy(ancestors.begin(),ancestors.end(),m_lineageNodes.begin()+1);
        }
        m_lineageFocus=0;
        m_lineageReturn=m_screens.current();
        m_screens.activate(Screen::Lineage);
    }
    std::uint32_t lineageId(std::size_t i) const {
        if(i==0) return m_lineageNodes[0].id;
        const auto& p=m_lineageNodes[(i-1)/2];
        return i%2?p.parentA:p.parentB;
    }
    void lineageInput() {
        using te::Input;
        Vector2 mouse;Input::getMousePosition(&mouse.x,&mouse.y);
        if(!m_navigation.pick&&(m_suppressMouse||!m_mouseClickValid||!Input::isMouseButtonJustReleased(te::MouseButton::Left)))return;
        const auto cards=ot::lineageCards(m_width,m_height);
        for(std::size_t i=0;i<cards.size();++i)
            if(ot::contains(cards[i],m_navigation.pick?m_navigation.pickAt:mouse))m_lineageFocus=i;
    }
    void drawLineage() {
        const float u=ot::toolScale(m_width,m_height),top=ot::toolbarHeight(m_width,m_height,true);
        const auto cards=ot::lineageCards(m_width,m_height);
        const auto caption=[&](Vector2 p,float size,te::Color c,const char* fmt,auto... args){text(p,size*u/m_u,c,fmt,args...);};
        caption({16*u,top+26*u},25,kWhite,"Family tree");
        caption({16*u,top+48*u},16,kDim,"Select any relative to inspect their genes");
        for(std::size_t i=1;i<cards.size();++i) {
            const auto a=cards[(i-1)/2], b=cards[i];
            const float xx=a.x+a.w*.5f, yy=a.y+a.h+4*u, x=b.x+b.w*.5f;
            const auto color=lineageId(i)?(i%2?kFavoriteColors[0]:kFavoriteColors[1]):kEdge;
            m_vectors->drawLine({xx,a.y+a.h},{xx,yy},u,color);
            m_vectors->drawLine({xx,yy},{x,yy},u,color);
            m_vectors->drawLine({x,yy},{x,b.y},u,color);
        }
        for(std::size_t i=0;i<cards.size();++i) {
            const auto r=cards[i]; const auto& n=m_lineageNodes[i];
            const auto id=lineageId(i);const bool selected=i==m_lineageFocus;
            const auto tone=i==0?kLand:i%2?kFavoriteColors[0]:kFavoriteColors[1];
            m_vectors->fillRect({r.x,r.y},{r.x+r.w,r.y+r.h},n.id?te::Color{16,30,40}:te::Color{10,19,29});
            m_vectors->drawRect({r.x,r.y},{r.x+r.w,r.y+r.h},selected?3*u:u,selected?kWhite:n.id?tone:kEdge);
            const float size=std::min(18.f,r.w/u/14.f);
            caption({r.x+8*u,r.y+21*u},size,n.id?tone:kDim,i==0?"Selected critter":i<3?(i%2?"Parent A":"Parent B"):(i%2?"Grandparent A":"Grandparent B"));
            if(n.id) {
                if(i==0&&!m_lineageName.empty()) {
                    const float fs=std::min(18.f,r.w/u/(.65f*(m_lineageName.view().size()+1)));
                    caption({r.x+8*u,r.y+46*u},fs,kWhite,"%s",m_lineageName.c_str());
                } else caption({r.x+8*u,r.y+46*u},size,kWhite,"#%u",n.id);
                const auto* eaten=m_habitat.eatenAncestor(m_lineageSeed,n);
                if(r.h>66*u)caption({r.x+8*u,r.y+r.h-9*u},14,eaten?kHunter:kDim,"Gen %d%s",n.generation,eaten?" | Meal logged":n.assisted?" | assisted":"");
                if(r.w>220*u&&r.h>70*u&&(i!=0||m_lineageName.empty())) {
                    ot::Critter c;c.genes=n.genes;c.body=ot::buildBody(c.genes);
                    c.pos={r.x+r.w-55*u,r.y+r.h*.5f};c.heading=.15f;
                    c.stride=m_time*3;
                    ot::drawCritter(*m_vectors,c,c.genes[ot::kGills]>.5f,0,std::min(r.h/55.f,r.w/135.f));
                }
            } else if(id) caption({r.x+8*u,r.y+46*u},size,kDim,"#%u (unknown)",id);
            else caption({r.x+8*u,r.y+46*u},size,kDim,m_lineageNodes[(i-1)/2].id?"No parent":"Unknown");
        }
        const float y=cards.back().y+cards.back().h+16*u;
        const float w=m_width-32*u,h=m_height-y-12*u;
        box(16*u,y,w,h);
        const auto& n=m_lineageNodes[m_lineageFocus];
        if(!n.id) {caption({28*u,y+30*u},18,kDim,"No genome recorded for this relative.");return;}
        caption({28*u,y+25*u},20,kWhite,"Genome #%u | Generation %d",n.id,n.generation);
        if(n.inheritanceKnown) caption({28*u,y+47*u},15,kDim,"A: #%u | B: #%u | * = mutation",n.parentA,n.parentB);
        else caption({28*u,y+47*u},15,kDim,n.parentA||n.parentB?"Inheritance details unavailable for this snapshot":"Founder - no inherited parents");
        const int cols=m_width>=m_height?2:1, rows=(static_cast<int>(ot::kGeneCount)+cols-1)/cols;
        const float cw=(w-24*u)/cols, dy=(h-62*u)/rows;
        for(std::size_t i=0;i<ot::kGeneCount;++i) {
            const float xx=28*u+cw*(i/rows), yy=y+62*u+dy*(i%rows);
            const bool b=(n.fromB>>i)&1, mutated=(n.mutations>>i)&1;
            const auto color=n.inheritanceKnown?kFavoriteColors[b?1:0]:kDim;
            const float fs=std::min({16.f,dy/u*.72f,cw/u/31.f});
            caption({xx,yy},fs,kWhite,"%s",kEnglishGenes[i]);
            const float bx=xx+cw*.49f,bw=cw*.24f, bh=std::max(3.f,dy*.28f);
            m_vectors->fillRect({bx,yy-bh},{bx+bw,yy},{26,41,53});
            m_vectors->fillRect({bx,yy-bh},{bx+bw*n.genes[i],yy},color);
            caption({xx+cw*.76f,yy},fs,color,"%.2f %s%s",static_cast<double>(n.genes[i]),n.inheritanceKnown?(b?"B":"A"):"",n.inheritanceKnown&&mutated?"*":"");
        }
    }

    void galleryInput() {
        using te::Input;
        Vector2 mouse;
        Input::getMousePosition(&mouse.x, &mouse.y);
        if (!m_navigation.pick && (m_suppressMouse || !m_mouseClickValid ||
            !Input::isMouseButtonJustReleased(te::MouseButton::Left))) return;
        const auto card = ot::galleryCardAt(m_navigation.pick ? m_navigation.pickAt : mouse, m_width, m_height);
        if (card) {
            const auto index = m_galleryPage * ot::kSpecimensPerPage + *card;
            if (index < m_terrarium.size()) selectSpecimen(index);
        }
    }

    void beginRename() {
        if(!m_gallerySelected || *m_gallerySelected>=m_terrarium.size()) return;
        m_renameDraft=m_terrarium.at(*m_gallerySelected).name;
        m_renaming=true; m_renameSelectAll=true; m_renameError=false;
        te::Input::clearTextInput();
#ifdef __EMSCRIPTEN__
        m_webRename=beginWebName(m_renameDraft.c_str(),static_cast<int>(m_renameDraft.view().size()));
#endif
        if(!m_webRename) setTextInputEnabled(true);
    }
    void finishRename(bool save) {
        if(save && m_gallerySelected) {
            if(!m_terrarium.rename(*m_gallerySelected,m_renameDraft.view())) {m_renameError=true;return;}
            m_terrariumSaved=m_terrariumStorage.save(m_terrarium);
            galleryNotice(m_terrariumSaved?"Name saved":"Name changed for this session; save failed");
        }
        if(!m_webRename) setTextInputEnabled(false);
        te::Input::clearTextInput(); m_renaming=false; m_webRename=false;
        m_touch.reset(); m_navigation={}; m_mouseClickValid=false; m_mouseToolbar=false; m_dragging=false;
    }
    void updateRename() {
        using te::Input; using te::Key;
#ifdef __EMSCRIPTEN__
        if(m_webRename) {
            char bytes[ot::SpecimenName::kMaxBytes];
            const int n=pollWebName(bytes,sizeof(bytes));
            if(n==-1) return;
            if(n<0 || !m_renameDraft.assign({bytes,static_cast<std::size_t>(n)})) finishRename(false);
            else finishRename(true);
            return;
        }
#endif
        if(Input::isKeyJustPressed(Key::Escape)||m_navigation.tool==ot::Tool::Terrarium) {finishRename(false);return;}
        if(Input::isKeyJustPressed(Key::Enter)||m_navigation.tool==ot::Tool::Rename) {finishRename(true);return;}
        const bool ctrl=Input::isKeyPressed(Key::LeftCtrl)||Input::isKeyPressed(Key::RightCtrl);
        if(ctrl&&Input::isKeyJustPressed(Key::A)) m_renameSelectAll=true;
        if(Input::isKeyJustPressed(Key::Backspace)) {if(m_renameSelectAll)m_renameDraft.clear();else m_renameDraft.popBack();m_renameSelectAll=false;m_renameError=false;}
        const auto append=[&](std::string_view value) {
            if(value.empty())return;
            m_renameError=!(m_renameSelectAll?m_renameDraft.assign(value):m_renameDraft.append(value));
            if(!m_renameError)m_renameSelectAll=false;
        };
        if(ctrl&&Input::isKeyJustPressed(Key::V)) append(getClipboardText());
        else append(Input::textInputThisFrame());
    }
    void drawRename() {
        const float u=ot::toolScale(m_width,m_height);
        const float w=std::min(m_width-32*u,650*u),h=176*u,x=(m_width-w)/2,y=(m_height-h)/2;
        const float toolbar=ot::toolbarHeight(m_width,m_height,true);
        m_vectors->fillRect({0,toolbar},{m_width,m_height},{0,0,0,115});
        m_vectors->fillRect({x,y},{x+w,y+h},{8,16,27,255});
        m_vectors->drawRect({x,y},{x+w,y+h},std::max(1.f,u),kEdge);
        text({x+16*u,y+34*u},24*u/m_u,kWhite,"Name your specimen");
        m_vectors->fillRect({x+16*u,y+49*u},{x+w-16*u,y+100*u},m_renameSelectAll?te::Color{45,76,108}:te::Color{12,23,36});
        text({x+24*u,y+84*u},24*u/m_u,kWhite,"%s%s",m_renameDraft.c_str(),m_renameSelectAll?"":"_");
        text({x+16*u,y+130*u},16*u/m_u,m_renameError?kHunter:kDim,m_renameError?"Use up to 24 Latin characters.":"Enter: save | Esc: cancel");
        text({x+16*u,y+153*u},14*u/m_u,kDim,"Leave empty to remove the name.");
    }
    void saveLighting() {
        if(!m_terrarium.setLighting(m_habitat.lighting())) return;
        m_terrariumSaved=m_terrariumStorage.save(m_terrarium);
        galleryNotice(m_terrariumSaved?"Lighting saved":"Lighting changed for this session; local save failed");
    }
    float habitatFitDistance() const { return std::clamp(1450.f*std::max(1.f,1.35f/(m_width/m_height)),1450.f,3300.f); }
    void habitatInput(float dt) {
        using te::Input; using te::MouseButton;
        m_habitat.step(dt);
        const auto selectedId=m_gallerySelected&&*m_gallerySelected<m_terrarium.size()?m_terrarium.at(*m_gallerySelected).collectionId:0;
        if(m_habitat.pruneKilled(m_terrarium)>0) {
            m_gallerySelected.reset();
            for(std::size_t i=0;i<m_terrarium.size();++i) if(m_terrarium.at(i).collectionId==selectedId) selectSpecimen(i);
            m_galleryPage=std::min(m_galleryPage,galleryPages()-1);
            m_terrariumSaved=m_terrariumStorage.save(m_terrarium);
            galleryNotice(m_terrariumSaved?"Dietary adjustment logged. A pet was lost; collection saved.":"A pet was lost this session; local save failed.");
        }
        Vector2 mouse;Input::getMousePosition(&mouse.x,&mouse.y);
        const bool left=!m_suppressMouse&&Input::isMouseButtonPressed(MouseButton::Left);
        const bool right=!m_suppressMouse&&(Input::isMouseButtonPressed(MouseButton::Right)||Input::isMouseButtonPressed(MouseButton::Middle));
        const auto pan=[&](Vector2 d) {
            const float k=m_habitatOrbit.distance/m_height, c=std::cos(m_habitatOrbit.yaw),s=std::sin(m_habitatOrbit.yaw);
            m_habitatOrbit.x=std::clamp(m_habitatOrbit.x-k*(d.x*c+d.y*s),-500.f,500.f);
            m_habitatOrbit.z=std::clamp(m_habitatOrbit.z+k*(d.x*s-d.y*c),-260.f,260.f);
        };
        const auto rotate=[&](Vector2 d) {
            m_habitatOrbit.yaw-=d.x*.006f;
            m_habitatOrbit.pitch=std::clamp(m_habitatOrbit.pitch+d.y*.005f,.45f,1.45f);
        };
        if(m_dragging&&(right||(left&&(mouse-m_pressed).length()>6))) {m_autoOrbit=false; if(right||m_habitatPan)pan(mouse-m_lastMouse);else rotate(mouse-m_lastMouse);}
        if(m_navigation.drag.length()>0) {m_autoOrbit=false; if(m_habitatPan||m_navigation.twoFinger)pan(m_navigation.drag);else rotate(m_navigation.drag);}
        if(m_navigation.twoFinger) {m_autoOrbit=false;m_habitatOrbit.yaw-=m_navigation.twist;}
        const auto wheel=m_suppressMouse?0:Input::getMouseWheelDelta();
        if(wheel||m_navigation.zoom!=1)m_autoOrbit=false;
        m_habitatOrbit.distance=std::clamp(m_habitatOrbit.distance*std::pow(.85f,wheel)/m_navigation.zoom,650.f,3300.f);
        if(m_autoOrbit) m_habitatOrbit.yaw+=dt*.15f;
        m_habitatOrbit.yaw=std::remainder(m_habitatOrbit.yaw,6.2831853f);
        m_lastMouse=mouse;m_dragging=left||right;
        if(!m_cinemaMode&&(m_navigation.pick||(!m_suppressMouse&&m_mouseClickValid&&Input::isMouseButtonJustReleased(MouseButton::Left)))) {
            const auto& cam=m_view.aim(m_habitatOrbit,m_width/m_height);
            const auto at=m_navigation.pick?m_navigation.pickAt:mouse;
            float best=45;
            for(std::size_t i=0;i<m_habitat.size();++i) {
                if(!m_habitat.at(i).active)continue;
                float x,y,z;
                if(!cam.projectWorldToNdc(ot::View3D::habitatPosition(m_habitat.at(i)),x,y,z))continue;
                float d=(Vector2{(x+1)*m_width/2,(1-y)*m_height/2}-at).length();
                if(d<best){best=d;selectSpecimen(i);}
            }
        }
    }
    void drawHabitatText() {
        const float u=ot::toolScale(m_width,m_height), y=ot::toolbarHeight(m_width,m_height,true)+24*u;
        text({16*u,y},22*u/m_u,kWhite,"3D Terrarium | %zu / %zu active | Lights %zu / %zu",m_habitat.active(),m_habitat.size(),m_habitat.lights(),ot::TerrariumHabitat::kMaxLights);
        const bool armed=m_friendlyConfirmUntil>m_time;
        text({16*u,y+26*u},16*u/m_u,m_habitat.chaos()||armed?kHunter:kLand,m_habitat.chaos()?"Lunchtime: UNSUPERVISED - permanent losses":"Friendly fire OFF - collection protected");
        if(armed) {
            box(12*u,y+40*u,m_width-24*u,65*u);
            text({24*u,y+65*u},18*u/m_u,kHunter,"Your collection might diminish due to disagreements between your delicious pets!");
            text({24*u,y+88*u},16*u/m_u,kWhite,"Press Confirm fire to accept permanent losses.");
        } else if(m_time<m_galleryNoticeUntil) {
            text({16*u,y+50*u},16*u/m_u,kHunter,m_galleryNotice);
        }
        const auto& cam=m_view.aim(m_habitatOrbit,m_width/m_height);
        // Selected label takes priority; other labels are only drawn when
        // their screen-space rectangles do not overlap an accepted label.
        std::array<ot::ToolRect,ot::Terrarium::kCapacity> labels{};
        std::size_t labelCount=0;
        for(std::size_t order=0;order<m_habitat.size()+1;++order) {
            const std::size_t i=order==0?m_gallerySelected.value_or(m_habitat.size()):order-1;
            if(i>=m_habitat.size()||(order!=0&&m_gallerySelected==i)||!m_habitat.at(i).active)continue;
            const auto& s=m_terrarium.at(i);
            if(s.name.empty()&&m_gallerySelected!=i) continue;
            auto at=ot::View3D::habitatPosition(m_habitat.at(i));at.y+=45;
            float x,z,depth;
            if(!cam.projectWorldToNdc(at,x,z,depth)||std::abs(x)>.94f||std::abs(z)>.8f)continue;
            Vector2 p{(x+1)*m_width/2,(1-z)*m_height/2};
            const char* name=s.name.empty()?"Selected":s.name.c_str();
            float w=std::min(190.f*u,static_cast<float>(std::strlen(name))*9*u+16*u);
            if(armed && p.y+2*u>y+40*u && p.y-22*u<y+105*u) continue;
            const auto diaryCount=std::min<std::size_t>(3,m_habitat.logSize());
            if(!armed&&diaryCount>0&&p.x-w/2<12*u+std::min(m_width-24*u,860*u)&&
               p.y+2*u>y+76*u&&p.y-22*u<y+(102+42*static_cast<float>(diaryCount))*u) continue;
            const bool focus=m_gallerySelected==i;
            if(!focus && m_habitatOrbit.distance>2100) continue;
            const ot::ToolRect r{p.x-w/2,p.y-22*u,w,24*u};
            if(r.y<y+32*u||r.y+r.h>m_height-90*u||r.x<0||r.x+r.w>m_width)continue;
            const bool overlaps=std::any_of(labels.begin(),labels.begin()+labelCount,[&](ot::ToolRect a){
                return r.x<a.x+a.w+4*u && r.x+r.w+4*u>a.x && r.y<a.y+a.h+4*u && r.y+r.h+4*u>a.y;
            });
            if(overlaps)continue;
            labels[labelCount++]=r;
            m_vectors->fillRect({r.x,r.y},{r.x+r.w,r.y+r.h},focus?te::Color{8,20,29,235}:te::Color{8,20,29,175});
            m_vectors->drawRect({r.x,r.y},{r.x+r.w,r.y+r.h},u,focus?kLand:kEdge);
            const float size=std::min(15*u,(w-12*u)/(.62f*std::max<std::size_t>(1,std::strlen(name))));
            text({r.x+6*u,r.y+17*u},size/m_u,focus?kLand:kDim,name);
        }
        // A bounded session diary: actual predation only, no invented casualties.
        if(!armed&&m_habitat.logSize()>0) {
            const float top=y+76*u, width=std::min(m_width-24*u,860*u);
            const auto count=std::min<std::size_t>(3,m_habitat.logSize());
            box(12*u,top,width,(26+42*static_cast<float>(count))*u);
            text({24*u,top+19*u},16*u/m_u,kLand,"Terrarium gossip");
            for(std::size_t i=0;i<count;++i) {
                const auto& meal=m_habitat.latestMeal(i);
                const auto headline=ot::TerrariumHabitat::headline(meal);
                const float line=top+(42+42*static_cast<float>(i))*u;
                const float size=std::min(16*u,(width-24*u)/(.63f*static_cast<float>(std::strlen(headline.data())+1)));
                text({24*u,line},size/m_u,kWhite,"%s",headline.data());
                text({24*u,line+17*u},13*u/m_u,kDim,"Gen %d | Grazer, allegedly | Specimen #%llu",meal.prey.generation,static_cast<unsigned long long>(meal.prey.collectionId));
            }
        }
        const float bottom=m_height-16*u;
        if(m_gallerySelected&&*m_gallerySelected<m_terrarium.size()) {
            const auto& s=m_terrarium.at(*m_gallerySelected);
            box(12*u,bottom-62*u,m_width-24*u,65*u);
            text({24*u,bottom-34*u},20*u/m_u,kWhite,"%s | Specimen #%llu | Gen %d | %s",s.name.empty()?"Unnamed":s.name.c_str(),static_cast<unsigned long long>(s.collectionId),s.critter.generation,s.wet?"Water":"Land");
            text({24*u,bottom-10*u},15*u/m_u,kDim,"Drag: rotate | Right drag / Pan: move | Pinch / wheel: zoom");
        }
    }
    void drawTerrariumToolbar() {
        using ot::Tool;
        const float u=ot::toolScale(m_width,m_height);
        for(const auto tool:ot::galleryTools(inHabitat(),inLineage())) {
            const auto r=ot::toolRect(tool,m_width,m_height,true,inHabitat(),inLineage());
            const char* label=""; bool enabled=true; auto color=kWhite;
            switch(tool) {
            case Tool::Terrarium: label=m_renaming?"Cancel":"Back to world";break;
            case Tool::PreviousPage: label="Previous";enabled=m_galleryPage>0;break;
            case Tool::NextPage: label="Next";enabled=m_galleryPage+1<galleryPages();break;
            case Tool::Lineage: label=inLineage()?"Back":"Family tree";enabled=inLineage()||m_gallerySelected.has_value();break;
            case Tool::Rename: label=m_renaming?"Save name":"Rename";enabled=m_gallerySelected.has_value();break;
            case Tool::Release: label=m_releaseConfirmUntil>m_time?"Remove?":"Remove";enabled=m_gallerySelected.has_value();break;
            case Tool::Habitat: label=inHabitat()?"Collection":"3D habitat";enabled=m_has3d&&m_view.hasHabitat();break;
            case Tool::Chaos: label=m_habitat.chaos()?"Friendly Fire ON":m_friendlyConfirmUntil>m_time?"Confirm fire":"Friendly Fire OFF";color=m_habitat.chaos()||m_friendlyConfirmUntil>m_time?kHunter:kLand;break;
            case Tool::Flare: label=m_habitat.flares()?"Abrams Approved":"Flares: OFF";enabled=m_view.hasFlares();break;
            case Tool::HabitatOrbit:label=m_autoOrbit?"Cinema Drift ON":"Cinema Drift";break;
            case Tool::HabitatPan:label=m_habitatPan?"Pan: on":"Pan: off";break;
            case Tool::AddLight:label="+ Light";enabled=m_habitat.lights()<ot::TerrariumHabitat::kMaxLights;break;
            case Tool::RemoveLight:label="- Light";enabled=m_habitat.lights()>0;break;
            case Tool::LightColor:label="Light color";if(m_habitat.lights()){auto c=m_habitat.light(m_habitat.lights()-1);color={static_cast<std::uint8_t>(255*c.r),static_cast<std::uint8_t>(255*c.g),static_cast<std::uint8_t>(255*c.b)};}break;
            case Tool::ToggleHud:label="Cinema Mode";enabled=!m_habitat.chaos();break;
            case Tool::Fullscreen:label=isFullscreen()?"Window":"Fullscreen";break;
            default:break;
            }
            if(m_renaming&&tool!=Tool::Rename&&tool!=Tool::Terrarium)enabled=false;
            if(inHabitat()) {
                const bool active=(tool==Tool::HabitatOrbit&&m_autoOrbit)||(tool==Tool::HabitatPan&&m_habitatPan)||(tool==Tool::Flare&&m_habitat.flares()&&m_view.hasFlares());
                if(active) {
                    color=tool==Tool::Flare?te::Color{210,154,255}:kWater;
                    m_vectors->fillRect({r.x,r.y},{r.x+r.w,r.y+r.h},{16,34,48,230});
                    m_vectors->drawRect({r.x,r.y},{r.x+r.w,r.y+r.h},2*u,color);
                } else {
                    box(r.x,r.y,r.w,r.h);
                    if(tool==Tool::Terrarium||tool==Tool::Habitat||tool==Tool::Lineage)
                        m_vectors->fillRect({r.x,r.y+r.h-3*u},{r.x+r.w,r.y+r.h}, {82,130,165,180});
                }
            } else box(r.x,r.y,r.w,r.h);
            const float size=std::min(24.f*u,r.w/(.63f*static_cast<float>(std::strlen(label)+1)));
            text({r.x+(r.w-size*.60f*std::strlen(label))*.5f,r.y+r.h*.5f+size*.35f},size/m_u,enabled?color:kDim,label);
        }
    }

    void drawTerrarium() {
        auto& b = *m_vectors;
        const auto layout = ot::galleryLayout(m_width, m_height);
        const float u = ot::toolScale(m_width, m_height);
        const auto label = [&](Vector2 p, float size, te::Color color, const char* fmt, auto... args) {
            text(p, size * u / m_u, color, fmt, args...);
        };
        const auto h = layout.heading;
        label({h.x, h.y + 24*u}, 26, kWhite, "My terrarium  %zu / %zu", m_terrarium.size(), ot::Terrarium::kCapacity);
        const char* storage = "Not saved; session only";
        using Storage = ot::TerrariumStorage::State;
        if (m_terrariumSaved) storage = "Saved locally";
        else if (m_storageState == Storage::Invalid) storage = "Invalid save preserved; session only";
        else if (m_storageState == Storage::UnsupportedVersion) storage = "Newer save preserved; session only";
        else if (m_storageState == Storage::MigrationFailed) storage = "Migration not saved; original preserved";
        label({h.x, h.y + 48*u}, 15, m_terrariumSaved ? kDim : te::Color{255,185,90}, storage);
        label({h.x + h.w - 200*u, h.y + 24*u}, 18, kDim, "Page %zu / %zu", m_galleryPage + 1, galleryPages());

        const std::size_t first = m_galleryPage * ot::kSpecimensPerPage;
        for (std::size_t i = 0; i < layout.cards.size(); ++i) {
            const auto r = layout.cards[i];
            const Vector2 a{r.x, r.y}, z{r.x+r.w, r.y+r.h};
            const std::size_t index = first + i;
            if (index >= m_terrarium.size()) {
                b.fillRect(a, z, {11, 22, 32, 255});
                b.drawRect(a, z, u, {35, 55, 68});
                if (index < ot::Terrarium::kCapacity)
                    label({r.x + 14*u, r.y + 26*u}, 15, {75, 96, 110}, "Empty");
                continue;
            }
            const auto& specimen = m_terrarium.at(index);
            const auto& c = specimen.critter;
            const auto tint = specimen.wet ? kWater : kLand;
            const bool selected = m_gallerySelected == index;
            b.fillRect(a, z, specimen.wet ? te::Color{10, 34, 49} : te::Color{27, 38, 29});
            b.drawRect(a, z, (selected ? 3.0f : 1.0f)*u, selected ? kWhite : tint);
            b.fillRect(a, {r.x+4*u, z.y}, tint);
            if(specimen.name.empty()) label({r.x + 14*u, r.y + 28*u}, 19, kWhite, "Specimen #%llu", static_cast<unsigned long long>(specimen.collectionId));
            else label({r.x + 14*u, r.y + 28*u}, 17, kWhite, "%s",specimen.name.c_str());
            label({r.x + r.w - 115*u, r.y + 28*u}, 16, kDim, "Gen %d", c.generation);

            // A protected animated specimen, not a second ecosystem. Small
            // deterministic motion inside each compartment; no extra GPU pass.
            ot::Critter display = c;
            const float phase = m_time * 0.6f + static_cast<float>(index) * 1.7f;
            display.pos = {r.x + r.w * (0.5f + 0.07f * std::sin(phase)),
                           r.y + r.h * (0.5f + 0.04f * std::cos(phase * 0.8f))};
            display.heading = 0.25f * std::sin(phase) + 0.2f;
            display.stride = m_time * (3.0f + c.genes[ot::kRhythm] * 2.0f);
            const float scale = std::min(r.w, r.h) * 0.105f / 10.0f;
            const float halo = std::min(r.w, r.h) * 0.29f;
            b.fillCircle({display.pos.x, display.pos.y}, halo,
                         specimen.wet ? te::Color{15, 49, 64} : te::Color{35, 49, 33}, 36);
            ot::drawCritter(b, display, specimen.wet, 0, scale);
            label({r.x + 14*u, r.y + r.h - 14*u}, 16, tint, "%s | %d leg pairs | %s",
                  specimen.wet ? "Water" : "Land", c.body.legPairs, c.genes[ot::kDiet] > 0.5f ? "Hunter" : "Grazer");
        }
        const auto d = layout.details;
        box(d.x, d.y, d.w, d.h);
        if (m_terrarium.size() == 0) {
            label({d.x+16*u,d.y+32*u}, 22, kWhite, "Your collection is empty");
            label({d.x+16*u,d.y+60*u}, 17, kDim, "Return to the world, inspect a critter and press Collect (K).");
        } else if (m_gallerySelected && *m_gallerySelected < m_terrarium.size()) {
            const auto& s = m_terrarium.at(*m_gallerySelected);
            const auto& c = s.critter;
            label({d.x+14*u,d.y+26*u}, 18, kWhite, "Specimen #%llu  |  Critter #%u  |  Gen %d  |  Age %.0fs  |  Young %d",
                  static_cast<unsigned long long>(s.collectionId), static_cast<unsigned>(c.id), c.generation, static_cast<double>(c.age), c.children);
            label({d.x+14*u,d.y+49*u}, 15, kDim, "Seed %llu  |  Collected at %.0fs  |  Parents #%u / #%u%s",
                  static_cast<unsigned long long>(s.seed), s.collectedAt, static_cast<unsigned>(c.parentA),
                  static_cast<unsigned>(c.parentB), c.assisted ? " (assisted)" : "");
            const float cw = (d.w - 28*u) / layout.geneColumns;
            for (std::size_t i = 0; i < ot::kGeneCount; ++i) {
                const float x = d.x+14*u + cw*static_cast<float>(i % layout.geneColumns);
                const float y = d.y + (74+22*static_cast<float>(i / layout.geneColumns))*u;
                label({x,y}, 15, kDim, "%s %.2f", kEnglishGenes[i], static_cast<double>(c.genes[i]));
            }
        } else {
            label({d.x+14*u,d.y+30*u}, 20, kWhite, "Tap a specimen to inspect its genes");
        }
        if (m_time < m_galleryNoticeUntil) {
            const float y = d.y + d.h - 10*u;
            b.fillRect({d.x + 4*u, y-18*u}, {d.x+d.w-4*u, y+5*u}, {6, 12, 21, 255});
            label({d.x+14*u,y}, 16, kWhite, m_galleryNotice);
        }
    }

    void drawHudButton() {
        const auto r = inHabitat()&&m_cinemaMode?ot::cinemaRestoreRect(m_width,m_height):ot::hudRect(m_width, m_height);
        const char* label = navigationHudHidden() ? "Show HUD" : "Hide HUD";
        const float size = std::min(23.0f * ot::toolScale(m_width,m_height), r.w / 6.5f);
        box(r.x,r.y,r.w,r.h);
        text({r.x+(r.w-size*0.60f*std::strlen(label))*0.5f,
              r.y+r.h*0.5f+size*0.35f},size/m_u,kWhite,label);
    }

    void drawToolbar() {
        using ot::Tool;
        const float u = ot::toolScale(m_width, m_height);
        const int selectedIndex = m_world.find(m_selected);
        const bool collected = m_lineUp.empty() &&
            ((selectedIndex >= 0 && m_terrarium.find(m_seed, m_world.critters()[static_cast<std::size_t>(selectedIndex)]).has_value()) ||
             (m_selected && m_selected == m_collectedId && m_time < m_collectedUntil));
        char speed[24], favoriteA[32], favoriteB[32], terrarium[32], wish[48];
        if(m_wishes.active())std::snprintf(wish,sizeof wish,"%s%s",m_wishes.progress().achievedId?"[x] ":"Wish: ",m_wishes.description().name);
        else std::snprintf(wish,sizeof wish,"Wish: off");
        std::snprintf(terrarium, sizeof terrarium, "Terrarium: %zu", m_terrarium.size());
        const auto label = [&](char* out, std::size_t size, std::size_t slot) {
            if (const auto id = m_favorites.get(slot)) std::snprintf(out, size, "Fav %c: #%u", 'A' + static_cast<int>(slot), static_cast<unsigned>(id));
            else std::snprintf(out, size, "Fav %c: empty", 'A' + static_cast<int>(slot));
        };
        label(favoriteA, sizeof favoriteA, 0);
        label(favoriteB, sizeof favoriteB, 1);
        std::snprintf(speed, sizeof speed, "Speed %dx", kSpeeds[static_cast<std::size_t>(m_speed)]);
        const char* labels[ot::kWorldToolCount] = {m_paused ? "Resume" : "Pause", speed,
            m_has3d ? (m_3d ? "2D view" : "3D view") : "2D only", m_touchOrbit && m_3d ? "Orbit: on" : "Orbit: off",
            m_follow ? "Following" : "Follow", "Find critter", "Panel", m_lineUp.empty() ? "Line-up" : "World",
            "Reset view", "Deselect", "New world", isFullscreen() ? "Window" : "Fullscreen", m_feeding ? "Feed: on" : "Feed: off", favoriteA, favoriteB, "Breed pair", collected ? "[x] Collected!" : "Collect", terrarium, "Family tree",wish};
        for (int i = 0; i < ot::kWorldToolCount; ++i) {
            const auto tool = static_cast<Tool>(i);
            const auto r = ot::toolRect(tool, m_width, m_height);
            const int favorite = tool == Tool::FavoriteA ? 0 : (tool == Tool::FavoriteB ? 1 : -1);
            const bool enabled = ((tool != Tool::View && tool != Tool::LineUp) || m_has3d) &&
                                 (tool != Tool::Orbit || m_3d) && ((tool != Tool::Feed && tool != Tool::Breed && tool != Tool::Collect && favorite < 0) || m_lineUp.empty()) &&
                                 (tool != Tool::Breed || m_favorites.ready()) &&
                                 (tool != Tool::Collect || selectedIndex >= 0 || collected) &&
                                 (tool != Tool::Lineage || (selectedIndex >= 0 && m_lineUp.empty())) &&
                                 (tool != Tool::Wish || m_lineUp.empty());
            box(r.x, r.y, r.w, r.h);
            if (tool == Tool::Feed && m_feeding) m_vectors->drawRect({r.x, r.y}, {r.x + r.w, r.y + r.h}, 2.0f, {255,195,65});
            if (favorite >= 0 && m_favorites.get(static_cast<std::size_t>(favorite)))
                m_vectors->drawRect({r.x, r.y}, {r.x + r.w, r.y + r.h}, 2.0f, kFavoriteColors[favorite]);
            if(tool==Tool::Wish&&m_wishes.active())m_vectors->drawRect({r.x,r.y},{r.x+r.w,r.y+r.h},2.f,m_wishes.progress().achievedId?kLand:kWater);
            if (tool == Tool::Collect && collected) m_vectors->drawRect({r.x,r.y}, {r.x+r.w,r.y+r.h}, 2.0f, kLand);
            const auto color = enabled ? (tool == Tool::Collect && collected ? kLand : (favorite >= 0 ? kFavoriteColors[favorite] : kWhite)) : kDim;
            const float size = std::min(24.0f * u, r.w / (0.63f * static_cast<float>(std::strlen(labels[i]) + 1)));
            text({r.x + (r.w - size * 0.60f * std::strlen(labels[i])) * 0.5f,
                  r.y + r.h * 0.5f + size * 0.35f}, size / m_u, color, labels[i]);
        }
    }

    struct Text {
        char chars[ot::TerrariumHabitat::kHeadlineBytes];
        Vector2 pos; // baseline, pixels
        float size;
        te::Color color;
    };

    // ---- world and view -------------------------------------------------------

    void newWorld(std::uint64_t seed) {
        m_seed = seed ? seed : (std::random_device{}() % 100000u) + 1u;
        m_world.reset(m_seed);
        m_collectedId = 0;
        m_minGround = m_maxGround = 0;
        const auto& terrain = m_world.terrain();
        for (int y = 0; y <= ot::Terrain::kRows; ++y) for (int x = 0; x <= ot::Terrain::kColumns; ++x) {
            const float h = terrain.corner(x,y);
            m_minGround = std::min(m_minGround, h*90);
            m_maxGround = std::max(m_maxGround, h*70);
        }
        m_favorites.clear();
        m_wishes.reset();
        m_favoriteMessageUntil = 0;
        m_ground.build(m_world.terrain());
        if (m_has3d) m_view.build(getRenderer(), m_world.terrain());
        m_lineUp.clear();
        m_selected = 0;
        m_follow = false;
        m_clock = 0.0f;
        m_feeding = false;
        m_feedMessageUntil = 0;
    }

    void pickCritter(bool hunter) {
        const auto& all = m_world.critters();
        if (all.empty()) return;
        const std::size_t start = m_pick(m_rng) % all.size();
        for (std::size_t n = 0; n < all.size(); ++n) {
            const ot::Critter& c = all[(start + n) % all.size()];
            if (!hunter || c.genes[ot::kDiet] > 0.5f) {
                m_selected = c.id;
                m_follow = true;
                m_zoom = std::max(m_zoom, 3.0f);
                m_orbit.distance = std::min(m_orbit.distance, 220.0f);
                m_orbit.x = c.pos.x;
                m_orbit.z = c.pos.y;
                return;
            }
        }
        if (hunter) pickCritter(false);
    }

    // Twelve critters as unlike each other as the world holds: each next one is
    // the furthest from those already picked.
    void showLineUp() {
        m_feeding = false;
        const auto& all = m_world.critters();
        m_lineUp.clear();
        if (all.empty()) return;
        m_lineUp.push_back(all.front());
        while (m_lineUp.size() < 12 && m_lineUp.size() < all.size()) {
            const ot::Critter* best = nullptr;
            float furthest = -1.0f;
            for (const ot::Critter& c : all) {
                float nearest = 1e9f;
                for (const ot::Critter& chosen : m_lineUp) nearest = std::min(nearest, shapeDistance(c, chosen));
                if (nearest > furthest) {
                    furthest = nearest;
                    best = &c;
                }
            }
            m_lineUp.push_back(*best);
        }
        m_3d = true;
    }

    // How different two bodies look.
    static float shapeDistance(const ot::Critter& a, const ot::Critter& b) {
        float sum = 0.6f * static_cast<float>(std::abs(a.body.legPairs - b.body.legPairs));
        if (a.body.legPairs && b.body.legPairs) sum += 0.3f * static_cast<float>(std::abs(a.body.bones - b.body.bones));
        for (const ot::Gene g : {ot::kSize, ot::kSlender, ot::kLegLength, ot::kFins, ot::kGills, ot::kDiet, ot::kHue})
            sum += std::abs(a.genes[g] - b.genes[g]);
        return sum;
    }

    void drawLineUpText() {
        const float u = m_u;
        const float top = ot::toolbarHeight(m_width, m_height);
        text({24 * u, top + 40 * u}, 19, kWhite, "Twelve different critters from this world");
        text({24 * u, top + 64 * u}, 13, kDim, "L: return to world   V: 2D view");
        const auto& camera = m_view.aim(kLineUpView, m_width / m_height);
        for (std::size_t i = 0; i < m_lineUp.size(); ++i) {
            const ot::Critter& c = m_lineUp[i];
            const thengine::Vector3 below{(static_cast<float>(i % 4) - 1.5f) * 210.0f, 0.0f,
                                          (static_cast<float>(i / 4) - 1.0f) * 190.0f + 75.0f};
            float x = 0, y = 0, depth = 0;
            if (!camera.projectWorldToNdc(below, x, y, depth)) continue;
            const Vector2 at{(x + 1) / 2 * m_width - 90 * u, (1 - y) / 2 * m_height};
            if (c.body.legPairs > 0)
                text(at, 13, ot::familyColour(c.genes[ot::kHue]), "%d pairs, %d joints%s", c.body.legPairs,
                     c.body.bones, c.genes[ot::kGills] > 0.5f ? ", swimmer" : "");
            else
                text(at, 13, ot::familyColour(c.genes[ot::kHue]), "Legless%s",
                     c.genes[ot::kGills] > 0.5f ? ", swimmer" : ", crawler");
        }
    }

    void feedAt(std::optional<ot::Vec> at) {
        m_feedMessage = !at ? "Tap inside the aquarium" :
            (m_world.sprinkleFood(*at) > 0 ? "Food added" : "Food limit reached or outside world");
        m_feedMessageUntil = m_time + 2.0f;
    }

    void feed3D(Vector2 point, const te::g3d::Camera3D& camera) {
        const float tangent = std::tan(camera.fovY() * 0.5f);
        const auto ray = camera.forward() + camera.right() * ((2 * point.x / m_width - 1) * tangent * camera.aspect()) +
            camera.up() * ((1 - 2 * point.y / m_height) * tangent);
        feedAt(m_world.terrain().surfaceHit({camera.position.x, camera.position.z}, camera.position.y,
                    {ray.x, ray.z}, ray.y, camera.nearZ(), camera.farZ()));
    }

    // Drag to move, right drag to turn, wheel to come closer, click to pick.
    void constrainCamera() {
        m_orbit = ot::constrainWorldOrbit(m_orbit, m_width/m_height, m_world.terrain(), m_minGround, m_maxGround);
    }

    void look3d() {
        using te::Input;
        using te::MouseButton;
        Vector2 mouse;
        Input::getMousePosition(&mouse.x, &mouse.y);
        const Vector2 moved = mouse - m_lastMouse;
        const float wheel = m_suppressMouse ? 0 : Input::getMouseWheelDelta();
        m_orbit.distance = std::clamp(m_orbit.distance * std::pow(0.85f, wheel) / m_navigation.zoom, 50.0f, 2600.0f);
        if (!m_suppressMouse && Input::isMouseButtonJustPressed(MouseButton::Left)) m_pressed = mouse;
        const bool turning = !m_suppressMouse && (Input::isMouseButtonPressed(MouseButton::Right) ||
                             Input::isMouseButtonPressed(MouseButton::Middle));
        const bool dragging = !m_suppressMouse && Input::isMouseButtonPressed(MouseButton::Left);
        const auto turn = [&](Vector2 d) {
            m_orbit.yaw -= d.x * 0.006f;
            m_orbit.pitch = std::clamp(m_orbit.pitch + d.y * 0.005f, 0.2f, 1.45f);
        };
        const auto pan = [&](Vector2 d) {
            // Pull the ground along with the cursor.
            const float k = m_orbit.distance * 0.85f / m_height;
            const float c = std::cos(m_orbit.yaw), s = std::sin(m_orbit.yaw);
            const float along = d.y * k / std::max(0.4f, std::sin(m_orbit.pitch));
            m_orbit.x += -d.x * k * c - along * s;
            m_orbit.z += d.x * k * s - along * c;
            m_follow = false;
        };
        if (turning && m_dragging) turn(moved);
        else if (dragging && m_dragging && (mouse - m_pressed).length() > 6.0f) pan(moved);
        if (m_navigation.twoFinger) m_orbit.yaw -= m_navigation.twist;
        if (m_navigation.drag.length() > 0) {
            if (m_touchOrbit && !m_navigation.twoFinger) turn(m_navigation.drag * (900.0f / m_height));
            else pan(m_navigation.drag);
        }
        m_dragging = turning || dragging;
        m_lastMouse = mouse;

        constrainCamera();
        const bool picked = m_navigation.pick || (!m_suppressMouse && m_mouseClickValid && Input::isMouseButtonJustReleased(MouseButton::Left) && (mouse - m_pressed).length() <= 6.0f);
        if (picked && !m_hudHidden && m_lineUp.empty()) {
            const Vector2 point = m_navigation.pick ? m_navigation.pickAt : mouse;
            const auto& camera = m_view.aim(m_orbit, m_width / m_height);
            if (m_feeding) feed3D(point, camera);
            else {
                m_selected = 0;
                float nearest = m_navigation.pick ? std::max(25.0f, 40.0f * m_height / 900.0f) : 40.0f;
                for (const ot::Critter& c : m_world.critters()) {
                    float x = 0, y = 0, depth = 0;
                    if (!camera.projectWorldToNdc(ot::View3D::position(m_world.terrain(), c), x, y, depth)) continue;
                    const float d = (Vector2{(x + 1) / 2 * m_width, (1 - y) / 2 * m_height} - point).length();
                    if (d < nearest) {
                        nearest = d;
                        m_selected = c.id;
                    }
                }
            }
        }
        const int index = m_world.find(m_selected);
        if (m_follow && index >= 0) {
            const ot::Critter& c = m_world.critters()[static_cast<std::size_t>(index)];
            m_orbit.x = c.pos.x;
            m_orbit.z = c.pos.y;
        }
        if (!ot::validOrbit(m_orbit)) {
            std::fprintf(stderr, "Invalid camera state; resetting the view.\n");
            resetCamera();
        }
        constrainCamera();
    }

    [[nodiscard]] float viewScale() const {
        return std::max(m_width / ot::kWorldWidth, m_height / ot::kWorldHeight) * m_zoom;
    }

    void look() {
        using te::Input;
        using te::MouseButton;
        Vector2 mouse;
        Input::getMousePosition(&mouse.x, &mouse.y);
        const float wheel = m_suppressMouse ? 0 : Input::getMouseWheelDelta();
        const auto zoomAt = [&](Vector2 point, float factor) {
            // Zoom towards the cursor.
            const Vector2 under = m_centre + (point - Vector2{m_width / 2, m_height / 2}) / viewScale();
            const float before = m_zoom;
            m_zoom = std::clamp(m_zoom * factor, 1.0f, 8.0f);
            if (!m_follow) m_centre = under + (m_centre - under) * (before / m_zoom);
        };
        if (wheel != 0.0f) zoomAt(mouse, std::pow(1.2f, wheel));
        if (m_navigation.zoom != 1.0f) zoomAt(m_navigation.centre - m_navigation.drag, m_navigation.zoom);
        if (m_navigation.drag.length() > 0) {
            m_centre -= m_navigation.drag / viewScale();
            m_follow = false;
        }
        const bool left = !m_suppressMouse && Input::isMouseButtonPressed(MouseButton::Left);
        const bool drag = !m_suppressMouse && (left || Input::isMouseButtonPressed(MouseButton::Right) ||
                          Input::isMouseButtonPressed(MouseButton::Middle));
        if (!m_suppressMouse && Input::isMouseButtonJustPressed(MouseButton::Left)) m_pressed = mouse;
        if (drag && (mouse - m_lastMouse).length() > 0.0f && m_dragging) {
            if ((mouse - m_pressed).length() > 6.0f || !left) {
                m_centre -= (mouse - m_lastMouse) / viewScale();
                m_follow = false;
            }
        }
        m_dragging = drag;
        m_lastMouse = mouse;
        // A click that did not drag picks the critter under it.
        if (!m_hudHidden && (m_navigation.pick || (!m_suppressMouse && m_mouseClickValid && Input::isMouseButtonJustReleased(MouseButton::Left) && (mouse - m_pressed).length() <= 6.0f))) {
            const Vector2 point = m_navigation.pick ? m_navigation.pickAt : mouse;
            const Vector2 at = m_centre + (point - Vector2{m_width / 2, m_height / 2}) / viewScale();
            if (m_feeding) feedAt(ot::Vec{at.x, at.y});
            else {
                m_selected = 0;
                float nearest = m_navigation.pick ? std::max(30.0f, 20.0f / viewScale()) : 30.0f;
                for (const ot::Critter& c : m_world.critters()) {
                    const float d = (Vector2{c.pos.x, c.pos.y} - at).length() - c.radius() * kDrawScale;
                    if (d < nearest) {
                        nearest = d;
                        m_selected = c.id;
                    }
                }
            }
        }
        const int index = m_world.find(m_selected);
        if (m_follow && index >= 0) {
            const ot::Critter& c = m_world.critters()[static_cast<std::size_t>(index)];
            m_centre = {c.pos.x, c.pos.y};
        }
        const float halfW = m_width / 2 / viewScale(), halfH = m_height / 2 / viewScale();
        const auto keep = [](float v, float half, float size) {
            return half * 2 >= size ? size / 2 : std::clamp(v, half, size - half);
        };
        m_centre = {keep(m_centre.x, halfW, ot::kWorldWidth), keep(m_centre.y, halfH, ot::kWorldHeight)};
    }

    void drawWorld() {
        auto& b = *m_vectors;
        const float halfW = m_width / 2 / viewScale(), halfH = m_height / 2 / viewScale();
        const Vector2 min{m_centre.x - halfW, m_centre.y - halfH}, max{m_centre.x + halfW, m_centre.y + halfH};
        const auto seen = [&](ot::Vec p) {
            return p.x > min.x - 40 && p.x < max.x + 40 && p.y > min.y - 40 && p.y < max.y + 40;
        };
        m_ground.draw(b, min, max, m_time);
        for (const ot::Plant& plant : m_world.plants()) {
            if (!plant.alive || !seen(plant.pos)) continue;
            const Vector2 p{plant.pos.x, plant.pos.y};
            if (plant.supplemental) {
                b.drawParticle(p, 8.0f, {255, 195, 65, 255});
            } else if (m_world.terrain().water(plant.pos)) {
                b.drawParticle(p, 5.0f, {60, 200, 160, 210});
            } else {
                b.drawTriangle({p.x - 4, p.y + 3}, {p.x, p.y - 6}, {p.x + 4, p.y + 3}, {130, 200, 60, 220});
            }
        }
        for (const ot::Critter& c : m_world.critters()) {
            if (!seen(c.pos)) continue;
            // Run ahead by the part of a step not yet simulated.
            const float ahead = m_paused ? 0.0f : c.speed * m_clock;
            const Vector2 pos{c.pos.x + std::cos(c.heading) * ahead, c.pos.y + std::sin(c.heading) * ahead};
            ot::drawCritter(b, c, m_world.terrain().water(c.pos), ahead, kDrawScale);
            const int favorite = m_favorites.slotOf(c.id);
            if (!m_hudHidden && favorite >= 0) b.drawCircle(pos, c.radius() * kDrawScale * 2.8f, 3.0f, kFavoriteColors[favorite], 32);
            if (!m_hudHidden && c.id == m_selected) {
                b.drawCircle(pos, c.radius() * kDrawScale * 2.2f, 2.0f, kWhite, 28);
                b.drawCircle(pos, 30.0f + 190.0f * c.genes[ot::kSense], 1.0f, {235, 240, 255, 60}, 48);
            }
        }
    }

    // ---- panels ---------------------------------------------------------------

    template <class... Args>
    void text(Vector2 pos, float size, te::Color color, const char* format, Args... args) {
        if (m_textCount == m_texts.size()) return;
        Text& t = m_texts[m_textCount++];
        if constexpr (sizeof...(Args) == 0) std::snprintf(t.chars, sizeof t.chars, "%s", format);
        else std::snprintf(t.chars, sizeof t.chars, format, args...);
        t.pos = pos;
        t.size = size;
        t.color = color;
    }

    void box(float x, float y, float w, float h) {
        m_vectors->fillRect({x, y}, {x + w, y + h}, kPanel);
        m_vectors->drawRect({x, y}, {x + w, y + h}, 1.0f, kEdge);
    }

    void drawStatus() {
        const float u = m_u;
        const ot::Sample s = m_world.sample();
        const float top = ot::toolbarHeight(m_width, m_height);
        box(12 * u, top + 12 * u, 330 * u, 132 * u);
        const int seconds = static_cast<int>(m_world.time());
        text({24 * u, top + 38 * u}, 19, kWhite, "Critters %d", s.population);
        text({24 * u, top + 62 * u}, 15, kWater, "Water %d", s.inWater);
        text({150 * u, top + 62 * u}, 15, kLand, "Land %d", s.population - s.inWater);
        text({24 * u, top + 84 * u}, 15, kHunter, "Hunters %d", s.hunters);
        text({150 * u, top + 84 * u}, 15, kDim, "Gen %d", s.generation);
        text({24 * u, top + 108 * u}, 15, kDim, "Time %d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60);
        if (m_paused) text({24 * u, top + 132 * u}, 15, kWhite, "PAUSED");
        else text({24 * u, top + 132 * u}, 15, kWhite, "Speed %dx", kSpeeds[static_cast<std::size_t>(m_speed)]);
        text({150 * u, top + 132 * u}, 15, kDim, "Seed %u", static_cast<unsigned>(m_seed));

        const float hintY = m_height - 18 * u;
        const char* hint = te::Input::hasTouchInput()
            ? (m_3d ? "Tap to inspect | Drag to move | Pinch or twist | Orbit to turn"
                    : "Tap to inspect | Drag to move | Pinch to zoom")
            : (m_3d ? "Drag: move | Right drag: orbit | Wheel: zoom | Click: inspect | Space: pause"
                    : "Drag: move | Wheel: zoom | Click: inspect | Space: pause");
        char wishHint[256]{};
        if(m_wishes.active()) {
            const auto& d=m_wishes.description();
            const auto& p=m_wishes.progress();
            if(p.achievedId) {
                std::snprintf(wishHint,sizeof wishHint,"Wish fulfilled: %s | Offspring #%u | %u births | W / Wish: next goal",
                    d.name,p.achievedId,p.births);
            } else {
                const auto score=[&](std::uint32_t id,char* out) {
                    const int index=m_world.find(id);
                    if(index<0)std::snprintf(out,8,"-");
                    else std::snprintf(out,8,"%d/2",ot::wishTraits(m_wishes.current(),m_world.critters()[static_cast<std::size_t>(index)].genes).score());
                };
                char a[8],b[8],selected[8];score(m_favorites.get(0),a);score(m_favorites.get(1),b);score(m_selected,selected);
                std::snprintf(wishHint,sizeof wishHint,"%s | %s | Selected %s, A %s, B %s | Best %d/2 | Births %u",
                    d.name,d.criteria,selected,a,b,p.best,p.births);
            }
        }
        if (m_feeding) hint = m_time < m_feedMessageUntil ? m_feedMessage : "Tap / click to feed | Drag to move | Feed or B to exit";
        else if (m_time < m_favoriteMessageUntil) hint = m_favoriteMessage;
        else if (m_wishes.active()) hint=wishHint;
        else if (m_world.find(m_selected) >= 0) hint = "Collect (K): save this critter | Fav A / B: mark favorite";
        else if (m_favorites.ready()) hint = "Breed pair (Y): create offspring from your two favorites";
        const float hintSize = std::min(16.0f, (m_width - 40 * u) / (0.62f * std::strlen(hint) * u));
        box(12 * u, hintY - 18 * u, std::min(m_width - 24 * u, (std::strlen(hint) * hintSize * .62f + 22) * u), 24 * u);
        text({22 * u, hintY}, hintSize, m_feeding ? te::Color{255,195,65} : (hint==wishHint&&m_wishes.progress().achievedId?kLand:kDim), hint);
        if (s.population == 0)
            text({m_width / 2 - 230 * u, m_height / 2}, 22, kWhite, "All critters died. Start a new world.");
    }

    void drawPanel() {
        if (m_panel == 2) return;
        const float u = m_u, x = m_width - 352 * u, y = ot::toolbarHeight(m_width, m_height) + 12 * u;
        box(x, y, 340 * u, 526 * u);
        if (m_panel == 0) drawElements(x, y);
        else drawGeneHistory(x, y);
        drawPopulation(x, y + 382 * u);
    }

    // What the genes of water and land dwellers are on average, side by side.
    void drawElements(float x, float y) {
        const float u = m_u;
        std::array<float, ot::kGeneCount> wet{}, dry{};
        int wets = 0, drys = 0;
        for (const ot::Critter& c : m_world.critters()) {
            const bool water = m_world.terrain().water(c.pos);
            auto& sum = water ? wet : dry;
            for (std::size_t i = 0; i < ot::kGeneCount; ++i) sum[i] += c.genes[i];
            ++(water ? wets : drys);
        }
        text({x + 12 * u, y + 24 * u}, 15, kWhite, "Average genes");
        text({x + 196 * u, y + 24 * u}, 14, kWater, "Water");
        text({x + 256 * u, y + 24 * u}, 14, kLand, "Land");
        for (std::size_t i = 0; i < ot::kHue; ++i) {
            const float row = y + (48 + 20 * static_cast<float>(i)) * u;
            text({x + 12 * u, row + 4 * u}, 13, kDim, kEnglishGenes[i]);
            m_vectors->fillRect({x + 180 * u, row - 7 * u},
                                {x + (180 + 150 * wet[i] / std::max(1, wets)) * u, row - 1 * u}, kWater);
            m_vectors->fillRect({x + 180 * u, row},
                                {x + (180 + 150 * dry[i] / std::max(1, drys)) * u, row + 6 * u}, kLand);
        }
    }

    void line(float x, float y, float w, float h, float top, te::Color color, float (*value)(const ot::Sample&)) {
        const std::size_t n = m_world.historySize();
        for (std::size_t i = 1; i < n; ++i) {
            const auto point = [&](std::size_t k) {
                return Vector2{x + w * static_cast<float>(k) / static_cast<float>(n - 1),
                               y + h - h * std::min(1.0f, value(m_world.history(k)) / top)};
            };
            m_vectors->drawLine(point(i - 1), point(i), 1.5f * m_u, color);
        }
    }

    template <std::size_t G> static float mean(const ot::Sample& s) { return s.mean[G]; }

    void drawGeneHistory(float x, float y) {
        const float u = m_u;
        text({x + 12 * u, y + 24 * u}, 15, kWhite, "Gene history (0-1)");
        struct Curve { std::size_t gene; te::Color color; float (*value)(const ot::Sample&); };
        const Curve curves[6] = {{ot::kSize, {255, 255, 255}, mean<ot::kSize>},
                                 {ot::kLegs, {255, 180, 60}, mean<ot::kLegs>},
                                 {ot::kFins, kWater, mean<ot::kFins>},
                                 {ot::kGills, {255, 110, 190}, mean<ot::kGills>},
                                 {ot::kDiet, kHunter, mean<ot::kDiet>},
                                 {ot::kFear, kLand, mean<ot::kFear>}};
        m_vectors->drawRect({x + 12 * u, y + 38 * u}, {x + 328 * u, y + 218 * u}, 1.0f, kEdge);
        for (std::size_t i = 0; i < 6; ++i) {
            line(x + 12 * u, y + 38 * u, 316 * u, 180 * u, 1.0f, curves[i].color, curves[i].value);
            text({x + (12 + 108 * static_cast<float>(i % 3)) * u, y + (240 + 20 * static_cast<float>(i / 3)) * u}, 13,
                 curves[i].color, kEnglishGenes[curves[i].gene]);
        }
    }

    void drawPopulation(float x, float y) {
        const float u = m_u;
        float top = 100.0f;
        for (std::size_t i = 0; i < m_world.historySize(); ++i)
            top = std::max(top, static_cast<float>(m_world.history(i).population));
        text({x + 12 * u, y + 12 * u}, 14, kWhite, "Population (max %d)", static_cast<int>(top));
        const float gx = x + 12 * u, gy = y + 24 * u, gw = 316 * u, gh = 108 * u;
        m_vectors->drawRect({gx, gy}, {gx + gw, gy + gh}, 1.0f, kEdge);
        line(gx, gy, gw, gh, top, kWhite, [](const ot::Sample& s) { return static_cast<float>(s.population); });
        line(gx, gy, gw, gh, top, kWater, [](const ot::Sample& s) { return static_cast<float>(s.inWater); });
        line(gx, gy, gw, gh, top, kHunter, [](const ot::Sample& s) { return static_cast<float>(s.hunters); });
    }

    void drawSelected() {
        const int index = m_world.find(m_selected);
        if (index < 0) return;
        const ot::Critter& c = m_world.critters()[static_cast<std::size_t>(index)];
        const float u = m_u, x = 12 * u, y = ot::toolbarHeight(m_width, m_height) + 156 * u;
        box(x, y, 330 * u, 506 * u);
        const int favorite = m_favorites.slotOf(c.id);
        if (favorite >= 0) m_vectors->drawRect({x, y}, {x + 330 * u, y + 506 * u}, 2 * u, kFavoriteColors[favorite]);
        static constexpr const char* kMoods[] = {"Wandering", "Seeking food", "Hunting", "Fleeing",
                                                 "Gasping"};
        text({x + 12 * u, y + 24 * u}, 15, ot::familyColour(c.genes[ot::kHue]), "Critter %u",
             static_cast<unsigned>(c.id));
        text({x + 170 * u, y + 24 * u}, 14, kDim, kMoods[static_cast<int>(c.mood)]);
        text({x + 12 * u, y + 46 * u}, 13, kDim, "Gen %d, young %d, age %.0f s", c.generation, c.children,
             static_cast<double>(c.age));
        const auto bar = [&](float row, const char* name, float value, te::Color color) {
            text({x + 12 * u, row + 5 * u}, 13, kDim, name);
            m_vectors->drawRect({x + 180 * u, row - 5 * u}, {x + 318 * u, row + 5 * u}, 1.0f, kEdge);
            m_vectors->fillRect({x + 180 * u, row - 5 * u}, {x + (180 + 138 * value) * u, row + 5 * u}, color);
        };
        static constexpr const char* kGaits[] = {"Swims", "Walks", "Crawls"};
        const ot::Gait gait = ot::gaitIn(c.body, m_world.terrain().water(c.pos));
        if (c.body.legPairs > 0)
            text({x + 12 * u, y + 66 * u}, 13, kWhite, "%s, %d pairs, %d joints, mass %.1f",
                 kGaits[static_cast<int>(gait)], c.body.legPairs, c.body.bones, static_cast<double>(c.body.mass));
        else
            text({x + 12 * u, y + 66 * u}, 13, kWhite, "%s, legless, mass %.1f", kGaits[static_cast<int>(gait)],
                 static_cast<double>(c.body.mass));
        bar(y + 90 * u, "Energy", c.energy / c.maxEnergy(), {255, 190, 60});
        bar(y + 108 * u, "Oxygen", c.oxygen, {120, 200, 255});
        for (std::size_t i = 0; i < ot::kGeneCount; ++i)
            bar(y + (136 + 21 * static_cast<float>(i)) * u, kEnglishGenes[i], c.genes[i],
                ot::familyColour(c.genes[ot::kHue]));
        if (c.parentB)
            text({x + 12 * u, y + 496 * u}, 13, kDim, "%s #%u + #%u", c.assisted ? "Assisted parents" : "Parents",
                 static_cast<unsigned>(c.parentA), static_cast<unsigned>(c.parentB));
        else if (c.parentA)
            text({x + 12 * u, y + 496 * u}, 13, kDim, "Parent #%u", static_cast<unsigned>(c.parentA));
        else text({x + 12 * u, y + 496 * u}, 13, kDim, "Founder");
    }

    Options m_options;
    ot::Ecosystem m_world;
    ot::Ground m_ground;
    ot::View3D m_view;
    ot::Orbit m_orbit;
    std::vector<ot::Critter> m_lineUp;
    bool m_has3d = false, m_3d = false;
    std::unique_ptr<te::ContentManager> m_content;
    std::unique_ptr<te::SpriteBatch> m_batch;
    std::unique_ptr<te::VectorBatch> m_vectors;
    std::unique_ptr<te::PostProcessBloom> m_bloom;
    std::shared_ptr<te::SpriteFont> m_font;
    te::Camera2D m_camera;
    std::array<Text, 128> m_texts{};
    std::size_t m_textCount = 0;
    std::mt19937 m_rng{7};
    std::uniform_int_distribution<std::uint32_t> m_pick;
    std::uint64_t m_seed = 1;
    std::uint32_t m_selected = 0;
    ot::FavoritePair m_favorites;
    ot::BreedingWishes m_wishes;
    ot::Terrarium m_terrarium;
    ot::TerrariumStorage m_terrariumStorage;
    ot::TerrariumStorage::State m_storageState = ot::TerrariumStorage::State::Unavailable;
    ot::AquariumScreens m_screens;
    ot::Screen m_lineageReturn=ot::Screen::World;
    std::array<ot::BirthRecord,7> m_lineageNodes{};
    ot::SpecimenName m_lineageName;
    std::uint64_t m_lineageSeed=0;
    std::size_t m_lineageFocus=0;
    bool m_resumeHabitat=false, m_cinemaMode=false;
    bool m_terrariumSaved = false, m_hudHidden = false;
    ot::TerrariumHabitat m_habitat;
    ot::Orbit m_habitatOrbit;
    bool m_autoOrbit=false,m_habitatPan=false;
    float m_friendlyConfirmUntil=0;
    bool m_renaming=false,m_renameSelectAll=false,m_renameError=false,m_webRename=false;
    ot::SpecimenName m_renameDraft;
    std::uint32_t m_collectedId = 0;
    float m_collectedUntil = 0, m_minGround = 0, m_maxGround = 0;
    std::size_t m_galleryPage = 0;
    std::optional<std::size_t> m_gallerySelected;
    float m_releaseConfirmUntil = 0.0f;
    const char* m_galleryNotice = "";
    float m_galleryNoticeUntil = 0.0f;
    float m_favoriteMessageUntil = 0;
    const char* m_favoriteMessage = "";
    Vector2 m_centre{ot::kWorldWidth / 2, ot::kWorldHeight / 2}, m_lastMouse, m_pressed;
    float m_zoom = 1.0f, m_clock = 0.0f, m_time = 0.0f, m_width = 1600.0f, m_height = 900.0f, m_u = 1.0f;
    int m_speed = 0, m_panel = 0;
    bool m_paused = false, m_follow = false, m_dragging = false, m_feeding = false;
    float m_feedMessageUntil = 0;
    const char* m_feedMessage = "";
    ot::TouchNavigation m_touch;
    ot::Navigation m_navigation;
    std::optional<ot::Tool> m_mouseTool;
    bool m_mouseToolMoved = false;
    bool m_mouseToolbar = false, m_suppressMouse = false, m_touchOrbit = false, m_mouseClickValid = false;
};

} // namespace

int main(int argc, char** argv) {
    // --seed N    the same world again
    // --warp S    run S seconds of world time before showing it
    // --speed 1-6 start at that speed
    // --follow    start by following a hunter
    // --2d        start in the flat view; V switches
    // --lineup    start with twelve different critters side by side; L switches
    // --distance D 3D camera distance
    Options options;
    for (int i = 1; i < argc; ++i) {
        const bool more = i + 1 < argc;
        if (more && std::strcmp(argv[i], "--seed") == 0) options.seed = std::strtoull(argv[++i], nullptr, 10);
        else if (more && std::strcmp(argv[i], "--warp") == 0) options.warp = std::strtof(argv[++i], nullptr);
        else if (more && std::strcmp(argv[i], "--speed") == 0)
            options.speed = std::clamp(std::atoi(argv[++i]) - 1, 0, static_cast<int>(kSpeeds.size()) - 1);
        else if (std::strcmp(argv[i], "--follow") == 0) options.follow = true;
        else if (std::strcmp(argv[i], "--2d") == 0) options.flat = true;
        else if (std::strcmp(argv[i], "--lineup") == 0) options.lineUp = true;
        else if (more && std::strcmp(argv[i], "--distance") == 0) options.distance = std::strtof(argv[++i], nullptr);
    }
    Sandbox game(options);
    const int result = game.run();
#ifdef __EMSCRIPTEN__
    if (result != 0) EM_ASM({ if (Module['reportStartupError']) Module['reportStartupError'](); });
#endif
    return result;
}
