#include "thengine/Input.h"
#include "../src/input/ControllerState.h"
#include <SDL3/SDL.h>
#include <array>
#include <cstdio>
#include <cstdlib>

using namespace thengine;

#define CHECK(expr) do { if (!(expr)) { \
    std::fprintf(stderr, "Line %d: %s (%s)\n", __LINE__, #expr, SDL_GetError()); \
    std::exit(1); } } while (false)

static void frame() {
    SDL_PumpEvents();
    Input::beginFrame();
}

static SDL_JoystickID attach(const char* name, Uint16 product, bool pad = false) {
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = pad ? SDL_JOYSTICK_TYPE_GAMEPAD : SDL_JOYSTICK_TYPE_FLIGHT_STICK;
    desc.name = name;
    desc.vendor_id = 0x1234;
    desc.product_id = product;
    desc.naxes = 6;
    desc.nbuttons = pad ? 15 : 48;
    desc.nhats = 2;
    auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id);
    return id;
}

static void testSticks() {
    const int base = Input::getJoystickCount();
    auto throttle = attach("Throttle", 1);
    auto id = attach("Stick", 2);
    frame();
    CHECK(Input::getJoystickCount() == base + 2);
    auto info = Input::getJoystickInfo(base + 1);
    CHECK(info.type == InputDeviceType::Joystick && info.name == "Stick");
    CHECK(info.guid.size() == 32 && info.vendorId == 0x1234 && info.productId == 2);
    CHECK(info.axisCount == 6 && info.buttonCount == 48 && info.hatCount == 2);
    auto stick = SDL_GetJoystickFromID(id);
    CHECK(SDL_SetJoystickVirtualButton(stick, 47, true));
    CHECK(SDL_SetJoystickVirtualAxis(stick, 0, -32768));
    CHECK(SDL_SetJoystickVirtualAxis(stick, 1, -1));
    CHECK(SDL_SetJoystickVirtualAxis(stick, 2, 1));
    CHECK(SDL_SetJoystickVirtualAxis(stick, 5, 32767));
    CHECK(SDL_SetJoystickVirtualHat(stick, 1, SDL_HAT_RIGHTUP));
    frame();
    CHECK(Input::isJoystickButtonJustPressed(47, base + 1));
    CHECK(SDL_DetachVirtualJoystick(throttle));
    frame();
    CHECK(Input::getJoystickName(base) == "Stick");
    CHECK(Input::isJoystickButtonPressed(47, base));
    CHECK(!Input::isJoystickButtonJustPressed(47, base));
    CHECK(Input::getJoystickAxis(0, base) == -1 && Input::getJoystickAxis(5, base) == 1);
    CHECK(Input::getJoystickAxis(1, base) == -1.0f / 32768.0f);
    CHECK(Input::getJoystickAxis(2, base) == 1.0f / 32767.0f);
    CHECK(Input::getJoystickHat(1, base) == JoystickHat::RightUp);
    CHECK(Input::getJoystickHat(0, base) == JoystickHat::Centered);
    CHECK(!Input::isJoystickButtonPressed(48, base));
    CHECK(Input::getJoystickAxis(-1, base) == 0 && Input::getJoystickHat(2, base) == JoystickHat::Centered);
    CHECK(SDL_DetachVirtualJoystick(id));
    frame();
    CHECK(!Input::isJoystickButtonPressed(47, base) && Input::getJoystickAxis(5, base) == 0);
    id = attach("Stick", 2);
    throttle = attach("Throttle", 1);
    frame();
    CHECK(Input::getJoystickInfo(base).guid == info.guid);
    CHECK(!Input::isJoystickButtonPressed(47, base));
    CHECK(SDL_DetachVirtualJoystick(id));
    CHECK(SDL_DetachVirtualJoystick(throttle));
    frame();
}

static void testPad(int index, GamepadType type, const char* mapping,
                    std::array<std::string_view, 6> labels) {
    const int count = Input::getJoystickCount();
    auto id = attach("Test pad", 10 + static_cast<int>(type), true);
    CHECK(SDL_SetGamepadMapping(id, mapping));
    frame();
    CHECK(Input::getJoystickCount() == count);
    CHECK(Input::isGamepadConnected(index));
    CHECK(Input::getGamepadInfo(index).type == InputDeviceType::Gamepad);
    CHECK(!Input::getGamepadName(index).empty());
    CHECK(Input::getGamepadType(index) == type);
    using B = GamepadButton;
    constexpr B buttons[]{B::A, B::B, B::X, B::Y, B::LeftShoulder, B::RightShoulder};
    for (int i = 0; i < 6; ++i)
        CHECK(Input::getGamepadButtonName(buttons[i], index) == labels[i]);
    auto pad = SDL_GetJoystickFromID(id);
    CHECK(SDL_SetJoystickVirtualButton(pad, 0, true));
    CHECK(SDL_SetJoystickVirtualAxis(pad, 0, 100));
    frame();
    CHECK(Input::isGamepadButtonJustPressed(B::A, index));
    CHECK(Input::getGamepadAxis(GamepadAxis::LeftX, index) == 0);
    frame();
    CHECK(Input::isGamepadButtonPressed(B::A, index) && !Input::isGamepadButtonJustPressed(B::A, index));
    CHECK(SDL_SetJoystickVirtualButton(pad, 0, false));
    frame();
    CHECK(Input::isGamepadButtonJustReleased(B::A, index));
    CHECK(SDL_DetachVirtualJoystick(id));
    frame();
    CHECK(!Input::isGamepadConnected(index));
}

static void testGamepadIndexChange(int index) {
    const auto first = attach("First pad", 21, true);
    const auto second = attach("Second pad", 22, true);
    frame();
    // Keep the virtual device alive independently of the engine's handles.
    auto* pad = SDL_OpenJoystick(second);
    CHECK(pad);
    CHECK(SDL_SetJoystickVirtualButton(pad, 0, true));
    frame();
    CHECK(Input::isGamepadButtonJustPressed(GamepadButton::A, index + 1));
    CHECK(SDL_DetachVirtualJoystick(first));
    frame();
    CHECK(Input::getGamepadInfo(index).productId == 22);
    CHECK(Input::isGamepadButtonPressed(GamepadButton::A, index));
    CHECK(!Input::isGamepadButtonJustPressed(GamepadButton::A, index));
    CHECK(!Input::isGamepadConnected(index + 1));
    CHECK(SDL_SetJoystickVirtualButton(pad, 0, false));
    frame();
    CHECK(Input::isGamepadButtonJustReleased(GamepadButton::A, index));
    SDL_CloseJoystick(pad);
    CHECK(SDL_DetachVirtualJoystick(second));
    frame();
}

int main() {
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    frame();
    CHECK(Input::getJoystickInfo(-1).type == InputDeviceType::Unknown);
    CHECK(Input::getGamepadButtonName(GamepadButton::Count).empty());
    testSticks();
    int i = 0;
    while (Input::isGamepadConnected(i)) ++i;
    if (i + 1 < Input::MaxGamepads) testGamepadIndexChange(i);
    if (i < Input::MaxGamepads) {
        // Adding a mapping to a connected raw device must transfer ownership.
        const int count = Input::getJoystickCount();
        auto id = attach("Convertible", 8);
        frame();
        CHECK(Input::getJoystickCount() == count + 1);
        CHECK(SDL_SetGamepadMapping(id, "*,*,a:b0,leftx:a0,"));
        frame();
        CHECK(Input::getJoystickCount() == count && Input::isGamepadConnected(i));
        CHECK(SDL_DetachVirtualJoystick(id));
        frame();
        testPad(i, GamepadType::Xbox, "*,*,a:b0,leftx:a0,type:xboxone,", {"A","B","X","Y","LB","RB"});
        testPad(i, GamepadType::PlayStation, "*,*,a:b0,leftx:a0,type:ps5,",
                {"CROSS","CIRCLE","SQUARE","TRIANGLE","L1","R1"});
        testPad(i, GamepadType::Nintendo, "*,*,a:b0,leftx:a0,type:switchpro,", {"B","A","Y","X","L","R"});
        testPad(i, GamepadType::Unknown, "*,*,a:b0,leftx:a0,type:standard,",
                {"South","East","West","North","Left Shoulder","Right Shoulder"});
    }
    thengine::detail::shutdownControllers();
    SDL_Quit();
}
