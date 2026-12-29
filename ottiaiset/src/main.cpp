// Öttiäiset: a sandbox where critters in water and on land evolve by natural
// selection. You watch; the world decides who has young.
#include "CritterArt.h"
#include "Ecosystem.h"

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
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <random>

namespace te = thengine;
namespace ot = ottiaiset;
using te::Vector2;

namespace {

constexpr std::array<int, 6> kSpeeds{1, 2, 4, 8, 16, 64};
constexpr float kDrawScale = 1.5f; // critters are drawn larger than they are
const te::Color kWhite{235, 240, 255}, kDim{145, 160, 190}, kWater{90, 180, 255}, kLand{170, 220, 90},
    kHunter{255, 90, 80}, kPanel{6, 10, 20, 215}, kEdge{90, 120, 170, 160};

struct Options {
    std::uint64_t seed = 0; // 0: a new one each time
    float warp = 0.0f;      // world seconds to run before showing
    int speed = 0;          // index into kSpeeds
    bool follow = false;    // start by following a hunter
};

class Sandbox : public te::Game {
public:
    explicit Sandbox(Options options)
        : te::Game("Öttiäiset", 1600, 900), m_options(options), m_speed(options.speed) {
        setFramerateLimit(120);
    }

protected:
    void onLoadContent() override {
        te::Renderer& r = getRenderer();
        m_content = std::make_unique<te::ContentManager>(r);
        m_batch = std::make_unique<te::SpriteBatch>(r);
        m_vectors = std::make_unique<te::VectorBatch>(r);
        m_bloom = std::make_unique<te::PostProcessBloom>(r);
        m_bloom->setIntensity(0.55f);
        m_bloom->setThreshold(0.6f);
        m_font = m_content->loadFont("assets/fonts/DejaVuSansMono.ttf", 32.0f, 1024, 1024);
        newWorld(m_options.seed);
        for (float t = 0.0f; t < m_options.warp; t += ot::kTick) m_world.step();
        if (m_options.follow) pickCritter(true);
    }

    bool onUpdate(float dt) override {
        using te::Input;
        using te::Key;
        if (!m_font) {
            std::fprintf(stderr, "Öttiäiset: assets are missing\n");
            return false;
        }
        if (Input::isKeyJustPressed(Key::Q)) return false;
        if (Input::isKeyJustPressed(Key::F11)) setFullscreen(!isFullscreen());
        if (Input::isKeyJustPressed(Key::Space)) m_paused = !m_paused;
        for (std::size_t i = 0; i < kSpeeds.size(); ++i) {
            const Key key = static_cast<Key>(static_cast<int>(Key::Digit1) + static_cast<int>(i));
            if (Input::isKeyJustPressed(key)) {
                m_speed = static_cast<int>(i);
                m_paused = false;
            }
        }
        if (Input::isKeyJustPressed(Key::R)) newWorld(0);
        if (Input::isKeyJustPressed(Key::G)) m_panel = (m_panel + 1) % 3;
        if (Input::isKeyJustPressed(Key::Tab)) pickCritter(Input::isKeyPressed(Key::LeftShift));
        if (Input::isKeyJustPressed(Key::F)) m_follow = !m_follow;
        if (Input::isKeyJustPressed(Key::Escape)) m_selected = 0;
        if (Input::isKeyJustPressed(Key::C)) {
            m_zoom = 1.0f;
            m_follow = false;
            m_centre = {ot::kWorldWidth / 2, ot::kWorldHeight / 2};
        }

        m_time += dt;
        if (!m_paused) {
            m_clock += std::min(dt, 0.05f) * static_cast<float>(kSpeeds[static_cast<std::size_t>(m_speed)]);
            // A slow machine falls behind the wanted speed, not behind the screen.
            for (int steps = 0; m_clock >= ot::kTick && steps < 120; ++steps) {
                m_world.step();
                m_clock -= ot::kTick;
            }
            m_clock = std::min(m_clock, ot::kTick);
        }
        look();
        return true;
    }

    void onRender(float /*dt*/) override {
        te::Renderer& r = getRenderer();
        int w = 0, h = 0;
        r.getActiveTargetPixelSize(w, h);
        if (w <= 0 || h <= 0 || !m_font) return;
        m_width = static_cast<float>(w);
        m_height = static_cast<float>(h);
        const float scale = viewScale();
        m_camera.setZoom(scale);
        m_camera.setPosition(m_centre);

        m_bloom->begin();
        r.clear(4, 6, 12, 255);
        m_vectors->begin(m_camera);
        drawWorld();
        m_vectors->end();
        m_bloom->end();

        // The display panels, in pixels, sharp on top.
        te::Camera2D screen;
        screen.setPosition({m_width / 2, m_height / 2});
        m_u = m_height / 900.0f;
        m_textCount = 0;
        m_vectors->begin(screen);
        drawStatus();
        drawPanel();
        drawSelected();
        m_vectors->end();
        m_batch->begin();
        for (std::size_t i = 0; i < m_textCount; ++i) {
            const Text& t = m_texts[i];
            const float s = t.size * m_u / m_font->getSize();
            m_batch->drawString(m_font, t.chars, t.pos, t.color, 0.0f, {0, 0}, {s, s});
        }
        m_batch->end();
    }

private:
    struct Text {
        char chars[120];
        Vector2 pos; // baseline, pixels
        float size;
        te::Color color;
    };

    // ---- world and view -------------------------------------------------------

    void newWorld(std::uint64_t seed) {
        m_seed = seed ? seed : (std::random_device{}() % 100000u) + 1u;
        m_world.reset(m_seed);
        m_ground.build(m_world.terrain());
        m_selected = 0;
        m_follow = false;
        m_clock = 0.0f;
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
                return;
            }
        }
        if (hunter) pickCritter(false);
    }

    [[nodiscard]] float viewScale() const {
        return std::min(m_width / ot::kWorldWidth, m_height / ot::kWorldHeight) * m_zoom;
    }

    void look() {
        using te::Input;
        using te::MouseButton;
        Vector2 mouse;
        Input::getMousePosition(&mouse.x, &mouse.y);
        const float wheel = Input::getMouseWheelDelta();
        if (wheel != 0.0f) {
            // Zoom towards the cursor.
            const Vector2 under = m_camera.screenToWorld(mouse.x, mouse.y, m_width, m_height);
            const float before = m_zoom;
            m_zoom = std::clamp(m_zoom * std::pow(1.2f, wheel), 1.0f, 8.0f);
            if (!m_follow) m_centre = under + (m_centre - under) * (before / m_zoom);
        }
        const bool left = Input::isMouseButtonPressed(MouseButton::Left);
        const bool drag = left || Input::isMouseButtonPressed(MouseButton::Right) ||
                          Input::isMouseButtonPressed(MouseButton::Middle);
        if (Input::isMouseButtonJustPressed(MouseButton::Left)) m_pressed = mouse;
        if (drag && (mouse - m_lastMouse).length() > 0.0f && m_dragging) {
            if ((mouse - m_pressed).length() > 6.0f || !left) {
                m_centre -= (mouse - m_lastMouse) / viewScale();
                m_follow = false;
            }
        }
        m_dragging = drag;
        m_lastMouse = mouse;
        // A click that did not drag picks the critter under it.
        if (Input::isMouseButtonJustReleased(MouseButton::Left) && (mouse - m_pressed).length() <= 6.0f) {
            const Vector2 at = m_camera.screenToWorld(mouse.x, mouse.y, m_width, m_height);
            m_selected = 0;
            float nearest = 30.0f;
            for (const ot::Critter& c : m_world.critters()) {
                const float d = (Vector2{c.pos.x, c.pos.y} - at).length() - c.radius() * kDrawScale;
                if (d < nearest) {
                    nearest = d;
                    m_selected = c.id;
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
            if (m_world.terrain().water(plant.pos)) {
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
            if (c.id == m_selected) {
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
        box(12 * u, 12 * u, 330 * u, 132 * u);
        const int seconds = static_cast<int>(m_world.time());
        text({24 * u, 38 * u}, 19, kWhite, "Öttiäisiä %d", s.population);
        text({24 * u, 62 * u}, 15, kWater, "vedessä %d", s.inWater);
        text({150 * u, 62 * u}, 15, kLand, "maalla %d", s.population - s.inWater);
        text({24 * u, 84 * u}, 15, kHunter, "petoja %d", s.hunters);
        text({150 * u, 84 * u}, 15, kDim, "sukupolvi %d", s.generation);
        text({24 * u, 108 * u}, 15, kDim, "aika %d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60);
        if (m_paused) text({24 * u, 132 * u}, 15, kWhite, "TAUKO");
        else text({24 * u, 132 * u}, 15, kWhite, "nopeus %dx", kSpeeds[static_cast<std::size_t>(m_speed)]);
        text({150 * u, 132 * u}, 15, kDim, "maailma %u", static_cast<unsigned>(m_seed));

        box(12 * u, m_height - 38 * u, 900 * u, 28 * u);
        text({22 * u, m_height - 19 * u}, 13, kDim,
             "Välilyönti tauko  1-6 nopeus  rulla/veto näkymä  klikkaus/Tab valitse  F seuraa  "
             "C koko maailma  G paneeli  R uusi");
        if (s.population == 0)
            text({m_width / 2 - 230 * u, m_height / 2}, 22, kWhite, "Kaikki kuolivat. R aloittaa uuden maailman.");
    }

    void drawPanel() {
        if (m_panel == 2) return;
        const float u = m_u, x = m_width - 352 * u, y = 12 * u;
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
        text({x + 12 * u, y + 24 * u}, 15, kWhite, "Geenit keskimäärin");
        text({x + 196 * u, y + 24 * u}, 14, kWater, "vesi");
        text({x + 256 * u, y + 24 * u}, 14, kLand, "maa");
        for (std::size_t i = 0; i < ot::kHue; ++i) {
            const float row = y + (48 + 20 * static_cast<float>(i)) * u;
            text({x + 12 * u, row + 4 * u}, 13, kDim, ot::kGeneNames[i]);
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
        text({x + 12 * u, y + 24 * u}, 15, kWhite, "Geenien kehitys (0-1)");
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
                 curves[i].color, ot::kGeneNames[curves[i].gene]);
        }
    }

    void drawPopulation(float x, float y) {
        const float u = m_u;
        float top = 100.0f;
        for (std::size_t i = 0; i < m_world.historySize(); ++i)
            top = std::max(top, static_cast<float>(m_world.history(i).population));
        text({x + 12 * u, y + 12 * u}, 14, kWhite, "Kanta (enintään %d)", static_cast<int>(top));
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
        const float u = m_u, x = 12 * u, y = 156 * u;
        box(x, y, 330 * u, 506 * u);
        static constexpr const char* kMoods[] = {"harhailee", "hakee kasvia", "saalistaa", "pakenee",
                                                 "haukkoo happea"};
        text({x + 12 * u, y + 24 * u}, 15, ot::familyColour(c.genes[ot::kHue]), "Öttiäinen %u",
             static_cast<unsigned>(c.id));
        text({x + 170 * u, y + 24 * u}, 14, kDim, kMoods[static_cast<int>(c.mood)]);
        text({x + 12 * u, y + 46 * u}, 13, kDim, "sukupolvi %d, lapsia %d, ikä %.0f s", c.generation, c.children,
             static_cast<double>(c.age));
        const auto bar = [&](float row, const char* name, float value, te::Color color) {
            text({x + 12 * u, row + 5 * u}, 13, kDim, name);
            m_vectors->drawRect({x + 180 * u, row - 5 * u}, {x + 318 * u, row + 5 * u}, 1.0f, kEdge);
            m_vectors->fillRect({x + 180 * u, row - 5 * u}, {x + (180 + 138 * value) * u, row + 5 * u}, color);
        };
        static constexpr const char* kGaits[] = {"ui", "kävelee", "ryömii"};
        const ot::Gait gait = ot::gaitIn(c.body, m_world.terrain().water(c.pos));
        if (c.body.legPairs > 0)
            text({x + 12 * u, y + 66 * u}, 13, kWhite, "%s, %d jalkaparia, %d niveltä, massa %.1f",
                 kGaits[static_cast<int>(gait)], c.body.legPairs, c.body.bones, static_cast<double>(c.body.mass));
        else
            text({x + 12 * u, y + 66 * u}, 13, kWhite, "%s, jalaton, massa %.1f", kGaits[static_cast<int>(gait)],
                 static_cast<double>(c.body.mass));
        bar(y + 90 * u, "energia", c.energy / c.maxEnergy(), {255, 190, 60});
        bar(y + 108 * u, "happi", c.oxygen, {120, 200, 255});
        for (std::size_t i = 0; i < ot::kGeneCount; ++i)
            bar(y + (136 + 21 * static_cast<float>(i)) * u, ot::kGeneNames[i], c.genes[i],
                ot::familyColour(c.genes[ot::kHue]));
    }

    Options m_options;
    ot::Ecosystem m_world;
    ot::Ground m_ground;
    std::unique_ptr<te::ContentManager> m_content;
    std::unique_ptr<te::SpriteBatch> m_batch;
    std::unique_ptr<te::VectorBatch> m_vectors;
    std::unique_ptr<te::PostProcessBloom> m_bloom;
    std::shared_ptr<te::SpriteFont> m_font;
    te::Camera2D m_camera;
    std::array<Text, 96> m_texts{};
    std::size_t m_textCount = 0;
    std::mt19937 m_rng{7};
    std::uniform_int_distribution<std::uint32_t> m_pick;
    std::uint64_t m_seed = 1;
    std::uint32_t m_selected = 0;
    Vector2 m_centre{ot::kWorldWidth / 2, ot::kWorldHeight / 2}, m_lastMouse, m_pressed;
    float m_zoom = 1.0f, m_clock = 0.0f, m_time = 0.0f, m_width = 1600.0f, m_height = 900.0f, m_u = 1.0f;
    int m_speed = 0, m_panel = 0;
    bool m_paused = false, m_follow = false, m_dragging = false;
};

} // namespace

int main(int argc, char** argv) {
    // --seed N    the same world again
    // --warp S    run S seconds of world time before showing it
    // --speed 1-6 start at that speed
    // --follow    start by following a hunter
    Options options;
    for (int i = 1; i < argc; ++i) {
        const bool more = i + 1 < argc;
        if (more && std::strcmp(argv[i], "--seed") == 0) options.seed = std::strtoull(argv[++i], nullptr, 10);
        else if (more && std::strcmp(argv[i], "--warp") == 0) options.warp = std::strtof(argv[++i], nullptr);
        else if (more && std::strcmp(argv[i], "--speed") == 0)
            options.speed = std::clamp(std::atoi(argv[++i]) - 1, 0, static_cast<int>(kSpeeds.size()) - 1);
        else if (std::strcmp(argv[i], "--follow") == 0) options.follow = true;
    }
    Sandbox game(options);
    return game.run();
}
