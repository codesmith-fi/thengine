#pragma once

namespace thengine {

class [[deprecated("Use GameStateLayer, Entity, or ui::UIComponent instead")]] ActiveObject {
public:
    virtual ~ActiveObject() = default;
    virtual void update(float deltaTime) = 0;
};

} // namespace thengine
