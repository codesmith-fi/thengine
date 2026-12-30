#pragma once

#include <SDL3/SDL_events.h>

namespace thengine::detail {
void processTouchEvent(const SDL_TouchFingerEvent& event);
void cancelTouches() noexcept;
void resetTouches() noexcept;
}
