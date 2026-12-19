# Legacy, `[[deprecated]]` & Frozen API Map

Back to: [API Index](README.md)

`thengine` follows the **Frozen Public API** contract ([Architecture.md](../Architecture.md) §6): existing public signatures and structs are never removed or broken so dependent games remain buildable. Legacy interfaces are either marked `[[deprecated]]` or documented as `Frozen`.

---

## 1. `[[deprecated]]` APIs (Compiler Warns on Use)

| Legacy Type / Method | Header | Replacement | Migration Note |
| --- | --- | --- | --- |
| `thengine::Camera3D` | `thengine/view/Camera3D.h` | `thengine::g3d::Camera3D` (`thengine/graphics3d/Camera3D.h`) | Migrate to quaternion orientation and `[0, 1]` Reversed-Z projection (`-Z` forward). |
| `thengine::Renderer3D` (+ `Renderer3D::Light3D`) | `thengine/graphics/Renderer3D.h` | `thengine::g3d::MeshRenderer3D` (`thengine/graphics3d/MeshRenderer3D.h`) | Use GPU-indexed `Mesh3D`, `Pipeline3D`, and `g3d::Light3D` / `StarLight3D` lighting. |
| `ParticleSystem::render3D(...)` | `thengine/graphics/ParticleSystem.h` | `thengine::g3d::ParticleSystem3D` (`thengine/graphics3d/ParticleSystem3D.h`) | Use GPU-instanced zero-alloc `ParticleSystem3D` inside `MeshRenderer3D::begin`/`end`. |
| `thengine::UIWidget` | `thengine/ui/UIWidget.h` | `thengine::ui::UIComponent` (`thengine/ui/UIComponent.h`) | Build new UI as `VectorBatch`-based `thengine::ui` components. |
| `thengine::ActiveObject` | `thengine/ActiveObject.h` | `GameStateLayer`, `Entity`, or `thengine::ui::UIComponent` | Inherit directly from the target subsystem base class. |
| `SessionManager::takeLastData(...)` | `thengine/net/SessionManager.h` | `SessionManager::takeNextData(...)` | Direct 1:1 rename (`takeLastData` was a misnamed FIFO alias). |
| `thengine::ui::AlertType` (`@deprecated` alias) | `thengine/ui/UIHUDAlert.h` | `thengine::ui::HUDAlertSeverity` | Direct 1:1 rename. |

---

## 2. Legacy Families (Retained Without Breaking Changes)

| Subsystem | Headers | Status | Note |
| --- | --- | --- | --- |
| **Legacy `SpriteBatch` UI** | `ui/UIWidget.h`, `ui/UIWindow.h`, `ui/UIButton.h`, `ui/UIManager.h`, `ui/UICommandEvent.h` | `Legacy` (`UIWidget` `[[deprecated]]`) | Do not build new screens on this path; use the `thengine::ui::UIComponent` family. |
| **2D Matrix `Matrix4`** | `thengine/math/Matrix4.h` | `Legacy` / `Frozen` | Frozen for the 2D pipeline (`Renderer`, `SpriteBatch`, `VectorBatch`, `Camera2D`). Prefer `Matrix4x4` for new math/3D code and convert with `toMatrix4x4()` / `fromMatrix4x4()`. |
| **2D Particle System** | `graphics/Particle*.h` | `Current` (2D) / `Legacy` (3D) | `render(SpriteBatch&)` remains active for 2D; only `render3D(...)` is deprecated. |

---

## 3. `Frozen` Game-Specific APIs (Do Not Extend with Game Logic)

These APIs carry game-specific features from earlier projects. They remain intact for existing dependent games, but new game-specific features must live in game code:

- **`PostProcessBloom` (`thengine/graphics/PostProcessBloom.h`):**
  - Frozen passes: gravity lens (`setGravityLensEnabled`, `setGravityWells`), Gargantua black hole (`applyBlackHolePass`), binary celestial / neutron star / magnetar overlays (`applyBinaryCelestialPass`, `applyNeutronStarPass`, `applyMagnetarPass`), matrix glitch (`setMatrixGlitch`), radial implosion (`setRadialImplosion`), and screen death blur (`setScreenDeathFx`).
  - Core bloom (`begin`/`end`, `setIntensity`, `setBlurSpread`, `setThreshold`) is `Current`.
- **`audio::AudioManager` (`thengine/audio/AudioManager.h`):**
  - Frozen parts: `LaserType`, `EngineSoundClass`, and sci-fi synthesizer methods (`playLaser`, `playMiningDrillLoopSegment`, `playWarpDriveLoopSegment`, `playNemesisPulse`, etc.).
  - Core (`initialize`/`shutdown`/`playBuffer`/`worldToPan`/`setTimeDilation`) is `Current`; use `AudioSystem` + `Sound` for file-based WAV audio.
- **`PhysicsBody2D` (`thengine/physics/PhysicsBody2D.h`):**
  - Frozen fields: `health`, `maxHealth`, `tier`, `maxTier`. Store destructibility in a game-side component for new games.
- **`UIToastNotification` (`thengine/ui/UIToastNotification.h`):**
  - `ToastCategory::Auto` (default) preserves legacy color/text header inference for existing games. New callers should use `queueToastEx(ToastItem)` with explicit `ToastCategory` and `headerTag`.

---

## 4. Parallel Systems — Selection Guide

| Need | Use This | Avoid for New Code |
| --- | --- | --- |
| 3D rendering | `g3d::MeshRenderer3D` + `g3d::Camera3D` + `Matrix4x4` | `Renderer3D` + `view/Camera3D` |
| 3D wireframe as 2D vectors | `WireframeProjector3D` (`+Z` forward) + `VectorBatch` | Custom hand-rolled 3D projection |
| 3D particles | `g3d::ParticleSystem3D` | `ParticleSystem::render3D` |
| UI & HUD | `thengine::ui::UIComponent` + `UIVectorFrame` + `UITextLayout` | `UIWidget` / `UIWindow` / `UIButton` / `UIManager` |
| Audio (files vs. PCM) | `AudioSystem` + `Sound` (WAV, `[0, 1]`) or `audio::AudioManager::playBuffer` (PCM, `0–100`) | Adding new game-specific synthesizers to `AudioManager` |
