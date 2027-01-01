#pragma once

#include "Project.h"
#include <functional>

namespace minidaw {
using Changed = std::function<void()>;
void amplitude(Json& env, const Changed& changed);
void filterGraph(const Json& filter);
void waveCards(Json& source, const Changed& changed);
} // namespace minidaw
