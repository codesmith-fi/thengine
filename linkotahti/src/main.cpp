// Linkotähti: swing the orb on its rope through the enemies (arcade), or throw it
// through puzzle levels.
#include "Puzzle.h"
#include "TouchControls.h"
#include "Vectors.h"
#include "World.h"

#include "thengine/AudioSystem.h"
#include "thengine/ContentManager.h"
#include "thengine/Game.h"
#include "thengine/Input.h"
#include "thengine/Renderer.h"
#include "thengine/Sound.h"
#include "thengine/graphics/FullscreenPass.h"
#include "thengine/graphics/PostProcessBloom.h"
#include "thengine/graphics/RenderTarget.h"
#include "thengine/graphics/Shader.h"
#include "thengine/graphics/SpriteBatch.h"
#include "thengine/graphics/SpriteFont.h"
#include "thengine/graphics/Texture.h"
#include "thengine/graphics/VectorBatch.h"
#include "thengine/view/Camera2D.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace te = thengine;
namespace pz = linkotahti::puzzle;
using te::Vector2;
using linkotahti::Vec;
using linkotahti::Kind;
using linkotahti::touchMove;
using linkotahti::touchReel;
using linkotahti::touchPause;
using linkotahti::touchMenu;
using linkotahti::touchRestart;
using linkotahti::touchGoo;
using linkotahti::touchConfirm;
using linkotahti::touchRadius;

namespace {

constexpr float kPi = 3.14159265f;

te::Color fade(te::Color c, float alpha) { return c.withAlpha(std::clamp(alpha, 0.0f, 1.0f)); }

const te::Color kShipColor{120, 225, 255};
const te::Color kOrbColor{255, 200, 80};
const te::Color kWhite{255, 255, 255};
const te::Color kDim{150, 165, 200};

te::Color enemyColor(Kind k) {
    return k == Kind::Drifter ? te::Color{255, 95, 120}
         : k == Kind::Dasher  ? te::Color{190, 120, 255}
                              : te::Color{110, 235, 140};
}

struct Particle { Vec pos, vel; float life, maxLife, size; te::Color color; };
struct Popup { Vec pos; std::string text; float life; };
struct Halo { Vec pos; float size; te::Color color; };

Vector2 v2(Vec p) { return {p.x, p.y}; }
Vec vec(Vector2 p) { return {p.x, p.y}; }
const te::Color kGold{255, 215, 90};
const te::Color kPink{255, 90, 180};
const te::Color kCyan{80, 230, 255};
const te::Color kGoo{150, 255, 90};
const te::Color kJello{255, 120, 220};
const te::Color kBubbleColors[3]{{255, 90, 90}, {90, 220, 120}, {255, 205, 70}};

class LinkoGame : public te::Game {
public:
    LinkoGame(bool autoplay, int autoPuzzle)
        : Game("Linkotähti", 1280, 720), m_autoplay(autoplay), m_autoPuzzle(autoPuzzle) {}

protected:
    using Screen = linkotahti::TouchScreen;

    void onPreWindowCreate() override { te::Input::setTouchMouseEmulation(false); }

    void onLoadContent() override {
        te::Renderer& r = getRenderer();
        m_content = std::make_unique<te::ContentManager>(r);
        m_batch = std::make_unique<te::SpriteBatch>(r);
        const auto image = [&](const char* name) {
            return m_content->load<te::Texture>(std::string("assets/images/") + name);
        };
        m_dot = image("dot.png");
        m_glow = image("glow.png");
        m_vectors = std::make_unique<te::VectorBatch>(r);
        m_bloom = std::make_unique<te::PostProcessBloom>(r);
        m_bloom->setThreshold(0.3f);
        m_bloom->setBlurSpread(1.5f);
        m_bloom->setIntensity(0.85f);
        m_camera.setPosition({linkotahti::kWidth / 2, linkotahti::kHeight / 2});
        m_camera.setMaxShake(24.0f);
        // Without the shader the water is drawn as plain dots.
        if (auto shader = te::Shader::loadFromFile(r, "assets/shaders/water.frag", 1, 0)) {
            te::FullscreenPassOptions options;
            options.blendMode = te::BlendMode::Alpha;
            m_waterPass = te::FullscreenPass::create(r, shader, options);
        }
        m_font = m_content->loadFont("assets/fonts/DejaVuSansMono.ttf", 24.0f);
        m_bigFont = m_content->loadFont("assets/fonts/DejaVuSansMono.ttf", 72.0f, 1024, 1024);
        m_ok = m_dot && m_glow && m_font && m_bigFont;

        if (m_audio.initialize()) {
            const auto sound = [](const char* name) {
                auto s = std::make_shared<te::Sound>();
                return s->load(std::string("assets/audio/") + name) ? s : nullptr;
            };
            m_kill = sound("kill.wav");
            m_clank = sound("clank.wav");
            m_hurt = sound("hurt.wav");
            m_fling = sound("fling.wav");
            m_dash = sound("dash.wav");
            m_waveSound = sound("wave.wav");
            m_overSound = sound("over.wav");
            m_boing = sound("boing.wav");
            m_audio.playMusicStream("assets/audio/music.wav", true, 0.4f);
        }

        std::uniform_real_distribution<float> x(0.0f, linkotahti::kWidth), y(0.0f, linkotahti::kHeight),
            s(3.0f, 9.0f);
        for (int i = 0; i < 110; ++i) m_stars.push_back({{x(m_rng), y(m_rng)}, {}, 0, 0, s(m_rng), kDim});

        const std::string pref = getWritablePrefPath("codesmith", "linkotahti");
        if (!pref.empty()) {
            m_scorePath = std::filesystem::path(pref) / "highscore.txt";
            std::ifstream in(m_scorePath);
            in >> m_best;
        }
        if (m_autoPuzzle >= 0) startPuzzle(m_autoPuzzle);
        else if (m_autoplay) start();
    }

    bool onUpdate(float dt) override {
        using te::Input;
        using te::Key;
        using te::GamepadButton;
        if (!m_ok) {
            std::fprintf(stderr, "Linkotähti: assets are missing\n");
            return false;
        }
        m_audio.update(dt);
        m_time += dt;
        const Screen screenBefore = m_screen;
        updateTouchControls();

        const bool confirm = Input::isKeyJustPressed(Key::Enter) || Input::isKeyJustPressed(Key::Space) ||
                             Input::isMouseButtonJustPressed(te::MouseButton::Left) ||
                             Input::isGamepadButtonJustPressed(GamepadButton::A);
        const bool pause = Input::isKeyJustPressed(Key::Escape) || Input::isKeyJustPressed(Key::P) ||
                           Input::isGamepadButtonJustPressed(GamepadButton::Start) || m_touch.pause;
        const bool quit = Input::isKeyJustPressed(Key::Q) ||
                          Input::isGamepadButtonJustPressed(GamepadButton::Back) || m_touch.menu;
        if (Input::isKeyJustPressed(Key::F11) || Input::isGamepadButtonJustPressed(GamepadButton::Y))
            setFullscreen(!isFullscreen());
        if (Input::isKeyJustPressed(Key::M) || Input::isGamepadButtonJustPressed(GamepadButton::X)) {
            m_music = !m_music;
            if (m_music) m_audio.playMusicStream("assets/audio/music.wav", true, 0.4f);
            else m_audio.stopMusic();
        }

        switch (m_screen) {
        case Screen::Title: {
            if (quit || Input::isKeyJustPressed(Key::Escape)) return false;
            updateEffects(dt);
            if (Input::isKeyJustPressed(Key::Up) || Input::isKeyJustPressed(Key::Down) ||
                Input::isKeyJustPressed(Key::W) || Input::isKeyJustPressed(Key::S) ||
                Input::isGamepadButtonJustPressed(GamepadButton::DpadUp) ||
                Input::isGamepadButtonJustPressed(GamepadButton::DpadDown))
                m_menu = 1 - m_menu;
            const Vec mouse = mouseWorld();
            bool onItem = false;
            for (int i = 0; i < 2; ++i) {
                if (std::abs(mouse.x - linkotahti::kWidth / 2) < 220 && std::abs(mouse.y - menuY(i)) < 28) {
                    onItem = true;
                    if (mouseMoved(mouse)) m_menu = i;
                }
            }
            const bool click = Input::isMouseButtonJustPressed(te::MouseButton::Left);
            if (m_touch.selection >= 0) m_menu = m_touch.selection;
            if ((confirm && (!click || onItem)) || pause || m_touch.selection >= 0) {
                if (m_menu == 0) start();
                else startPuzzle(0);
            }
            break;
        }
        case Screen::Puzzle:
            if (quit || pause) m_screen = Screen::Title;
            else playPuzzle(dt);
            break;
        case Screen::Paused:
            if (quit) m_screen = Screen::Title;
            else if (pause || confirm || m_touch.confirm) m_screen = Screen::Playing;
            break;
        case Screen::Over:
            m_overTime += dt;
            updateEffects(dt);
            if (quit || pause) m_screen = Screen::Title;
            else if (m_overTime > 0.8f && (confirm || m_autoplay || m_touch.confirm)) start();
            break;
        case Screen::Playing:
            if (pause || (!hasWindowFocus() && !m_autoplay)) {
                m_screen = Screen::Paused;
                break;
            }
            play(dt);
            break;
        }
        // A finger that selected a menu or changed screens must not launch or
        // steer in the new screen until the player starts a new contact.
        if (screenBefore != m_screen) m_touchControls.reset();
        m_lastMouse = mouseWorld();
        m_camera.updateTrauma(dt);
        return true;
    }

    void onRender(float /*dt*/) override {
        te::Renderer& r = getRenderer();
        int w = 0, h = 0;
        r.getActiveTargetPixelSize(w, h);
        if (w <= 0 || h <= 0 || !m_ok) return;
        m_width = static_cast<float>(w);
        m_height = static_cast<float>(h);
        m_scale = std::min(w / linkotahti::kWidth, h / linkotahti::kHeight);
        m_camera.setZoom(m_scale);

        const bool liquid = m_screen == Screen::Puzzle && drawWaterField(w, h);

        // Glows and shapes go through bloom; texts are drawn on top, sharp.
        m_bloom->begin();
        r.clear(6, 8, 18, 255);
        m_halos.clear();
        collectHalos();
        m_batch->begin();
        for (const auto& s : m_stars)
            sprite(m_dot, s.pos, s.size, fade(kDim, 0.2f + 0.15f * std::sin(m_time * 1.3f + s.pos.x)));
        for (const auto& halo : m_halos) sprite(m_glow, halo.pos, halo.size, halo.color);
        m_batch->end();
        if (liquid) m_waterPass->draw({m_waterField->getTexture()});

        m_vectors->begin(m_camera);
        switch (m_screen) {
        case Screen::Title: drawTitleShapes(); break;
        case Screen::Puzzle: drawPuzzleShapes(); break;
        default: drawArcadeShapes(); break;
        }
        for (const auto& p : m_particles) {
            const float k = std::clamp(p.life / p.maxLife, 0.0f, 1.0f);
            m_vectors->drawLine(v2(p.pos), v2(p.pos - p.vel * 0.025f), p.size * 0.22f * k + 1.0f, fade(p.color, k));
        }
        m_vectors->end();
        m_bloom->end();

        if (te::Input::hasTouchInput()) drawTouchControls();

        m_batch->begin();
        for (const auto& p : m_popups) text(m_font, p.text, p.pos, 1.0f, fade(kWhite, p.life * 2));
        if (m_screen == Screen::Title) drawTitleText();
        else if (m_screen == Screen::Puzzle) drawPuzzleText();
        else drawArcadeText();
        if (te::Input::hasTouchInput()) drawTouchLabels();
        m_batch->end();
    }

    void onReleaseContent() override {
        m_audio.stopMusic();
        m_audio.shutdown();
    }

private:
    void updateTouchControls() {
        m_touch = m_touchControls.update(te::Input::getTouches(), m_screen,
            getWindowWidth(), getWindowHeight(), m_puzzle.gooLeft > 0,
            hasWindowFocus(), m_aim.angle, m_aim.power);
    }

    void drawTouchControls() {
        te::Camera2D hud;
        hud.setPosition({640, 360});
        hud.setZoom(m_scale);
        m_vectors->begin(hud);
        auto button = [&](Vec center, float hw = 85, float hh = 35) {
            const auto lo = v2(center - Vec{hw, hh}), hi = v2(center + Vec{hw, hh});
            m_vectors->fillRect(lo, hi, {6, 8, 18, 180});
            m_vectors->drawRect(lo, hi, 2, fade(kShipColor, 0.85f));
        };
        if (m_screen == Screen::Playing) {
            m_vectors->fillCircle(v2(touchMove), touchRadius, {6, 8, 18, 150});
            m_vectors->drawCircle(v2(touchMove), touchRadius, 3, fade(kShipColor, 0.8f));
            m_vectors->fillCircle(v2(touchMove + m_touch.move * (touchRadius - 30)), 30, fade(kShipColor, 0.65f));
            m_vectors->fillCircle(v2(touchReel), touchRadius, fade(kGold, m_touch.reel ? 0.65f : 0.15f));
            m_vectors->drawCircle(v2(touchReel), touchRadius, 3, fade(kGold, 0.9f));
            button(touchPause);
        } else if (m_screen == Screen::Puzzle) {
            button(touchMenu); button(touchRestart);
            if (m_puzzle.gooLeft > 0) button(touchGoo);
        } else if (m_screen == Screen::Paused || m_screen == Screen::Over) {
            button(touchMenu); button(touchConfirm, 145, 40);
        }
        m_vectors->end();
    }
    void drawTouchLabels() {
        auto label = [&](const char* name, Vec center) { text(m_font, name, center, 0.9f, kWhite); };
        if (m_screen == Screen::Playing) {
            label("Reel", touchReel); label("Pause", touchPause);
            text(m_font, "Move", {touchMove.x, touchMove.y - touchRadius - 16}, 0.8f, kDim);
        } else if (m_screen == Screen::Puzzle) {
            label("Menu", touchMenu); label("Restart", touchRestart);
            if (m_puzzle.gooLeft > 0) label(m_aim.goo ? "Star" : "Goo", touchGoo);
        } else if (m_screen == Screen::Paused || m_screen == Screen::Over) {
            label("Menu", touchMenu); label(m_screen == Screen::Paused ? "Resume" : "Play again", touchConfirm);
        }
    }

    void start() {
        m_touchControls.reset();
        m_world.reset(m_autoplay ? 7u : std::random_device{}());
        clearEffects();
        m_jellies.clear();
        m_flash = m_banner = m_freeze = m_overTime = 0.0f;
        m_newBest = false;
        m_screen = Screen::Playing;
    }

    linkotahti::Input readInput() {
        using te::Input;
        using te::Key;
        using te::GamepadButton;
        using te::GamepadAxis;
        linkotahti::Input in;
        if (m_autoplay) {
            in.move = Vec{std::cos(m_time * 5.0f), std::sin(m_time * 5.0f)} +
                      (Vec{linkotahti::kWidth / 2, linkotahti::kHeight / 2} - m_world.ship) * (1.0f / 300.0f);
            in.reel = std::fmod(m_time, 2.0f) < 0.9f;
            return in;
        }
        const auto key = [](Key a, Key b) { return Input::isKeyPressed(a) || Input::isKeyPressed(b); };
        const auto pad = [](GamepadButton b) { return Input::isGamepadButtonPressed(b); };
        if (key(Key::A, Key::Left) || pad(GamepadButton::DpadLeft)) in.move.x -= 1;
        if (key(Key::D, Key::Right) || pad(GamepadButton::DpadRight)) in.move.x += 1;
        if (key(Key::W, Key::Up) || pad(GamepadButton::DpadUp)) in.move.y -= 1;
        if (key(Key::S, Key::Down) || pad(GamepadButton::DpadDown)) in.move.y += 1;
        const Vec stick{Input::getGamepadAxis(GamepadAxis::LeftX), Input::getGamepadAxis(GamepadAxis::LeftY)};
        if (stick.length() > 0.2f) in.move = stick;
        if (Input::isMouseButtonPressed(te::MouseButton::Right) && m_scale > 0.0f) {
            in.move = (mouseWorld() - m_world.ship) * (1.0f / 90.0f);
        }
        in.reel = Input::isKeyPressed(Key::Space) || key(Key::LeftShift, Key::RightShift) ||
                  Input::isMouseButtonPressed(te::MouseButton::Left) || pad(GamepadButton::A) ||
                  pad(GamepadButton::RightShoulder) ||
                  Input::getGamepadAxis(GamepadAxis::RightTrigger) > 0.3f;
        if (m_touch.moving) in.move = m_touch.move;
        in.reel = in.reel || m_touch.reel;
        return in;
    }

    void play(float dt) {
        updateEffects(dt);
        if (m_freeze > 0.0f) { // a short hit stop sells the impact
            m_freeze -= dt;
            return;
        }
        m_world.update(dt, readInput());
        updateJellies(dt);
        m_trail.push_back(m_world.orb);
        if (m_trail.size() > 14) m_trail.erase(m_trail.begin());

        for (const auto& e : m_world.events) {
            using linkotahti::EventType;
            switch (e.type) {
            case EventType::Kill:
                burst(e.pos, enemyColor(e.kind), 26, 380);
                m_popups.push_back({e.pos, "+" + std::to_string(e.value), 0.9f});
                m_camera.addTrauma(0.3f);
                m_freeze = 0.045f;
                play(m_kill, 0.7f);
                break;
            case EventType::Clank:
                burst(e.pos, kWhite, 6, 220);
                poke(e.pos, 180.0f);
                play(m_clank, 0.4f);
                break;
            case EventType::Hurt:
                burst(e.pos, kShipColor, 40, 450);
                m_camera.addTrauma(0.8f);
                m_flash = 0.35f;
                play(m_hurt, 0.8f);
                break;
            case EventType::Fling: play(m_fling, 0.5f); break;
            case EventType::Dash: play(m_dash, 0.35f); break;
            case EventType::WaveStart:
                m_banner = 1.8f;
                play(m_waveSound, 0.5f);
                break;
            case EventType::GameOver:
                burst(e.pos, kShipColor, 90, 600);
                play(m_overSound, 0.8f);
                m_screen = Screen::Over;
                if (m_world.score > m_best && !m_autoplay) {
                    m_best = m_world.score;
                    m_newBest = true;
                    std::ofstream(m_scorePath) << m_best << '\n';
                }
                break;
            }
        }
    }

    void play(const std::shared_ptr<te::Sound>& s, float volume) {
        if (s) m_audio.playSound(s, volume);
    }

    void burst(Vec pos, te::Color color, int count, float speed) {
        std::uniform_real_distribution<float> a(0, 2 * kPi), v(0.2f, 1.0f), l(0.25f, 0.7f), s(8, 22);
        for (int i = 0; i < count; ++i) {
            const float angle = a(m_rng), sp = v(m_rng) * speed, life = l(m_rng);
            m_particles.push_back({pos, {std::cos(angle) * sp, std::sin(angle) * sp}, life, life, s(m_rng), color});
        }
    }

    void updateEffects(float dt) {
        for (auto& p : m_particles) {
            p.pos += p.vel * dt;
            p.vel = p.vel * std::exp(-3.5f * dt);
            p.life -= dt;
        }
        std::erase_if(m_particles, [](const Particle& p) { return p.life <= 0; });
        for (auto& p : m_popups) {
            p.pos.y -= 45 * dt;
            p.life -= dt;
        }
        std::erase_if(m_popups, [](const Popup& p) { return p.life <= 0; });
        m_flash = std::max(0.0f, m_flash - dt);
        m_banner = std::max(0.0f, m_banner - dt);
    }

    void clearEffects() {
        m_particles.clear();
        m_popups.clear();
        m_trail.clear();
    }

    // World coordinates; size is the sprite's width in world units.
    void sprite(const std::shared_ptr<te::Texture>& tex, Vec pos, float size, te::Color color) {
        const float s = size * m_scale / 128.0f;
        m_batch->draw(tex, m_camera.worldToScreen(v2(pos), m_width, m_height), {s, s}, 0.0f, {0.5f, 0.5f}, color);
    }

    [[nodiscard]] Vec mouseWorld() const {
        float x = 0, y = 0;
        te::Input::getMousePosition(&x, &y);
        return vec(m_camera.screenToWorld(x, y, m_width, m_height));
    }
    [[nodiscard]] bool mouseMoved(Vec now) const { return (now - m_lastMouse).length() > 1.0f; }
    static float menuY(int item) { return 450.0f + item * 60.0f; }

    // Text centred on pos.
    void text(const std::shared_ptr<te::SpriteFont>& font, const std::string& str, Vec pos, float size,
              te::Color color) {
        const te::Vector2 m = font->measureString(str);
        const float s = size * m_scale;
        // drawString takes the baseline; half a capital's height below the centre.
        m_batch->drawString(font, str,
                            {m_width / 2 + (pos.x - linkotahti::kWidth / 2) * m_scale - m.x * s / 2,
                             m_height / 2 + (pos.y - linkotahti::kHeight / 2) * m_scale + font->getSize() * 0.36f * s},
                            color, 0.0f, {0, 0}, {s, s});
    }

    // ---- arcade -------------------------------------------------------------

    // Arcade enemies are jellies: a soft body whose hub follows the enemy.
    void updateJellies(float dt) {
        std::erase_if(m_jellies, [&](const auto& item) {
            return std::none_of(m_world.enemies.begin(), m_world.enemies.end(),
                                [&](const linkotahti::Enemy& e) { return e.id == item.first; });
        });
        for (const auto& e : m_world.enemies) {
            if (e.spawnTime > 0.0f) continue;
            auto found = m_jellies.find(e.id);
            if (found == m_jellies.end()) {
                const int sides = e.kind == Kind::Shell ? 8 : e.kind == Kind::Dasher ? 6 : 10;
                auto body = te::SoftBody2D::createRegularPolygon(sides, v2(e.pos), e.radius() + 3.0f, 0.1f, 45.0f, 1.0f);
                body.nodes().back().setMass(0.0f);
                found = m_jellies.emplace(e.id, std::move(body)).first;
            }
            auto& body = found->second;
            body.nodes().back().position = v2(e.pos);
            for (float left = std::min(dt, 0.05f); left > 0.0f; left -= pz::kStep) {
                body.update(std::min(left, pz::kStep));
            }
        }
    }

    void poke(Vec at, float strength) {
        for (auto& [id, body] : m_jellies) {
            if ((vec(body.nodes().back().position) - at).length() < 60.0f) body.explodeFrom(v2(at), strength);
        }
    }

    void collectHalos() {
        if (m_flash > 0.0f) m_halos.push_back({m_world.ship, 1400, fade({255, 60, 80}, m_flash)});
        if (m_screen == Screen::Title) return;
        if (m_screen == Screen::Puzzle) {
            const bool lit = m_puzzle.litTime > 0.0f;
            m_halos.push_back({vec(m_puzzle.star.position), lit ? 150.0f : 80.0f, fade(kGold, lit ? 0.22f : 0.1f)});
            for (const auto& t : m_puzzle.targets)
                if (t.active) m_halos.push_back({vec(t.pos), 170, fade(kCyan, 0.35f)});
            return;
        }
        for (const auto& e : m_world.enemies)
            if (e.spawnTime <= 0.0f) m_halos.push_back({e.pos, e.radius() * 6, fade(enemyColor(e.kind), 0.18f)});
        const bool lethal = m_world.orbVel.length() > linkotahti::kLethalSpeed;
        m_halos.push_back({m_world.orb, lethal ? 160.0f : 80.0f, fade(kGold, lethal ? 0.2f : 0.08f)});
    }

    void drawShip(Vec pos, float angle, float size, te::Color color) {
        const Vec f{std::cos(angle), std::sin(angle)}, side{-f.y, f.x};
        const Vector2 points[4] = {v2(pos + f * size), v2(pos - f * (size * 0.8f) + side * (size * 0.7f)),
                                   v2(pos - f * (size * 0.3f)), v2(pos - f * (size * 0.8f) - side * (size * 0.7f))};
        m_vectors->fillPolygon(points, 4, color.withAlpha(0.3f));
        m_vectors->drawPolyline(points, 4, 3.0f, color, true);
    }

    void drawFrame(te::Color color) {
        m_vectors->drawRect({4, 4}, {linkotahti::kWidth - 4, linkotahti::kHeight - 4}, 3.0f, color);
    }

    void drawArcadeShapes() {
        const auto& w = m_world;
        auto& b = *m_vectors;
        drawFrame({60, 90, 190});
        const bool lethal = w.orbVel.length() > linkotahti::kLethalSpeed;
        const bool heavy = w.orbVel.length() > linkotahti::kShellSpeed;

        for (std::size_t i = 1; lethal && i < m_trail.size(); ++i) {
            const float k = static_cast<float>(i) / m_trail.size();
            b.drawLine(v2(m_trail[i - 1]), v2(m_trail[i]), 3.0f + 14.0f * k, fade(kGold, 0.4f * k));
        }
        b.drawLine(v2(w.ship), v2(w.orb), w.reeling ? 4.0f : 2.0f,
                   w.reeling ? fade(kGold, 0.9f) : fade(kShipColor, 0.55f));

        for (const auto& e : w.enemies) {
            const te::Color c = enemyColor(e.kind);
            if (e.spawnTime > 0.0f) {
                linkotahti::drawRing(b, v2(e.pos), 20 + 45 * std::min(e.spawnTime, 1.0f), 2.0f, fade(c, 0.7f));
                continue;
            }
            const auto jelly = m_jellies.find(e.id);
            const bool aiming = e.kind == Kind::Dasher && e.phase == 1;
            if (jelly != m_jellies.end())
                linkotahti::drawJelly(b, jelly->second, aiming && std::fmod(m_time, 0.16f) < 0.08f ? kWhite : c);
            if (e.kind == Kind::Dasher) {
                const Vec aim = e.phase == 2 ? e.vel : w.ship - e.pos;
                drawShip(e.pos, std::atan2(aim.y, aim.x), 11.0f, c);
                if (aiming) linkotahti::drawRing(b, v2(e.pos), 20 + 50 * e.stateTime, 2.0f, c);
            } else if (e.kind == Kind::Shell) {
                linkotahti::drawGlenz(b, v2(e.pos), e.radius() * 0.75f, 1.0f, m_time + e.id, c,
                                      e.hp > 1 ? kWhite : c);
            } else { // eyes
                const Vec look = (w.ship - e.pos).normalized() * 4.0f;
                for (float side : {-6.0f, 6.0f}) b.fillCircle(v2(e.pos + look + Vec{side, 0}), 2.8f, kWhite, 10);
            }
        }

        const te::Color orbA = heavy ? kWhite : lethal ? kGold : te::Color{140, 120, 110};
        const te::Color orbB = heavy ? kGold : lethal ? kPink : te::Color{100, 90, 130};
        linkotahti::drawGlenz(b, v2(w.orb), 22.0f, 1.9f, m_time, orbA, orbB);

        if (!w.over && (w.safeTime <= 0.0f || std::fmod(m_time, 0.2f) < 0.12f)) {
            const float angle = w.shipVel.length() > 20 ? std::atan2(w.shipVel.y, w.shipVel.x) : -kPi / 2;
            drawShip(w.ship, angle, 19.0f, kShipColor);
        }
    }

    void drawArcadeText() {
        using linkotahti::kHeight;
        using linkotahti::kWidth;
        const float cx = kWidth / 2, cy = kHeight / 2;
        text(m_font, "Score " + std::to_string(m_world.score), {120, 30}, 1.0f, kWhite);
        text(m_font, "Wave " + std::to_string(m_world.wave), {cx, 30}, 1.0f, kDim);
        text(m_font, "Lives " + std::to_string(m_world.lives), {kWidth - 110, 30}, 1.0f, kShipColor);
        if (m_world.combo > 1) text(m_font, "Combo x" + std::to_string(m_world.combo), {120, 64}, 0.9f, kOrbColor);
        if (m_banner > 0.0f && m_screen == Screen::Playing) {
            text(m_bigFont, "Wave " + std::to_string(m_world.wave), {cx, 170}, 0.7f, fade(kWhite, m_banner));
            const char* hint = m_world.wave == 2 ? "Purple enemies aim and charge!"
                             : m_world.wave == 4 ? "Green shells need two heavy hits!"
                                                 : nullptr;
            if (hint) text(m_font, hint, {cx, 230}, 1.0f, fade(kOrbColor, m_banner));
        }
        if (m_screen == Screen::Paused) {
            text(m_bigFont, "Pause", {cx, cy - 40}, 1.0f, kWhite);
            if (!te::Input::hasTouchInput()) text(m_font, "Resume: Esc / Enter / Start     Menu: Q / Back", {cx, cy + 40}, 1.0f, kDim);
        }
        if (m_screen == Screen::Over) {
            text(m_bigFont, "Game over", {cx, cy - 90}, 1.0f, kWhite);
            text(m_font, "Score " + std::to_string(m_world.score) + "   Wave " + std::to_string(m_world.wave),
                 {cx, cy}, 1.2f, kWhite);
            text(m_font, m_newBest ? std::string("New high score!") : "Best " + std::to_string(m_best),
                 {cx, cy + 45}, 1.0f, kOrbColor);
            if (!te::Input::hasTouchInput()) text(m_font, "Retry: Enter / click / A     Menu: Esc / Start", {cx, kHeight - 120}, 0.9f, kDim);
        }
    }

    // ---- title --------------------------------------------------------------

    void drawTitleShapes() {
        const float a = m_time * 2.4f;
        const Vec hub{linkotahti::kWidth / 2, 190};
        const Vec ball = hub + Vec{std::cos(a) * 390, std::sin(a) * 90};
        m_vectors->drawLine(v2(hub), v2(ball), 2.0f, fade(kShipColor, 0.4f));
        linkotahti::drawGlenz(*m_vectors, v2(ball), 46.0f, 1.9f, m_time, kGold, kPink);
        drawFrame({60, 90, 190});
    }

    void drawTitleText() {
        const float cx = linkotahti::kWidth / 2;
        text(m_bigFont, "LINKOTÄHTI", {cx, 190}, 1.2f, kWhite);
        text(m_font, "Swing and sling the star on its rope.", {cx, 340}, 0.9f, kDim);
        const char* const items[2] = {"Arcade", "Puzzle"};
        for (int i = 0; i < 2; ++i) {
            text(m_font, m_menu == i ? "> " + std::string(items[i]) + " <" : std::string(items[i]), {cx, menuY(i)},
                 1.3f, m_menu == i ? kGold : kWhite);
        }
        text(m_font, te::Input::hasTouchInput() ? "Tap a mode to play" : "Choose: arrows / D-pad     Start: Enter / click / tap / A", {cx, 600}, 0.9f, kShipColor);
        text(m_font, "Q quit   M music   F11 fullscreen   (gamepad: Back, X, Y)", {cx, 660}, 0.75f, kDim);
        if (m_best > 0) text(m_font, "Arcade best " + std::to_string(m_best), {cx, 695}, 0.8f, kOrbColor);
    }

    // ---- puzzle -------------------------------------------------------------

    void startPuzzle(int level) {
        m_touchControls.reset();
        m_puzzle.load(level);
        clearEffects();
        m_demo = pz::Puzzle::solution(level);
        m_demoStep = 0;
        m_preview = {};
        m_aim.goo = false;
        m_puzzleClock = m_solvedTime = m_flash = 0.0f;
        m_wait = 1.5f;
        m_screen = Screen::Puzzle;
    }

    void playPuzzle(float dt) {
        using te::GamepadAxis;
        using te::GamepadButton;
        using te::Input;
        using te::Key;
        updateEffects(dt);
        if (Input::isKeyJustPressed(Key::R) || Input::isGamepadButtonJustPressed(GamepadButton::B) || m_touch.restart) {
            startPuzzle(m_puzzle.level);
            return;
        }
        for (int i = 0; i < pz::kLevelCount; ++i) {
            if (Input::isKeyJustPressed(static_cast<Key>(static_cast<int>(Key::Digit1) + i))) {
                startPuzzle(i);
                return;
            }
        }
        if (m_puzzle.gooLeft > 0 && !m_autoplay &&
            (Input::isKeyJustPressed(Key::G) || Input::isMouseButtonJustPressed(te::MouseButton::Right) ||
             Input::isGamepadButtonJustPressed(GamepadButton::LeftShoulder) || m_touch.goo)) {
            m_aim.goo = !m_aim.goo;
        }
        const bool launch = Input::isKeyJustPressed(Key::Space) || Input::isKeyJustPressed(Key::Enter) ||
                            Input::isMouseButtonJustPressed(te::MouseButton::Left) ||
                            Input::isGamepadButtonJustPressed(GamepadButton::A) || m_touch.launch;
        if (m_puzzle.solved()) {
            m_solvedTime += dt;
            if (m_solvedTime > (m_autoplay ? 3.0f : 0.6f) && (launch || m_autoplay)) {
                startPuzzle((m_puzzle.level + 1) % pz::kLevelCount);
                return;
            }
        } else if (m_autoplay) {
            playDemo(dt);
        } else {
            aim(dt);
            if (launch) {
                if (m_puzzle.canRecall()) m_puzzle.recall();
                else if (!m_puzzle.flying) m_puzzle.launch(m_aim);
            }
        }

        // Fixed frames, so the same throw always does the same thing.
        constexpr float kFrame = 1.0f / 60.0f;
        m_puzzleClock += std::min(dt, 0.1f);
        while (m_puzzleClock >= kFrame) {
            m_puzzleClock -= kFrame;
            m_puzzle.update(kFrame);
            handlePuzzleEvents();
        }
        m_preview = m_puzzle.flying || m_puzzle.solved() ? pz::Preview{} : m_puzzle.preview(m_aim);
        m_trail.push_back(vec(m_puzzle.star.position));
        if (!m_puzzle.flying) m_trail.clear();
        if (m_trail.size() > 18) m_trail.erase(m_trail.begin());
    }

    void aim(float dt) {
        using te::GamepadAxis;
        using te::GamepadButton;
        using te::Input;
        using te::Key;
        const auto held = [](Key a, Key b, GamepadButton pad) {
            return Input::isKeyPressed(a) || Input::isKeyPressed(b) || Input::isGamepadButtonPressed(pad);
        };
        // Fine steps with Shift.
        const float fine = Input::isKeyPressed(Key::LeftShift) || Input::isKeyPressed(Key::RightShift) ? 0.2f : 1.0f;
        if (held(Key::A, Key::Left, GamepadButton::DpadLeft)) m_aim.angle -= 1.4f * fine * dt;
        if (held(Key::D, Key::Right, GamepadButton::DpadRight)) m_aim.angle += 1.4f * fine * dt;
        if (held(Key::W, Key::Up, GamepadButton::DpadUp)) m_aim.power += 0.6f * fine * dt;
        if (held(Key::S, Key::Down, GamepadButton::DpadDown)) m_aim.power -= 0.6f * fine * dt;
        const Vec stick{Input::getGamepadAxis(GamepadAxis::LeftX), Input::getGamepadAxis(GamepadAxis::LeftY)};
        if (stick.length() > 0.4f) {
            m_aim.angle = std::atan2(stick.y, stick.x);
            m_aim.power = (stick.length() - 0.4f) / 0.6f;
        }
        const Vec mouse = mouseWorld();
        if (m_touch.aiming || mouseMoved(mouse)) {
            const Vec d = (m_touch.aiming ? m_touch.aim : mouse) - vec(m_puzzle.ship);
            m_aim.angle = std::atan2(d.y, d.x);
            m_aim.power = (d.length() - 40.0f) / 450.0f;
        }
        m_aim.power = std::clamp(m_aim.power, 0.0f, 1.0f);
    }

    void playDemo(float dt) {
        if (m_puzzle.flying) {
            m_wait += dt;
            if (m_wait > 6.0f) {
                m_puzzle.recall();
                m_wait = 0.0f;
            }
            return;
        }
        if (m_wait > 4.0f || (m_demoStep == 0 && m_wait > 3.0f)) {
            if (m_demoStep >= m_demo.size()) {
                startPuzzle(m_puzzle.level);
                return;
            }
            m_aim = m_demo[m_demoStep++];
            m_puzzle.launch(m_aim);
            m_wait = 0.0f;
        }
        m_wait += dt;
    }

    void handlePuzzleEvents() {
        using pz::EventType;
        for (const auto& e : m_puzzle.events) {
            const Vec at = vec(e.pos);
            switch (e.type) {
            case EventType::Launch: play(m_fling, 0.6f); break;
            case EventType::Hit:
                burst(at, kCyan, 40, 420);
                m_camera.addTrauma(0.35f);
                play(m_kill, 0.8f);
                break;
            case EventType::Wrong: play(m_clank, 0.2f); break;
            case EventType::Valve: play(m_waveSound, 0.6f); break;
            case EventType::Pop:
                burst(at, kPink, 70, 520);
                m_camera.addTrauma(0.45f);
                play(m_hurt, 0.5f);
                break;
            case EventType::Bounce: play(m_clank, 0.25f); break;
            case EventType::Splash:
                burst(at, kCyan, 16, 260);
                play(m_dash, 0.4f);
                break;
            case EventType::Stick:
                burst(at, kGoo, 18, 180);
                play(m_dash, 0.5f);
                break;
            case EventType::Boing:
                burst(at, kJello, 30, 380);
                m_camera.addTrauma(0.3f);
                play(m_boing, 0.9f);
                break;
            case EventType::Solved: play(m_waveSound, 0.8f); break;
            }
        }
    }

    // A soft dot for each particle, added up in an offscreen texture that the
    // water shader then cuts into one surface. False when there is no water.
    bool drawWaterField(int w, int h) {
        if (!m_waterPass || m_puzzle.water.particles.empty()) return false;
        te::Renderer& r = getRenderer();
        if (!m_waterField || m_waterField->getWidth() != w || m_waterField->getHeight() != h) {
            m_waterField = te::RenderTarget::create(r, w, h);
            if (!m_waterField) return false;
        }
        r.setRenderTarget(m_waterField->getTexture());
        r.clear(0, 0, 0, 255);
        m_batch->begin();
        for (const auto& drop : m_puzzle.water.particles) {
            sprite(m_glow, vec(drop.position), drop.radius * 6.4f, kWhite);
        }
        m_batch->end();
        r.setRenderTarget(nullptr);
        return true;
    }

    void drawGoo(Vector2 at) {
        auto& b = *m_vectors;
        b.fillCircle(at, pz::kGooRadius, fade(kGoo, 0.8f), 20);
        for (float side : {-6.0f, 6.0f}) {
            b.fillCircle(at + Vector2(side, -3.0f), 4.5f, kWhite, 10);
            b.fillCircle(at + Vector2(side, -2.0f), 2.0f, {20, 30, 30}, 8);
        }
    }

    // Looks like the goo that lights it, shows how close a ball has to take hold
    // and points there from the nearest thing goo can stretch from.
    void drawGooSwitch(const pz::Target& t) {
        const auto& p = m_puzzle;
        auto& b = *m_vectors;
        if (t.active) {
            linkotahti::drawRing(b, t.pos, pz::kTargetRadius + 3.0f * std::sin(m_time * 6.0f), 4.0f, kGoo);
            drawGoo(t.pos);
            return;
        }
        const float reach = pz::kTargetRadius + pz::kGooRadius + pz::kGooReach;
        constexpr int kDashes = 28;
        for (int i = 0; i < kDashes; ++i) {
            const float a = 2.0f * kPi * static_cast<float>(i) / kDashes + m_time * 0.15f;
            const float z = a + kPi / kDashes;
            b.drawLine(t.pos + Vector2(std::cos(a), std::sin(a)) * reach,
                       t.pos + Vector2(std::cos(z), std::sin(z)) * reach, 2.0f, fade(kGoo, 0.35f));
        }
        linkotahti::drawRing(b, t.pos, pz::kTargetRadius, 4.0f, kGoo);
        drawGoo(t.pos);

        Vector2 from = p.posts.empty() ? Vector2(p.ship) : p.posts.front();
        const auto consider = [&](Vector2 at) {
            if ((at - t.pos).length() < (from - t.pos).length()) from = at;
        };
        for (const auto& post : p.posts) consider(post);
        for (const auto& g : p.goo) consider(g.pos);
        const Vector2 way = t.pos - from;
        const float length = way.length();
        for (float d = 30.0f + std::fmod(m_time * 30.0f, 24.0f); d < length - pz::kTargetRadius - 8.0f; d += 24.0f)
            b.fillCircle(from + way * (d / length), 3.0f, fade(kGoo, 0.6f), 8);
    }

    void drawPuzzleShapes() {
        const auto& p = m_puzzle;
        auto& b = *m_vectors;
        drawFrame({60, 90, 190});
        if (!m_waterPass) p.water.render(b);
        for (const auto& w : p.walls) {
            b.fillRect({w.x, w.y}, {w.x + w.width, w.y + w.height}, {70, 90, 170, 90});
            b.drawRect({w.x, w.y}, {w.x + w.width, w.y + w.height}, 3.0f, {120, 150, 255});
        }
        for (const auto& post : p.posts) {
            linkotahti::drawRing(b, post, pz::kPostRadius, 4.0f, {120, 255, 190});
            b.fillCircle(post, 6.0f, {120, 255, 190}, 12);
        }
        if (p.tap.x > 0.0f) {
            b.drawRect({p.tap.x - 40, 4}, {p.tap.x + 40, 26}, 3.0f, {120, 150, 255});
        }
        for (const auto& j : p.jellies)
            if (!j.popped) linkotahti::drawJelly(b, j.body, kPink);

        for (const auto& bumper : p.bumpers) linkotahti::drawJelly(b, bumper.body, kJello);
        for (const auto& g : p.goo) {
            for (const auto& link : g.links) b.drawLine(g.pos, link, 6.0f, fade(kGoo, 0.55f));
        }
        for (const auto& g : p.goo) drawGoo(g.pos);
        for (const auto& ball : p.bubbles) {
            if (ball.popped) continue;
            const te::Color c = kBubbleColors[ball.colour % 3];
            b.fillCircle(ball.pos, pz::kBubbleRadius - 1.0f, fade(c, 0.55f), 24);
            linkotahti::drawRing(b, ball.pos, pz::kBubbleRadius - 2.0f, 3.0f, c);
            b.fillCircle(ball.pos + Vector2(-6.0f, -7.0f), 4.0f, fade(kWhite, 0.7f), 8);
        }

        for (const auto& t : p.targets) {
            if (t.kind == pz::TargetKind::Goo) {
                drawGooSwitch(t);
                continue;
            }
            const te::Color c = t.active ? kCyan : t.armed ? kWhite : te::Color{110, 110, 140};
            const float radius = pz::kTargetRadius;
            if (t.kind == pz::TargetKind::Float) linkotahti::drawRing(b, t.pos, radius + 6.0f, 3.0f, c);
            linkotahti::drawRing(b, t.pos, radius + (t.active ? 3.0f * std::sin(m_time * 6.0f) : 0.0f), 3.0f, c);
            linkotahti::drawGlenz(b, t.pos, radius * 0.7f, t.kind == pz::TargetKind::Valve ? 0.6f : 1.0f,
                                  t.active ? m_time * 2.0f : m_time * 0.4f, c, t.active ? kWhite : c);
            // A float that is still down: arrows say "lift me".
            if (t.kind == pz::TargetKind::Float && !t.armed && !t.active) {
                for (int i = 0; i < 3; ++i) {
                    const float rise = std::fmod(m_time * 0.8f + static_cast<float>(i) / 3.0f, 1.0f);
                    const Vector2 tip = t.pos + Vector2(0.0f, -radius - 16.0f - 60.0f * rise);
                    const te::Color arrow = fade(kCyan, 1.0f - rise);
                    b.drawLine(tip + Vector2(-14.0f, 11.0f), tip, 4.0f, arrow);
                    b.drawLine(tip + Vector2(14.0f, 11.0f), tip, 4.0f, arrow);
                }
            }
        }

        if (p.rope.size() > 1 && p.flying) b.drawPolyline(p.rope, 2.5f, fade(kShipColor, 0.85f));
        for (std::size_t i = 1; p.litTime > 0.0f && i < m_trail.size(); ++i) {
            const float k = static_cast<float>(i) / m_trail.size();
            b.drawLine(v2(m_trail[i - 1]), v2(m_trail[i]), 3.0f + 12.0f * k, fade(kGold, 0.4f * k));
        }
        const bool lit = !p.flying || p.litTime > 0.0f;
        const bool gooBall = p.flying ? p.gooFlying : m_aim.goo && p.gooLeft > 0;
        if (gooBall) {
            drawGoo(p.star.position);
        } else {
            linkotahti::drawGlenz(b, p.star.position, pz::kStarRadius + 4.0f, 1.9f, m_time, lit ? kGold : kDim,
                                  lit ? kPink : kDim);
        }
        // The ship sits under the waiting star, so it is drawn on top and larger.
        drawShip(vec(p.ship), m_aim.angle, p.flying ? 17.0f : 28.0f, p.flying ? kShipColor : kWhite);

        // Where this throw would go, and what it would light.
        const auto& path = m_preview.path;
        for (std::size_t i = 4; i < path.size(); i += 4) {
            const float k = 1.0f - static_cast<float>(i) / (pz::kPreviewTime * 60.0f);
            b.fillCircle(path[i], 2.0f + 2.0f * k, fade(kGold, 0.25f + 0.65f * k), 8);
        }
        for (int i : m_preview.lights) {
            const Vector2 at = p.targets[static_cast<std::size_t>(i)].pos;
            linkotahti::drawRing(b, at, pz::kTargetRadius + 9.0f + 2.0f * std::sin(m_time * 9.0f), 4.0f, kGold);
        }
        // Where the goo would take hold, and which balls would burst.
        if (m_preview.sticks && !path.empty())
            linkotahti::drawRing(b, path.back(), pz::kGooRadius, 3.0f, kGoo);
        for (int i : m_preview.pops) {
            const Vector2 at = p.bubbles[static_cast<std::size_t>(i)].pos;
            linkotahti::drawRing(b, at, pz::kBubbleRadius + 3.0f, 2.5f, kGold);
        }
    }

    void drawPuzzleText() {
        const auto& p = m_puzzle;
        const float cx = linkotahti::kWidth / 2;
        text(m_font, "Level " + std::to_string(p.level + 1) + ": " + pz::Puzzle::name(p.level), {170, 30}, 1.0f, kWhite);
        text(m_font, "Throws " + std::to_string(p.throws) + " / par " + std::to_string(pz::Puzzle::par(p.level)),
             {cx, 30}, 1.0f, kGold);
        text(m_font, pz::Puzzle::hint(p.level), {cx, 64}, 0.62f, kDim);
        if (p.gooLeft > 0 || !p.goo.empty()) {
            text(m_font, "Goo balls " + std::to_string(p.gooLeft) + (m_aim.goo ? "   [GOO]" : "   [STAR]") +
                             "   Switch: G / right click / Goo button",
                 {cx, 670}, 0.75f, m_aim.goo ? kGoo : kGold);
        }
        for (const auto& t : p.targets)
            if (t.order > 0 && !t.active) text(m_font, std::to_string(t.order), {t.pos.x - 58, t.pos.y}, 1.0f, kWhite);
        for (const auto& t : p.targets) {
            if (t.kind == pz::TargetKind::Goo && !t.active)
                text(m_font, "GOO SWITCH", {t.pos.x + 118, t.pos.y}, 0.8f, kGoo);
            if (t.kind == pz::TargetKind::Float && !t.active)
                text(m_font, t.armed ? "HIT FLOAT" : "RAISE WITH WATER", {t.pos.x - 185, t.pos.y - 20}, 0.75f, kCyan);
        }
        // The last level has its float where the help line would be.
        if (p.level + 1 < pz::kLevelCount) text(m_font, te::Input::hasTouchInput() ? "Drag to aim, release to throw or recall" : "Aim: mouse/arrows (Shift fine)   Throw/recall: click/Space/A   R restart   1-5 level   Esc menu",
             {cx, 700}, 0.65f, kDim);
        if (p.solved()) {
            const int extra = p.throws - pz::Puzzle::par(p.level);
            const char* verdict = extra <= 0 ? "Three stars!" : extra <= 2 ? "Two stars" : "One star";
            text(m_bigFont, "Solved", {cx, 300}, 1.0f, kWhite);
            text(m_font, verdict, {cx, 370}, 1.3f, kGold);
            text(m_font, p.level + 1 < pz::kLevelCount ? "Next level: click / tap / Enter / A"
                                                        : "All levels cleared! Restart: click / tap / Enter / A",
                 {cx, 420}, 0.9f, kShipColor);
        }
    }

    linkotahti::World m_world;
    Screen m_screen = Screen::Title;
    bool m_autoplay = false;
    linkotahti::TouchControls m_touchControls;
    linkotahti::TouchActions m_touch;
    bool m_ok = false;
    bool m_music = true;
    bool m_newBest = false;
    int m_best = 0;
    std::filesystem::path m_scorePath;

    std::unique_ptr<te::ContentManager> m_content;
    std::unique_ptr<te::SpriteBatch> m_batch;
    std::shared_ptr<te::Texture> m_dot, m_glow;
    std::unique_ptr<te::VectorBatch> m_vectors;
    std::unique_ptr<te::PostProcessBloom> m_bloom;
    std::shared_ptr<te::RenderTarget> m_waterField;
    std::shared_ptr<te::FullscreenPass> m_waterPass;
    te::Camera2D m_camera;
    std::vector<Halo> m_halos;
    std::map<int, te::SoftBody2D> m_jellies; // one for each arcade enemy, by id
    pz::Puzzle m_puzzle;
    pz::Throw m_aim{-0.8f, 0.6f};
    pz::Preview m_preview;
    std::vector<pz::Throw> m_demo;
    std::size_t m_demoStep = 0;
    Vec m_lastMouse;
    int m_menu = 0;
    int m_autoPuzzle = -1;
    float m_puzzleClock = 0.0f, m_solvedTime = 0.0f, m_wait = 0.0f;
    float m_width = 1280.0f, m_height = 720.0f;
    std::shared_ptr<te::SpriteFont> m_font, m_bigFont;
    te::AudioSystem m_audio;
    std::shared_ptr<te::Sound> m_kill, m_clank, m_hurt, m_fling, m_dash, m_waveSound, m_overSound, m_boing;

    std::mt19937 m_rng{42};
    std::vector<Particle> m_stars, m_particles;
    std::vector<Popup> m_popups;
    std::vector<Vec> m_trail;
    float m_scale = 1.0f, m_time = 0.0f, m_flash = 0.0f, m_banner = 0.0f,
          m_freeze = 0.0f, m_overTime = 0.0f;
};

} // namespace

int main(int argc, char** argv) {
    // --autoplay: the arcade game plays itself (for smoke tests and screenshots).
    // --autoplay-puzzle [level]: plays the known solutions, starting from a level.
    const bool autoplay = argc > 1 && std::strcmp(argv[1], "--autoplay") == 0;
    int puzzle = -1;
    if (argc > 1 && std::strcmp(argv[1], "--autoplay-puzzle") == 0)
        puzzle = argc > 2 ? std::clamp(std::atoi(argv[2]) - 1, 0, pz::kLevelCount - 1) : 0;
    LinkoGame game(autoplay || puzzle >= 0, puzzle);
    const int result = game.run();
#ifdef __EMSCRIPTEN__
    if (result != 0) {
        EM_ASM({ if (Module['reportStartupError']) Module['reportStartupError'](); });
    }
#endif
    return result;
}
