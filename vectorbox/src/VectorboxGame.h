#pragma once

#include "thengine/ContentManager.h"
#include "thengine/FpsCounter.h"
#include "thengine/Game.h"
#include "thengine/audio/AudioManager.h"
#include "thengine/core/GameStateManager.h"
#include "thengine/graphics/BasicEffect.h"
#include "thengine/graphics/SpriteBatch.h"
#include "thengine/graphics/SpriteFont.h"
#include "thengine/graphics/VectorBatch.h"
#include <memory>
#include <string>

constexpr int WINDOW_WIDTH = 1280;
constexpr int WINDOW_HEIGHT = 768;

class VectorboxState;
class DreamBlastState;
class SpaceRogueState;
class ClearLayer;
class HudLayer;
class VectorLayer;
class DreamBlastClearLayer;
class DreamBlastHudLayer;
class BubbleLayer;
class SpaceRogueLayer;
class SpaceRogueHudLayer;
class SignalHackingOverlay;

class VectorboxGame : public thengine::Game {
public:
  friend class VectorboxState;
  friend class DreamBlastState;
  friend class SpaceRogueState;
  friend class ClearLayer;
  friend class HudLayer;
  friend class VectorLayer;
  friend class DreamBlastClearLayer;
  friend class DreamBlastHudLayer;
  friend class BubbleLayer;
  friend class SpaceRogueLayer;
  friend class SpaceRogueHudLayer;
  friend class SignalHackingOverlay;

  VectorboxGame(const std::string &title, int width, int height);
  ~VectorboxGame() override;

  thengine::GameStateManager &getStateManager() { return m_stateManager; }
  thengine::audio::AudioManager &getAudio() { return m_audio; }

  /** 0 = Aquarium, 1 = DreamBlast, 2 = SpaceRogue */
  [[nodiscard]] int getActiveStateId() const { return m_activeStateId; }

  void switchToState(int id);

protected:
  void onInitialize() override;
  void onLoadContent() override;
  bool onUpdate(float deltaTime) override;
  void onRender(float deltaTime) override;
  void onReleaseContent() override;
  void onShutdown() override;

private:

  std::unique_ptr<thengine::SpriteBatch> m_spriteBatch;
  std::unique_ptr<thengine::VectorBatch> m_vectorBatch;
  std::unique_ptr<thengine::ContentManager> m_content;
  std::shared_ptr<thengine::BasicEffect> m_basicEffect;
  std::shared_ptr<thengine::SpriteFont> m_debugFont;
  thengine::GameStateManager m_stateManager;
  thengine::audio::AudioManager m_audio;
  thengine::FpsCounter m_fpsCounter;
  bool m_requestExit = false;
  int m_activeStateId = 0;
};
