#pragma once

#include "thengine/ContentManager.h"
#include "thengine/Game.h"
#include "thengine/graphics/BasicEffect.h"
#include "thengine/view/Camera2D.h"
#include "thengine/graphics/Sprite.h"
#include "thengine/graphics/Texture.h"
#include "thengine/graphics/SpriteBatch.h"
#include "thengine/graphics/SpriteFont.h"
#include "thengine/FpsCounter.h"
#include <array>
#include <memory>
#include <string>

constexpr int MAX_SPRITES = 100;
constexpr int WINDOW_WIDTH = 1280;
constexpr int WINDOW_HEIGHT = 768;

#include "thengine/core/GameStateManager.h"

class SandboxState;
class SandboxWorldLayer;
class SandboxHudLayer;
class PostProcessLayer;

class SandboxGame : public thengine::Game {
public:
  friend class SandboxState;
  friend class SandboxWorldLayer;
  friend class SandboxHudLayer;
  friend class PostProcessLayer;

  SandboxGame(const std::string &title, int width, int height);
  ~SandboxGame() override;

  thengine::GameStateManager& getStateManager() { return m_stateManager; }

protected:
  void onInitialize() override;
  void onLoadContent() override;
  bool onUpdate(float deltaTime) override;
  void onRender(float deltaTime) override;
  void onReleaseContent() override;
  void onShutdown() override;

private:
  bool m_hasLoggedUpdate;
  bool m_hasLoggedRender;
  int m_culledCount;
  thengine::Sprite m_player;
  std::array<thengine::Sprite, MAX_SPRITES> m_sprites;

  std::unique_ptr<thengine::SpriteBatch> m_spriteBatch;
  std::unique_ptr<thengine::ContentManager> m_content;
  std::shared_ptr<thengine::Texture> m_testTexture1;
  std::shared_ptr<thengine::Texture> m_testTexture2;
  std::shared_ptr<thengine::Texture> m_testTexture3;
  std::shared_ptr<thengine::Texture> m_playerTexture;
  std::shared_ptr<thengine::BasicEffect> m_basicEffect;
  std::shared_ptr<thengine::SpriteFont> m_debugFont;
  thengine::GameStateManager m_stateManager;
  int m_activeStateId = 0;
  thengine::Camera2D m_camera;
  thengine::FpsCounter m_fpsCounter;
  float m_lightingTime = 0.0f;

  thengine::PointLight m_redLight;
  thengine::PointLight m_greenLight;
  thengine::PointLight m_blueLight;
};
