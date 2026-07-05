#include "thengine/core/GameState.h"
#include "thengine/core/GameStateLayer.h"
#include "thengine/DebugLogger.h"

namespace thengine {

bool GameState::update(float deltaTime) {
    for (auto& layer : m_layers) {
        if (layer) {
            layer->update(deltaTime);
        }
    }
    return true;
}

void GameState::render() {
    for (auto& layer : m_layers) {
        if (layer) {
            layer->render();
        }
    }
}

void GameState::addLayer(std::shared_ptr<GameStateLayer> layer) {
    if (layer) {
        m_layers.push_back(layer);
        layer->onAttach();
    }
}

} // namespace thengine
