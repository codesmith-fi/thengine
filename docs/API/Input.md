# Input, touch and device handling

[API index](README.md) · [Web deployment](../Web.md)

[Input.h](../../engine/include/thengine/Input.h) is an SDL-free static facade.
Game polls input once per frame before `onUpdate`. Read it there; don't poll
SDL or reset the input snapshot yourself.

## Desktop / controller input

| API | Meaning |
| --- | --- |
| `isKeyPressed`, `isKeyJustPressed`, `isKeyJustReleased` | Held state and frame edges using `Key`; `keyName` supplies labels. |
| `isMouseButtonPressed`, `isMouseButtonJustPressed`, `isMouseButtonJustReleased` | Mouse button state and edges using `MouseButton`. |
| `getMousePosition(&x,&y)`, `getMouseDelta(&dx,&dy)`, `getMouseWheelDelta()` | Drawable-pixel position, accumulated relative motion and wheel movement. Relative motion is not a normalized screen position. |
| `isGamepadConnected(index)`, `getGamepadAxis(axis,index)` | Up to `MaxGamepads = 4`, sticks [-1,1] with deadzone, triggers [0,1]. |
| `isGamepadButtonPressed/JustPressed/JustReleased(button,index)` | Mapped controller buttons; use `getGamepadType`, `getGamepadButtonName` for prompts. |
| `getJoystickCount()`, `getJoystickAxis(axis,index)`, `getJoystickHat(hat,index)` | Raw joystick input, zero-based indices, axes [-1,1] without deadzone. |
| `isJoystickButtonPressed/JustPressed(button,index)` | Raw joystick buttons. Query axis/button/hat counts and apply device-specific bindings, deadzones and calibration. |
| `getGamepadInfo`, `getJoystickInfo`, name getters | Device name, GUID, serial, vendor/product and capability counts. |
| `textInputThisFrame()` | UTF-8 text typed this frame; enable text input on Game when entering a text field. |

`Game::setRelativeMouseMode` controls pointer locking; `getClipboardText` and
`setClipboardText` expose UTF-8 clipboard access. Browser device and permission
availability differs from native platforms. Input event bookkeeping methods
(e.g. `setMousePixelScale`, `appendTextInput`) are engine plumbing; normally
game code only reads snapshots. `Input::handle()` returns a process-lifetime
reference for instance-shaped UI APIs.

## Touch API

`Input::getTouches()` returns a borrowed `std::span<const TouchPoint>` for this
frame, including active and ended contacts. Do not retain it across frames.
Track contacts by **both** `deviceId` and `fingerId`, not by array index.

| TouchPoint member | Meaning |
| --- | --- |
| `x,y`, `startX,startY` | Normalized window coordinates, not game-world coordinates; may be outside [0,1]. |
| `deltaX,deltaY`, `pressure` | Normalized movement and reported pressure. |
| `down`, `justPressed`, `justReleased` | Contact state and frame edges; a short tap may contain both edges in one frame. |
| `canceled` | Interrupted or canceled contact; must not trigger a completed action. |
| `leftWindow` | Sticky out-of-window flag (including out-and-back motion within the frame). |

`Input::hasTouchInput()` becomes true after real touch input has been received;
it is not a permanent classification of the device. Keyboard, mouse and touch
can coexist. Disable SDL's synthetic touch-to-mouse events when implementing
separate touch gestures, otherwise a tap may also fire a mouse action:

```cpp
void onPreWindowCreate() override {
    thengine::Input::setTouchMouseEmulation(false);
}
```

An example of a touch release handler inside a Game:

```cpp
for (const auto& touch : thengine::Input::getTouches()) {
    if (touch.canceled || touch.leftWindow) {
        // Clear gesture ownership for (touch.deviceId, touch.fingerId).
        continue;
    }
    const float x = touch.x * getWindowWidth();
    const float y = touch.y * getWindowHeight();
    if (touch.justReleased) {
        // Hit-test or complete an owned gesture at drawable-pixel (x, y).
        (void)x;
        (void)y;
    }
}
```

This is only the event-handling portion, not a complete gesture recognizer.
Convert to the coordinate space used by your UI; for 2D world picking use
`Camera2D::screenToWorld`. Assign ownership on contact down (button versus
world), track motion/slop, and only activate the same button on a valid release.
Rebase pinch/rotation when a contact is added or removed. Reset state on
focus loss, cancel, resize and navigation changes as needed. Keep genuine mouse
controls active; do not make all mobile interaction depend on pointer lock.

### In-repository examples

- [Linkotähti](../../linkotahti/README.md): independent two-finger movement and
  reel, drag/release aim, touch menu, cancellation and synthetic-mouse suppression.
- [Öttiäiset](../../ottiaiset/README.md): tap to inspect, one-finger drag,
  pinch zoom, 3D twist and a touch toolbar. Its
  [TouchNavigation.h](../../ottiaiset/src/TouchNavigation.h) includes gesture
  ownership and regression-tested hit testing.

The engine exposes contacts, not an automatic virtual joystick or gesture
recognition UI; design controls for the application. Test touch on physical
devices, including fullscreen exits, multitouch, tab changes and canvas edges.
