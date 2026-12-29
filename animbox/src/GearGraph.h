#pragma once
#include "thengine/animation/AnimationMachine.h"

namespace demo {
inline std::shared_ptr<const thengine::animation::AnimationGraph> gearGraph() {
    using namespace thengine;
    using namespace thengine::animation;
    auto angle = [](float radians) { return Quaternion::fromAxisAngle({0, 0, 1}, radians); };
    Part upper, lower;
    upper.rest.position = {0, -0.5f, 0};
    upper.pivot = {0, 0.5f, 0};
    upper.rotations = {{0, angle(1.48f)}, {2, angle(0.26f)}};
    lower.parent = 0;
    lower.rest.position = {0, -1, 0};
    lower.pivot = upper.pivot;
    lower.rotations = {{0.35, angle(-2.66f)}, {2, angle(-0.55f)}};
    auto clip = std::make_shared<RigidClip>(2, std::vector<Part>{upper, lower});
    enum State { Stowed, Opening, Extended, Closing };
    return std::make_shared<AnimationGraph>(
        std::vector<AnimationState>{
            {"Stowed", clip, 0}, {"Opening", clip},
            {"Extended", clip, 0, false, 1}, {"Closing", clip, -1}},
        std::vector<Transition>{
            {Stowed, Opening, Trigger::ParameterOn},
            {Opening, Extended, Trigger::Finished},
            {Opening, Closing, Trigger::ParameterOff, 0, 1, 0, true},
            {Extended, Closing, Trigger::ParameterOff},
            {Closing, Stowed, Trigger::Finished},
            {Closing, Opening, Trigger::ParameterOn, 0, 1, 0, true}},
        1);
}
}
