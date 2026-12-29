// Linkotähti: swing the orb on its rope through the enemies.
#include "World.h"

#include "thengine/AudioSystem.h"
#include "thengine/ContentManager.h"
#include "thengine/Game.h"
#include "thengine/Input.h"
#include "thengine/Renderer.h"
#include "thengine/Sound.h"
#include "thengine/graphics/SpriteBatch.h"
#include "thengine/graphics/SpriteFont.h"
#include "thengine/graphics/Texture.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace te = thengine;
using linkotahti::Vec;
using linkotahti::Kind;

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

class LinkoGame : public te::Game {
public:
    explicit LinkoGame(bool autoplay) : Game("Linkotähti", 1280, 720), m_autoplay(autoplay) {}

protected:
    enum class Screen { Title, Playing, Paused, Over };

    void onLoadContent() override {
        te::Renderer& r = getRenderer();
        m_content = std::make_unique<te::ContentManager>(r);
        m_batch = std::make_unique<te::SpriteBatch>(r);
        const auto image = [&](const char* name) {
            return m_content->load<te::Texture>(std::string("assets/images/") + name);
        };
        m_ship = image("ship.png");
        m_orb = image("orb.png");
        m_dot = image("dot.png");
        m_ring = image("ring.png");
        m_glow = image("glow.png");
        m_drifter = image("drifter.png");
        m_dasher = image("dasher.png");
        m_shell = image("shell.png");
        m_font = m_content->loadFont("assets/fonts/DejaVuSansMono.ttf", 24.0f);
        m_bigFont = m_content->loadFont("assets/fonts/DejaVuSansMono.ttf", 72.0f, 1024, 1024);
        m_ok = m_ship && m_orb && m_dot && m_ring && m_glow && m_drifter && m_dasher && m_shell &&
               m_font && m_bigFont;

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
        if (m_autoplay) start();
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

        const bool confirm = Input::isKeyJustPressed(Key::Enter) || Input::isKeyJustPressed(Key::Space) ||
                             Input::isMouseButtonJustPressed(te::MouseButton::Left) ||
                             Input::isGamepadButtonJustPressed(GamepadButton::A);
        const bool pause = Input::isKeyJustPressed(Key::Escape) || Input::isKeyJustPressed(Key::P) ||
                           Input::isGamepadButtonJustPressed(GamepadButton::Start);
        const bool quit = Input::isKeyJustPressed(Key::Q) ||
                          Input::isGamepadButtonJustPressed(GamepadButton::Back);
        if (Input::isKeyJustPressed(Key::F11) || Input::isGamepadButtonJustPressed(GamepadButton::Y))
            setFullscreen(!isFullscreen());
        if (Input::isKeyJustPressed(Key::M) || Input::isGamepadButtonJustPressed(GamepadButton::X)) {
            m_music = !m_music;
            if (m_music) m_audio.playMusicStream("assets/audio/music.wav", true, 0.4f);
            else m_audio.stopMusic();
        }

        switch (m_screen) {
        case Screen::Title:
            if (quit || Input::isKeyJustPressed(Key::Escape)) return false;
            if (confirm || pause) start();
            break;
        case Screen::Paused:
            if (quit) m_screen = Screen::Title;
            else if (pause || confirm) m_screen = Screen::Playing;
            break;
        case Screen::Over:
            m_overTime += dt;
            updateEffects(dt);
            if (quit || pause) m_screen = Screen::Title;
            else if (m_overTime > 0.8f && (confirm || m_autoplay)) start();
            break;
        case Screen::Playing:
            if (pause || (!hasWindowFocus() && !m_autoplay)) {
                m_screen = Screen::Paused;
                break;
            }
            play(dt);
            break;
        }
        return true;
    }

    void onRender(float /*dt*/) override {
        te::Renderer& r = getRenderer();
        int w = 0, h = 0;
        r.getActiveTargetPixelSize(w, h);
        if (w <= 0 || h <= 0 || !m_ok) return;
        m_scale = std::min(w / linkotahti::kWidth, h / linkotahti::kHeight);
        m_offset = {(w - linkotahti::kWidth * m_scale) / 2, (h - linkotahti::kHeight * m_scale) / 2};
        Vec shake;
        if (m_shake > 0.0f) {
            std::uniform_real_distribution<float> d(-m_shake, m_shake);
            shake = {d(m_rng), d(m_rng)};
        }
        m_shakeOffset = shake;

        r.clear(8, 10, 22, 255);
        m_batch->begin();
        for (const auto& s : m_stars)
            sprite(m_dot, s.pos, s.size, 0, fade(kDim, 0.25f + 0.2f * std::sin(m_time * 1.3f + s.pos.x)));
        if (m_screen != Screen::Title) {
            // Arena edge
            for (float x = 6; x < linkotahti::kWidth; x += 26) {
                sprite(m_dot, {x, 3}, 10, 0, {60, 90, 170});
                sprite(m_dot, {x, linkotahti::kHeight - 3}, 10, 0, {60, 90, 170});
            }
            for (float y = 6; y < linkotahti::kHeight; y += 26) {
                sprite(m_dot, {3, y}, 10, 0, {60, 90, 170});
                sprite(m_dot, {linkotahti::kWidth - 3, y}, 10, 0, {60, 90, 170});
            }
            drawWorld();
        }
        for (const auto& p : m_particles) sprite(m_dot, p.pos, p.size, 0, fade(p.color, p.life / p.maxLife));
        for (const auto& p : m_popups) text(m_font, p.text, p.pos, 1.0f, fade(kWhite, p.life * 2));
        m_shakeOffset = {};
        drawHud();
        m_batch->end();
    }

    void onReleaseContent() override {
        m_audio.stopMusic();
        m_audio.shutdown();
    }

private:
    void start() {
        m_world.reset(m_autoplay ? 7u : std::random_device{}());
        m_particles.clear();
        m_popups.clear();
        m_trail.clear();
        m_shake = m_flash = m_banner = m_freeze = m_overTime = 0.0f;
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
            float mx = 0, my = 0;
            Input::getMousePosition(&mx, &my);
            const Vec target{(mx - m_offset.x) / m_scale, (my - m_offset.y) / m_scale};
            in.move = (target - m_world.ship) * (1.0f / 90.0f);
        }
        in.reel = Input::isKeyPressed(Key::Space) || key(Key::LeftShift, Key::RightShift) ||
                  Input::isMouseButtonPressed(te::MouseButton::Left) || pad(GamepadButton::A) ||
                  pad(GamepadButton::RightShoulder) ||
                  Input::getGamepadAxis(GamepadAxis::RightTrigger) > 0.3f;
        return in;
    }

    void play(float dt) {
        updateEffects(dt);
        if (m_freeze > 0.0f) { // a short hit stop sells the impact
            m_freeze -= dt;
            return;
        }
        m_world.update(dt, readInput());
        m_trail.push_back(m_world.orb);
        if (m_trail.size() > 14) m_trail.erase(m_trail.begin());

        for (const auto& e : m_world.events) {
            using linkotahti::EventType;
            switch (e.type) {
            case EventType::Kill:
                burst(e.pos, enemyColor(e.kind), 26, 380);
                m_popups.push_back({e.pos, "+" + std::to_string(e.value), 0.9f});
                m_shake = std::max(m_shake, 6.0f);
                m_freeze = 0.045f;
                play(m_kill, 0.7f);
                break;
            case EventType::Clank:
                burst(e.pos, kWhite, 6, 220);
                play(m_clank, 0.4f);
                break;
            case EventType::Hurt:
                burst(e.pos, kShipColor, 40, 450);
                m_shake = 16.0f;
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
        m_shake = std::max(0.0f, m_shake - 40.0f * dt);
        m_flash = std::max(0.0f, m_flash - dt);
        m_banner = std::max(0.0f, m_banner - dt);
    }

    // World coordinates; size is the sprite's width in world units.
    void sprite(const std::shared_ptr<te::Texture>& tex, Vec pos, float size, float angle, te::Color color) {
        const float s = size * m_scale / 128.0f;
        m_batch->draw(tex,
                      {m_offset.x + (pos.x + m_shakeOffset.x) * m_scale,
                       m_offset.y + (pos.y + m_shakeOffset.y) * m_scale},
                      {s, s}, angle, {0.5f, 0.5f}, color);
    }

    // Text centred on pos.
    void text(const std::shared_ptr<te::SpriteFont>& font, const std::string& str, Vec pos, float size,
              te::Color color) {
        const te::Vector2 m = font->measureString(str);
        const float s = size * m_scale;
        // drawString takes the baseline; half a capital's height below the centre.
        m_batch->drawString(font, str,
                            {m_offset.x + pos.x * m_scale - m.x * s / 2,
                             m_offset.y + pos.y * m_scale + font->getSize() * 0.36f * s},
                            color, 0.0f, {0, 0}, {s, s});
    }

    void drawWorld() {
        const auto& w = m_world;
        const bool lethal = w.orbVel.length() > linkotahti::kLethalSpeed;
        const bool heavy = w.orbVel.length() > linkotahti::kShellSpeed;
        const te::Color orbColor = heavy ? te::Color{255, 245, 210} : lethal ? kOrbColor : te::Color{140, 120, 110};

        for (std::size_t i = 0; lethal && i < m_trail.size(); ++i) {
            const float k = static_cast<float>(i) / m_trail.size();
            sprite(m_dot, m_trail[i], 20 + 40 * k, 0, fade(orbColor, 0.35f * k));
        }
        for (int i = 1; i < 10; ++i) { // rope
            const Vec p = w.ship + (w.orb - w.ship) * (i / 10.0f);
            sprite(m_dot, p, 9, 0, w.reeling ? fade(kOrbColor, 0.9f) : fade(kShipColor, 0.55f));
        }

        for (const auto& e : w.enemies) {
            const te::Color c = enemyColor(e.kind);
            if (e.spawnTime > 0.0f) {
                sprite(m_ring, e.pos, 40 + 90 * std::min(e.spawnTime, 1.0f), 0, fade(c, 0.7f));
                continue;
            }
            const Vec aim = w.ship - e.pos;
            const float facing = std::atan2(aim.y, aim.x);
            const float size = e.radius() * 3.0f;
            sprite(m_glow, e.pos, size * 2.0f, 0, fade(c, 0.25f));
            if (e.kind == Kind::Dasher) {
                const bool aiming = e.phase == 1;
                const float angle = e.phase == 2 ? std::atan2(e.vel.y, e.vel.x) : facing;
                sprite(m_dasher, e.pos, size * 1.2f, angle,
                       aiming && std::fmod(m_time, 0.16f) < 0.08f ? kWhite : c);
                if (aiming) sprite(m_ring, e.pos, 30 + 100 * e.stateTime, 0, c);
            } else if (e.kind == Kind::Shell) {
                sprite(m_shell, e.pos, size, m_time * 0.7f, e.hp > 1 ? c : fade(c, 0.65f));
            } else {
                sprite(m_drifter, e.pos, size * 1.1f, m_time * 2.0f + e.pos.x * 0.01f, c);
            }
        }

        sprite(m_glow, w.orb, lethal ? 150.0f : 80.0f, 0, fade(orbColor, lethal ? 0.5f : 0.25f));
        sprite(m_orb, w.orb, 68, 0, orbColor);

        if (!w.over && (w.safeTime <= 0.0f || std::fmod(m_time, 0.2f) < 0.12f)) {
            const float angle = w.shipVel.length() > 20 ? std::atan2(w.shipVel.y, w.shipVel.x) : -kPi / 2;
            sprite(m_glow, w.ship, 90, 0, fade(kShipColor, 0.35f));
            sprite(m_ship, w.ship, 56, angle, kShipColor);
        }
    }

    void drawHud() {
        using linkotahti::kWidth;
        using linkotahti::kHeight;
        const float cx = kWidth / 2, cy = kHeight / 2;
        if (m_screen == Screen::Title) {
            const float a = m_time * 2.4f;
            const Vec hub{cx, 250};
            const Vec ball = hub + Vec{std::cos(a) * 340, std::sin(a) * 70};
            for (int i = 1; i < 16; ++i) sprite(m_dot, hub + (ball - hub) * (i / 16.0f), 9, 0, fade(kShipColor, 0.4f));
            sprite(m_glow, ball, 140, 0, fade(kOrbColor, 0.5f));
            sprite(m_orb, ball, 68, 0, kOrbColor);
            text(m_bigFont, "LINKOTÄHTI", hub, 1.2f, kWhite);
            text(m_font, "Heiluta tähteä köydessä vihollisten läpi. Vain vauhdikas tähti tuhoaa.", {cx, 385}, 0.9f, kDim);
            text(m_font, "Liiku    WASD / nuolet / hiiren oikea / vasen tatti", {cx, 440}, 0.9f, kWhite);
            text(m_font, "Kelaa    välilyönti / shift / hiiren vasen / A / RT", {cx, 474}, 0.9f, kWhite);
            text(m_font, "Kelaa lyhyeksi, päästä irti ja tähti sinkoutuu!", {cx, 508}, 0.9f, kOrbColor);
            if (std::fmod(m_time, 1.0f) < 0.7f) text(m_font, "Aloita: Enter / klikkaus / A", {cx, 590}, 1.1f, kShipColor);
            text(m_font, "Q lopeta   M musiikki   F11 koko näyttö   (ohjain: Back, X, Y)", {cx, 660}, 0.75f, kDim);
            if (m_best > 0) text(m_font, "Ennätys " + std::to_string(m_best), {cx, 695}, 0.8f, kOrbColor);
            return;
        }
        text(m_font, "Pisteet " + std::to_string(m_world.score), {120, 30}, 1.0f, kWhite);
        text(m_font, "Aalto " + std::to_string(m_world.wave), {cx, 30}, 1.0f, kDim);
        for (int i = 0; i < m_world.lives; ++i) sprite(m_ship, {kWidth - 40.0f - i * 34, 32}, 34, -kPi / 2, kShipColor);
        if (m_world.combo > 1) text(m_font, "Kombo x" + std::to_string(m_world.combo), {120, 64}, 0.9f, kOrbColor);
        if (m_banner > 0.0f && m_screen == Screen::Playing) {
            text(m_bigFont, "Aalto " + std::to_string(m_world.wave), {cx, 170}, 0.7f, fade(kWhite, m_banner));
            const char* hint = m_world.wave == 2 ? "Violetit tähtäävät ja syöksyvät!"
                             : m_world.wave == 4 ? "Vihreät kuoret vaativat kovan iskun, kahdesti!"
                                                 : nullptr;
            if (hint) text(m_font, hint, {cx, 230}, 1.0f, fade(kOrbColor, m_banner));
        }
        if (m_flash > 0.0f) sprite(m_glow, m_world.ship, 1400, 0, fade({255, 60, 80}, m_flash));
        if (m_screen == Screen::Paused) {
            text(m_bigFont, "Tauko", {cx, cy - 40}, 1.0f, kWhite);
            text(m_font, "Jatka: Esc / Enter / Start     Valikkoon: Q / Back", {cx, cy + 40}, 1.0f, kDim);
        }
        if (m_screen == Screen::Over) {
            text(m_bigFont, "Peli ohi", {cx, cy - 90}, 1.0f, kWhite);
            text(m_font, "Pisteet " + std::to_string(m_world.score) + "   Aalto " + std::to_string(m_world.wave),
                 {cx, cy}, 1.2f, kWhite);
            text(m_font, m_newBest ? std::string("Uusi ennätys!") : "Ennätys " + std::to_string(m_best),
                 {cx, cy + 45}, 1.0f, kOrbColor);
            text(m_font, "Uudestaan: Enter / klikkaus / A     Valikkoon: Esc / Start", {cx, kHeight - 120}, 0.9f, kDim);
        }
    }

    linkotahti::World m_world;
    Screen m_screen = Screen::Title;
    bool m_autoplay = false;
    bool m_ok = false;
    bool m_music = true;
    bool m_newBest = false;
    int m_best = 0;
    std::filesystem::path m_scorePath;

    std::unique_ptr<te::ContentManager> m_content;
    std::unique_ptr<te::SpriteBatch> m_batch;
    std::shared_ptr<te::Texture> m_ship, m_orb, m_dot, m_ring, m_glow, m_drifter, m_dasher, m_shell;
    std::shared_ptr<te::SpriteFont> m_font, m_bigFont;
    te::AudioSystem m_audio;
    std::shared_ptr<te::Sound> m_kill, m_clank, m_hurt, m_fling, m_dash, m_waveSound, m_overSound;

    std::mt19937 m_rng{42};
    std::vector<Particle> m_stars, m_particles;
    std::vector<Popup> m_popups;
    std::vector<Vec> m_trail;
    Vec m_offset, m_shakeOffset;
    float m_scale = 1.0f, m_time = 0.0f, m_shake = 0.0f, m_flash = 0.0f, m_banner = 0.0f,
          m_freeze = 0.0f, m_overTime = 0.0f;
};

} // namespace

int main(int argc, char** argv) {
    // --autoplay: the game plays itself (for smoke tests and screenshots).
    LinkoGame game(argc > 1 && std::strcmp(argv[1], "--autoplay") == 0);
    return game.run();
}
