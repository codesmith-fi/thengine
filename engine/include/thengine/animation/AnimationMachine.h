#pragma once
#include "thengine/animation/RigidAnimation.h"
#include <cstddef>
#include <string>

namespace thengine::animation {

struct AnimationState {
    std::string name;
    std::shared_ptr<const RigidClip> clip;
    double speed = 1;      // Negative starts at the end. Zero holds a pose.
    bool loop = false;
    double holdPhase = 0;  // Normalized sample time when speed is zero.
};

enum class Trigger { Finished, ParameterOn, ParameterOff, Event };

struct Transition {
    std::size_t from, to;
    Trigger trigger;
    std::size_t input = 0;
    int priority = 0;
    double fade = 0;
    bool preservePhase = false;
};

class AnimationGraph {
public:
    AnimationGraph(std::vector<AnimationState> states, std::vector<Transition> transitions,
                   std::size_t parameters = 0, std::size_t events = 0);
    const AnimationState& state(std::size_t id) const { return states_.at(id); }
private:
    friend class AnimationMachine;
    const std::vector<AnimationState> states_;
    const std::vector<Transition> transitions_;
    const std::size_t parameters_, events_;
};

class AnimationMachine {
public:
    explicit AnimationMachine(std::shared_ptr<const AnimationGraph> graph, std::size_t initial = 0);
    void setParameter(std::size_t id, bool value) { parameters_.at(id) = value; }
    void fire(std::size_t id) { events_.at(id) = true; }
    bool paused = false;
    // False means the transition budget was exhausted. The last pose remains valid.
    bool advance(double seconds);
    std::size_t stateId() const { return current_; }
    const AnimationState& state() const { return graph_->state(current_); }
    double time() const { return time_; }
    std::span<Pose> local() { return output_; }
    std::span<const Matrix4x4> resolve(const Matrix4x4& root = Matrix4x4::identity());
private:
    const Transition* select() const;
    void sample();
    std::shared_ptr<const AnimationGraph> graph_;
    std::size_t current_;
    double time_ = 0, fade_ = 0, elapsed_ = 0;
    std::vector<unsigned char> parameters_, events_;
    std::vector<Pose> base_, source_, output_;
    std::vector<Matrix4x4> world_;
};
}
