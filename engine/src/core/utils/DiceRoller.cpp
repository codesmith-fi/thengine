#include "thengine/utils/DiceRoller.h"
#include <regex>
#include <random>
#include <cstdlib>

namespace thengine {

int DiceRoller::roll(const std::string& formula) {
    if (formula.empty()) {
        return 0;
    }

    // Match patterns:
    // Option 1: XdY
    // Option 2: XdY+Z
    // Option 3: XdY-Z
    // We can use a regex: ^([0-9]+)[dD]([0-9]+)(?:([+-])([0-9]+))?$
    static const std::regex pattern(R"(^([0-9]+)[dD]([0-9]+)(?:([+-])([0-9]+))?$)");
    std::smatch match;

    if (!std::regex_match(formula, match, pattern)) {
        return 0;
    }

    int numDice = std::stoi(match[1].str());
    int numSides = std::stoi(match[2].str());

    if (numDice <= 0 || numSides <= 0) {
        return 0;
    }

    int modifier = 0;
    if (match[3].matched && match[4].matched) {
        char sign = match[3].str()[0];
        int modVal = std::stoi(match[4].str());
        if (sign == '+') {
            modifier = modVal;
        } else if (sign == '-') {
            modifier = -modVal;
        }
    }

    // Roll the dice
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
