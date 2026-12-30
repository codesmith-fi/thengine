#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace thengine {

enum class Key {
    // Letters
    A, B, C, D, E, F, G, H, I, J, K, L, M,
    N, O, P, Q, R, S, T, U, V, W, X, Y, Z,

    // Digits
    Digit0, Digit1, Digit2, Digit3, Digit4,
    Digit5, Digit6, Digit7, Digit8, Digit9,

    // Function keys
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,

    // Navigation / editing
    Escape,
    Space,
    Tab,
    Enter,
    Return = Enter,
    Backspace,
    Insert,
    Delete,
    Home,
    End,
    PageUp,
    PageDown,
    CapsLock,
    Up,
    Down,
    Left,
    Right,

    // Modifiers
    LeftShift,
    RightShift,
    LeftCtrl,
    RightCtrl,
    LeftAlt,
    RightAlt,

    // Capture / system (often used for screenshots)
    PrintScreen,
    SysReq,

    // Punctuation / symbols
    Minus,      // also: Minus || KpMinus for is* queries (compat)
    Equals,
    Plus,       // Equals || KpPlus (compat)
    Comma,
    Period,
    Slash,
    Semicolon,
    Apostrophe,
    Grave,
    LeftBracket,
    RightBracket,
    Backslash,

    // Keypad
    Kp0, Kp1, Kp2, Kp3, Kp4, Kp5, Kp6, Kp7, Kp8, Kp9,
    KpPlus,
    KpMinus,
    KpMultiply,
    KpDivide,
    KpEnter,
    KpPeriod,

    Count,
    Unknown = Count
};

enum class MouseButton {
    Left,
    Middle,
    Right,
    X1,
    X2,
    Count
};

/** A contact is identified by the pair (deviceId, fingerId), not by its index. */
struct TouchPoint {
    std::uint64_t deviceId = 0, fingerId = 0;
    // Normalized window coordinates (may be outside [0,1] at the edges).
    float x = 0, y = 0, startX = 0, startY = 0;
    float deltaX = 0, deltaY = 0, pressure = 0;
    bool down = false, justPressed = false, justReleased = false, canceled = false;
    // Sticky for this contact, including an out-and-back motion within one frame.
    bool leftWindow = false;
};

enum class GamepadType { Unknown, Xbox, PlayStation, Nintendo };
enum class InputDeviceType { Unknown, Gamepad, Joystick };

struct InputDeviceInfo {
    InputDeviceType type = InputDeviceType::Unknown;
    std::string name, guid, serial;
    std::uint16_t vendorId = 0, productId = 0;
    int axisCount = 0, buttonCount = 0, hatCount = 0;
};

enum class JoystickHat : std::uint8_t {
    Centered = 0, Up = 1, Right = 2, Down = 4, Left = 8,
    RightUp = 3, RightDown = 6, LeftDown = 12, LeftUp = 9
};

enum class GamepadButton {
    A,
    B,
    X,
    Y,
    Back,
    Guide,
    Start,
    LeftStick,
    RightStick,
    LeftShoulder,
    RightShoulder,
    DpadUp,
    DpadDown,
    DpadLeft,
    DpadRight,
    Count
};

enum class GamepadAxis {
    LeftX,
    LeftY,
    RightX,
    RightY,
    LeftTrigger,
    RightTrigger,
    Count
};

class Input {
public:
    static constexpr int MaxGamepads = 4;

    /**
     * Process-lifetime handle for APIs that take Input& (UIComponent, …).
     * Keyboard/mouse/gamepad state remains in the static facade methods.
     */
    [[nodiscard]] static Input &handle() noexcept;

    /** Snapshot previous frame and poll current keyboard/mouse/gamepad state. */
    static void beginFrame() noexcept;

    [[nodiscard]] static bool isKeyPressed(Key key) noexcept;
    [[nodiscard]] static bool isKeyJustPressed(Key key) noexcept;
    [[nodiscard]] static bool isKeyJustReleased(Key key) noexcept;

    [[nodiscard]] static bool isMouseButtonPressed(MouseButton button) noexcept;
    [[nodiscard]] static bool isMouseButtonJustPressed(MouseButton button) noexcept;
    [[nodiscard]] static bool isMouseButtonJustReleased(MouseButton button) noexcept;

    [[nodiscard]] static float getMouseWheelDelta() noexcept;
    static void setMouseWheelDelta(float delta) noexcept;
    static void clearMouseWheelDelta() noexcept;
    static void getMousePosition(float* x, float* y) noexcept;
    /** Scale logical window mouse coords into physical drawable pixels (HiDPI 1:1 UI mapping). */
    static void setMousePixelScale(float scaleX, float scaleY) noexcept;
    /** Accumulated relative mouse motion (xrel, yrel) for this frame. */
    static void getMouseDelta(float* dx, float* dy) noexcept;
    static void accumulateMouseDelta(float dx, float dy) noexcept;
    static void clearMouseDelta() noexcept;
    /** Active and ended contacts for onUpdate/onRender. Do not retain the span across frames. */
    [[nodiscard]] static std::span<const TouchPoint> getTouches() noexcept;
    /** True after this game has received at least one real touch. */
    [[nodiscard]] static bool hasTouchInput() noexcept;
    /** Set before handling touches; disable when implementing independent touch controls. */
    static bool setTouchMouseEmulation(bool enabled) noexcept;
    /** Human-readable short name for a Key (for settings / keybinding UI). */
    [[nodiscard]] static std::string_view keyName(Key key) noexcept;

    /**
     * SDL text-input events accumulated this frame (UTF-8).
     * Cleared at beginFrame(); Game forwards SDL_EVENT_TEXT_INPUT here.
     */
    static void appendTextInput(std::string_view utf8) noexcept;
    [[nodiscard]] static const std::string &textInputThisFrame() noexcept;
    static void clearTextInput() noexcept;

    [[nodiscard]] static GamepadType getGamepadType(int index = 0) noexcept;
    [[nodiscard]] static std::string_view getGamepadButtonName(GamepadButton button, int index = 0) noexcept;
    [[nodiscard]] static bool isGamepadConnected(int index = 0) noexcept;
    [[nodiscard]] static bool isGamepadButtonPressed(GamepadButton button, int index = 0) noexcept;
    [[nodiscard]] static bool isGamepadButtonJustPressed(GamepadButton button, int index = 0) noexcept;
    [[nodiscard]] static bool isGamepadButtonJustReleased(GamepadButton button, int index = 0) noexcept;
    /** Stick axes in [-1, 1] with deadzone; triggers in [0, 1]. */
    [[nodiscard]] static float getGamepadAxis(GamepadAxis axis, int index = 0) noexcept;

    /** Raw joystick axes in [-1, 1], without a deadzone. All indices are zero-based. */
    [[nodiscard]] static int getJoystickCount() noexcept;
    [[nodiscard]] static float getJoystickAxis(int axis, int index = 0) noexcept;
    [[nodiscard]] static bool isJoystickButtonPressed(int button, int index = 0) noexcept;
    [[nodiscard]] static bool isJoystickButtonJustPressed(int button, int index = 0) noexcept;
    [[nodiscard]] static JoystickHat getJoystickHat(int hat, int index = 0) noexcept;
    [[nodiscard]] static int getJoystickAxisCount(int index = 0) noexcept;
    [[nodiscard]] static int getJoystickButtonCount(int index = 0) noexcept;
    [[nodiscard]] static int getJoystickHatCount(int index = 0) noexcept;
    [[nodiscard]] static std::string_view getGamepadName(int index = 0) noexcept;
    [[nodiscard]] static InputDeviceInfo getGamepadInfo(int index = 0);
    [[nodiscard]] static std::string_view getJoystickName(int index = 0) noexcept;
    [[nodiscard]] static InputDeviceInfo getJoystickInfo(int index = 0);
};

} // namespace thengine
