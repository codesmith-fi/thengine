# thengine API reference

Start here if you are integrating the engine or working as a coding agent. All public engine headers are listed below; the linked guides describe usage, ownership, common pitfalls and current platform constraints. The C++ headers are the authoritative source for complete signatures, defaults, overloads and fields. This is a curated reference, not generated Doxygen.

- Read the [architecture and compatibility rules](../Architecture.md) before modifying the engine.
- Build with [the README](../../README.md#building) and use the [web deployment guide](../Web.md) for browsers.
- The [animation guide](../RigidAnimation.md) and [asset packing guide](../AssetPacking.md) cover those subsystems in depth.
- Prefer public SDL-free interfaces; never include private implementation headers in game code.
- All headers below are included as `thengine/<path>`. The bundled nlohmann JSON header is a third-party dependency, not an engine API.

## API families

- [Core and lifecycle](Core.md)
- [Input](Input.md)
- [2D drawing and visibility](Rendering2D.md)
- [Modern 3D graphics](Rendering3D.md)
- [Animation](Rendering3D.md)
- [Physics, navigation and mathematics](Simulation.md)
- [User interface](UI.md)
- [Audio](AudioNetworking.md), including [music instruments](AudioNetworking.md#music-instruments), [offline rendering](AudioNetworking.md#offline-rendering), [real-time playback](AudioNetworking.md#real-time-playback) and [synthesis effects](AudioNetworking.md#synthesis-effects)
- [Native networking](AudioNetworking.md)
- [Assets and packing](../AssetPacking.md)

## Public header index

### Core and lifecycle
[Usage guide](Core.md)

- [`Game.h`](../../engine/include/thengine/Game.h)
- [`Renderer.h`](../../engine/include/thengine/Renderer.h)
- [`ContentManager.h`](../../engine/include/thengine/ContentManager.h)
- [`Entity.h`](../../engine/include/thengine/Entity.h)
- [`ActiveObject.h`](../../engine/include/thengine/ActiveObject.h) — deprecated; retained for compatibility
- [`FpsCounter.h`](../../engine/include/thengine/FpsCounter.h)
- [`DebugLogger.h`](../../engine/include/thengine/DebugLogger.h)
- [`core/ActiveRenderObject.h`](../../engine/include/thengine/core/ActiveRenderObject.h)
- [`core/GameState.h`](../../engine/include/thengine/core/GameState.h)
- [`core/GameStateLayer.h`](../../engine/include/thengine/core/GameStateLayer.h)
- [`core/GameStateManager.h`](../../engine/include/thengine/core/GameStateManager.h)
- [`utils/DiceRoller.h`](../../engine/include/thengine/utils/DiceRoller.h)
- [`utils/Event.h`](../../engine/include/thengine/utils/Event.h)

### Input
[Usage guide](Input.md)

- [`Input.h`](../../engine/include/thengine/Input.h)

### 2D drawing and visibility
[Usage guide](Rendering2D.md)

- [`graphics/BasicEffect.h`](../../engine/include/thengine/graphics/BasicEffect.h)
- [`graphics/BlendMode.h`](../../engine/include/thengine/graphics/BlendMode.h)
- [`graphics/FullscreenPass.h`](../../engine/include/thengine/graphics/FullscreenPass.h)
- [`graphics/LightTypes.h`](../../engine/include/thengine/graphics/LightTypes.h)
- [`graphics/Particle.h`](../../engine/include/thengine/graphics/Particle.h)
- [`graphics/ParticleEffect.h`](../../engine/include/thengine/graphics/ParticleEffect.h)
- [`graphics/ParticleEmitter.h`](../../engine/include/thengine/graphics/ParticleEmitter.h)
- [`graphics/ParticleSystem.h`](../../engine/include/thengine/graphics/ParticleSystem.h)
- [`graphics/PostProcessBloom.h`](../../engine/include/thengine/graphics/PostProcessBloom.h)
- [`graphics/RenderTarget.h`](../../engine/include/thengine/graphics/RenderTarget.h)
- [`graphics/ScreenEffect.h`](../../engine/include/thengine/graphics/ScreenEffect.h)
- [`graphics/Renderer3D.h`](../../engine/include/thengine/graphics/Renderer3D.h) — deprecated; retained for compatibility
- [`graphics/Shader.h`](../../engine/include/thengine/graphics/Shader.h)
- [`graphics/Sprite.h`](../../engine/include/thengine/graphics/Sprite.h)
- [`graphics/SpriteBatch.h`](../../engine/include/thengine/graphics/SpriteBatch.h)
- [`graphics/SpriteEffect.h`](../../engine/include/thengine/graphics/SpriteEffect.h)
- [`graphics/SpriteFont.h`](../../engine/include/thengine/graphics/SpriteFont.h)
- [`graphics/Texture.h`](../../engine/include/thengine/graphics/Texture.h)
- [`graphics/TextureRegion.h`](../../engine/include/thengine/graphics/TextureRegion.h)
- [`graphics/VectorBatch.h`](../../engine/include/thengine/graphics/VectorBatch.h)
- [`graphics/Vertex.h`](../../engine/include/thengine/graphics/Vertex.h)
- [`graphics/WireframeProjector3D.h`](../../engine/include/thengine/graphics/WireframeProjector3D.h)
- [`view/Camera2D.h`](../../engine/include/thengine/view/Camera2D.h)
- [`view/Camera3D.h`](../../engine/include/thengine/view/Camera3D.h) — deprecated; retained for compatibility
- [`view/IObstacleProvider.h`](../../engine/include/thengine/view/IObstacleProvider.h)
- [`view/LightSource.h`](../../engine/include/thengine/view/LightSource.h)
- [`view/VisibilitySolver.h`](../../engine/include/thengine/view/VisibilitySolver.h)
- [`view/VisibilityTypes.h`](../../engine/include/thengine/view/VisibilityTypes.h)

### Modern 3D graphics
[Usage guide](Rendering3D.md)

- [`graphics3d/Camera3D.h`](../../engine/include/thengine/graphics3d/Camera3D.h)
- [`graphics3d/CubeSphereQuadtree.h`](../../engine/include/thengine/graphics3d/CubeSphereQuadtree.h)
- [`graphics3d/Frustum3D.h`](../../engine/include/thengine/graphics3d/Frustum3D.h)
- [`graphics3d/InstanceBatch3D.h`](../../engine/include/thengine/graphics3d/InstanceBatch3D.h)
- [`graphics3d/Light3D.h`](../../engine/include/thengine/graphics3d/Light3D.h)
- [`graphics3d/Mesh3D.h`](../../engine/include/thengine/graphics3d/Mesh3D.h)
- [`graphics3d/MeshRenderer3D.h`](../../engine/include/thengine/graphics3d/MeshRenderer3D.h)
- [`graphics3d/ParticleSystem3D.h`](../../engine/include/thengine/graphics3d/ParticleSystem3D.h)
- [`graphics3d/Primitives3D.h`](../../engine/include/thengine/graphics3d/Primitives3D.h)
- [`graphics3d/SkinnedMesh3D.h`](../../engine/include/thengine/graphics3d/SkinnedMesh3D.h)
- [`graphics3d/Starfield3D.h`](../../engine/include/thengine/graphics3d/Starfield3D.h)
- [`graphics3d/Vertex3D.h`](../../engine/include/thengine/graphics3d/Vertex3D.h)

### Animation
[Usage guide](Rendering3D.md)

- [`animation/AnimationMachine.h`](../../engine/include/thengine/animation/AnimationMachine.h)
- [`animation/InverseKinematics.h`](../../engine/include/thengine/animation/InverseKinematics.h)
- [`animation/PoseMixer.h`](../../engine/include/thengine/animation/PoseMixer.h)
- [`animation/RigidAnimation.h`](../../engine/include/thengine/animation/RigidAnimation.h)
- [`animation/SkinnedModel.h`](../../engine/include/thengine/animation/SkinnedModel.h)

### Physics, navigation and mathematics
[Usage guide](Simulation.md)

- [`physics/Collision2D.h`](../../engine/include/thengine/physics/Collision2D.h)
- [`physics/ParticleFluid2D.h`](../../engine/include/thengine/physics/ParticleFluid2D.h)
- [`physics/PhysicsBody2D.h`](../../engine/include/thengine/physics/PhysicsBody2D.h)
- [`physics/SoftBody2D.h`](../../engine/include/thengine/physics/SoftBody2D.h)
- [`physics/WarpGrid.h`](../../engine/include/thengine/physics/WarpGrid.h)
- [`physics3d/Collision3D.h`](../../engine/include/thengine/physics3d/Collision3D.h)
- [`physics3d/PhysicsWorld3D.h`](../../engine/include/thengine/physics3d/PhysicsWorld3D.h)
- [`physics3d/RigidBody3D.h`](../../engine/include/thengine/physics3d/RigidBody3D.h)
- [`navigation/Pathfinder.h`](../../engine/include/thengine/navigation/Pathfinder.h)
- [`math/Math.h`](../../engine/include/thengine/math/Math.h)
- [`math/Matrix4.h`](../../engine/include/thengine/math/Matrix4.h)
- [`math/Matrix4x4.h`](../../engine/include/thengine/math/Matrix4x4.h)
- [`math/Quaternion.h`](../../engine/include/thengine/math/Quaternion.h)
- [`math/Vector3.h`](../../engine/include/thengine/math/Vector3.h)
- [`primitives/Color.h`](../../engine/include/thengine/primitives/Color.h)
- [`primitives/Rectangle.h`](../../engine/include/thengine/primitives/Rectangle.h)
- [`primitives/Vector2.h`](../../engine/include/thengine/primitives/Vector2.h)

### User interface
[Usage guide](UI.md)

- [`ui/NavigableMenu.h`](../../engine/include/thengine/ui/NavigableMenu.h)
- [`ui/UIAnchoredCallout.h`](../../engine/include/thengine/ui/UIAnchoredCallout.h)
- [`ui/UIButton.h`](../../engine/include/thengine/ui/UIButton.h)
- [`ui/UICommandEvent.h`](../../engine/include/thengine/ui/UICommandEvent.h)
- [`ui/UIComponent.h`](../../engine/include/thengine/ui/UIComponent.h)
- [`ui/UIFloatingCallout.h`](../../engine/include/thengine/ui/UIFloatingCallout.h)
- [`ui/UIHUDAlert.h`](../../engine/include/thengine/ui/UIHUDAlert.h)
- [`ui/UIManager.h`](../../engine/include/thengine/ui/UIManager.h)
- [`ui/UIModalTimedNotification.h`](../../engine/include/thengine/ui/UIModalTimedNotification.h)
- [`ui/UINonModalDialog.h`](../../engine/include/thengine/ui/UINonModalDialog.h)
- [`ui/UINotification.h`](../../engine/include/thengine/ui/UINotification.h)
- [`ui/UIProgressBar.h`](../../engine/include/thengine/ui/UIProgressBar.h)
- [`ui/UIRollingNotification.h`](../../engine/include/thengine/ui/UIRollingNotification.h)
- [`ui/UIStatusBanner.h`](../../engine/include/thengine/ui/UIStatusBanner.h)
- [`ui/UITextLayout.h`](../../engine/include/thengine/ui/UITextLayout.h)
- [`ui/UIToastNotification.h`](../../engine/include/thengine/ui/UIToastNotification.h)
- [`ui/UIVectorFrame.h`](../../engine/include/thengine/ui/UIVectorFrame.h)
- [`ui/UIWidget.h`](../../engine/include/thengine/ui/UIWidget.h) — deprecated; retained for compatibility
- [`ui/UIWindow.h`](../../engine/include/thengine/ui/UIWindow.h)

[Optional ImGui desktop window](../../engine/include/thengine/ui/ImGuiWindow.h)
is available from `thengine::imgui` when MiniDAW is enabled. Set
`ImGuiWindowOptions::layoutFile`, for example in `userSettingsDirectory`, to keep
window positions and sizes between runs. `FolderDialog` opens the system's folder picker
without blocking the frame callback. See the [editor build guide](../../minidaw/README.md).

### Audio
[Usage guide](AudioNetworking.md)

- [`AudioSystem.h`](../../engine/include/thengine/AudioSystem.h)
- [`Sound.h`](../../engine/include/thengine/Sound.h)
- [`audio/AudioManager.h`](../../engine/include/thengine/audio/AudioManager.h)
- [`audio/Synth.h`](../../engine/include/thengine/audio/Synth.h)
- [`audio/SynthEffects.h`](../../engine/include/thengine/audio/SynthEffects.h)
- [`audio/MusicSequencer.h`](../../engine/include/thengine/audio/MusicSequencer.h)
- [`audio/RealtimeMusic.h`](../../engine/include/thengine/audio/RealtimeMusic.h) — [sample-clock playback and track mixing](AudioNetworking.md#real-time-playback)
- [`audio/MusicPitchSequencer.h`](../../engine/include/thengine/audio/MusicPitchSequencer.h) — [instrument pitch sequences and real-time preview](AudioNetworking.md#pitch-step-sequencer)

### Native networking
[Usage guide](AudioNetworking.md)

- [`net/Net.h`](../../engine/include/thengine/net/Net.h)
- [`net/NetEndian.h`](../../engine/include/thengine/net/NetEndian.h)
- [`net/NetPacket.h`](../../engine/include/thengine/net/NetPacket.h)
- [`net/NetSession.h`](../../engine/include/thengine/net/NetSession.h)
- [`net/NetStream.h`](../../engine/include/thengine/net/NetStream.h)
- [`net/NetTypes.h`](../../engine/include/thengine/net/NetTypes.h)
- [`net/SessionManager.h`](../../engine/include/thengine/net/SessionManager.h)
- [`net/UdpEndpoint.h`](../../engine/include/thengine/net/UdpEndpoint.h)
- [`net/UdpSocket.h`](../../engine/include/thengine/net/UdpSocket.h)

### Assets and packing
[Usage guide](../AssetPacking.md)

- [`vfs/PakFormat.h`](../../engine/include/thengine/vfs/PakFormat.h)
- [`vfs/PakWriter.h`](../../engine/include/thengine/vfs/PakWriter.h)
- [`vfs/VirtualFileSystem.h`](../../engine/include/thengine/vfs/VirtualFileSystem.h)

## Third-party dependency

- [`nlohmann/json.hpp`](../../engine/include/thengine/nlohmann/json.hpp) — bundled JSON library. Follow its own documentation and license.

## Maintaining this reference

When adding a public header, add it to this index and the appropriate guide. When adding an API, document its namespace, ownership and lifetime, units, failure behavior, backend limitations, and an example when useful. Update existing examples and architecture notes without weakening the frozen public API policy.
