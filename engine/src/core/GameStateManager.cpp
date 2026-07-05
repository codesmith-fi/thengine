#include "thengine/core/GameStateManager.h"
#include "thengine/core/GameState.h"

namespace thengine {

GameStateManager::GameStateManager()
    : m_activeState(nullptr) {}

void GameStateManager::addState(int id, std::shared_ptr<GameState> state) {
    if (state) {
        m_states[id] = state;
    }
}

void GameStateManager::activateState(int id) {
    auto it = m_states.find(id);
    if (it != m_states.end()) {
        if (m_activeState) {
            m_activeState->onExit();
        }
        m_activeState = it->second;
        if (m_activeState) {
            m_activeState->onEnter();
        }
    }
}

void GameStateManager::clear() {
    if (m_activeState) {
        m_activeState->onExit();
        m_activeState.reset();
    }
    m_states.clear();
}

bool GameStateManager::update(float deltaTime) {
    if (m_activeState) {
        return m_activeState->update(deltaTime);
    }
    return false; // No active state, stop loop
}

void GameStateManager::render() {
    if (m_activeState) {
        m_activeState->render();
    }
}

} // namespace thengine
