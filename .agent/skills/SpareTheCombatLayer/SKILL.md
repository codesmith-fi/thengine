---
name: SpareTheCombatLayer
description: >-
  Keep domain logic out of CombatLayer via Host interfaces, thin OrbitGate-style
  wiring, and sim controllers. Use when touching CombatLayer, placing a new
  feature near combat, extracting from CombatLayer, wiring a dialog that would
  depend on CombatLayer (ShipStatusDialog / MarketDialog / station UI),
  reviewing LOC growth on CombatLayer.cpp, or adding a sim controller /
  OrbitGate-style gate.
disable-model-invocation: true
---

# Spare The Combat Layer

Game-specific on-demand gate for features, extracts, and PR review near combat hotspots. The Voidstrike paths and types below are examples from a dependent game, not files or APIs in the thengine repository. Apply this pattern only to a game that owns the corresponding domain.
`CombatLayer` is an **orchestrator + presenter bridge only** — not a domain dump.

Authoritative rules: cite, do not paste —
- [docs/Architecture.md](../../../docs/Architecture.md)
- [Core API and game lifecycle](../../../docs/API/Core.md)

## Checklist

Copy and track:

```
SpareTheCombatLayer:
- [ ] 1. Domain ownership
- [ ] 2. Mutation path
- [ ] 3. No hardware in sim
- [ ] 4. Boy Scout / net LOC on CombatLayer
- [ ] 5. Dialog never takes CombatLayer*
- [ ] 6. Thin gate + controller in src/sim/
- [ ] 7. Exit criteria pass
```

### 1. Domain ownership

Where does the logic belong? Prefer packages over `CombatLayer.cpp`:

| Concern | Home |
|---------|------|
| Economy / pricing | `src/economy/` |
| Player / wallet / clearance | `src/session/` or `PlayerSession` |
| Sector / navigation / flight sim | `src/galaxy/` or `src/sim/` |
| Quests / missions | `src/contracts/` |
| Station services | station service managers (not layer methods) |

### 2. Mutation path

- Player assets → `PlayerSession` (or dedicated session/campaign models)
- Market stock → `StationEconomy` / `StationServiceManager`
- Never invent parallel inventory / wallet / fuel state on the layer or dialog

### 3. No hardware in sim

Domain / `src/sim/` controllers **never** poll keyboard, mouse, touch, gamepad, renderer, SDL, or audio.
Pass **intent flags** from the orchestrator (e.g. `dockPressed`, `togglePressed`, `manualControlActive`).

### 4. Boy Scout / LOC ceiling

Hotspots: `CombatLayer.cpp`, `ShipStatusDialog.cpp`, other >800 LOC files.

- Do **not** add a substantive feature to `CombatLayer` unless net LOC on that file **decreases or holds** via extraction.
- `.cpp` >1000 LOC → decompose before merge; approaching 800 → extract first.

### 5. Dialog Host pattern

Dialogs **must never** take `CombatLayer*`. Immediate reject.

Depend only on domain models / services, or a small **Host** interface that `CombatLayer` implements:

- Hosts: `voidstrike/src/ui/*Host.h` (`ShipStatusHost`, `MarketHost`, `StationHost`, …)
- Dialog holds `Host*`, calls virtuals for session, ship snapshot, toasts, SFX
- Outer-world actions (undock, warp, toast) → Host method, callback, or action intent — not layer includes

### 6. Thin gate + controller (`src/sim/`)

Mirror the existing pattern:

1. **Controller** in `voidstrike/src/sim/` owns domain state + per-frame update
2. **Gate struct** carries frame intents / eligibility flags from the layer (no hardware)
3. **Frame output** (optional) returns presentation/flight commands for the layer to apply
4. **CombatLayer** only: build gate → `controller.update(...)` → apply output / hooks

Reference implementations:

| Piece | File |
|-------|------|
| Orbit gate + controller | `voidstrike/src/sim/OrbitAutopilotController.h` |
| Warp controller | `voidstrike/src/sim/WarpController.h` |
| Docking gate + hooks | `voidstrike/src/sim/DockingController.h` |
| Orchestrator members / Host impl | `voidstrike/src/states/layers/CombatLayer.h` |
| Dialog Host surface | `voidstrike/src/ui/ShipStatusHost.h` |

Layer wiring examples: `CombatLayer::makeOrbitGate()`, `makeDockingGate()`.

### 7. Exit criteria

**Pass when all are true:**

- New/changed domain logic lives outside `CombatLayer` (or is a one-line route into a controller)
- No dialog/overlay constructor or setter takes `CombatLayer*`
- Sim controller has zero input/render includes; gates carry intent
- Net LOC on `CombatLayer.cpp` did not grow for a feature add (Boy Scout)
- Persistence / station commerce not inlined on the layer

**Reject / send back when any are true:**

- Business rules, eligibility, or sim math landed in `CombatLayer` methods
- `CombatLayer*` passed into UI
- Hardware polling inside `src/sim/`
- Feature piled onto a hotspot without extraction
- Duplicate authoritative player/station state on view/layer

## PR review one-liner

> Domain in package/`src/sim/`; layer builds gate + applies output; dialogs talk to Host — spare the combat layer.
