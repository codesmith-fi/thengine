# `thengine` Public API Reference

Directory-style reference for the public headers of `thengine` (`engine/include/thengine/`).  
All public headers are **SDL-free** (PIMPL isolation); game code must never include `<SDL3/...>` headers directly.

## Architecture Layers

```mermaid
flowchart TD
    App["Game Application (Game, GameState, GameStateLayer, GameStateManager)"]

    subgraph Presentation["Presentation & UI"]
        UI["UI (thengine::ui — UIComponent, NavigableMenu, HUD/Notifications)"]
        G2D["Graphics 2D (Renderer, SpriteBatch, VectorBatch, PostProcessBloom, Camera2D)"]
        G3D["Graphics 3D (thengine::g3d — MeshRenderer3D, Camera3D, CubeSphereQuadtree, ParticleSystem3D)"]
    end

    subgraph Simulation["Simulation & Services"]
        P2D["Physics 2D (PhysicsBody2D, Collision2D, ParticleFluid2D, SoftBody2D, WarpGrid)"]
        P3D["Physics 3D (thengine::p3d — RigidBody3D, Collision3D, PhysicsWorld3D)"]
        Audio["Audio (AudioSystem/Sound + audio::AudioManager)"]
        Net["Networking (thengine::net — UdpSocket, SessionManager, NetStream)"]
        Nav["Navigation (Pathfinder, INavigableMap)"]
    end

    subgraph Foundation["Foundation"]
        Core["Core & IO (Input, ContentManager, Entity, FpsCounter, DebugLogger, Event)"]
        Math["Math & Primitives (Matrix4x4, Quaternion, Vector3, Vector2, Color, Rectangle)"]
    end

    App --> UI
    App --> G2D
    App --> G3D
    App --> Simulation
    UI --> G2D
    G2D --> Core
    G3D --> G2D
    G3D --> Math
    G2D --> Math
    P2D --> Math
    P3D --> Math
    Audio --> Core
    Net --> Core
    Nav --> Math
```

## Module Index

| Module | File | Contents |
| --- | --- | --- |
| **Core & Math** | [core_math.md](core_math.md) | `Game`, state management, `Input`, `ContentManager`, `Entity`, `DebugLogger`, `Event`, `Matrix4x4`, `Quaternion`, `Vector3`, primitives |
| **Graphics 2D & View** | [graphics_2d.md](graphics_2d.md) | `Renderer`, `SpriteBatch`, `VectorBatch`, `Texture`, `Shader`, `BasicEffect`, `FullscreenPass`, `PostProcessBloom`, `WireframeProjector3D`, 2D particles, `Camera2D`, `VisibilitySolver` |
| **Graphics 3D** | [graphics_3d.md](graphics_3d.md) | `thengine::g3d`: `MeshRenderer3D`, `Camera3D`, `Frustum3D`, `Mesh3D`, `Primitives3D`, `InstanceBatch3D`, `Light3D`, `CubeSphereQuadtree`, `ParticleSystem3D`, `Starfield3D` |
| **UI** | [ui.md](ui.md) | `thengine::ui`: `UIComponent`, `UIVectorFrame`, `UITextLayout`, `NavigableMenu`, `UINonModalDialog`, `UIProgressBar`, `UIFloatingCallout`, notification components |
| **Systems** | [systems.md](systems.md) | `AudioSystem`/`Sound`, `audio::AudioManager`, Physics 2D, Physics 3D (`thengine::p3d`), Networking (`thengine::net`), `Pathfinder` |
| **Legacy & Deprecations** | [legacy_map.md](legacy_map.md) | Full map of `[[deprecated]]`, `Legacy`, and `Frozen` APIs with their modern replacements |

## Current vs. `[[deprecated]]` / Legacy APIs

| Legacy Interface | Status | Current Replacement |
| --- | --- | --- |
| `thengine::Camera3D` (`view/Camera3D.h`) | `[[deprecated]]` | `thengine::g3d::Camera3D` (`graphics3d/Camera3D.h`) |
| `thengine::Renderer3D` (`graphics/Renderer3D.h`) | `[[deprecated]]` | `thengine::g3d::MeshRenderer3D` (`graphics3d/MeshRenderer3D.h`) |
| `ParticleSystem::render3D(...)` (`graphics/ParticleSystem.h`) | `[[deprecated]]` | `thengine::g3d::ParticleSystem3D` (`graphics3d/ParticleSystem3D.h`) |
| `thengine::UIWidget` (`ui/UIWidget.h`) + `UIWindow`, `UIButton`, `UIManager`, `UICommandEvent` | `[[deprecated]]` / `Legacy` | `thengine::ui::UIComponent` (`ui/UIComponent.h`) + `VectorBatch` components |
| `thengine::ActiveObject` (`ActiveObject.h`) | `[[deprecated]]` | `GameStateLayer`, `Entity`, or `thengine::ui::UIComponent` |
| `SessionManager::takeLastData(...)` (`net/SessionManager.h`) | `[[deprecated]]` | `SessionManager::takeNextData(...)` |
| `thengine::Matrix4` (`math/Matrix4.h`) | `Legacy` / `Frozen` (2D) | `thengine::Matrix4x4` (`math/Matrix4x4.h`); use `toMatrix4x4()` / `fromMatrix4x4()` |
| `PostProcessBloom` celestial / glitch / implosion passes | `Frozen` | Core bloom (`begin`/`end`); place new game-specific passes in game code |
| `audio::AudioManager` sci-fi synthesizers (`LaserType`, etc.) | `Frozen` | `playBuffer(...)` or `AudioSystem` + `Sound`; place new game-specific SFX in game code |
| `PhysicsBody2D` `health`/`maxHealth`/`tier`/`maxTier` | `Frozen` | Store destructibility state in a game-side component |
| `ToastItem` `category = ToastCategory::Auto` (color inference) | `Legacy` (default) | `ToastItem::category` + `ToastItem::headerTag` via `queueToastEx()` |

## General Conventions & Constraints

- **Status labels:**
  - `Current` — active, recommended API for new code.
  - `Frozen` — retained for backward compatibility with existing games; do not extend with new game-specific logic.
  - `Legacy` / `[[deprecated]]` — superseded by a newer system; kept intact for compatibility.
- **Coordinate & depth conventions:**
  - **2D:** screen coordinates start at the top-left (`+X` right, `+Y` down).
  - **3D (`thengine::g3d` & `thengine::p3d`):** right-handed (`+X` right, `+Y` up, **`-Z` forward**), SDL3 GPU `[0, 1]` depth, and **Reversed-Z** (`near → 1.0`, `far/∞ → 0.0`, `DepthCompareOp3D::Greater`).
  - **Exception (`WireframeProjector3D`):** right-handed **`+Z` forward** (CPU projection into `VectorBatch`).
- **Zero-allocation frame loop:** hot `update()`/`render()` paths use pre-reserved buffers and fixed-capacity pools (`g3d`, `p3d`, `net`, `UIVectorFrame`, `UITextLayout`, `UIStatusBanner`).
