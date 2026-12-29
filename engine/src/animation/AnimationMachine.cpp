#include "thengine/animation/AnimationMachine.h"
#include "thengine/animation/PoseMixer.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace thengine::animation {
namespace {
double entry(const AnimationState& state) {
    if (state.speed == 0) return state.holdPhase * state.clip->duration();
    return state.speed < 0 ? state.clip->duration() : 0;
}

double remaining(const AnimationState& state, double time) {
    const double distance = state.speed < 0 ? time : state.clip->duration() - time;
    return distance / std::abs(state.speed);
}
}

AnimationGraph::AnimationGraph(std::vector<AnimationState> states, std::vector<Transition> transitions,
                               std::size_t parameters, std::size_t events)
    : states_(std::move(states)), transitions_(std::move(transitions)),
      parameters_(parameters), events_(events) {
    if (states_.empty()) throw std::invalid_argument("Empty animation graph");
    for (const auto& s : states_) {
        if (!s.clip || s.clip->size() != states_.front().clip->size() || !std::isfinite(s.speed)
            || !(s.holdPhase >= 0 && s.holdPhase <= 1))
            throw std::invalid_argument("Invalid animation state");
    }
    for (const auto& t : transitions_) {
        if (t.from >= states_.size() || t.to >= states_.size() || !std::isfinite(t.fade) || t.fade < 0)
            throw std::invalid_argument("Invalid transition endpoint or fade");
        if ((t.trigger == Trigger::Event && t.input >= events_)
            || ((t.trigger == Trigger::ParameterOn || t.trigger == Trigger::ParameterOff)
                && t.input >= parameters_))
            throw std::invalid_argument("Unknown animation input");
    }
}

AnimationMachine::AnimationMachine(std::shared_ptr<const AnimationGraph> graph, std::size_t initial)
    : graph_(std::move(graph)), current_(initial) {
    if (!graph_ || initial >= graph_->states_.size()) throw std::invalid_argument("Invalid initial state");
    parameters_.resize(graph_->parameters_);
    events_.resize(graph_->events_);
    const auto count = state().clip->size();
    base_.resize(count);
    source_.resize(count);
    output_.resize(count);
    world_.resize(count);
    time_ = entry(state());
    sample();
    output_ = base_;
}

const Transition* AnimationMachine::select() const {
    const Transition* best = nullptr;
    for (const auto& t : graph_->transitions_) {
        if (t.from != current_ || (best && best->priority >= t.priority)) continue;
        bool active = false;
        switch (t.trigger) {
        case Trigger::Finished:
            active = !state().loop && state().speed != 0 && remaining(state(), time_) == 0;
            break;
        case Trigger::ParameterOn: active = parameters_[t.input]; break;
        case Trigger::ParameterOff: active = !parameters_[t.input]; break;
        case Trigger::Event: active = events_[t.input]; break;
        }
        if (active) best = &t;
    }
    return best;
}

void AnimationMachine::sample() {
    state().clip->sample(time_, base_);
    if (elapsed_ < fade_) {
        const float t = static_cast<float>(elapsed_ / fade_);
        applyLayer(base_, source_, {1 - t*t*(3 - 2*t)});
    }
}

bool AnimationMachine::advance(double seconds) {
    if (!std::isfinite(seconds) || seconds < 0) throw std::invalid_argument("Invalid animation step");
    if (paused) return true;
    unsigned budget = 64;
    bool ok = true;
    while (true) {
        if (const auto* t = select()) {
            if (budget == 0) { ok = false; break; }
            --budget;
            if (t->trigger == Trigger::Event) events_[t->input] = false;
            const double phase = time_ / state().clip->duration();
            source_ = base_;
            current_ = t->to;
            time_ = t->preservePhase ? phase * state().clip->duration() : entry(state());
            fade_ = t->fade;
            elapsed_ = 0;
            sample();
            continue;
        }
        if (seconds == 0) break;

        const auto& s = state();
        const double duration = s.clip->duration();
        double step = seconds;
        if (s.loop && s.speed != 0) {
            const double period = duration / std::abs(s.speed);
            time_ = std::fmod(time_ + std::fmod(step, period)*s.speed, duration);
            if (time_ < 0) time_ += duration;
        } else if (s.speed != 0) {
            const double left = remaining(s, time_);
            if (left > 0 && left <= step) {
                step = left;
                time_ = s.speed < 0 ? 0 : duration;
            } else if (left > 0) {
                time_ = std::clamp(time_ + step*s.speed, 0., duration);
            }
        }
        elapsed_ += step;
        seconds -= step;
        sample();
    }
    std::fill(events_.begin(), events_.end(), 0);
    output_ = base_;
    return ok;
}

std::span<const Matrix4x4> AnimationMachine::resolve(const Matrix4x4& root) {
    state().clip->resolve(output_, world_, root);
    return world_;
}
}
