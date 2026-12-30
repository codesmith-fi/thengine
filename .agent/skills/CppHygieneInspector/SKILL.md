---
name: CppHygieneInspector
description: >-
  Enforce C++20 hygiene for thengine and dependent games: max ~40–50 line methods, no
  nested/mega lambdas, std::span/string_view/ranges, [[nodiscard]], no hot-path
  heap (update/draw), const& params, disciplined auto. Use when writing or
  reviewing C++ (.h/.hpp/.cpp), refactoring AI output, inspecting update()/draw()
  loops, or cleaning nested auto-lambda / novel-length functions. On-demand only.
disable-model-invocation: true
---

# C++ Hygiene Inspector

Opinionated C++20 checklist for this repo. Do not break the frozen public API to satisfy a style preference; game-specific names below are illustrative. Targets AI failure modes (mega-methods,
nested `auto` lambdas, hot-path allocs) — not a language textbook.

Layer / MVC placement is **out of scope**. Cross-link only:
- [SpareTheCombatLayer (external game pattern)](../SpareTheCombatLayer/SKILL.md)
- [docs/Architecture.md](../../../docs/Architecture.md)
- [Public API reference](../../../docs/API/README.md)

## When to use

- Writing or reviewing `.h` / `.hpp` / `.cpp` under `engine/`, demo applications or dependent games
- Diffs that grow hotspots, `update()` / `draw()`, or multi-step logic
- Cleaning AI output with nested lambdas / mystery `auto` / heap in loops

## Local style anchors

| Signal | Pattern here |
|--------|----------------|
| Naming | Types `PascalCase`; methods/vars camelCase; members `m_`; constants `kName` |
| Helpers | Short public API + private methods + anon-namespace free functions (`OrbitAutopilotController`) |
| Ownership | `unique_ptr` exclusive; `shared_ptr` for explicitly shared assets, GPU resources, clips or UI/layer lifetime; raw **non-owning** (`Host*`) |
| Optional | `std::optional` for absent values |
| Errors | `try`/`catch` for parse/IO only — **not** sim/control-flow |
| Vecs | `thengine::Vector2` (and similar small trivially-copyable) may pass by value |

## Checklist

```
CppHygieneInspector:
- [ ] 1. No mega-methods / nested lambdas
- [ ] 2. C++20 idioms (span / string_view / ranges / nodiscard)
- [ ] 3. Realtime / memory hygiene (hot path)
- [ ] 4. Encapsulation / auto clarity
- [ ] 5. Header / ownership / no god-class growth
- [ ] 6. Exit criteria pass
```

### 1. No mega-methods / nested lambdas

**Reject when any are true:**
- Function body ~**>40–50 lines** of logic (divide and conquer; split for reusability)
- Nested lambdas, chained `auto` lambdas as control flow, or multi-screen lambda bodies
- Lambda longer than **1–3 lines** that is not a trivial `std::ranges` / algorithm helper

**Prefer:** clearly named **private methods** / anon-namespace helpers. Never nested auto-monsters.

```cpp
// BAD — mega-method + nested autos
void refresh() {
  auto stepA = [&]() {
    auto stepB = [&]() { /* dozens of lines */ };
    stepB();
  };
  stepA();
}

// GOOD — short ranges lambda + named helpers
namespace {
[[nodiscard]] bool canInstall(const Host &h, int slot) { /*…*/ }
}
void ShipStatusDialog::refreshContent() {
  auto ready = [](const Slot &s) { return s.free && s.powered; }; // 1 line OK
  if (!canInstall(*m_host, m_selectedSlot)) return;
  applyInstall(*m_host, m_selectedSlot);
}
```

Shape to match: `OrbitAutopilotController` — short public `update`, private helpers, anon-namespace math.

### 2. C++20 idioms

- Prefer `std::span` and `std::string_view` for buffers/text — avoid copies/allocs
- Prefer `std::ranges` algorithms over index loops when clarity holds
- Put `[[nodiscard]]` on state checks and pure computation / query / factory returns
- Use `std::optional` freely where neighbors do; **do not invent concepts** unless the touched area already has them

```cpp
// BAD
std::string label = buildLabel(cfg);          // copy when view suffices
for (size_t i = 0; i < v.size(); ++i) …
bool ok = checkReady(); (void)ok;             // discarded state check

// GOOD
void apply(std::string_view name, std::span<const float> samples);
std::ranges::any_of(slots, [](const Slot &s) { return s.free; });
[[nodiscard]] bool isReady() const noexcept;
```

### 3. Realtime / memory hygiene (hot path)

In `update()` / `draw()` (and callees on that path):

**Reject:**
- Heap: `new`, `std::make_shared`, `std::make_unique` for per-frame junk
- `push_back` / `emplace_back` without prior `reserve` (or stable preallocated storage)
- `std::format` / `std::string` building / concatenating every frame

**Params:** pass vector types and state objects as `const&` (or `&` when mutating). Pass **by value** only if small trivially copyable (`thengine::Vector2`, similar).

```cpp
// BAD — hot path
void CombatLayer::update(float dt) {
  auto msg = std::format("hp={}", hp);   // alloc
  m_enemies.push_back(spawn());          // growth without reserve
  void step(State s);                    // fat state by value
}

// GOOD
void step(const State &s, thengine::Vector2 offset);
// Pre-size / reuse buffers outside the per-frame path
```

### 4. Encapsulation / `auto` clarity

- `auto` **only** when the type is obvious (`make_unique`, iterators, casts) or truly unspeakable
- **Reject** mystery `auto` whose return type is unclear inside the function
- Prefer explicit types on public/header APIs and non-obvious returns
- Never return `auto` from a header-declared API when the concrete type is the contract

```cpp
// BAD
auto result = computeCourse(*ship, *body);  // what is result?

// GOOD
Course result = computeCourse(*ship, *body);
auto ship = std::make_unique<Ship>(spec);   // obvious
for (const auto &body : sector.bodies()) …  // iterator OK
```

### 5. Header / ownership / god-class

- Headers: `#pragma once`; forward-declare pointer/ref members; no multi-screen bodies in headers
- Ownership: no raw **owning** pointers; match neighbors; clear who deletes what
- Do not grow `CombatLayer.cpp` or other >~800–1000 LOC hotspots with feature bulk — extract (**placement** → SpareTheCombatLayer)
- No exceptions as normal control flow in sim/UI update paths
- Comments: purpose / invariants only — do not narrate

## Reject patterns (quick)

| Reject | Prefer |
|--------|--------|
| Method >~40–50 lines / novel of steps | Private methods / anon-namespace helpers |
| Nested or >3-line control-flow lambdas | Named helper; 1–3 line ranges predicate only |
| Mystery `auto` / `auto` at public API | Explicit type |
| Hot-path `new` / `make_shared` / `format` / unreserved growth | Preallocated buffers; `string_view` / `span` |
| Fat state by value | `const&` (value only for `thengine::Vector2`-scale) |
| Feature piled onto CombatLayer / huge dialog | Extract; SpareTheCombatLayer |
| Owning raw pointer / fat header include for `T*` | `unique_ptr` / forward decl |
| `throw` to skip a sim frame | Early `return` / flags / `optional` |

## Exit criteria

**Pass when all are true:**
- Methods stay ~≤40–50 lines; complex logic lives in named helpers
- Lambdas are 1–3 line algorithm helpers only — no nested auto-monsters
- `span` / `string_view` / ranges / `[[nodiscard]]` used where they fit
- No heap / string-build / unreserved growth on `update`/`draw` paths
- Params are `const&` (or small trivially-copyable by value); `auto` is obvious
- Headers lean; ownership clear; hotspots did not absorb a feature without extraction

**Reject / send back when any are true:**
- Mega-method or nested/chained `auto` lambdas as structure
- Hot-path allocations or string formatting
- Unclear `auto` hiding important types
- God-class growth / owning raw pointers / header bloat / exception-as-control-flow
