#include "thengine/Input.h"
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_scancode.h>

namespace thengine {

static float s_mouseWheelDelta = 0.0f;

bool Input::isKeyPressed(Key key) noexcept {
    SDL_Scancode scancode = SDL_SCANCODE_UNKNOWN;

    switch (key) {
        case Key::Escape: scancode = SDL_SCANCODE_ESCAPE; break;
        case Key::W:      scancode = SDL_SCANCODE_W; break;
        case Key::A:      scancode = SDL_SCANCODE_A; break;
        case Key::S:      scancode = SDL_SCANCODE_S; break;
        case Key::D:      scancode = SDL_SCANCODE_D; break;
        case Key::Space:  scancode = SDL_SCANCODE_SPACE; break;
        case Key::Up:     scancode = SDL_SCANCODE_UP; break;
        case Key::Down:   scancode = SDL_SCANCODE_DOWN; break;
        case Key::Left:   scancode = SDL_SCANCODE_LEFT; break;
        case Key::Right:  scancode = SDL_SCANCODE_RIGHT; break;
        case Key::Q:      scancode = SDL_SCANCODE_Q; break;
        case Key::E:      scancode = SDL_SCANCODE_E; break;
        case Key::G:      scancode = SDL_SCANCODE_G; break;
        case Key::Plus: {
            const bool* state = SDL_GetKeyboardState(nullptr);
            return state[SDL_SCANCODE_EQUALS] || state[SDL_SCANCODE_KP_PLUS] || state[SDL_SCANCODE_I];
        }
        case Key::Minus: {
            const bool* state = SDL_GetKeyboardState(nullptr);
            return state[SDL_SCANCODE_MINUS] || state[SDL_SCANCODE_KP_MINUS] || state[SDL_SCANCODE_O];
        }
    }

    if (scancode != SDL_SCANCODE_UNKNOWN) {
        const bool* state = SDL_GetKeyboardState(nullptr);
        return state[scancode];
    }

    return false;
}

float Input::getMouseWheelDelta() noexcept {
    return s_mouseWheelDelta;
}

void Input::setMouseWheelDelta(float delta) noexcept {
    s_mouseWheelDelta = delta;
}

void Input::clearMouseWheelDelta() noexcept {
    s_mouseWheelDelta = 0.0f;
}

} // namespace thengine
