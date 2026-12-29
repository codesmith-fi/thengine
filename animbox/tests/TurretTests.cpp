#include "../src/TurretDemo.h"
#include <stdexcept>

int main() {
    demo::TurretDemo turret;
    bool kicked = false, returned = false;
    for (int frame = 0; frame < 600; ++frame) {
        if (frame == 20 || frame == 39 || frame == 177) turret.reverse();
        turret.update(1.0/60);
        std::array<thengine::Vector3,6> centers{};
        int index = 0;
        turret.render([&](bool, const auto& matrix, auto, auto) {
            centers.at(index++) = matrix.transformPoint({});
        });
        const auto pivot = centers[2];
        const auto barrel = centers[4] - pivot;
        const auto target = centers[5] - pivot;
        if (!(barrel.normalized().dot(target.normalized()) > 0.99999f))
            throw std::runtime_error("Turret lost target");
        if (barrel.length() < 0.96f) kicked = true;
        if (kicked && barrel.length() > 1.18f) returned = true;
    }
    if (!returned) throw std::runtime_error("Missing recoil or recovery");
}
