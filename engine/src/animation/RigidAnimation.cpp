#include "thengine/animation/RigidAnimation.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace thengine::animation {
namespace {
bool valid(Vector3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
bool valid(Quaternion q) {
    const float n = q.w*q.w + q.x*q.x + q.y*q.y + q.z*q.z;
    return std::isfinite(n) && n > 1e-10f;
}

template<class T>
void check(const std::vector<RigidKey<T>>& keys, double duration) {
    double previous = -1;
    for (const auto& k : keys) {
        if (!(k.time >= 0 && k.time > previous && k.time <= duration && valid(k.value)))
            throw std::invalid_argument("Invalid rigid animation key");
        previous = k.time;
    }
}

Vector3 mix(Vector3 a, Vector3 b, float t) { return a + (b - a) * t; }
Quaternion mix(Quaternion a, Quaternion b, float t) {
    return Quaternion::slerp(a.normalized(), b.normalized(), t);
}

template<class T>
T evaluate(const std::vector<RigidKey<T>>& keys, double time, T fallback) {
    if (keys.empty()) return fallback;
    if (time <= keys.front().time) return keys.front().value;
    if (time >= keys.back().time) return keys.back().value;
    auto b = std::upper_bound(keys.begin(), keys.end(), time,
                              [](double t, const auto& key) { return t < key.time; });
    const auto& a = *(b - 1);
    return mix(a.value, b->value, static_cast<float>((time - a.time) / (b->time - a.time)));
}

Matrix4x4 translate(Vector3 v) { return Matrix4x4::createTranslation(v.x, v.y, v.z); }
}

RigidClip::RigidClip(double seconds, std::vector<Part> parts)
    : seconds_(seconds), parts_(std::move(parts)) {
    if (!std::isfinite(seconds) || seconds <= 0)
        throw std::invalid_argument("Expected positive clip duration");
    for (std::size_t i = 0; i < size(); ++i) {
        const auto& p = parts_[i];
        if (p.parent < -1 || (p.parent >= 0 && static_cast<std::size_t>(p.parent) >= i)
            || !valid(p.pivot) || !valid(p.rest.position) || !valid(p.rest.rotation)
            || !valid(p.rest.scale))
            throw std::invalid_argument("Invalid rigid part or parent order");
        check(p.positions, seconds);
        check(p.rotations, seconds);
        check(p.scales, seconds);
    }
}

void RigidClip::sample(double time, std::span<Pose> local) const {
    if (!std::isfinite(time) || local.size() != size())
        throw std::invalid_argument("Invalid sample time or pose count");
    for (std::size_t i = 0; i < size(); ++i) {
        const auto& p = parts_[i];
        local[i] = {evaluate(p.positions, time, p.rest.position),
                    evaluate(p.rotations, time, p.rest.rotation).normalized(),
                    evaluate(p.scales, time, p.rest.scale)};
    }
}

void RigidClip::resolve(std::span<const Pose> local, std::span<Matrix4x4> world,
                        const Matrix4x4& root) const {
    if (local.size() != size() || world.size() != size())
        throw std::invalid_argument("Expected one pose and matrix per part");
    for (std::size_t i = 0; i < size(); ++i) {
        const auto& part = parts_[i];
        const auto& p = local[i];
        const auto& parent = part.parent < 0 ? root : world[part.parent];
        world[i] = parent * translate(p.position + part.pivot)
            * p.rotation.normalized().toMatrix4x4()
            * Matrix4x4::createScale(p.scale.x, p.scale.y, p.scale.z)
            * translate(-part.pivot);
    }
}

RigidPlayer::RigidPlayer(std::shared_ptr<const RigidClip> clip) : clip_(std::move(clip)) {
    if (!clip_) throw std::invalid_argument("Missing rigid clip");
    local_.resize(clip_->size());
    world_.resize(clip_->size());
    seek(0);
}

void RigidPlayer::seek(double seconds) {
    if (!std::isfinite(seconds)) throw std::invalid_argument("Invalid playback time");
    const double end = clip_->duration();
    if (loop) {
        seconds = std::fmod(seconds, end);
        if (seconds < 0) seconds += end;
    }
    time_ = std::clamp(seconds, 0.0, end);
    clip_->sample(time_, local_);
}

void RigidPlayer::advance(double deltaSeconds) {
    if (!paused && speed != 0) seek(time_ + deltaSeconds * speed);
}

std::span<const Matrix4x4> RigidPlayer::resolve(const Matrix4x4& root) {
    clip_->resolve(local_, world_, root);
    return world_;
}
} // namespace thengine::animation
