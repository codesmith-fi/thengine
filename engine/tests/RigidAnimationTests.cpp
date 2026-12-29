#include "thengine/animation/RigidAnimation.h"
#include <cmath>
#include <stdexcept>

using namespace thengine;
using namespace thengine::animation;

void near(double a, double b) {
    if (std::abs(a - b) < 0.0001) return;
    throw std::runtime_error("Expected " + std::to_string(b) + ", got " + std::to_string(a));
}

int main() {
    Part arm, tip;
    arm.pivot = {1, 0, 0};
    arm.positions = {{0, {}}, {2, {2, 0, 0}}};
    arm.scales = {{0, {1, 1, 1}}, {2, {3, 1, 1}}};
    const auto turn = [](float angle) { return Quaternion::fromAxisAngle({0, 0, 1}, angle); };
    arm.rotations = {{0, turn(2.9f)}, {2, turn(-2.9f)}};
    tip.parent = 0;
    tip.rest.position = {2, 0, 0};
    auto clip = std::make_shared<RigidClip>(2, std::vector<Part>{arm, tip});
    RigidPlayer a(clip), b(clip);
    for (int i = 0; i < 60; ++i) a.advance(1.0 / 60);
    near(b.time(), 0);
    b.advance(1);
    near(a.time(), b.time());
    auto world = a.resolve(Matrix4x4::createTranslation(3, 0, 0));
    near(world[0].transformPoint(arm.pivot).x, 5);
    near(world[1].transformPoint({}).x, 3); // Short arc through 180 degrees.
    a.speed = -2;
    a.advance(0);
    near(a.resolve()[1].transformPoint({}).x, 0);
    a.advance(0.25);
    near(a.time(), 0.5);
    a.advance(3);
    near(a.time(), 0);
    b.advance(10);
    near(b.time(), 2);
    b.loop = true;
    b.seek(2);
    near(b.time(), 0);
    b.advance(6.25);
    near(b.time(), 0.25);
    b.speed = -1;
    b.advance(0.5);
    near(b.time(), 1.75);
    b.paused = true;
    b.advance(1);
    near(b.time(), 1.75);
    b.local()[0] = Pose{};
    near(b.resolve()[1].transformPoint({}).x, 2);
    try {
        RigidClip invalid(2, {tip});
        return 1;
    } catch (const std::invalid_argument&) {}
    arm.positions[1].time = 0;
    try {
        RigidClip invalid(2, {arm});
        return 1;
    } catch (const std::invalid_argument&) {}
}
