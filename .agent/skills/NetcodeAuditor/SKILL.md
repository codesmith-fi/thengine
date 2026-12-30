---
name: multiplayer-netcode-auditor
description: Audits game code, network messages, state synchronization, and new features against multiplayer architecture rules. Use when reviewing, designing, or refactoring netcode, state sync, host authority, late-join handshakes, or multiplayer gameplay features.
---

# multiplayer-netcode-auditor

Audits multiplayer game code, network payloads, and gameplay features to ensure strict host authority, deterministic synchronization, bandwidth discipline, and zero-allocation safety. The space-game examples are domain-specific, not engine-provided gameplay APIs. Consult the [native networking API](../../../docs/API/AudioNetworking.md) for engine transport capabilities.

## When to Use

- Reviewing or implementing network messages, snapshots, or synchronization logic
- Adding new gameplay systems (such as HUD state modes, station views, economy tickers, or NPC behaviors) that must work across host and clients
- Auditing code for potential desyncs, client-side authority leaks, or bandwidth bloat

## Audit Steps

1. **Verify Host Authority and Action Validation**
   - Confirm that the host is the single source of truth for world simulation, authoritative time (`GalaxyTime`), NPC AI, economy state, and validation of state-mutating player actions (purchases, cargo transfers, ship mode switches).
   - Flag any path where a client mutates shared gameplay state locally without host confirmation or diverges from host state.

2. **Check Seed and Authoritative Time Synchronization**
   - Verify that both the session RNG seed and the authoritative simulation clock (`GalaxyTime` / simulation timestamp) are synchronized to clients during initial join (`handshake`) and continuously during gameplay.
   - Ensure time-dependent procedural elements (orbital mechanics, planetary positions, stations) evaluate identically across all connected clients.

3. **Enforce Three-Tier Synchronization Discipline**
   - **Continuous (`Host -> Clients`):** Allow only lightweight real-time spatial and active state (transforms, velocities, explicit propulsion flags, active hull/shield/power/mode states, authoritative timestamps).
   - **On-Demand (`Request / Response`):** Ensure heavy or contextual data (station overview stats, item catalogs and prices, detailed ship cargo or loadout) is fetched only when requested by the player, never broadcast continuously.
   - **Event-Driven / Subscription (`Host -> Subscribed Clients`):** Verify that reactive feeds (such as market price tickers) are pushed only when state changes and only to clients with that feature currently active.

4. **Enforce No Pause in Multiplayer**
   - Confirm that when a multiplayer session is active, no menu, settings screen, station interface, or local input can pause `stepFixed`, `GalaxyTime`, orbital motion, NPC traffic, or background economy.

5. **Validate Zero-Allocation, POD Payloads, and MVC Boundaries**
   - Check that all network messages, snapshots, and sync buffers use bounded payloads with explicit wire serialization (never raw struct-memory transmission) in the `Model` layer with zero per-frame heap allocations (`new`, `malloc`, dynamic containers, or `std::string` in hot paths).
   - Verify that the `View` layer only renders synchronized `Model` state and never sends network packets or runs sync logic directly.

6. **Produce Structured Audit Report**
   - Group findings by severity (`Critical`, `Warning`, `OK`).
   - Cite the exact file, struct, or function, explain the desync or bandwidth risk, and provide a concrete fix aligned with [docs/Architecture.md](../../../docs/Architecture.md).

## Gotchas

- **Pose-only sync traps:** Syncing transforms without explicit state flags (e.g., propulsion phase or ship mode) causes client UI and visual effects to drift even when positions match.
- **Unbounded broadcasts:** Broadcasting full station inventories or market tables every tick saturates bandwidth; always gate detailed state behind explicit client requests.
- **Accidental local pause:** UI modals inherited from single-player flows often freeze local simulation ticks unless explicitly guarded by multiplayer session checks.

