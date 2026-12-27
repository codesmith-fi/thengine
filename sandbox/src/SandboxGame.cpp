#include "SandboxGame.h"
#include "states/SandboxState.h"
#include "states/PostProcessState.h"
#include "thengine/DebugLogger.h"
#include "thengine/graphics/Shader.h"
#include "thengine/Input.h"
#include "thengine/Renderer.h"
#include <algorithm>
#include <format>
#include <cmath>

SandboxGame::SandboxGame(const std::string &title, int width, int height)
    : thengine::Game(title, width, height), m_hasLoggedUpdate(false),
      m_hasLoggedRender(false), m_culledCount(0) {

  m_player.setPosition(thengine::Vector2(width / 2.0f, height / 2.0f));
  m_player.setScale(thengine::Vector2(0.1f, 0.1f));
  m_player.setDepth(2.0f); // Set depth high so it is drawn last (on top)
  m_player.setColor(
      thengine::Color(255, 255, 255, 255)); // White tint so texture is visible
}

SandboxGame::~SandboxGame() = default;

void SandboxGame::onInitialize() {
  LOG_INFO() << "SandboxGame initialized!";
  m_content = std::make_unique<thengine::ContentManager>(getRenderer());
  m_spriteBatch = std::make_unique<thengine::SpriteBatch>(getRenderer());
  m_camera.setPosition(m_player.getPosition());
  m_camera.setZoom(1.0f);
  m_camera.setRotation(0.0f);
}

void SandboxGame::onLoadContent() {
  m_testTexture1 = m_content->load<thengine::Texture>("assets/test1.png");
  m_testTexture2 = m_content->load<thengine::Texture>("assets/test2.png");
  m_testTexture3 = m_content->load<thengine::Texture>("assets/test3.png");
  m_playerTexture = m_content->load<thengine::Texture>("assets/player.png");

  auto vert = m_content->load<::thengine::Shader>("assets/shaders/basic.vert");
  auto frag = m_content->load<::thengine::Shader>("assets/shaders/basic.frag");
  m_basicEffect = std::make_shared<::thengine::BasicEffect>(getRenderer(), vert, frag);

  srand(time(NULL));

  int currentTex = 0;
  float scale = 0.1f;
  for (int i = 0; i < MAX_SPRITES; i++) {
    int randomX = rand() % WINDOW_WIDTH;
    int randomY = rand() % WINDOW_HEIGHT;
    LOG_INFO() << "Sprite " << i << " at (" << randomX << ", " << randomY
               << ")";
               
    // Depth 0.0 (furthest) - 1.0 (closest)
    float depth = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
    // Scale is based on depth (smaller depth = smaller size)
    scale = 0.05f + (depth * 0.25f);
    
    m_sprites[i].setDepth(depth);
    m_sprites[i].setPosition(thengine::Vector2(randomX, randomY));
    m_sprites[i].setScale(thengine::Vector2(scale, scale));
    m_sprites[i].setColor(thengine::Color(
        255, 255, 255, 255)); // White tint so texture is visible
    switch (currentTex) {
    case 0:
      m_sprites[i].setTexture(m_testTexture1);
      break;
    case 1:
      m_sprites[i].setTexture(m_testTexture2);
      break;
    case 2:
      m_sprites[i].setTexture(m_testTexture3);
      break;
    }
    currentTex = (currentTex + 1) % 3;
  }
  
  m_player.setTexture(m_playerTexture);

  m_debugFont = m_content->loadFont("assets/fonts/DejaVuSansMono.ttf", 24.0f);

  // Initialize point lights static parameters (color, intensity, radius)
  m_redLight.radius = 180.0f;
  m_redLight.intensity = 2.0f;
  m_redLight.color[0] = 1.0f;
  m_redLight.color[1] = 0.2f;
  m_redLight.color[2] = 0.2f;
  m_redLight.color[3] = 1.0f;

  m_greenLight.radius = 250.0f;
  m_greenLight.intensity = 1.8f;
  m_greenLight.color[0] = 0.2f;
  m_greenLight.color[1] = 1.0f;
  m_greenLight.color[2] = 0.2f;
  m_greenLight.color[3] = 1.0f;

  m_blueLight.radius = 130.0f;
  m_blueLight.intensity = 2.2f;
  m_blueLight.color[0] = 0.2f;
  m_blueLight.color[1] = 0.2f;
  m_blueLight.color[2] = 1.0f;
  m_blueLight.color[3] = 1.0f;

  // Initialize and register SandboxState
  m_stateManager.addState(0, std::make_shared<SandboxState>(this));
  m_stateManager.addState(1, std::make_shared<PostProcessState>(this));
  m_stateManager.activateState(0);
}

bool SandboxGame::onUpdate(float deltaTime) {
  if (!m_hasLoggedUpdate) {
    LOG_INFO() << "SandboxGame updating! First frame delta time: " << deltaTime;
    m_hasLoggedUpdate = true;
  }

  // TAB switches between the 2D sandbox and the post-processing example.
  if (thengine::Input::isKeyJustPressed(thengine::Key::Tab)) {
    m_activeStateId = 1 - m_activeStateId;
    m_stateManager.activateState(m_activeStateId);
  }

  return m_stateManager.update(deltaTime);
}

void SandboxGame::onRender(float deltaTime) {
  if (!m_hasLoggedRender) {
    LOG_INFO() << "SandboxGame rendering! First frame delta time: " << deltaTime;
    m_hasLoggedRender = true;
  }

  m_stateManager.render();
}

void SandboxGame::onReleaseContent() {
  LOG_INFO() << "SandboxGame releasing content!";
}

void SandboxGame::onShutdown() { LOG_INFO() << "SandboxGame shutting down!"; }
