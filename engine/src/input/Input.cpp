#include "thengine/Input.h"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_stdinc.h>

#include <algorithm>
#include <cmath>
#include <array>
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

struct KeyInfo {
    SDL_Scancode scancode;
    std::string_view name;
};

constexpr std::array<KeyInfo, static_cast<size_t>(Key::Count)> kKeyTable = {{
    // Letters
    {SDL_SCANCODE_A, "A"}, {SDL_SCANCODE_B, "B"}, {SDL_SCANCODE_C, "C"},
    {SDL_SCANCODE_D, "D"}, {SDL_SCANCODE_E, "E"}, {SDL_SCANCODE_F, "F"},
    {SDL_SCANCODE_G, "G"}, {SDL_SCANCODE_H, "H"}, {SDL_SCANCODE_I, "I"},
    {SDL_SCANCODE_J, "J"}, {SDL_SCANCODE_K, "K"}, {SDL_SCANCODE_L, "L"},
    {SDL_SCANCODE_M, "M"}, {SDL_SCANCODE_N, "N"}, {SDL_SCANCODE_O, "O"},
    {SDL_SCANCODE_P, "P"}, {SDL_SCANCODE_Q, "Q"}, {SDL_SCANCODE_R, "R"},
    {SDL_SCANCODE_S, "S"}, {SDL_SCANCODE_T, "T"}, {SDL_SCANCODE_U, "U"},
    {SDL_SCANCODE_V, "V"}, {SDL_SCANCODE_W, "W"}, {SDL_SCANCODE_X, "X"},
    {SDL_SCANCODE_Y, "Y"}, {SDL_SCANCODE_Z, "Z"},

    // Digits
    {SDL_SCANCODE_0, "0"}, {SDL_SCANCODE_1, "1"}, {SDL_SCANCODE_2, "2"},
    {SDL_SCANCODE_3, "3"}, {SDL_SCANCODE_4, "4"}, {SDL_SCANCODE_5, "5"},
    {SDL_SCANCODE_6, "6"}, {SDL_SCANCODE_7, "7"}, {SDL_SCANCODE_8, "8"},
    {SDL_SCANCODE_9, "9"},

    // Function keys
    {SDL_SCANCODE_F1, "F1"},   {SDL_SCANCODE_F2, "F2"},   {SDL_SCANCODE_F3, "F3"},
    {SDL_SCANCODE_F4, "F4"},   {SDL_SCANCODE_F5, "F5"},   {SDL_SCANCODE_F6, "F6"},
    {SDL_SCANCODE_F7, "F7"},   {SDL_SCANCODE_F8, "F8"},   {SDL_SCANCODE_F9, "F9"},
    {SDL_SCANCODE_F10, "F10"}, {SDL_SCANCODE_F11, "F11"}, {SDL_SCANCODE_F12, "F12"},

    // Navigation / editing
    {SDL_SCANCODE_ESCAPE, "ESC"},
    {SDL_SCANCODE_SPACE, "SPACE"},
    {SDL_SCANCODE_TAB, "TAB"},
    {SDL_SCANCODE_RETURN, "ENTER"},
    {SDL_SCANCODE_BACKSPACE, "BKSP"},
    {SDL_SCANCODE_INSERT, "INS"},
    {SDL_SCANCODE_DELETE, "DEL"},
    {SDL_SCANCODE_HOME, "HOME"},
    {SDL_SCANCODE_END, "END"},
    {SDL_SCANCODE_PAGEUP, "PGUP"},
    {SDL_SCANCODE_PAGEDOWN, "PGDN"},
    {SDL_SCANCODE_CAPSLOCK, "CAPS"},
    {SDL_SCANCODE_UP, "UP"},
    {SDL_SCANCODE_DOWN, "DOWN"},
    {SDL_SCANCODE_LEFT, "LEFT"},
    {SDL_SCANCODE_RIGHT, "RIGHT"},

    // Modifiers
    {SDL_SCANCODE_LSHIFT, "LSHIFT"},
    {SDL_SCANCODE_RSHIFT, "RSHIFT"},
    {SDL_SCANCODE_LCTRL, "LCTRL"},
    {SDL_SCANCODE_RCTRL, "RCTRL"},
    {SDL_SCANCODE_LALT, "LALT"},
    {SDL_SCANCODE_RALT, "RALT"},

    // Capture / system
    {SDL_SCANCODE_PRINTSCREEN, "PRTSC"},
    {SDL_SCANCODE_SYSREQ, "SYSREQ"},

    // Punctuation / symbols
    {SDL_SCANCODE_MINUS, "-"},
    {SDL_SCANCODE_EQUALS, "="},
    {SDL_SCANCODE_UNKNOWN, "+"},
    {SDL_SCANCODE_COMMA, ","},
    {SDL_SCANCODE_PERIOD, "."},
    {SDL_SCANCODE_SLASH, "/"},
    {SDL_SCANCODE_SEMICOLON, ";"},
    {SDL_SCANCODE_APOSTROPHE, "'"},
    {SDL_SCANCODE_GRAVE, "`"},
    {SDL_SCANCODE_LEFTBRACKET, "["},
    {SDL_SCANCODE_RIGHTBRACKET, "]"},
    {SDL_SCANCODE_BACKSLASH, "\\"},

    // Keypad
    {SDL_SCANCODE_KP_0, "KP0"},
    {SDL_SCANCODE_KP_1, "KP1"},
    {SDL_SCANCODE_KP_2, "KP2"},
    {SDL_SCANCODE_KP_3, "KP3"},
    {SDL_SCANCODE_KP_4, "KP4"},
    {SDL_SCANCODE_KP_5, "KP5"},
    {SDL_SCANCODE_KP_6, "KP6"},
    {SDL_SCANCODE_KP_7, "KP7"},
    {SDL_SCANCODE_KP_8, "KP8"},
    {SDL_SCANCODE_KP_9, "KP9"},
    {SDL_SCANCODE_KP_PLUS, "KP+"},
    {SDL_SCANCODE_KP_MINUS, "KP-"},
    {SDL_SCANCODE_KP_MULTIPLY, "KP*"},
    {SDL_SCANCODE_KP_DIVIDE, "KP/"},
    {SDL_SCANCODE_KP_ENTER, "KPENTER"},
    {SDL_SCANCODE_KP_PERIOD, "KP."},
}};

static_assert(kKeyTable.size() == static_cast<size_t>(Key::Count),
              "kKeyTable must stay in sync with enum class Key");

SDL_Scancode toScancode(Key key) noexcept {
    const auto idx = static_cast<size_t>(key);
    if (idx < kKeyTable.size()) {
        return kKeyTable[idx].scancode;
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
    const auto idx = static_cast<size_t>(key);
    if (idx < kKeyTable.size()) {
        return kKeyTable[idx].name;
    }
    return "KEY";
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
