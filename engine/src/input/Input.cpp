#include "thengine/Input.h"

#include "ControllerState.h"
#include "TouchState.h"
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_version.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_touch.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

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
std::vector<TouchPoint> s_touches;
bool s_hasTouchInput = false;

struct GamepadSlot {
    GamepadType type = GamepadType::Unknown;
    InputDeviceInfo info;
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
    slot = {};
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

struct JoystickSlot {
    SDL_Joystick* device = nullptr;
    InputDeviceInfo info;
    std::vector<float> axes;
    std::vector<Uint8> previous, buttons;
    std::vector<JoystickHat> hats;
};

std::vector<JoystickSlot> s_sticks;
std::atomic_bool s_dirty{true};
bool s_watching = false;

// SDL may deliver watches on a worker thread. Only change handles at frame boundaries.
bool SDLCALL watchDevices(void*, SDL_Event* event) {
    switch (event->type) {
        case SDL_EVENT_JOYSTICK_ADDED:
        case SDL_EVENT_JOYSTICK_REMOVED:
        case SDL_EVENT_GAMEPAD_ADDED:
        case SDL_EVENT_GAMEPAD_REMOVED:
        case SDL_EVENT_GAMEPAD_REMAPPED:
            s_dirty = true;
            break;
    }
    return true;
}

GamepadType family(SDL_Gamepad* pad) noexcept {
    switch (SDL_GetGamepadType(pad)) {
        case SDL_GAMEPAD_TYPE_XBOX360:
        case SDL_GAMEPAD_TYPE_XBOXONE: return GamepadType::Xbox;
        case SDL_GAMEPAD_TYPE_PS3:
        case SDL_GAMEPAD_TYPE_PS4:
        case SDL_GAMEPAD_TYPE_PS5: return GamepadType::PlayStation;
#if SDL_VERSION_ATLEAST(3, 4, 0)
        case SDL_GAMEPAD_TYPE_GAMECUBE:
#endif
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return GamepadType::Nintendo;
        default: return GamepadType::Unknown;
    }
}

InputDeviceInfo describe(SDL_Joystick* device, SDL_Gamepad* pad = nullptr) {
    InputDeviceInfo info;
    info.type = pad ? InputDeviceType::Gamepad : InputDeviceType::Joystick;
    if (auto name = pad ? SDL_GetGamepadName(pad) : SDL_GetJoystickName(device)) info.name = name;
    if (auto serial = SDL_GetJoystickSerial(device)) info.serial = serial;
    char guid[33]{};
    SDL_GUIDToString(SDL_GetJoystickGUID(device), guid, sizeof(guid));
    info.guid = guid;
    info.vendorId = SDL_GetJoystickVendor(device);
    info.productId = SDL_GetJoystickProduct(device);
    info.axisCount = std::max(0, SDL_GetNumJoystickAxes(device));
    info.buttonCount = std::max(0, SDL_GetNumJoystickButtons(device));
    info.hatCount = std::max(0, SDL_GetNumJoystickHats(device));
    return info;
}

void refreshDevices() {
    int count = 0;
    auto ids = SDL_GetJoysticks(&count);
    if (!ids) s_dirty = true;

    std::erase_if(s_sticks, [](auto& stick) {
        if (SDL_JoystickConnected(stick.device) && !SDL_IsGamepad(SDL_GetJoystickID(stick.device)))
            return false;
        SDL_CloseJoystick(stick.device);
        return true;
    });

    int n = 0;
    for (int i = 0; ids && i < count; ++i) {
        const auto id = ids[i];
        if (SDL_IsGamepad(id)) {
            if (n >= Input::MaxGamepads) continue;
            // Keep the original SDL enumeration order and carry button history across moves.
            for (int j = n; j < Input::MaxGamepads; ++j) {
                if (s_pads[j].id == id) {
                    std::swap(s_pads[n], s_pads[j]);
                    break;
                }
            }
            auto& slot = s_pads[n++];
            if (slot.id != id) {
                closePad(slot);
                slot.pad = SDL_OpenGamepad(id);
                if (!slot.pad) {
                    s_dirty = true;
                    continue;
                }
                slot.id = id;
                slot.connected = true;
            }
            slot.type = family(slot.pad);
            slot.info = describe(SDL_GetGamepadJoystick(slot.pad), slot.pad);
            continue;
        }
        if (std::any_of(s_sticks.begin(), s_sticks.end(), [id](const auto& stick) {
            return SDL_GetJoystickID(stick.device) == id;
        })) continue;

        auto device = SDL_OpenJoystick(id);
        if (!device) continue;
        auto& stick = s_sticks.emplace_back();
        stick.device = device;
        stick.info = describe(device);
        stick.axes.resize(stick.info.axisCount);
        stick.buttons.resize(stick.info.buttonCount);
        stick.previous.resize(stick.info.buttonCount);
        stick.hats.resize(stick.info.hatCount);
    }
    SDL_free(ids);
    for (int i = n; i < Input::MaxGamepads; ++i) closePad(s_pads[i]);
}

void updateControllers() noexcept {
    if (!s_watching) s_watching = SDL_AddEventWatch(watchDevices, nullptr);
    if (!s_watching || s_dirty.exchange(false)) refreshDevices();

    for (auto& stick : s_sticks) {
        stick.previous.swap(stick.buttons);
        for (int i = 0; i < stick.info.buttonCount; ++i)
            stick.buttons[i] = SDL_GetJoystickButton(stick.device, i);
        for (int i = 0; i < stick.info.axisCount; ++i) {
            const auto raw = SDL_GetJoystickAxis(stick.device, i);
            stick.axes[i] = raw / (raw < 0 ? 32768.0f : 32767.0f);
        }
        for (int i = 0; i < stick.info.hatCount; ++i)
            stick.hats[i] = static_cast<JoystickHat>(SDL_GetJoystickHat(stick.device, i));
    }

    for (auto& slot : s_pads) {
        if (!slot.connected) continue;
        std::memcpy(slot.buttonsPrev, slot.buttonsCurr, sizeof(slot.buttonsPrev));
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

}

} // namespace

void detail::shutdownControllers() noexcept {
    if (s_watching) SDL_RemoveEventWatch(watchDevices, nullptr);
    s_watching = false;
    s_dirty = true;
    for (auto& pad : s_pads) closePad(pad);
    for (auto& stick : s_sticks) SDL_CloseJoystick(stick.device);
    s_sticks.clear();
}

GamepadType Input::getGamepadType(int index) noexcept {
    return isGamepadConnected(index) ? s_pads[index].type : GamepadType::Unknown;
}

std::string_view Input::getGamepadButtonName(GamepadButton button, int index) noexcept {
    if (!isValidGamepadButton(button)) return {};
    static constexpr std::string_view generic[] = {
        "South", "East", "West", "North", "Back", "Guide", "Start", "Left Stick", "Right Stick",
        "Left Shoulder", "Right Shoulder", "D-pad Up", "D-pad Down", "D-pad Left", "D-pad Right"
    };
    static_assert(std::size(generic) == kGamepadButtonCount);
    static constexpr std::string_view xbox[] = {"A", "B", "X", "Y", "LB", "RB"};
    static constexpr std::string_view playStation[] = {"CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "L1", "R1"};
    static constexpr std::string_view nintendo[] = {"B", "A", "Y", "X", "L", "R"};
    const int b = static_cast<int>(button);
    int label = b;
    if (button == GamepadButton::LeftShoulder) label = 4;
    else if (button == GamepadButton::RightShoulder) label = 5;
    else if (b >= 4) return generic[b];

    switch (getGamepadType(index)) {
        case GamepadType::Xbox: return xbox[label];
        case GamepadType::PlayStation: return playStation[label];
        case GamepadType::Nintendo: return nintendo[label];
        default: return generic[b];
    }
}

std::string_view Input::getGamepadName(int index) noexcept {
    if (!isGamepadConnected(index)) return {};
    return s_pads[index].info.name;
}

InputDeviceInfo Input::getGamepadInfo(int index) {
    return isGamepadConnected(index) ? s_pads[index].info : InputDeviceInfo{};
}

int Input::getJoystickCount() noexcept {
    return static_cast<int>(s_sticks.size());
}

static const InputDeviceInfo& stickInfo(int index) noexcept {
    static const InputDeviceInfo empty;
    return index >= 0 && index < Input::getJoystickCount() ? s_sticks[index].info : empty;
}

InputDeviceInfo Input::getJoystickInfo(int index) { return stickInfo(index); }
std::string_view Input::getJoystickName(int index) noexcept { return stickInfo(index).name; }
int Input::getJoystickAxisCount(int index) noexcept { return stickInfo(index).axisCount; }
int Input::getJoystickButtonCount(int index) noexcept { return stickInfo(index).buttonCount; }
int Input::getJoystickHatCount(int index) noexcept { return stickInfo(index).hatCount; }

float Input::getJoystickAxis(int axis, int index) noexcept {
    if (axis < 0 || axis >= getJoystickAxisCount(index)) return 0.0f;
    return s_sticks[index].axes[axis];
}

bool Input::isJoystickButtonPressed(int button, int index) noexcept {
    return button >= 0 && button < getJoystickButtonCount(index) && s_sticks[index].buttons[button];
}

bool Input::isJoystickButtonJustPressed(int button, int index) noexcept {
    return isJoystickButtonPressed(button, index) && !s_sticks[index].previous[button];
}

JoystickHat Input::getJoystickHat(int hat, int index) noexcept {
    if (hat < 0 || hat >= getJoystickHatCount(index)) return JoystickHat::Centered;
    return s_sticks[index].hats[hat];
}

void Input::beginFrame() noexcept {
    std::erase_if(s_touches, [](const TouchPoint& touch) { return !touch.down; });
    for (auto& touch : s_touches) {
        touch.justPressed = false;
        touch.deltaX = touch.deltaY = 0;
    }
    clearMouseWheelDelta();
    clearMouseDelta();
    clearTextInput();
    updateKeyboard();
    updateMouse();
    updateControllers();
}

std::span<const TouchPoint> Input::getTouches() noexcept { return s_touches; }
bool Input::hasTouchInput() noexcept { return s_hasTouchInput; }
bool Input::setTouchMouseEmulation(bool enabled) noexcept {
    return SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, enabled ? "1" : "0");
}

void detail::processTouchEvent(const SDL_TouchFingerEvent& event) {
    // Do not turn a normal desktop mouse into an on-screen controller.
    if (event.touchID == SDL_MOUSE_TOUCHID) return;
    const auto it = std::find_if(s_touches.begin(), s_touches.end(), [&](const TouchPoint& touch) {
        return touch.down && touch.deviceId == event.touchID && touch.fingerId == event.fingerID;
    });
    const bool outside = event.x < 0 || event.x > 1 || event.y < 0 || event.y > 1;
    if (event.type == SDL_EVENT_FINGER_DOWN) {
        if (it != s_touches.end()) return;
        s_hasTouchInput = true;
        s_touches.push_back({event.touchID, event.fingerID, event.x, event.y,
                             event.x, event.y, 0, 0, event.pressure, true, true, false, false, outside});
        return;
    }
    if (it == s_touches.end()) return; // A canceled/unknown contact cannot start an action.
    auto& touch = *it;
    touch.deltaX += event.x - touch.x;
    touch.deltaY += event.y - touch.y;
    touch.x = event.x;
    touch.y = event.y;
    touch.pressure = event.pressure;
    touch.leftWindow = touch.leftWindow || outside;
    if (event.type == SDL_EVENT_FINGER_UP || event.type == SDL_EVENT_FINGER_CANCELED) {
        touch.down = false;
        touch.justReleased = true;
        touch.canceled = event.type == SDL_EVENT_FINGER_CANCELED;
    }
}

void detail::cancelTouches() noexcept {
    for (auto& touch : s_touches) {
        if (!touch.down) continue;
        touch.down = false;
        touch.justReleased = true;
        touch.canceled = true;
        touch.pressure = 0;
    }
}

void detail::resetTouches() noexcept {
    s_touches.clear();
    s_hasTouchInput = false;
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
