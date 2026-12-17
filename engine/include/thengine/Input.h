#pragma once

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
    /** Human-readable short name for a Key (for settings / keybinding UI). */
    [[nodiscard]] static std::string_view keyName(Key key) noexcept;

    /**
     * SDL text-input events accumulated this frame (UTF-8).
     * Cleared at beginFrame(); Game forwards SDL_EVENT_TEXT_INPUT here.
     */
    static void appendTextInput(std::string_view utf8) noexcept;
    [[nodiscard]] static const std::string &textInputThisFrame() noexcept;
    static void clearTextInput() noexcept;

    [[nodiscard]] static bool isGamepadConnected(int index = 0) noexcept;
    [[nodiscard]] static bool isGamepadButtonPressed(GamepadButton button, int index = 0) noexcept;
    [[nodiscard]] static bool isGamepadButtonJustPressed(GamepadButton button, int index = 0) noexcept;
    [[nodiscard]] static bool isGamepadButtonJustReleased(GamepadButton button, int index = 0) noexcept;
    /** Stick axes in [-1, 1] with deadzone; triggers in [0, 1]. */
    [[nodiscard]] static float getGamepadAxis(GamepadAxis axis, int index = 0) noexcept;
};

} // namespace thengine
