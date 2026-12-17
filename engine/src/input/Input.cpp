#include "thengine/Input.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

namespace thengine {

Input &Input::handle() noexcept {
    static Input instance;
    return instance;
}

namespace {

constexpr int kKeyCount = static_cast<int>(Key::Count);
constexpr int kMouseButtonCount = static_cast<int>(MouseButton::Count);
constexpr int kGamepadButtonCount = static_cast<int>(GamepadButton::Count);
constexpr int kGamepadAxisCount = static_cast<int>(GamepadAxis::Count);
constexpr float kAxisDeadzone = 0.15f;
constexpr float kAxisMax = 32767.0f;

bool s_keysPrev[kKeyCount]{};
bool s_keysCurr[kKeyCount]{};

bool s_mousePrev[kMouseButtonCount]{};
bool s_mouseCurr[kMouseButtonCount]{};
float s_mouseWheelDelta = 0.0f;
float s_mouseX = 0.0f;
float s_mouseY = 0.0f;
float s_mousePixelScaleX = 1.0f;
float s_mousePixelScaleY = 1.0f;
float s_mouseDeltaX = 0.0f;
float s_mouseDeltaY = 0.0f;
std::string s_textInputThisFrame;

struct GamepadSlot {
    SDL_Gamepad* pad = nullptr;
    SDL_JoystickID id = 0;
    bool connected = false;
    bool buttonsPrev[kGamepadButtonCount]{};
    bool buttonsCurr[kGamepadButtonCount]{};
    float axes[kGamepadAxisCount]{};
};

GamepadSlot s_pads[Input::MaxGamepads]{};

bool isValidKey(Key key) noexcept {
    const int i = static_cast<int>(key);
    return i >= 0 && i < kKeyCount;
}

bool isValidMouseButton(MouseButton button) noexcept {
    const int i = static_cast<int>(button);
    return i >= 0 && i < kMouseButtonCount;
}

bool isValidGamepadButton(GamepadButton button) noexcept {
    const int i = static_cast<int>(button);
    return i >= 0 && i < kGamepadButtonCount;
}

bool isValidGamepadAxis(GamepadAxis axis) noexcept {
    const int i = static_cast<int>(axis);
    return i >= 0 && i < kGamepadAxisCount;
}

bool isValidPadIndex(int index) noexcept {
    return index >= 0 && index < Input::MaxGamepads;
}

SDL_Scancode toScancode(Key key) noexcept {
    switch (key) {
        case Key::A: return SDL_SCANCODE_A;
        case Key::B: return SDL_SCANCODE_B;
        case Key::C: return SDL_SCANCODE_C;
        case Key::D: return SDL_SCANCODE_D;
        case Key::E: return SDL_SCANCODE_E;
        case Key::F: return SDL_SCANCODE_F;
        case Key::G: return SDL_SCANCODE_G;
        case Key::H: return SDL_SCANCODE_H;
        case Key::I: return SDL_SCANCODE_I;
        case Key::J: return SDL_SCANCODE_J;
        case Key::K: return SDL_SCANCODE_K;
        case Key::L: return SDL_SCANCODE_L;
        case Key::M: return SDL_SCANCODE_M;
        case Key::N: return SDL_SCANCODE_N;
        case Key::O: return SDL_SCANCODE_O;
        case Key::P: return SDL_SCANCODE_P;
        case Key::Q: return SDL_SCANCODE_Q;
        case Key::R: return SDL_SCANCODE_R;
        case Key::S: return SDL_SCANCODE_S;
        case Key::T: return SDL_SCANCODE_T;
        case Key::U: return SDL_SCANCODE_U;
        case Key::V: return SDL_SCANCODE_V;
        case Key::W: return SDL_SCANCODE_W;
        case Key::X: return SDL_SCANCODE_X;
        case Key::Y: return SDL_SCANCODE_Y;
        case Key::Z: return SDL_SCANCODE_Z;

        case Key::Digit0: return SDL_SCANCODE_0;
        case Key::Digit1: return SDL_SCANCODE_1;
        case Key::Digit2: return SDL_SCANCODE_2;
        case Key::Digit3: return SDL_SCANCODE_3;
        case Key::Digit4: return SDL_SCANCODE_4;
        case Key::Digit5: return SDL_SCANCODE_5;
        case Key::Digit6: return SDL_SCANCODE_6;
        case Key::Digit7: return SDL_SCANCODE_7;
        case Key::Digit8: return SDL_SCANCODE_8;
        case Key::Digit9: return SDL_SCANCODE_9;

        case Key::F1: return SDL_SCANCODE_F1;
        case Key::F2: return SDL_SCANCODE_F2;
        case Key::F3: return SDL_SCANCODE_F3;
        case Key::F4: return SDL_SCANCODE_F4;
        case Key::F5: return SDL_SCANCODE_F5;
        case Key::F6: return SDL_SCANCODE_F6;
        case Key::F7: return SDL_SCANCODE_F7;
        case Key::F8: return SDL_SCANCODE_F8;
        case Key::F9: return SDL_SCANCODE_F9;
        case Key::F10: return SDL_SCANCODE_F10;
        case Key::F11: return SDL_SCANCODE_F11;
        case Key::F12: return SDL_SCANCODE_F12;

        case Key::Escape: return SDL_SCANCODE_ESCAPE;
        case Key::Space: return SDL_SCANCODE_SPACE;
        case Key::Tab: return SDL_SCANCODE_TAB;
        case Key::Enter: return SDL_SCANCODE_RETURN;
        case Key::Backspace: return SDL_SCANCODE_BACKSPACE;
        case Key::Insert: return SDL_SCANCODE_INSERT;
        case Key::Delete: return SDL_SCANCODE_DELETE;
        case Key::Home: return SDL_SCANCODE_HOME;
        case Key::End: return SDL_SCANCODE_END;
        case Key::PageUp: return SDL_SCANCODE_PAGEUP;
        case Key::PageDown: return SDL_SCANCODE_PAGEDOWN;
        case Key::CapsLock: return SDL_SCANCODE_CAPSLOCK;
        case Key::Up: return SDL_SCANCODE_UP;
        case Key::Down: return SDL_SCANCODE_DOWN;
        case Key::Left: return SDL_SCANCODE_LEFT;
        case Key::Right: return SDL_SCANCODE_RIGHT;

        case Key::LeftShift: return SDL_SCANCODE_LSHIFT;
        case Key::RightShift: return SDL_SCANCODE_RSHIFT;
        case Key::LeftCtrl: return SDL_SCANCODE_LCTRL;
        case Key::RightCtrl: return SDL_SCANCODE_RCTRL;
        case Key::LeftAlt: return SDL_SCANCODE_LALT;
        case Key::RightAlt: return SDL_SCANCODE_RALT;

        case Key::PrintScreen: return SDL_SCANCODE_PRINTSCREEN;
        case Key::SysReq: return SDL_SCANCODE_SYSREQ;

        case Key::Minus: return SDL_SCANCODE_MINUS;
        case Key::Equals: return SDL_SCANCODE_EQUALS;
        case Key::Comma: return SDL_SCANCODE_COMMA;
        case Key::Period: return SDL_SCANCODE_PERIOD;
        case Key::Slash: return SDL_SCANCODE_SLASH;
        case Key::Semicolon: return SDL_SCANCODE_SEMICOLON;
        case Key::Apostrophe: return SDL_SCANCODE_APOSTROPHE;
        case Key::Grave: return SDL_SCANCODE_GRAVE;
        case Key::LeftBracket: return SDL_SCANCODE_LEFTBRACKET;
        case Key::RightBracket: return SDL_SCANCODE_RIGHTBRACKET;
        case Key::Backslash: return SDL_SCANCODE_BACKSLASH;

        case Key::Kp0: return SDL_SCANCODE_KP_0;
        case Key::Kp1: return SDL_SCANCODE_KP_1;
        case Key::Kp2: return SDL_SCANCODE_KP_2;
        case Key::Kp3: return SDL_SCANCODE_KP_3;
        case Key::Kp4: return SDL_SCANCODE_KP_4;
        case Key::Kp5: return SDL_SCANCODE_KP_5;
        case Key::Kp6: return SDL_SCANCODE_KP_6;
        case Key::Kp7: return SDL_SCANCODE_KP_7;
        case Key::Kp8: return SDL_SCANCODE_KP_8;
        case Key::Kp9: return SDL_SCANCODE_KP_9;
        case Key::KpPlus: return SDL_SCANCODE_KP_PLUS;
        case Key::KpMinus: return SDL_SCANCODE_KP_MINUS;
        case Key::KpMultiply: return SDL_SCANCODE_KP_MULTIPLY;
        case Key::KpDivide: return SDL_SCANCODE_KP_DIVIDE;
        case Key::KpEnter: return SDL_SCANCODE_KP_ENTER;
        case Key::KpPeriod: return SDL_SCANCODE_KP_PERIOD;

        case Key::Plus:
        case Key::Count:
            break;
    }
    return SDL_SCANCODE_UNKNOWN;
}

SDL_GamepadButton toSdlGamepadButton(GamepadButton button) noexcept {
    switch (button) {
        case GamepadButton::A: return SDL_GAMEPAD_BUTTON_SOUTH;
        case GamepadButton::B: return SDL_GAMEPAD_BUTTON_EAST;
        case GamepadButton::X: return SDL_GAMEPAD_BUTTON_WEST;
        case GamepadButton::Y: return SDL_GAMEPAD_BUTTON_NORTH;
        case GamepadButton::Back: return SDL_GAMEPAD_BUTTON_BACK;
        case GamepadButton::Guide: return SDL_GAMEPAD_BUTTON_GUIDE;
        case GamepadButton::Start: return SDL_GAMEPAD_BUTTON_START;
        case GamepadButton::LeftStick: return SDL_GAMEPAD_BUTTON_LEFT_STICK;
        case GamepadButton::RightStick: return SDL_GAMEPAD_BUTTON_RIGHT_STICK;
        case GamepadButton::LeftShoulder: return SDL_GAMEPAD_BUTTON_LEFT_SHOULDER;
        case GamepadButton::RightShoulder: return SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER;
        case GamepadButton::DpadUp: return SDL_GAMEPAD_BUTTON_DPAD_UP;
        case GamepadButton::DpadDown: return SDL_GAMEPAD_BUTTON_DPAD_DOWN;
        case GamepadButton::DpadLeft: return SDL_GAMEPAD_BUTTON_DPAD_LEFT;
        case GamepadButton::DpadRight: return SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
        case GamepadButton::Count: break;
    }
    return SDL_GAMEPAD_BUTTON_INVALID;
}

SDL_GamepadAxis toSdlGamepadAxis(GamepadAxis axis) noexcept {
    switch (axis) {
        case GamepadAxis::LeftX: return SDL_GAMEPAD_AXIS_LEFTX;
        case GamepadAxis::LeftY: return SDL_GAMEPAD_AXIS_LEFTY;
        case GamepadAxis::RightX: return SDL_GAMEPAD_AXIS_RIGHTX;
        case GamepadAxis::RightY: return SDL_GAMEPAD_AXIS_RIGHTY;
        case GamepadAxis::LeftTrigger: return SDL_GAMEPAD_AXIS_LEFT_TRIGGER;
        case GamepadAxis::RightTrigger: return SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
        case GamepadAxis::Count: break;
    }
    return SDL_GAMEPAD_AXIS_INVALID;
}

float normalizeAxis(Sint16 raw, bool trigger) noexcept {
    if (trigger) {
        const float v = static_cast<float>(raw) / kAxisMax;
        return std::clamp(v, 0.0f, 1.0f);
    }
    float v = static_cast<float>(raw) / kAxisMax;
    v = std::clamp(v, -1.0f, 1.0f);
    if (std::fabs(v) < kAxisDeadzone) {
        return 0.0f;
    }
    // Rescale so values just outside the deadzone map toward full range.
    const float sign = v < 0.0f ? -1.0f : 1.0f;
    return sign * (std::fabs(v) - kAxisDeadzone) / (1.0f - kAxisDeadzone);
}

void closePad(GamepadSlot& slot) noexcept {
    if (slot.pad) {
        SDL_CloseGamepad(slot.pad);
        slot.pad = nullptr;
    }
    slot.id = 0;
    slot.connected = false;
    std::memset(slot.buttonsPrev, 0, sizeof(slot.buttonsPrev));
    std::memset(slot.buttonsCurr, 0, sizeof(slot.buttonsCurr));
    std::memset(slot.axes, 0, sizeof(slot.axes));
}

void updateKeyboard() noexcept {
    std::memcpy(s_keysPrev, s_keysCurr, sizeof(s_keysPrev));
    std::memset(s_keysCurr, 0, sizeof(s_keysCurr));

    const bool* state = SDL_GetKeyboardState(nullptr);
    if (!state) {
        return;
    }

    for (int i = 0; i < kKeyCount; ++i) {
        const Key key = static_cast<Key>(i);
        if (key == Key::Plus) {
            s_keysCurr[i] = state[SDL_SCANCODE_EQUALS] || state[SDL_SCANCODE_KP_PLUS];
            continue;
        }
        if (key == Key::Minus) {
            // Compat: Minus reports main-row or keypad minus.
            s_keysCurr[i] = state[SDL_SCANCODE_MINUS] || state[SDL_SCANCODE_KP_MINUS];
            continue;
        }
        const SDL_Scancode sc = toScancode(key);
        if (sc != SDL_SCANCODE_UNKNOWN) {
            s_keysCurr[i] = state[sc];
        }
    }
}

void updateMouse() noexcept {
    std::memcpy(s_mousePrev, s_mouseCurr, sizeof(s_mousePrev));

    float rawX = 0.0f;
    float rawY = 0.0f;
    const SDL_MouseButtonFlags flags = SDL_GetMouseState(&rawX, &rawY);
    s_mouseX = rawX * s_mousePixelScaleX;
    s_mouseY = rawY * s_mousePixelScaleY;
    s_mouseCurr[static_cast<int>(MouseButton::Left)] = (flags & SDL_BUTTON_LMASK) != 0;
    s_mouseCurr[static_cast<int>(MouseButton::Middle)] = (flags & SDL_BUTTON_MMASK) != 0;
    s_mouseCurr[static_cast<int>(MouseButton::Right)] = (flags & SDL_BUTTON_RMASK) != 0;
    s_mouseCurr[static_cast<int>(MouseButton::X1)] = (flags & SDL_BUTTON_X1MASK) != 0;
    s_mouseCurr[static_cast<int>(MouseButton::X2)] = (flags & SDL_BUTTON_X2MASK) != 0;
}

void updateGamepads() noexcept {
    for (auto& slot : s_pads) {
        std::memcpy(slot.buttonsPrev, slot.buttonsCurr, sizeof(slot.buttonsPrev));
    }

    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    if (!ids) {
        for (auto& slot : s_pads) {
            closePad(slot);
        }
        return;
    }

    const int n = std::min(count, Input::MaxGamepads);

    // Close pads that are no longer present or moved slots.
    for (int i = 0; i < Input::MaxGamepads; ++i) {
        if (!s_pads[i].connected) {
            continue;
        }
        bool stillPresent = false;
        if (i < n && ids[i] == s_pads[i].id) {
            stillPresent = true;
        }
        if (!stillPresent || !SDL_GamepadConnected(s_pads[i].pad)) {
            closePad(s_pads[i]);
        }
    }

    for (int i = 0; i < n; ++i) {
        GamepadSlot& slot = s_pads[i];
        if (!slot.connected || slot.id != ids[i]) {
            closePad(slot);
            slot.pad = SDL_OpenGamepad(ids[i]);
            if (!slot.pad) {
                continue;
            }
            slot.id = ids[i];
            slot.connected = true;
        }

        for (int b = 0; b < kGamepadButtonCount; ++b) {
            const SDL_GamepadButton sdlBtn = toSdlGamepadButton(static_cast<GamepadButton>(b));
            slot.buttonsCurr[b] = SDL_GetGamepadButton(slot.pad, sdlBtn);
        }
        for (int a = 0; a < kGamepadAxisCount; ++a) {
            const GamepadAxis axis = static_cast<GamepadAxis>(a);
            const SDL_GamepadAxis sdlAxis = toSdlGamepadAxis(axis);
            const Sint16 raw = SDL_GetGamepadAxis(slot.pad, sdlAxis);
            const bool trigger = (axis == GamepadAxis::LeftTrigger || axis == GamepadAxis::RightTrigger);
            slot.axes[a] = normalizeAxis(raw, trigger);
        }
    }

    for (int i = n; i < Input::MaxGamepads; ++i) {
        closePad(s_pads[i]);
    }

    SDL_free(ids);
}

} // namespace

void Input::beginFrame() noexcept {
    clearMouseWheelDelta();
    clearMouseDelta();
    clearTextInput();
    updateKeyboard();
    updateMouse();
    updateGamepads();
}

void Input::appendTextInput(std::string_view utf8) noexcept {
    s_textInputThisFrame.append(utf8);
}

const std::string &Input::textInputThisFrame() noexcept {
    return s_textInputThisFrame;
}

void Input::clearTextInput() noexcept {
    s_textInputThisFrame.clear();
}

bool Input::isKeyPressed(Key key) noexcept {
    if (!isValidKey(key)) {
        return false;
    }
    return s_keysCurr[static_cast<int>(key)];
}

bool Input::isKeyJustPressed(Key key) noexcept {
    if (!isValidKey(key)) {
        return false;
    }
    const int i = static_cast<int>(key);
    return s_keysCurr[i] && !s_keysPrev[i];
}

bool Input::isKeyJustReleased(Key key) noexcept {
    if (!isValidKey(key)) {
        return false;
    }
    const int i = static_cast<int>(key);
    return !s_keysCurr[i] && s_keysPrev[i];
}

bool Input::isMouseButtonPressed(MouseButton button) noexcept {
    if (!isValidMouseButton(button)) {
        return false;
    }
    return s_mouseCurr[static_cast<int>(button)];
}

bool Input::isMouseButtonJustPressed(MouseButton button) noexcept {
    if (!isValidMouseButton(button)) {
        return false;
    }
    const int i = static_cast<int>(button);
    return s_mouseCurr[i] && !s_mousePrev[i];
}

bool Input::isMouseButtonJustReleased(MouseButton button) noexcept {
    if (!isValidMouseButton(button)) {
        return false;
    }
    const int i = static_cast<int>(button);
    return !s_mouseCurr[i] && s_mousePrev[i];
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

void Input::getMousePosition(float* x, float* y) noexcept {
    if (x) {
        *x = s_mouseX;
    }
    if (y) {
        *y = s_mouseY;
    }
}

void Input::setMousePixelScale(float scaleX, float scaleY) noexcept {
    s_mousePixelScaleX = (std::isfinite(scaleX) && scaleX > 0.01f) ? scaleX : 1.0f;
    s_mousePixelScaleY = (std::isfinite(scaleY) && scaleY > 0.01f) ? scaleY : 1.0f;
}

void Input::getMouseDelta(float* dx, float* dy) noexcept {
    if (dx) {
        *dx = s_mouseDeltaX;
    }
    if (dy) {
        *dy = s_mouseDeltaY;
    }
}

void Input::accumulateMouseDelta(float dx, float dy) noexcept {
    s_mouseDeltaX += dx;
    s_mouseDeltaY += dy;
}

void Input::clearMouseDelta() noexcept {
    s_mouseDeltaX = 0.0f;
    s_mouseDeltaY = 0.0f;
}

std::string_view Input::keyName(Key key) noexcept {
    switch (key) {
    case Key::A: return "A"; case Key::B: return "B"; case Key::C: return "C";
    case Key::D: return "D"; case Key::E: return "E"; case Key::F: return "F";
    case Key::G: return "G"; case Key::H: return "H"; case Key::I: return "I";
    case Key::J: return "J"; case Key::K: return "K"; case Key::L: return "L";
    case Key::M: return "M"; case Key::N: return "N"; case Key::O: return "O";
    case Key::P: return "P"; case Key::Q: return "Q"; case Key::R: return "R";
    case Key::S: return "S"; case Key::T: return "T"; case Key::U: return "U";
    case Key::V: return "V"; case Key::W: return "W"; case Key::X: return "X";
    case Key::Y: return "Y"; case Key::Z: return "Z";
    case Key::Digit0: return "0"; case Key::Digit1: return "1"; case Key::Digit2: return "2";
    case Key::Digit3: return "3"; case Key::Digit4: return "4"; case Key::Digit5: return "5";
    case Key::Digit6: return "6"; case Key::Digit7: return "7"; case Key::Digit8: return "8";
    case Key::Digit9: return "9";
    case Key::Space: return "SPACE";
    case Key::Tab: return "TAB";
    case Key::Enter: return "ENTER";
    case Key::Backspace: return "BKSP";
    case Key::Escape: return "ESC";
    case Key::Up: return "UP";
    case Key::Down: return "DOWN";
    case Key::Left: return "LEFT";
    case Key::Right: return "RIGHT";
    case Key::LeftShift: return "LSHIFT";
    case Key::RightShift: return "RSHIFT";
    case Key::LeftCtrl: return "LCTRL";
    case Key::RightCtrl: return "RCTRL";
    case Key::LeftAlt: return "LALT";
    case Key::RightAlt: return "RALT";
    case Key::Minus: return "-";
    case Key::Equals: return "=";
    case Key::Comma: return ",";
    case Key::Period: return ".";
    case Key::Slash: return "/";
    case Key::Semicolon: return ";";
    case Key::LeftBracket: return "[";
    case Key::RightBracket: return "]";
    default: return "KEY";
    }
}

bool Input::isGamepadConnected(int index) noexcept {
    if (!isValidPadIndex(index)) {
        return false;
    }
    return s_pads[index].connected;
}

bool Input::isGamepadButtonPressed(GamepadButton button, int index) noexcept {
    if (!isValidPadIndex(index) || !isValidGamepadButton(button) || !s_pads[index].connected) {
        return false;
    }
    return s_pads[index].buttonsCurr[static_cast<int>(button)];
}

bool Input::isGamepadButtonJustPressed(GamepadButton button, int index) noexcept {
    if (!isValidPadIndex(index) || !isValidGamepadButton(button) || !s_pads[index].connected) {
        return false;
    }
    const int i = static_cast<int>(button);
    return s_pads[index].buttonsCurr[i] && !s_pads[index].buttonsPrev[i];
}

bool Input::isGamepadButtonJustReleased(GamepadButton button, int index) noexcept {
    if (!isValidPadIndex(index) || !isValidGamepadButton(button) || !s_pads[index].connected) {
        return false;
    }
    const int i = static_cast<int>(button);
    return !s_pads[index].buttonsCurr[i] && s_pads[index].buttonsPrev[i];
}

float Input::getGamepadAxis(GamepadAxis axis, int index) noexcept {
    if (!isValidPadIndex(index) || !isValidGamepadAxis(axis) || !s_pads[index].connected) {
        return 0.0f;
    }
    return s_pads[index].axes[static_cast<int>(axis)];
}

} // namespace thengine
