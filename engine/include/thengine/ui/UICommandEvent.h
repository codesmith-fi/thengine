#pragma once
#include "thengine/utils/Event.h"
#include <string>

namespace thengine {

class UICommandEvent : public Event<const std::string&> {
public:
    static UICommandEvent& getInstance() {
        static UICommandEvent instance;
        return instance;
    }
};

} // namespace thengine
