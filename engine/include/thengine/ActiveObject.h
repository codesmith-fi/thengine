#pragma once

namespace thengine {

class ActiveObject {
public:
    virtual ~ActiveObject() = default;
    virtual void update(float deltaTime) = 0;
};

} // namespace thengine
