# thengine — instructions for coding agents

Read and strictly follow [docs/Architecture.md](docs/Architecture.md) before
designing, editing or reviewing engine code. It is the authoritative policy for
compatibility, allocation, GPU resource lifetime and rendering performance.

## Start here

- [README.md](README.md): project layout, build commands, demos and integration.
- [docs/API/README.md](docs/API/README.md): complete public header index and
  usage guides. Inspect the actual headers before using or extending an API;
  never invent an interface.
- [docs/Web.md](docs/Web.md): WebGPU, touch, browser startup, mobile budgets
  and release verification.
- [docs/AssetPacking.md](docs/AssetPacking.md) and
  [docs/RigidAnimation.md](docs/RigidAnimation.md): deeper subsystem guides.

## Working rules

- Game code uses the public C++20 SDL-free API. Keep platform/backend calls
  inside the engine, keep game-specific rules inside games, and prefer
  extending existing systems over parallel implementations.
- The public API is frozen: additive compatible extensions only. Preserve
  older applications and explicitly retain deprecated interfaces.
- Keep GPU resources and reusable buffers alive across frames; allocate at
  load time, bound simulation work and observe backend capacity limits.
- For input changes, preserve genuine keyboard/mouse/controller interaction
  and test touch cancellation, focus, multi-contact ownership and fullscreen.
- Check nearby examples before implementing a feature: sandbox, vectorbox,
  animbox, linkotahti and ottiaiset.
- Build the changed targets, run relevant CTest tests and browser shell tests
  for web changes. Distinguish automated checks from real-device validation.
  Update the API and user documentation when a public capability changes.
- Persistent game data must follow the save versioning and migration rules in
  Architecture.md; preserve old saves and test migrations before release.
- User-facing documentation and error messages are in English.
- The optional skills in .agent/skills include some legacy game-specific
  examples. Apply those only to the appropriate project; they do not
  override the engine architecture rules.
