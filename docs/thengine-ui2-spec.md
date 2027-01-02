# UI v2 Architecture and Implementation Specification

**Project** thengine · **Parent** TASK-379 · **Status** Decisions approved for implementation. Implementation and release acceptance remain open.

## 1. Purpose and scope

Deliver a reusable, game-first C++20 interface framework in thengine. A game supplies screens, content, commands and policy. A theme can change typography, materials and approved arrangements without recompiling a widget. Use Emberborn as the reference consumer and synthetic data for repeatable UIBox tests. Keep all framework and validation tasks in thengine. Production rollout to individual games remains voluntary.

Use the two concept sheets on comment 940 as visual references. Forged Iron & Ember uses dark iron, warm amber, rivets and moss green. Obsidian, Parchment & Antique Brass uses polished dark surfaces, brass ornament, serif type and sapphire focus accents. Prove that the same widget tree and actions support both.

## 2. Build and compatibility boundary

Expose engine/include/thengine/ui2/ and keep implementation under engine/src/ui2/. Provide UI.h plus focused headers. A consumer links thengine_ui2 explicitly. When enabled in a parent build, make the target available without forcing unused UI2, galleries or optional libraries into a legacy default build. Gate UIBox separately. With UI2 disabled, the engine and existing applications still build. Preserve legacy fonts, menu input, rendering order and visual defaults.

## 3. First delivery and collaboration

1. TASK-422 owns the initial build change and the core, layout and input header contracts. Review and record one accepted commit. Avoid concurrent edits to those headers before the gate.
2. TASK-423 exercises the smallest complete lifecycle in a headless UIBox process. One root and child, two independent contexts, typed references, queued input and clean destruction are enough.
3. After that gate, TASK-424 through TASK-428 can proceed independently. Coordinate shared header changes through the contract owner. Use one task branch and worktree per change. No automatic merges or task closure.
4. Integrate Materials, Typography Gallery, Golden Inventory and Golden Masteries in that order. Develop input and layout inspection alongside the features they inspect.

## 4. Runtime ownership and frame order

UIResources owns shared caches. UIContext owns a viewport, screen tree, focus scopes, transfers, input policy and events. UIRenderer executes the ordered DrawList. Keep GPU-free layout and input tests possible through fixture resources.

Read physical input once. Assign devices to contexts. Resolve pending geometry before hit testing. Dispatch each event, apply safe deferred mutations, restore valid focus and retain consumed physical input through release. Deliver typed application events. Map only eligible remaining input to gameplay commands. Advance simulation, synchronize presentation data, update transitions, measure dirty subtrees, arrange and paint. Keep referenced GPU resources valid until safe retirement.

## 5. Component API contract

- Typed create/add/find/require operations return checked references. Missing optional lookup returns an empty result. Required lookup reports the screen, ID and expected type. A stale or foreign reference cannot resolve to a recycled object.
- Widget exposes identity, visibility, enabled state, style, variants, layout, bounds and focus requests. Focus and capture owners arbitrate requests. Attach, detach, measure, arrange, event and paint hooks support custom widgets. Opt into continuous updates only when needed.
- Use change-aware setters for gauges and labels, keyed updates for collections and bind-on-demand rows for virtualized lists. Clear obsolete row state on reuse. The application owns the lifetime of source data.
- Prefer typed queued actions, value changes, selection changes and transfer intents carrying context and stable source IDs. Defer tree mutation until the current event path is complete. Restrict callbacks to safe local work.
- Expose the same validated properties through C++ and the declarative registry. JSON is the initial interchange format. Concrete method signatures, file schemas, tuning values and batching keys are implementation details to review in their owning tasks.

## 6. Reference interactions

**Inventory** uses character, backpack and details regions. Show three columns when wide, backpack plus tabbed character/details at medium width, then one tabbed region when compact. Use available logical container space. Preserve the selected item and reveal its active tab. Compare values with application-supplied positive, negative or neutral meaning independently of numeric direction.

**Transfer** starts from a pointer threshold, controller pick-up or keyboard action. Capture the initiating contact if applicable. Preview eligible targets through application policy. Confirm once against current source identity and target eligibility. Cancel on invalidation, focus loss or disruptive reflow. Outside release cancels. Closing or replacing a scope releases capture before locking its successor.

**Masteries** uses navigable nodes and connections in a zoomable canvas, with anchored controls outside the transform. Reveal focused nodes. The same transform governs drawing, hit tests and tooltips.

**Reference boundary** maps existing equip and unequip intents in the controller. No change to PlayerCommand, WorldState or GameEvent is authorized here. Keep synthesized sounds and rules in Emberborn. Exercise Legacy, Journal, run menu and HUD behavior through reference fixtures and an isolated integration build.

## 7. Definition of done

All core tasks through TASK-446 require recorded evidence. Validate UI2 ON/OFF, native and WebGPU, headless behavior, renderer-generated captures, two themes, invalid reload recovery, controller and keyboard reachability, pointer cancellation, scale changes and legacy compatibility. Track measured and arranged counts, atlas pressure, cache hits, geometry, draw calls and pipeline switches. Distinguish real hardware observations from synthetic tests. Never use desktop screenshots. Keep later extensions outside the core acceptance gate.

## 8. Locked decision — UI v1 compatibility and UI v2 coexistence

- Deprecate UI v1 in documentation only, without compiler warnings or a scheduled removal date. Retain the original implementation in maintenance mode. Preserve public APIs, defaults, appearance, rendering and input behavior. Existing games must build and run unchanged.
- Develop new UI capabilities in an independent `thengine::ui2` namespace. Neither version may depend on the other. Shared engine services may receive backward-compatible additions only.
- Support both versions in one application. The game controls input routing and draw order. Migration is explicit and voluntary, one screen at a time. UI v2 must not implicitly capture global input or leak render state.

## 9. Locked decisions — UI v2 architecture and scope

- Use a retained-mode hybrid with one persistent widget tree per UI context. Declarative layouts and programmatic C++ construction share the same widgets, layout, styling, input and rendering. Support dynamic content and custom drawing within that tree.
- Configure appearance and layout externally. Keep C++ composition available for all screens. Leave room for richer declarative bindings later. A full UI scripting language is outside the initial scope.
- Give widgets stable identities independent of style, geometry and display order. Support stable slot paths for fixed grids and data keys for reorderable lists so focus can follow the intended target.
- Use combinable dirty flags (None = 0, Style, Measure, Layout, Paint, Children) and cache reusable results. Invalidate dependent work when inputs change.
- Combine textures and nine-slice frames with procedural drawing and shader layers.
- Support runtime theme switching and development hot reload while preserving valid interaction state. Start with resource caching and safe fallback. Live reload must not block foundational work.
- Build UIBox as a component gallery first. Consider an editor later if needed.
- Prioritize games. Keep text input, scrolling, split panes and focus management reusable in tools such as MiniDAW.

## 10. Locked decisions — component responsibilities and responsive structure

- Widgets hold identity, content, structure, layout data, style references and semantic state. Use combinable WidgetState flags. Interaction services own transient states such as focus and pointer capture. Propagate dirty flags according to dependencies.
- Themes provide inheritable styles, named layers and deterministic state overrides. Keep application-defined variants separate from interaction state. StyleResolver resolves appearance and metrics. Painters produce a DrawList. Custom drawing belongs to presentation and respects local transforms and clipping.
- Compose reusable behaviors. Route semantic UI input to behaviors, which emit application-defined actions. The application owns bindings, gameplay rules and input policy (pass through, consume handled input or exclusive routing). Input capture does not imply pausing simulation.
- Distinguish widget identity, data key and current index. Support focus retention by widget, data key or position with deterministic fallback when the target disappears.
- Adapt screen structure to available space. Inventory must support three panels, two panels and a single tabbed view while retaining relevant state and access to actions.

## 11. Locked decisions — layout and controlled theme variants

- Use constraint-based Measure and Arrange in logical UI units with separate DPI and user scaling. Support content sizing, flexible shares, explicit bounds and aspect ratios.
- Share flexible sizing between Row and Column. Provide Grid, Overlay, Anchor with safe areas, Canvas with free positioning, pan and zoom, ScrollView and virtualized ListView. Add Split later for tools.
- Use container breakpoints based on stable parent-provided space with a deterministic default. AdaptiveLayout reuses component instances across variants. Preserve selection, scroll and valid focus. Never leave focus on a hidden target.
- Keep layout and theme separate. Themes may override exposed metrics and change structure through named layout variants under the screen's semantic contract. Preserve widget identities, required functionality and keyboard/gamepad reachability across variants.
- Cache measurement by constraints and relevant dependencies. Propagate measurement changes only where sizing depends on them. Arrangement alone does not invalidate style. Re-resolve affected styles when responsive style inputs change. Paint does not trigger layout.
- Share coordinate transforms and clipping across drawing, hit testing, focus, tooltips and drag/drop.
- Before Emberborn migration, validate responsive Inventory and Canvas/Anchor Masteries in UIBox. Provide a layout inspector with bounds, constraints, focus, clipping and cache/invalidation counters.

## 12. Locked decisions — screen contracts and theme boundaries

- The application owns the Screen Contract. Declare named regions, compatible content, required, optional or conditional presence, continuous visibility and per-input reachability independently. Themes cannot alter identities, data keys, action bindings, game rules, input policies, modal locks or accessibility minima. No executable theme scripts or direct game data access.
- Expose bounded metrics and explicitly customizable regions. Themes can select or supply compatible LayoutVariants. Select ResponsiveVariants separately by available space. Allow partial overrides and inheritance. Decorative elements are non-interactive, non-focusable and transparent to hit testing by default.
- Version schemas, contracts and theme packages independently. Validate structure and resources, contract compliance, geometry and navigation. Use validated inherited or game defaults and neutral visual fallbacks. Stage hot reload transactionally and retain the working UI on failure.
- Use configurable breakpoint hysteresis in logical units. Start deterministically and respect hard fit constraints immediately. Restore focus within the active scope, revealing the relevant tab when appropriate, then use a valid fallback. Update navigation before the next input. Cancel active drags safely on disruptive structural changes without committing a drop.
- Run Golden Inventory first in UIBox, including threshold jitter, focus, layout overrides, fallback, hot reload and invalidation tests. Follow with Golden Masteries for Canvas transforms, clipping and anchored controls.

## 13. Rendering direction — procedural and bitmap layers

Treat procedural 2D drawing through the existing thengine VectorBatch as a first-class UI v2 layer source. Prefer procedural construction for reusable geometry and decoration to minimize prebuilt bitmap assets. Support bitmap assets, atlases and sliced textures alongside vector drawing, including interleaved layers within the same component. Preserve visual order across rendering paths.

## 14. Locked decisions — procedural materials and geometry reuse

- Use reusable, inheritable material recipes and named, ordered layers including content. Support procedural frames, per-corner shaping, anchored decorations, 3/9-slice atlas regions, stretch/tile/mirror, generated surface textures and registered effects with validated parameters. Resolve shared resources at load time. Keep paint transitions separate from layout.
- Derive bevels, rarity borders and glow contours from the same asymmetric frame geometry. Cache local geometry by dimensions and all shape-affecting inputs. Derive stable visual variation from theme seed, material ID and widget ID independently of gameplay RNG. Include the effective seed in geometry keys only when it affects geometry.
- Preserve painter order across vector and bitmap passes. Merge adjacent draws only when pipeline, resources, clipping and other render state are compatible. Measure path switches in UIBox.
- Support Low, Medium and High visual quality without changing layout, interaction or legibility. Keep accessibility settings independent. Compare Procedural, Bitmap and Hybrid side by side in UIBox, including geometry, draw calls, resource use and available timing counters.

## 15. Locked decisions — typography and text rendering

- Default to runtime raster atlases from TTF and supported OTF fonts. Support opt-in vector fonts and leave room for SDF/MSDF. Use semantic text roles, font families, UTF-8, fallback, kerning and an extensible shaping interface. Preserve source casing by default. Defer advanced shaping, BiDi, broad CJK support and full editing/IME beyond Golden Inventory.
- Use one TextLayout result for measurement and painting, including baselines, positioned glyphs and inline objects. Support wrapping, ellipsis, clipping, scrolling and bounded shrink-to-fit. Offer a RichText builder and restricted markup. Support tabular digits and reserved numeric widths.
- Resolve inline action keycaps from bindings, device glyph set and scale. Separate visual keys from layout metrics. Invalidate measurement only when measured width, ascent, descent or baseline changes.
- Cache fonts, glyphs and text layouts separately. Budget atlas pages and pin referenced resources through draw submission and safe GPU retirement. Never evict or overwrite glyphs still in use.
- Include a Typography Gallery in UIBox covering scaling, fallback, wrapping, alignment, inline keycaps and cache diagnostics.

## 16. Locked decisions — input, focus, transfers and local co-op readiness

- Adapt thengine Input into pointer, semantic action, scroll and text events. Share configurable bindings with keycaps. Distinguish focus traversal from tab switching. Track the last meaningful input modality, ignoring idle pointers and stick drift. Configure dead zones, hysteresis and navigation repeat.
- Route events by active scope and policy. Preserve press ownership through release. Consumed physical input must be excluded from Emberborn DeviceInput-to-PlayerCommand mapping in the same frame, including alternate mappings. Keep unrelated gameplay input available under the active policy. One Cancel resolves one eligible operation.
- Keep focus, hover, selection, capture and activation distinct. Use nested focus scopes and modal locks. Prefer explicit links, then container navigation, then spatial navigation with deterministic fallback and configurable boundaries.
- Capture by pointer contact. Use one TransferSession across mouse, keyboard, controller and future touch gestures. Application policy previews valid targets. Emit device-independent TransferIntent requests. The game validates and commits changes. Cancel safely on interruption or invalidation. Before locking a new modal, cancel conflicting transfers and release their captures. Never implicitly drop items into the world.
- Reserve independent UIContext instances for local co-op with assigned devices, viewports, focus, modality, modal stacks and transfers. Share graphics resources. Full local multiplayer is outside initial acceptance.
- UIBox order: Materials, Typography Gallery, Golden Inventory, Golden Masteries. Develop Input & Navigation Inspector alongside them. Test synthetic events separately from physical device validation.

## 17. Locked decisions — public API, ownership and delivery

- Build a separate C++20 thengine_ui2 target with THENGINE_BUILD_UI2 default ON. Only UI v2 depends on thengine. Keep public headers SDL-free. Exclude unused UI2 targets from legacy consumer default builds and isolate optional dependencies.
- UIResources shares caches. UIContext owns a tree and interaction services. UIRenderer consumes ordered DrawLists. Use typed fluent WidgetRef<T> with context identity, index and generation checks on access. Never retain raw widget pointers across dispatch, update or reload.
- Favor shallow component composition, typed queued application events and optional local callbacks. Defer structural mutations to event boundaries. Use change-aware setters, keyed collections and virtualized sources. Share registry metadata, validation and factories between C++ and declarative construction. Support application widgets and headless tests.
- Freeze core, layout and input header contracts in one small reviewed change before parallel implementation. Start with the smallest headless UIBox slice.

## 18. Implementation dependency map

Each row lists direct prerequisites. TASK-379 is the coordination parent and stays open during implementation. Storysmith dependencies are recorded as task references in both directions. The first 25 tasks form the core release. The last three are independent follow-up tracks after their listed prerequisites.

| Task | Deliverable | Depends on |
|---|---|---|
| TASK-422 | Module boundary and public contract freeze | None |
| TASK-423 | First headless UIBox slice | TASK-422 |
| TASK-424 | Widget lifecycle, registry and event queue | TASK-423 |
| TASK-425 | Measure, arrange and shared coordinates | TASK-423 |
| TASK-426 | Ordered UI rendering and clipping | TASK-423 |
| TASK-427 | Input adapter, routing and context isolation | TASK-423 |
| TASK-428 | Font resources and raster glyph cache | TASK-423 |
| TASK-429 | Theme compiler and material recipes | TASK-424 |
| TASK-430 | ProceduralFrame and geometry cache | TASK-426 |
| TASK-431 | Atlas slices and hybrid painting | TASK-426, TASK-429 |
| TASK-432 | UIBox Materials comparison | TASK-430, TASK-431 |
| TASK-433 | TextLayout, rich content and keycaps | TASK-425, TASK-427, TASK-428, TASK-429 |
| TASK-434 | UIBox Typography Gallery | TASK-432, TASK-433 |
| TASK-435 | Focus scopes, modals and navigation inspector | TASK-424, TASK-425, TASK-427 |
| TASK-436 | Core controls, scrolling and keyed lists | TASK-429, TASK-433, TASK-435 |
| TASK-437 | Screen contracts and adaptive layouts | TASK-425, TASK-429, TASK-435 |
| TASK-438 | Transactional theme switching and hot reload | TASK-431, TASK-433, TASK-437 |
| TASK-439 | Unified transfers and inventory controls | TASK-435, TASK-436, TASK-437 |
| TASK-440 | Golden Inventory in UIBox | TASK-434, TASK-438, TASK-439 |
| TASK-441 | Canvas, NodeGraph and timeline navigation | TASK-435, TASK-436 |
| TASK-442 | Golden Masteries in UIBox | TASK-440, TASK-441 |
| TASK-443 | HUD gauges and notification components | TASK-436, TASK-431 |
| TASK-444 | Settings and reusable tool controls | TASK-436 |
| TASK-445 | Reference integration and input regression harness | TASK-442, TASK-443 |
| TASK-446 | Native, web and legacy acceptance | TASK-444, TASK-445 |
| TASK-447 | Optional distance-field text backend | TASK-434 |
| TASK-448 | Advanced shaping and editing extensions | TASK-444 |
| TASK-449 | Touch gestures and real-device validation | TASK-440 |

## Appendix — Work packages

### TASK-422 — Module boundary and public contract freeze

Parent: TASK-379  
Track: Core / Build and public API  
Depends on: None. Start here.  
Direct successors: TASK-423

#### Scope
Add THENGINE_BUILD_UI2 default ON and thengine_ui2 linked to thengine. Keep unused subproject builds out of ALL. Freeze core/, layout/ and input/ contracts in one small reviewed commit, including lifetime, units, consumption, ownership and errors. Document the compatibility boundary.

#### Acceptance
Compile a minimal SDL-free C++20 consumer. Build with UI2 ON and OFF and check legacy linkage. Publish the accepted header commit before parallel work.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-423 — First headless UIBox slice

Parent: TASK-379  
Track: Core / Core and UIBox bootstrap  
Depends on: TASK-422  
Direct successors: TASK-424, TASK-425, TASK-426, TASK-427, TASK-428

#### Scope
Wire UIResources, UIContext, typed handles and a minimal root with one child into a headless UIBox target. Separate drawing from update. Provide deterministic fixture selection and exit status.

#### Acceptance
Create two contexts sharing resources. Reject foreign, destroyed and recycled handles and expired contexts. Dispatch, update and destroy without a window or audio.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-424 — Widget lifecycle, registry and event queue

Parent: TASK-379  
Track: Core / Core  
Depends on: TASK-423  
Direct successors: TASK-429, TASK-435

#### Scope
Add change-aware setters, fluent typed references, queued variant events, local callbacks, custom widget registration and deferred tree edits. Expose one factory and property metadata for builders and loaders.

#### Acceptance
Equivalent C++ and data-built trees expose identical IDs. Destroy a parent inside a child callback, reuse its index and reject stale access after dispatch, update and reload.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-425 — Measure, arrange and shared coordinates

Parent: TASK-379  
Track: Core / Layout  
Depends on: TASK-423  
Direct successors: TASK-433, TASK-435, TASK-437

#### Scope
Implement constraints, logical units, DPI and player scale, safe areas, baseline, dirty propagation and cached layout. Support Row, Column, Grid, Overlay and Anchor over common bounds and clip transforms.

#### Acceptance
Check fractional scales, wrap constraints and local/screen round trips. Prove a paint change causes zero measures and a local text change stops at a fixed-size ancestor.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-426 — Ordered UI rendering and clipping

Parent: TASK-379  
Track: Core / Rendering  
Depends on: TASK-423  
Direct successors: TASK-430, TASK-431

#### Scope
Execute DrawLists with VectorBatch and sprite/effect paths. Preserve transparency order, nested clips and backend limits. Add compatible engine helpers only if necessary. Track batches and resource lifetimes.

#### Acceptance
Render interleaved transparent layers with clips on native and web. Verify no leaked state, no unsafe texture resort and bounded buffer use. Count compatible merges and path switches.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-427 — Input adapter, routing and context isolation

Parent: TASK-379  
Track: Core / Input  
Depends on: TASK-423  
Direct successors: TASK-433, TASK-435

#### Scope
Adapt thengine input to pointer, action, text and scroll events. Implement binding maps, meaningful modality, analog hysteresis/repeat, contact ownership and consumption through release. Partition devices and viewports before dispatch.

#### Acceptance
Replay drift, held buttons, touch cancellation, emulation and two assigned controllers. A consumed binding cannot produce another action that frame. Unrelated gameplay input survives when allowed.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-428 — Font resources and raster glyph cache

Parent: TASK-379  
Track: Core / Text resources  
Depends on: TASK-423  
Direct successors: TASK-433

#### Scope
Reuse existing font loading primitives additively. Provide family fallback, coverage checks, raster atlas pages, vector opt-in and an extensible shaping interface. Budget pages and pin in-flight resources.

#### Acceptance
Exercise accented text, missing glyphs, repeated sizes and budget exhaustion across frames. No live UV reuse. Legacy SpriteFont and VectorBatch output remains unchanged.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-429 — Theme compiler and material recipes

Parent: TASK-379  
Track: Core / Styling  
Depends on: TASK-424  
Direct successors: TASK-431, TASK-433, TASK-436, TASK-437

#### Scope
Resolve versioned palettes, typography, bounded metrics, inherited styles, variants, named layers, state precedence and quality profiles. Cache shared materials with registered shader parameters. Separate transitions, reduced motion and semantic sound cues.

#### Acceptance
Detect cycles, invalid parameters and missing resources. Demonstrate selected, focused and rarity layers together. Hover animation changes paint only.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-430 — ProceduralFrame and geometry cache

Parent: TASK-379  
Track: Core / Procedural rendering  
Depends on: TASK-426  
Direct successors: TASK-432

#### Scope
Build asymmetric corner contours, inset bevels, layered borders, rivets, anchored ornaments and seeded surface generation. Share local geometry across instances. Keep visual RNG independent.

#### Acceptance
Test mixed chamfer, rounded and square corners with glow and rarity outlines. Verify cache hits across tint and position changes and misses for shape-changing seeds.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-431 — Atlas slices and hybrid painting

Parent: TASK-379  
Track: Core / Bitmap rendering  
Depends on: TASK-426, TASK-429  
Direct successors: TASK-432, TASK-438, TASK-443

#### Scope
Implement named atlas regions, horizontal and vertical 3-slice, 9-slice, optional centers, stretch, tile and mirror. Resolve ordered material and content layers through shared paint commands.

#### Acceptance
Check fractional DPI, tiny destinations, cropped end tiles and atlas bleed. Verify vector, image, content and overlay order with a transparent fixture.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-432 — UIBox Materials comparison

Parent: TASK-379  
Track: Core / UIBox materials  
Depends on: TASK-430, TASK-431  
Direct successors: TASK-434

#### Scope
Show Procedural, Bitmap and Hybrid side by side for the same frame and controls. Add layer toggles, quality switches and visible counters for geometry, cache hits, memory, calls and pipeline switches.

#### Acceptance
Produce deterministic program screenshots at two scales. Verify no prebuilt frame texture is required for the procedural column. Report unavailable GPU counters explicitly.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-433 — TextLayout, rich content and keycaps

Parent: TASK-379  
Track: Core / Text layout  
Depends on: TASK-425, TASK-427, TASK-428, TASK-429  
Direct successors: TASK-434, TASK-436, TASK-438

#### Scope
Share positioned runs between measurement and painting. Support kerning, casing, fallback, baselines, overflow, restricted markup and builder, tabular digits, inline icons and action keycaps.

#### Acceptance
Test wrapping, accented text, long names and fixed-width HUD values. Equal-metric glyph changes repaint only. Baseline or advance changes remeasure affected lines.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-434 — UIBox Typography Gallery

Parent: TASK-379  
Track: Core / UIBox typography  
Depends on: TASK-432, TASK-433  
Direct successors: TASK-440, TASK-447

#### Scope
Display role samples, rich text, overflow, raster and vector text, keycaps and baseline guides. Include glyph coverage, cache and atlas diagnostics.

#### Acceptance
Capture several UI scales and simulated device changes. Verify draw bounds against measured lines and document unsupported scripts and optional backends.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-435 — Focus scopes, modals and navigation inspector

Parent: TASK-379  
Track: Core / Interaction  
Depends on: TASK-424, TASK-425, TASK-427  
Direct successors: TASK-436, TASK-437, TASK-439, TASK-441

#### Scope
Implement explicit links, logical container traversal, spatial fallback, scoped restoration, modal barriers and pointer capture. Add a pre-lock cancellation hook and UIBox inspector for event routing, hit bounds, focus edges and ownership.

#### Acceptance
Replay stationary mouse plus controller, nested modals, lost focus, removed targets and text editing. Cancel resolves once. Hidden targets never own focus.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-436 — Core controls, scrolling and keyed lists

Parent: TASK-379  
Track: Core / Widgets  
Depends on: TASK-429, TASK-433, TASK-435  
Direct successors: TASK-439, TASK-441, TASK-443, TASK-444

#### Scope
Compose Label, Image, Button, Keycap, Panel, Window, Tabs, ScrollView, virtualized ListView, Tooltip, Popup and Modal. Add keyed selection, focus reveal, paging and dynamic rebinding.

#### Acceptance
Navigate a long list without a mouse. Recycling clears previous state. Scroll offsets and item identity survive sorting. Verify popup clipping and dismissal.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-437 — Screen contracts and adaptive layouts

Parent: TASK-379  
Track: Core / Adaptive layout  
Depends on: TASK-425, TASK-429, TASK-435  
Direct successors: TASK-438, TASK-439

#### Scope
Validate named regions, action reachability, layout inheritance and responsive overrides. Implement container hysteresis, shared instances, tab reveal and layout inspector. Revalidate navigation before the next event.

#### Acceptance
Exercise 3/2/1 regions at boundaries in both directions. Hard minimums override hysteresis. Invalid variants fall back. Inspect focus, clips, bounds and invalidation counts.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-438 — Transactional theme switching and hot reload

Parent: TASK-379  
Track: Core / Theme runtime  
Depends on: TASK-431, TASK-433, TASK-437  
Direct successors: TASK-440

#### Scope
Stage resources, styles, layout and navigation before activation. Preserve identity, focus, selection and scroll. Retain the working screen on failure. Support explicit runtime switching and development reload.

#### Acceptance
Switch between two distinct packages without C++ edits. Inject broken assets, cycles and missing actions. No partial activation, stale handles or in-flight resource invalidation.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-439 — Unified transfers and inventory controls

Parent: TASK-379  
Track: Core / Transfers  
Depends on: TASK-435, TASK-436, TASK-437  
Direct successors: TASK-440

#### Scope
Implement Slot, SlotGrid, ComparisonView, transfer policy previews and a device-independent intent. Revalidate stable source and target at commit. Expose touch-ready gestures and inspect session state.

#### Acceptance
Mouse, keyboard and gamepad emit the same single intent. Cancel and release capture before modal lock. Outside drops, removed items, disconnects and disruptive reflow emit no game action.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-440 — Golden Inventory in UIBox

Parent: TASK-379  
Track: Core / Golden Inventory  
Depends on: TASK-434, TASK-438, TASK-439  
Direct successors: TASK-442, TASK-449

#### Scope
Use synthetic Emberborn-style equipment, backpack, comparison and footer. Build Forged Iron and Ember plus Obsidian and Antique Brass variants. Exercise alternate placement and compact tabs using one component tree.

#### Acceptance
Capture wide, medium and compact cases, threshold jitter and 150% scaling. Verify all actions by keyboard and controller, focus restoration, sorting, hot reload rollback and no gameplay leakage in a mock controller.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-441 — Canvas, NodeGraph and timeline navigation

Parent: TASK-379  
Track: Core / Canvas  
Depends on: TASK-435, TASK-436  
Direct successors: TASK-442

#### Scope
Implement local placement, clipping, pan, zoom, node states, logical links, connection painting and ensureVisible. Keep anchored controls outside the canvas transform.

#### Acceptance
Test transformed hit targets, focus reveal, graph links and clipped edges at several zoom levels. Fixed controls stay aligned.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-442 — Golden Masteries in UIBox

Parent: TASK-379  
Track: Core / Golden Masteries  
Depends on: TASK-440, TASK-441  
Direct successors: TASK-445

#### Scope
Build a data-driven mastery graph with anchored zoom controls, tabs, progress, tooltips and connections. Keep rules outside the widget library.

#### Acceptance
Capture deterministic views before and after pan, zoom and resize. Check pointer hits and controller traversal to off-screen nodes. Compare layout cache counters.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-443 — HUD gauges and notification components

Parent: TASK-379  
Track: Core / HUD  
Depends on: TASK-436, TASK-431  
Direct successors: TASK-445

#### Scope
Implement segmented and radial progress, masked flasks, action bars, cooldowns, tooltips, toast queues and callouts. Use shared materials, stable numeric widths and semantic sound events.

#### Acceptance
Run synthetic HUD updates at all quality tiers. Verify fill boundaries, overlay order, reduced motion and zero unrelated layout work.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-444 — Settings and reusable tool controls

Parent: TASK-379  
Track: Core / Controls  
Depends on: TASK-436  
Direct successors: TASK-446, TASK-448

#### Scope
Add checkbox, radio, toggle, slider, dropdown, separator, basic text field, context menu and resizable Split. Keep advanced IME out of initial scope.

#### Acceptance
Check keyboard editing versus navigation, pointer capture cancellation, slider steps, minimum pane sizes and gamepad-only operation.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-445 — Reference integration and input regression harness

Parent: TASK-379  
Track: Core / Reference validation  
Depends on: TASK-442, TASK-443  
Direct successors: TASK-446

#### Scope
Use Emberborn as the reference consumer. Exercise a controller adapter with existing equip and unequip intents, plus Legacy, Journal, run menu and HUD scenarios. Keep fixtures in thengine and use a disposable consumer build for integration checks.

#### Acceptance
Prove consumed clicks, Space and Cancel never reach same-frame gameplay mapping. Verify combat policy, synthesized cues and no PlayerCommand, WorldState or GameEvent changes. Record any migration gaps.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-446 — Native, web and legacy acceptance

Parent: TASK-379  
Track: Core / Release validation  
Depends on: TASK-444, TASK-445  
Direct successors: None

#### Scope
Publish API, schema, examples, compatibility guidance and UIBox test commands. Exercise native and WebGPU builds, loose and packed resources, legacy applications and optional module configurations.

#### Acceptance
Report CTest, browser shell, deterministic screenshots, performance counters and actual hardware checks separately. Document outstanding manual validation. Require Erno acceptance before merging.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-447 — Optional distance-field text backend

Parent: TASK-379  
Track: Follow-up / Later text  
Depends on: TASK-434  
Direct successors: None

#### Scope
Evaluate SDF and MSDF for scalable headings and outlines behind the existing text interfaces. Isolate dependencies and retain raster fallback.

#### Acceptance
Compare small and large glyph quality, atlas use and native/web cost. With feature OFF the base build and metrics tests pass.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-448 — Advanced shaping and editing extensions

Parent: TASK-379  
Track: Follow-up / Later internationalization  
Depends on: TASK-444  
Direct successors: None

#### Scope
Add optional complex shaping, bidirectional layout, language-aware fallback, large character sets and IME composition in staged changes under the text API.

#### Acceptance
Exercise mixed directions, clusters, composition cancellation, caret movement and atlas pressure. Document coverage and dependency costs.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.

### TASK-449 — Touch gestures and real-device validation

Parent: TASK-379  
Track: Follow-up / Later touch  
Depends on: TASK-440  
Direct successors: None

#### Scope
Complete long press, scrolling arbitration, multi-contact ownership and tap-to-place over existing transfer sessions.

#### Acceptance
Check synthetic cancellation and real-device behavior separately. One gesture produces at most one action, including with emulated mouse input.

Use a dedicated thengine worktree. Record tests and limitations. Use headless or program-generated screenshots only.
