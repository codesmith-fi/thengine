#include "VectorboxGame.h"
#include "states/DreamBlastState.h"
#include "states/SpaceRogueState.h"
#include "states/VectorboxState.h"
#include "thengine/DebugLogger.h"
#include "thengine/Input.h"
#include "thengine/graphics/Shader.h"
#include <cstdlib>

VectorboxGame::VectorboxGame(const std::string &title, int width, int height)
    : thengine::Game(title, width, height) {}

VectorboxGame::~VectorboxGame() = default;

void VectorboxGame::onInitialize() {
  LOG_INFO() << "VectorboxGame initialized!";
  m_content = std::make_unique<thengine::ContentManager>(getRenderer());
  m_spriteBatch = std::make_unique<thengine::SpriteBatch>(getRenderer());
  m_vectorBatch = std::make_unique<thengine::VectorBatch>(getRenderer());
  if (!m_audio.initialize()) {
    LOG_WARN() << "VectorboxGame: AudioManager unavailable (continuing silent).";
  }
}

void VectorboxGame::onLoadContent() {
  auto vert = m_content->load<thengine::Shader>("assets/shaders/basic.vert");
  auto frag = m_content->load<thengine::Shader>("assets/shaders/basic.frag");
  m_basicEffect =
      std::make_shared<thengine::BasicEffect>(getRenderer(), vert, frag);

  m_debugFont = m_content->loadFont("assets/fonts/DejaVuSansMono.ttf", 24.0f);

  // State 0 = aquarium, 1 = DreamBlast, 2 = SpaceRogue
  m_stateManager.addState(0, std::make_shared<VectorboxState>(this));
  m_stateManager.addState(1, std::make_shared<DreamBlastState>(this));
  m_stateManager.addState(2, std::make_shared<SpaceRogueState>(this));
  // Default aquarium. VECTORBOX_START_DREAMBLAST=1 or VECTORBOX_START_SPACEROGUE=1.
  int startId = 0;
  const char *startDream = std::getenv("VECTORBOX_START_DREAMBLAST");
  const char *startRogue = std::getenv("VECTORBOX_START_SPACEROGUE");
  if (startRogue && startRogue[0] == '1') {
    startId = 2;
  } else if (startDream && startDream[0] == '1') {
    startId = 1;
  }
  switchToState(startId);
}

void VectorboxGame::switchToState(int id) {
  if (id < 0 || id > 2) {
    return;
  }
  if (id == m_activeStateId && m_stateManager.getActiveState()) {
    return;
  }
  m_activeStateId = id;
  m_stateManager.activateState(id);
  const char *name = id == 0 ? "Aquarium" : id == 1 ? "DreamBlast" : "SpaceRogue";
  LOG_INFO() << "VectorboxGame: activated state id " << id << " (" << name << ")";
}

bool VectorboxGame::onUpdate(float deltaTime) {
  if (thengine::Input::isKeyJustPressed(thengine::Key::F1)) {
    switchToState(0);
  } else if (thengine::Input::isKeyJustPressed(thengine::Key::F2)) {
    switchToState(1);
  } else if (thengine::Input::isKeyJustPressed(thengine::Key::F3)) {
    switchToState(2);
  } else if (thengine::Input::isKeyJustPressed(thengine::Key::Tab)) {
    // SpaceRogue hacking / CRT death own Tab — don't steal mode cycling.
    bool blockTab = false;
    if (m_activeStateId == 2) {
      if (auto *rogue = dynamic_cast<SpaceRogueState *>(
              m_stateManager.getActiveState().get())) {
        blockTab = rogue->isHacking() || rogue->isLifeSupportDown();
      }
    }
    if (!blockTab) {
      switchToState((m_activeStateId + 1) % 3);
    }
  }

  m_audio.update(deltaTime);
  return m_stateManager.update(deltaTime);
}

void VectorboxGame::onRender(float /*deltaTime*/) {
  m_stateManager.render();
}

void VectorboxGame::onReleaseContent() {
  LOG_INFO() << "VectorboxGame releasing content!";
}

void VectorboxGame::onShutdown() {
  m_audio.shutdown();
  LOG_INFO() << "VectorboxGame shutting down!";
}
