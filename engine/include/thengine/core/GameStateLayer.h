#pragma once

namespace thengine {

class GameStateLayer {
public:
    virtual ~GameStateLayer() = default;

    virtual void onAttach() {}
    virtual void onDetach() {}

    virtual void update(float deltaTime) = 0;
    virtual void render() = 0;
};

} // namespace thengine
