#pragma once

namespace thengine {

enum class Key {
    Escape,
    W,
    A,
    S,
    D,
    Space,
    Up,
    Down,
    Left,
    Right,
    Q,
    E,
    G,
    Plus,
    Minus,
    I,
    Tab,
    O,
    T,
    L
};

class Input {
public:
    [[nodiscard]] static bool isKeyPressed(Key key) noexcept;
    [[nodiscard]] static float getMouseWheelDelta() noexcept;
    static void setMouseWheelDelta(float delta) noexcept;
    static void clearMouseWheelDelta() noexcept;
    static void getMousePosition(float* x, float* y) noexcept;
};

} // namespace thengine
