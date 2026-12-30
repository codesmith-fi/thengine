# User interface

[API index](README.md) · [Input](Input.md)

There are two UI paths. Keep existing applications compatible, but use
`thengine::ui::UIComponent` for new vector-based interface components.
Do not assume the desktop widgets automatically implement touch gestures.

## Modern vector UI (thengine::ui)

[UIComponent.h](../../engine/include/thengine/ui/UIComponent.h) defines
bounds, visibility, focus, enablement and optional background. Update
components using `update(Input::handle(), dt)` (or the base's convenience
overload where exposed). Draw through an active VectorBatch in screen space,
using each component's draw interface.

| Header / type | Responsibility |
| --- | --- |
| NavigableMenu | Item IDs, labels, status, details and columns; move/select, enable items, menu chrome and callbacks. |
| UIProgressBar | Fraction or bounded value, segment/style, orientation, labels and value display. |
| UIVectorFrame | Vector outlines and chamfered frame geometry. |
| UITextLayout | Measure and wrap text; inspect overloads for fixed-buffer and string-based workflows. |
| UIFloatingCallout / UIAnchoredCallout | Labels and world-object anchors, leader lines, body text and themes. |
| UIHUDAlert | Severity-based transient HUD alert, optional audio cues. |
| UIToastNotification | Queued/priority toasts, dismissal, top/bottom anchoring. |
| UIRollingNotification | Rolling feed with row capacity, lifetime/fades, optional sound. |
| UIStatusBanner | Persistent screen status; set text, clear, update and draw. |
| UIModalTimedNotification | Timed modal-style overlay with fade/hold phases. |
| UINonModalDialog | Configurable dialog lines, footer, screen anchoring and open/close state. |

`UINotification.h` is a convenience include for notification types.
For a minimal HUD:

```cpp
thengine::ui::UIProgressBar bar(20, 20, 260, 24, "Energy");
bar.setValue(75, 100);
bar.update(thengine::Input::handle(), dt);
// Between vectors.begin(screenCamera) and vectors.end():
bar.draw(vectors);
```

Create components once; update text/layout only when it changes. Set screen
size on components that request it after resize. Decide input ownership
before passing gestures to the world, keep touch buttons away from transient
browser chrome, and supply usable touch target sizes on small screens.

## Legacy UI (thengine)

`UIWidget` is deprecated in favor of UIComponent. `UIWindow` owns widgets,
`UIButton` provides a button, and `UIManager` registers windows.
`UICommandEvent` carries a command string. These remain public for older
applications; do not remove or change their contracts to modernize a game.

For actual touch-aware UI routing, see the two demos linked in [Input](Input.md).
