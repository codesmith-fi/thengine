#pragma once
#include <string>

namespace thengine {

class DiceRoller {
public:
    // Rolls a dice formula (e.g., "1d4", "2d8", "1d4+4", "2d6-1") and returns the result.
    // Falls back to 0 on invalid formats.
    static int roll(const std::string& formula);
};

} // namespace thengine
