#pragma once
#include <unordered_map>
#include <memory>

namespace thengine {
class GameState;

class GameStateManager {
public:
    GameStateManager();
    ~GameStateManager() = default;

    // Prevent copy/move
    GameStateManager(const GameStateManager&) = delete;
    GameStateManager& operator=(const GameStateManager&) = delete;
    GameStateManager(GameStateManager&&) = delete;
    GameStateManager& operator=(GameStateManager&&) = delete;

    void addState(int id, std::shared_ptr<GameState> state);
    void activateState(int id);
    void clear();

    bool update(float deltaTime);
    void render();

    std::shared_ptr<GameState> getActiveState() const { return m_activeState; }

private:
    std::unordered_map<int, std::shared_ptr<GameState>> m_states;
    std::shared_ptr<GameState> m_activeState;
};

} // namespace thengine
