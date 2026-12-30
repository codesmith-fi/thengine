# Core, Math, Primitives & Utils

Back to: [API Index](README.md)

---

## Core & Lifecycle (`namespace thengine`)

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `Game` | `thengine/Game.h` | `Current` | Base application loop host owning the window, SDL lifecycle, and `Renderer` (SDL-free PIMPL). |
| `DisplayMode` | `thengine/Game.h` | `Current` | Window mode enum: `Windowed`, `BorderlessFullscreen`, `Fullscreen`. |
| `GameStateManager` | `thengine/core/GameStateManager.h` | `Current` | Registry and active-state switcher for integer-ID `GameState` instances. |
| `GameState` | `thengine/core/GameState.h` | `Current` | Game state composed of ordered `GameStateLayer` instances. |
| `GameStateLayer` | `thengine/core/GameStateLayer.h` | `Current` | Abstract update/render layer inside a `GameState`. |
| `ActiveRenderObject` | `thengine/core/ActiveRenderObject.h` | `Current` | Optional toggleable update/render participant (non-modal by default). |
| `Entity` | `thengine/Entity.h` | `Current` | Abstract 2D game entity with position, scale, and rotation. |
| `ContentManager` | `thengine/ContentManager.h` | `Current` | Path-keyed asset loader and `std::shared_ptr` cache. |
| `Input` | `thengine/Input.h` | `Current` | Static, SDL-free input facade for keyboard, mouse, multi-touch, UTF-8 text input, up to 4 gamepads, and native joysticks. |
| `FpsCounter` | `thengine/FpsCounter.h` | `Current` | Sliding-interval frames-per-second counter. |
| `DebugLogger` | `thengine/DebugLogger.h` | `Current` | Thread-safe RAII stream logger writing to `std::cerr` (`LOG_DEBUG`/`INFO`/`WARN`/`ERROR`). |
| `ActiveObject` | `thengine/ActiveObject.h` | `[[deprecated]]` | Legacy abstract `update(float)` interface. Replacement: `GameStateLayer` / `Entity` / `ui::UIComponent`. |

### Essential Methods & Constraints

- **`Game`** (non-copyable, non-movable):
  - Public: `run()`, `setFramerateLimit(int)`, `getWindowWidth/Height()`, `setWindowIconPath(...)`, `setWindowSize(...)`, `setFullscreen`/`isFullscreen`, `setDisplayMode`/`getDisplayMode`, `setVSync`/`isVSyncEnabled`, `getDisplayNativeSize(...)`, `setTextInputEnabled`/`setRelativeMouseMode`, `getDeltaTime()`, `getTotalGameTime()`, `getRealizedFPS()`, `hasWindowFocus()`.
  - Static utilities: `getWritablePrefPath(org, app)`, `getClipboardText()`, `setClipboardText(...)`, `getMouseButtonPressedEvent()`.
  - Subclass hooks (`protected`): `onPreWindowCreate`, `onInitialize`, `onLoadContent`, `onUpdate(float) -> bool`, `onRender(float)`, `onReleaseContent`, `onShutdown`, `onWindowFocusLost`, `onWindowFocusGained`, `getRenderer()`.
  - Constraints: call `setWindowIconPath` before `run()` or inside `onPreWindowCreate`.
- **`GameStateManager` / `GameState` / `GameStateLayer`**:
  - `GameStateManager`: `addState(id, shared_ptr<GameState>)`, `activateState(id)`, `clear()`, `update(dt)`, `render()`, `getActiveState()`.
  - `GameState`: `onEnter()`, `onExit()`, `update(dt) -> bool`, `render()`, `addLayer(shared_ptr<GameStateLayer>)`.
  - `GameStateLayer`: `onAttach()`, `onDetach()`, `update(dt) = 0`, `render() = 0`.
- **`Entity`**: `update(dt)`, `render(SpriteBatch&) = 0`, `move(Vector2)`, `setPosition/getPosition`, `setScale/getScale`, `setRotation/getRotation`, `rotate(float)`.
- **`ContentManager`**: `explicit ContentManager(Renderer&)` (non-owning reference), `load<T>(path)` (specializations: `Texture`, `Shader`, `Sound`), `loadFont(path, fontSize, atlasW=512, atlasH=512)`. Font atlas dimensions are initial sizes with a minimum of 1024 per side. If packing fails, the shorter side doubles up to 4096 pixels per side. Larger explicit dimensions are retained. Loading returns `nullptr` if packing or texture creation fails.
- **`Input`** (`Key`, `MouseButton`, `GamepadButton`, `GamepadAxis`):
  - Static facade (`Input::handle()` returns a process-lifetime reference for APIs taking `Input&`).
  - Keyboard: `isKeyPressed`, `isKeyJustPressed`, `isKeyJustReleased`, `keyName(Key)`.
  - Mouse: `isMouseButtonPressed`/`JustPressed`/`JustReleased`, `getMousePosition`, `getMouseWheelDelta`, `getMouseDelta`, `setMousePixelScale`.
  - Text: `textInputThisFrame()`, `clearTextInput()` (cleared at `beginFrame()`).
  - Touch: `getTouches()` exposes independent `TouchPoint`s identified by `(deviceId, fingerId)`. Coordinates (`x/y`, `startX/startY`, `deltaX/deltaY`) are normalized to the window; multiply by drawable width/height for pixel coordinates. Coordinates may extend outside [0,1]. `leftWindow` records any such excursion until the contact ends. `justPressed` and `justReleased` may both be true for a fast tap; ended contacts remain available until the next frame. `canceled` accompanies a canceled release (including focus loss), not a normal tap. `hasTouchInput()` becomes true on the first real touch. Mouse-generated synthetic touch is ignored.
  - Games with their own touch controls should call `Input::setTouchMouseEmulation(false)` in `onPreWindowCreate()` to suppress SDL's touch-generated mouse events while leaving real mouse input intact. This is a global SDL hint, not a per-region filter. Implement direct touch interaction for menus as well, or leave emulation enabled for existing mouse-only UIs. Never trigger a throw or tap action on a canceled contact.
  - Gamepad (`MaxGamepads = 4`): `isGamepadConnected`, `isGamepadButtonPressed`/`JustPressed`/`JustReleased`, `getGamepadAxis` (sticks in `[-1, 1]` with deadzone, triggers in `[0, 1]`).
  - Gamepad prompts: `getGamepadType(index)` returns `GamepadType::Xbox`, `PlayStation`, `Nintendo` or `Unknown`. Pass the existing positional buttons to `getGamepadButtonName(button, index)`. For example, `GamepadButton::A` is always south and displays A, CROSS, B or South respectively. Shoulders use LB/RB, L1/R1, L/R or generic labels.
  - Joysticks: enumerate `0 .. getJoystickCount() - 1`. SDL-mapped gamepads are excluded, even beyond the four gamepad slots. Each unmapped device (stick, throttle, pedals etc.) has independent `getJoystickAxisCount`, `getJoystickButtonCount` and `getJoystickHatCount` values. All device and control indices start at zero. Device indices default to 0.
  - `getJoystickAxis(axis, index)` normalizes to `[-1, 1]` without a deadzone or calibration. `isJoystickButtonPressed(button, index)` reports held state and `isJoystickButtonJustPressed(button, index)` reports the first pressed frame. Buttons above 31 work identically.
  - `getJoystickHat(hat, index)` returns `JoystickHat` with Centered (0), Up (1), Right (2), Down (4), Left (8) or their diagonal combinations RightUp (3), RightDown (6), LeftDown (12), LeftUp (9).
  - `getGamepadName` and `getJoystickName` return views. Copy text before the next frame if retaining it. `getGamepadInfo` and `getJoystickInfo` return owned `InputDeviceInfo` snapshots containing type, name, guid, serial, vendorId, productId and physical axisCount, buttonCount and hatCount. Gamepad controls still use the mapped enums.
  - Hotplug changes are applied at frame boundaries. Recheck indices after device changes. Match profiles by GUID and vendor/product IDs plus serial when available. Identical units without a serial may require manual selection. Missing serials are empty and unavailable IDs are zero.
  - Invalid indices return neutral values (false, zero, centered, empty names or unknown device info). Valid gamepad buttons still have generic labels without a connected pad.
- **`DebugLogger`** (`DebugLogLevel`: `EDEBUG=-1`, `EINFO=0`, `EWARN=1`, `EERROR=2`):
  - Macros: `LOG()`, `LOG_DEBUG()`, `LOG_INFO()`, `LOG_WARN()`, `LOG_ERROR()` (and `*_NT()` without timestamps). `EDEBUG` is a no-op unless `g_verboseDebugLog = true`.

---

## Math (`namespace thengine` / `thengine::math`)

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `math::PI`, `TWO_PI`, `degToRad`, `radToDeg` | `thengine/math/Math.h` | `Current` | `constexpr noexcept` angle constants and degree/radian conversions. |
| `Matrix4x4` | `thengine/math/Matrix4x4.h` | `Current` | Canonical column-major 4×4 matrix for 3D and SDL3 GPU projections. |
| `Matrix4` | `thengine/math/Matrix4.h` | `Legacy` / `Frozen` | Frozen 2D column-major 4×4 matrix (`Renderer`, `SpriteBatch`, `VectorBatch`, `Camera2D`). |
| `Quaternion` | `thengine/math/Quaternion.h` | `Current` | Unit quaternion for gimbal-lock-free 6-DOF 3D orientation. |
| `Vector3` | `thengine/math/Vector3.h` | `Current` | 3D float vector (`x, y, z`). |

### Essential Methods & Conventions

- **`Matrix4x4`**: `identity`, `createTranslation`, `createScale`, `createRotationX/Y/Z`, `createOrthographic`, `createPerspective`, `createPerspectiveZeroToOne`, `createPerspectiveReversedZ`, `createPerspectiveInfiniteReversedZ`, `computeNormalMatrix`, `createLookAt`, `transformPoint`, `transformDirection`, `operator*`.
  - Convention: column-major (`m[row + col * 4]`); right-handed `-Z` forward; `ZeroToOne` (`[0, 1]`), `ReversedZ` (`-nearZ → 1.0`, `-farZ → 0.0`), `InfiniteReversedZ` (`-nearZ → 1.0`, `-∞ → 0.0`); `computeNormalMatrix` outputs an `std140`-safe 4×4 inverse-transpose.
- **`Matrix4`** (`Legacy` / `Frozen`): `identity`, `createTranslation`, `createRotationZ`, `createScale`, `createOrthographic(w, h)` (Y down, top-left origin), `operator*`, `operator==`/`!=`, **`toMatrix4x4()`**, **`fromMatrix4x4(const Matrix4x4&)`**.
- **`Quaternion`**: `identity`, `fromAxisAngle`, `slerp`, `normalized`, `conjugate`, `operator*`, `rotate`, `integrateAngularVelocity`, `integrateLocalAngularVelocity`, `right()`, `up()`, `forward()`, `toMatrix4()`, `toMatrix4x4()`.
- **`Vector3`**: `length`, `lengthSquared`, `normalized`, `dot`, `cross`, arithmetic operators.

---

## Primitives & Utils (`namespace thengine`)

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `Vector2` | `thengine/primitives/Vector2.h` | `Current` | 2D float vector (`x, y`; `length`, `normalized`, unclamped `lerp`). |
| `Rectangle` | `thengine/primitives/Rectangle.h` | `Current` | Axis-aligned 2D float rectangle (`x, y, width, height`). |
| `Color` | `thengine/primitives/Color.h` | `Current` | 8-bit per-channel RGBA (default opaque white; `fromFloats`, `withAlpha`). |
| `Event<Args...>` | `thengine/utils/Event.h` | `Current` | Token-based multicast delegate/event bus (`+=`, `-=`, `clear`, `invoke`/`operator()`). |
| `DiceRoller` | `thengine/utils/DiceRoller.h` | `Current` | Static tabletop dice-formula evaluator (`DiceRoller::roll("2d6+1")`, returns `0` on invalid input). |
