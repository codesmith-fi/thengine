# UI (`namespace thengine::ui`)

Back to: [API Index](README.md)

The modern UI layer lives in `thengine::ui`, inherits `UIComponent`, and renders via `VectorBatch`.  
The legacy `SpriteBatch`-based `thengine::UIWidget` hierarchy is marked `[[deprecated]]` / `Legacy` (see [legacy_map.md](legacy_map.md)).

---

## Base Class & Shared Building Blocks

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `UIComponent` | `thengine/ui/UIComponent.h` | `Current` | Base class for all modern engine UI components (non-copyable, SDL-free). |
| `UIVectorFrame` | `thengine/ui/UIVectorFrame.h` | `Current` | Zero-alloc 6-point chamfered vector frame with corner brackets and optional outer glow. |
| `UITextLayout` | `thengine/ui/UITextLayout.h` | `Current` | Zero-alloc word-wrap and text-width measurement into fixed buffers (`kMaxLines=8`, `kMaxLineChars=96`). |

### Essential Methods & Constraints

- **`UIComponent`**: `update(Input&, float) = 0`, `update(float)`, `draw()`, `drawBackground(VectorBatch&)`, `setVisible`/`isVisible`, `setEnabled`/`isEnabled`, `setFocused`/`isFocused`, `setBackgroundColor`/`setBackgroundEnabled`, `setPosition`/`setSize`/`setBounds`, `x/y/width/height/position()`.
- **`UIVectorFrame`**: fields `x, y, w, h, chamfer, borderThickness, bracketSize, bracketThickness, bracketInset, outerGlowPx, outerGlowThickness, drawFill, drawBrackets, fill, border, outerGlowColor, bracket`; methods `buildOutline(std::array<Vector2, 6>&)`, `draw(VectorBatch&)`.
- **`UITextLayout`**: `measureWidth(text, scale, letterSpacing)` (matches `VectorBatch::getTextWidth` UTF-8 codepoint metrics), `wrapFixed(text, maxWidth, scale, letterSpacing) -> WrappedLines`.

---

## Interactive Components & HUD Elements

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `NavigableMenu` | `thengine/ui/NavigableMenu.h` | `Current` | Keyboard/gamepad/mouse navigable list with 1- or 2-column dialog chrome (PIMPL). |
| `MenuItem`, `MenuItemColumn`, `MenuItemDetail`, `NavigableMenuChrome` | `thengine/ui/NavigableMenu.h` | `Current` | Row entry, fixed pixel column, detail pane, and shell chrome mode (`None`, `Dialog`, `TwoColumnDialog`). |
| `UINonModalDialog` | `thengine/ui/UINonModalDialog.h` | `Current` | Non-modal toggleable info panel (`DialogAnchor`, `DialogLine`; does not pause simulation). |
| `UIProgressBar` | `thengine/ui/UIProgressBar.h` | `Current` | Horizontal/vertical vector progress bar (`Segmented`/`Continuous`, `Box`/`Brackets`, auto-color, critical blink). |
| `UIFloatingCallout` | `thengine/ui/UIFloatingCallout.h` | `Current` | World- or screen-anchored CAD callout (distance fade, edge auto-flip, themes). |
| `UIAnchoredCallout` | `thengine/ui/UIAnchoredCallout.h` | `Current` | Non-blocking `open()`/`close()` instructional wrapper around `UIFloatingCallout`. |

### Essential Methods & Constraints

- **`NavigableMenu`**: `setItems`/`addItem`/`clearItems`, `selectedIndex`/`selectedId`/`moveSelection`, `setMaxVisibleItems`/`scrollOffset`, `update(Input&, float)`, `consumeConfirm/Cancel/Left/Right/SelectionChanged`, `setNavigate/Confirm/CancelSound`, `setChrome`, `setHeaderText`/`setFooterText`, `layoutCenteredOnScreen`, `draw(VectorBatch&)`. Draw inside `VectorBatch::begin`/`end`; `draw()` caches hit rects for the next `update()`.
- **`UINonModalDialog`**: `open`/`close`/`toggle`/`isOpen`, `setToggleKey`/`setToggleGamepadButton`/`setToggleEnabled`, `addLine`/`addStat`/`addHeader`/`addBlank`/`addSeparator`, `setFooter`, `setScreenSize`, `setAnchor`, `recalculateLayout`, `update`, `draw(VectorBatch&)`. Disable toggling while modal menus own input.
- **`UIProgressBar`**: `setProgress`/`setValue(cur, max, min)`, `setOrientation`, `setBarStyle`, `setFrameStyle`, `setLabelLayout`, `setValueDisplay`, `setColors`/`setAutoColorByProgress`, `setBlinkWhenCritical`, `setSmooth`, `getPreferredHeight()`, `update`, `draw(VectorBatch&)`.
- **`UIFloatingCallout`**: zero-alloc hot-path setters `setTitleCStr`/`setSubtitleCStr` + `drawAnchoredNameplate(...)`; `setAnchorWorldPos`, `setDistanceFade`, `setAlpha`/`setAlphaTarget`/`setAlphaSmoothRate`, `setTheme`/`applyNameplateStyle`, `draw(VectorBatch&, Camera2D&, w, h)`.

---

## Notification Components (`thengine/ui/UINotification.h`)

Umbrella header `UINotification.h` includes all notification components plus `UIVectorFrame.h` and `UITextLayout.h`. All components below are **non-modal** (`shouldUpdate() == true`, never steal input).

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `UIStatusBanner` | `thengine/ui/UIStatusBanner.h` | `Current` | Sticky, non-queued status strip with fixed buffer (`kMaxTextChars = 160`, zero-alloc). |
| `UIHUDAlert` | `thengine/ui/UIHUDAlert.h` | `Current` | Single-slot instant high-priority alert with synchronous SFX (`HUDAlertSeverity`: `ActionDenied`, `Warning`, `Critical`). |
| `UIToastNotification` | `thengine/ui/UIToastNotification.h` | `Current` | Queued HUD toast strip (fade-in → hold → fade-out, priority prepend/interrupt, word-count auto duration). |
| `UIRollingNotification` | `thengine/ui/UIRollingNotification.h` | `Current` | Frameless multi-row status feed with duplicate coalescing (`xN`) and pre-allocated row buffer. |
| `UIModalTimedNotification` | `thengine/ui/UIModalTimedNotification.h` | `Current` | Centered, timed multi-line comm panel (despite the name, **non-modal**). |

### Essential Methods & Constraints

- **`UIStatusBanner`**: `setScreenSize`, `setTopY`, `setColors`, `setText(std::string_view)`, `clear()`, `isVisible()`, `draw(VectorBatch&)`.
- **`UIHUDAlert`**: `setAudio`, `show(text, severity, duration=1.2f)`, `coalesce(prefix, text, severity, duration)` (in-place update without replaying SFX), `clear`/`clearIfPrefix`, `draw(VectorBatch&)`. (`AlertType` is a `@deprecated` alias for `HUDAlertSeverity`.)
- **`UIToastNotification`**:
  - Recommended: `queueToastEx(ToastItem)` / `queuePriorityToastEx(ToastItem, interruptCurrent)` with explicit `ToastCategory` (`Info`, `Warning`, `Hazard`, `Reward`, `Success`, `Milestone`) and optional `headerTag`.
  - Legacy compatibility: `queueToast(...)` / `queuePriorityToast(...)` (`ToastCategory::Auto` infers header tag and pulse from colors).
  - Note: `render(Renderer*)` is a no-op (`ActiveRenderObject` compatibility); draw with `draw(VectorBatch&)`.
- **`UIRollingNotification`**: `setAudio`, `push(text, color, sound=nullopt, coalesceDuplicates=true)`, `setMaxRows`, `setAlign`/`setStack`, `clear`, `draw(VectorBatch&)`.
- **`UIModalTimedNotification`**: `show(text, duration=5.0f, textColor, borderColor)`, `clear`, `setScreenSize`, `setTextScale`, `setMaxContentWidth`, `isShowing()`, `draw(VectorBatch&)`.
