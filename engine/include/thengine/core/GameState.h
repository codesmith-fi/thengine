#pragma once
#include <vector>
#include <memory>

namespace thengine {
class GameStateLayer;

class GameState {
public:
    GameState() = default;
    virtual ~GameState() = default;

    // Prevent copy/move
    GameState(const GameState&) = delete;
    GameState& operator=(const GameState&) = delete;
    GameState(GameState&&) = delete;
    GameState& operator=(GameState&&) = delete;

    virtual void onEnter() {}
    virtual void onExit() {}

    virtual bool update(float deltaTime);
    virtual void render();

    void addLayer(std::shared_ptr<GameStateLayer> layer);

protected:
    std::vector<std::shared_ptr<GameStateLayer>> m_layers;
};

} // namespace thengine
