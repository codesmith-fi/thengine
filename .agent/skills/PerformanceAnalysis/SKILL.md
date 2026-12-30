---
name: PerformanceAnalysis
description: >-
  Game-loop and rendering performance audit for C++ game engines and simulations
  (thengine and dependent games), targeting frame-time spikes, per-frame allocations,
  draw-call fragmentation, and O(N^2) bottlenecks.
disable-model-invocation: true
---

# Performance Inspection Hints

## Hot-Path Allocations
`new`, `make_shared`, `std::vector` growth, `std::string` construction/concatenation, or `std::function` captures inside `update()`, `fixedUpdate()`, or `render()`. → pre-allocate, reuse scratch buffers, pass `std::string_view`, or reserve capacity outside the loop.

## Unbounded O(N^2) Scans
nested loops over entities, projectiles, particles, or sector nodes for collision, proximity, or target selection without spatial partitioning or early-out pruning. → use spatial grid/hash, squared-distance checks (`distSq`), or swap-and-pop active pools.

## Draw-Call & Batch Fragmentation
frequent shader binds, texture swaps, render-target switches, or `SpriteBatch` flushes interleaved inside entity/UI draw loops. → sort by layer/material/texture and batch contiguous geometry before flushing.

## Dynamic Vertex / Buffer Churn
re-creating SDL_GPU resources, oversized per-frame uploads, redundant uniform pushes or pipeline binds per draw. → reuse preallocated ring buffers, batch/instance draws and respect per-frame capacity. Never wrap into already recorded upload ranges.

## Heavy Per-Frame String & UI Formatting
`std::to_string`, `snprintf`, `std::ostringstream`, or layout recalculations running every frame for HUD readouts, debug logs, or static panels. → update formatted text only when the underlying value changes (`dirty` flag).

## Redundant Graph / Map Lookups in Loops
repeated `std::unordered_map::find`, `std::map` lookups, or `dynamic_cast` inside tight per-entity update/render loops. → cache direct handles/indices or resolve once per frame.

## Expensive Math in Tight Loops
repeated `std::sqrt`, `std::sin`/`std::cos`, `std::pow`, or matrix inversions where squared distances, cached trig values, or incremental rotation suffice. → replace `sqrt` with `distSq` comparisons; hoist invariants out of loops.

## Unthrottled Background Simulation
macro economy, AI target re-evaluation, pathfinding, or radar scans ticking at full 60+ FPS instead of staggered intervals. → run at fixed low-frequency ticks (`0.1s–1.0s`) or spread across frames.

## Unbounded Container Growth
particle lists, projectile vectors, toast queues, or combat logs without a hard capacity cap or swap-and-pop removal (`erase(begin())` O(N) shifts). → enforce ring buffers / fixed pools and swap-and-pop erasure.

## WebGPU / Mobile
Check high-DPR drawable sizes, bounded simulation updates, shader complexity,
per-slot uniform capacity, instance staging and shader regeneration. See
[architecture](../../../docs/Architecture.md) and [WebGPU](../../../docs/Web.md).
Verify on physical devices; native success alone is not sufficient.

# Output Rules
- Report **only** concrete findings in the reviewed scope; skip categories with zero hits.
- Rank findings by expected frame-time impact: **[HIGH]**, **[MED]**, or **[LOW]**.
- Format each finding as: `**[IMPACT] [Category]** path/to/file:line — bottleneck → concrete optimization`.
- Do not modify files unless explicitly asked; keep the report concise and actionable.
