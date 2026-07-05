#include "thengine/utils/DiceRoller.h"
#include <regex>
#include <random>
#include <cstdlib>

namespace thengine {

int DiceRoller::roll(const std::string& formula) {
    if (formula.empty()) {
        return 0;
    }

    int numDice = 0;
    int numSides = 0;
    int modifier = 0;
    char d_char = '\0';
    char sign_char = '\0';

    int items = sscanf(formula.c_str(), "%d%c%d%c%d", &numDice, &d_char, &numSides, &sign_char, &modifier);
    if (items < 3) {
        return 0;
    }
    if (d_char != 'd' && d_char != 'D') {
        return 0;
    }

    if (items == 5) {
        if (sign_char == '-') {
            modifier = -modifier;
        } else if (sign_char != '+') {
            return 0;
        }
    } else if (items == 4) {
        return 0; // Matched sign but no modifier value
    } else {
        modifier = 0;
    }

    if (numDice <= 0 || numSides <= 0) {
        return 0;
    }

    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_int_distribution<int> distrib(1, numSides);

    int total = 0;
    for (int i = 0; i < numDice; ++i) {
        total += distrib(gen);
    }

    return total + modifier;
}

} // namespace thengine
