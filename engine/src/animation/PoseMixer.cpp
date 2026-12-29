#include "thengine/animation/PoseMixer.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace thengine::animation {
namespace {
float weight(float value) {
    if (!std::isfinite(value)) throw std::invalid_argument("Nonfinite pose weight");
    return std::clamp(value, 0.f, 1.f);
}
}

void applyLayer(std::span<Pose> destination, std::span<const Pose> layer, PoseLayer options) {
    const auto count = destination.size();
    if (layer.size() != count || (!options.mask.empty() && options.mask.size() != count)
        || (!options.reference.empty() && options.reference.size() != count))
        throw std::invalid_argument("Pose layer size mismatch");

    const float gain = weight(options.weight);
    for (std::size_t i = 0; i < count; ++i) {
        const float t = options.mask.empty() ? gain : gain * weight(options.mask[i]);
        if (t == 0) continue;
        Pose& dst = destination[i];
        const Pose& src = layer[i];
        if (options.reference.empty()) {
            dst.position += (src.position - dst.position) * t;
            dst.scale += (src.scale - dst.scale) * t;
            dst.rotation = Quaternion::slerp(dst.rotation, src.rotation, t);
        } else {
            const Pose& ref = options.reference[i];
            dst.position += (src.position - ref.position) * t;
            dst.scale += (src.scale - ref.scale) * t;
            const auto delta = ref.rotation.normalized().conjugate() * src.rotation.normalized();
            dst.rotation = (dst.rotation * Quaternion::slerp(Quaternion::identity(), delta, t)).normalized();
        }
    }
}

PoseMixer::PoseMixer(std::span<const Pose> initial)
    : base_(initial.begin(), initial.end()), snapshot_(base_), output_(base_) {}

void PoseMixer::startFade(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0)
        throw std::invalid_argument("Invalid fade duration");
    // A restart freezes the last mixed base, before recoil and procedural IK.
    interrupted_ = pending_;
    if (interrupted_) snapshot_ = base_;
    pending_ = true;
    elapsed_ = 0;
    duration_ = seconds;
}

void PoseMixer::update(double dt, std::span<const Pose> source, std::span<const Pose> target) {
    if (!std::isfinite(dt) || dt < 0 || source.size() != base_.size()
        || (pending_ && target.size() != base_.size()))
        throw std::invalid_argument("Invalid mixer time or pose count");
    const auto from = pending_ && interrupted_ ? std::span<const Pose>(snapshot_) : source;
    std::copy(from.begin(), from.end(), base_.begin());
    if (pending_) {
        elapsed_ += dt;
        if (elapsed_ >= duration_) {
            std::copy(target.begin(), target.end(), base_.begin());
            pending_ = false;
        } else {
            const float t = static_cast<float>(elapsed_ / duration_);
            applyLayer(base_, target, {t * t * (3 - 2 * t)});
        }
    }
    output_ = base_;
}

void PoseMixer::apply(std::span<const Pose> layer, PoseLayer options) {
    applyLayer(output_, layer, options);
}
}
