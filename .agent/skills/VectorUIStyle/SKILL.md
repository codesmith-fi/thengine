---
name: VectorUIStyle
description: >-
  Enforce 80s industrial vector / tactical CRT aesthetic for Voidstrike UI,
  dialogs, and HUD. Use when creating or modifying UI components, dialogs,
  HUD overlays, or text rendering.
disable-model-invocation: true
---

# Vector & UI Style Guide

This is a game-specific style, not a mandatory visual style for thengine or its other games. The Voidstrike paths and types below are dependent-game examples, not engine APIs. For reusable vector UI components, consult the [engine UI API](../../../docs/API/UI.md).

Voidstrike UI is hard-edged industrial CAD / tactical CRT: vector strokes, chamfer
panels, monospace telemetry. No glossy/rounded CSS panels, soft bitmap skins, or
invented palettes.

Layer / Host / MVC placement is **out of scope** — see SpareTheCombatLayer.

## Checklist

1. Reuse `voidstrike::ui::CadGlyphRenderer` / `ShipSchematicRenderer` before drawing new chrome.
2. Dialogs share `kCyan` / `kWarn` / `kAlert` / `kGold` (+ dim/glow variants) from existing dialogs.
3. Labels: ALL-CAPS with `//` / `///` telemetry prefixes (`/// HULL CAD-VIEW`, `CAD.GRID: 10m`).
4. No bitmap window skins — procedural `VectorBatch` strokes/fills only.
5. Viewport-relative anchors + opaque chamfer panels as in ShipStatus / Market.

## Reference implementations

- `voidstrike/src/ui/CadGlyphRenderer.h` / `.cpp` — `drawChamferBox`, `drawDiagonalChamferBox`, item/cargo glyphs
- `voidstrike/src/ui/ShipSchematicRenderer.h` / `.cpp` — `drawHullSchematic`, `drawHullWorld`
- `voidstrike/src/ui/ShipStatusDialog.cpp` — palette, CAD frame, selection pulse + corner brackets
- `voidstrike/src/ui/MarketDialog.cpp` — shared palette / chamfer cards

## Visual language

- **Edges:** Sharp 90°/45° chamfers via `CadGlyphRenderer::drawChamferBox` (or diagonal). Stroke ~1.0–1.5f; thicker only for glow/select.
- **Chrome:** Opaque dark chamfer panels (`kPanelBg`) + L-ticks / corner brackets / segmented bars. Filled panels OK when matching dialog opacity (no starfield bleed).
- **Type:** `VectorBatch::drawVectorText`, monospace tone, short military/telemetry copy.
- **Grids:** Subtle dotted lines, hash marks, axes, crosshairs when a blueprint view needs them.

## Color

- **Dialogs:** Reuse shared constants — do not invent hexes:
  - Cyan `Color(80, 225, 255)` (+ dim/glow): primary chrome, shields, nav, allied
  - Warn `Color(255, 170, 70)` / Gold `Color(240, 210, 100)`: cargo, fuel, warnings, selected tabs
  - Alert `Color(255, 80, 80)`: hull damage, critical, hostile/reject
  - Green `Color(120, 245, 170)`: healthy / ready secondary status
  - Bg: `kPanelBg(6, 14, 22, …)` / `kCardBg` — never light marketing greys
- **HUD bars:** `HudLayer`-local colors are fine for in-flight gauges; dialog chrome stays on the shared palette above.

## Selection

Match ShipStatus: selected cards use brighter border, brief pulse/glow, and corner brackets — not soft drop-shadows or rounded highlights.

## Constraints

- Prefer existing dialog draw helpers over new ad-hoc chrome.
- Layout: screen/viewport-relative anchors (ShipStatus / Market / Galaxy CAD cards).
