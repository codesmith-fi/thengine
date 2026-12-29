#pragma once
#include "thengine/math/Quaternion.h"
#include <memory>
#include <span>
#include <vector>

namespace thengine::animation {

struct Pose {
    Vector3 position{};
    Quaternion rotation{};
    Vector3 scale{1, 1, 1};
};

template<class T>
struct RigidKey {
    double time;
    T value;
};

struct Part {
    int parent = -1; // Parent precedes child, -1 attaches to the supplied root.
    Vector3 pivot{};
    Pose rest{};
    std::vector<RigidKey<Vector3>> positions;
    std::vector<RigidKey<Quaternion>> rotations;
    std::vector<RigidKey<Vector3>> scales;
};

class RigidClip {
public:
    RigidClip(double seconds, std::vector<Part> parts);
    double duration() const { return seconds_; }
    std::size_t size() const { return parts_.size(); }
    void sample(double time, std::span<Pose> local) const;
    void resolve(std::span<const Pose> local, std::span<Matrix4x4> world,
                 const Matrix4x4& root = Matrix4x4::identity()) const;
private:
    double seconds_;
    const std::vector<Part> parts_;
};

class RigidPlayer {
public:
    explicit RigidPlayer(std::shared_ptr<const RigidClip> clip);
    double speed = 1; // Negative plays backwards.
    bool loop = false;
    bool paused = false;
    double time() const { return time_; }
    void seek(double seconds);
    void advance(double deltaSeconds);
    std::span<Pose> local() { return local_; }
    std::span<const Matrix4x4> resolve(const Matrix4x4& root = Matrix4x4::identity());
private:
    std::shared_ptr<const RigidClip> clip_;
    double time_ = 0;
    std::vector<Pose> local_;
    std::vector<Matrix4x4> world_;
};

} // namespace thengine::animation
