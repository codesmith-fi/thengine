#pragma once
#include "thengine/animation/RigidAnimation.h"

namespace thengine::animation {

// An empty reference selects override. Otherwise add the delta from reference.
// An empty mask selects all parts. Spans are borrowed only during apply().
struct PoseLayer {
    float weight = 1;
    std::span<const float> mask{};
    std::span<const Pose> reference{};
};

void applyLayer(std::span<Pose> destination, std::span<const Pose> layer,
                PoseLayer options = {});

// Call startFade before the first fading frame. Supply both sampled clips
// each frame. Once complete, the destination clip becomes the new base.
class PoseMixer {
public:
    explicit PoseMixer(std::span<const Pose> initial);
    void startFade(double seconds);
    bool fading() const { return pending_; }
    void update(double dt, std::span<const Pose> source, std::span<const Pose> target = {});
    void apply(std::span<const Pose> layer, PoseLayer options = {});
    std::span<Pose> local() { return output_; }
private:
    std::vector<Pose> base_, snapshot_, output_;
    double elapsed_ = 0, duration_ = 0;
    bool pending_ = false, interrupted_ = false;
};
}
