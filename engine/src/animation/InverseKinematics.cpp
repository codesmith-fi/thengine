#include "thengine/animation/InverseKinematics.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace thengine::animation {
namespace {
using V = Vector3;
using Chain = std::span<const V>;
using Output = std::span<V>;
constexpr float pi = std::numbers::pi_v<float>;
constexpr float eps = 1e-6f;

V unit(V v, V fallback) {
    const float len = v.length();
    return len > eps ? v * (1 / len) : fallback;
}

V perpendicular(V axis, V pole) {
    const V ref = std::abs(axis.x) < 0.8f ? V{1, 0, 0} : V{0, 1, 0};
    return unit(axis.cross(pole).cross(axis), axis.cross(ref).normalized());
}

float limit(IKOptions o, std::size_t joint) {
    return o.maxBend.empty() ? pi : std::clamp(o.maxBend[joint - 1], 0.f, pi);
}

V steer(V from, V to, float weight, float maximum, V pole) {
    const float angle = std::acos(std::clamp(from.dot(to), -1.f, 1.f));
    if (weight >= 1 && angle <= maximum) return to;
    const float step = std::min(maximum, angle * weight);
    const V tangent = perpendicular(from, angle > pi - eps ? pole : to);
    return from * std::cos(step) + tangent * std::sin(step);
}

void prepare(Chain base, Output out, IKOptions o) {
    if (base.size() < 2 || base.size() != out.size() || base.data() == out.data()
        || (!o.maxBend.empty() && o.maxBend.size() != base.size() - 2)
        || !std::isfinite(o.weight) || o.iterations < 1 || !(o.tolerance >= 0))
        throw std::invalid_argument("Invalid IK buffers or settings");
    for (std::size_t i = 1; i < base.size(); ++i)
        if (!((base[i] - base[i-1]).length() > eps))
            throw std::invalid_argument("IK requires nonzero links");
    std::copy(base.begin(), base.end(), out.begin());
}

float blend(Chain base, Output out, V target, IKOptions o) {
    if (o.weight < 1) {
        V previous = out[0];
        for (std::size_t i = 1; i < out.size(); ++i) {
            const V original = base[i] - base[i-1];
            const V solved = out[i] - previous;
            previous = out[i];
            V dir = steer(original.normalized(), solved.normalized(), o.weight, pi, o.pole);
            if (i > 1)
                dir = steer((out[i-1] - out[i-2]).normalized(), dir, 1, limit(o, i-1), o.pole);
            out[i] = out[i-1] + dir * original.length();
        }
    }
    return (out.back() - target).length();
}
}

float solveTwoBone(Chain base, V target, Output out, IKOptions o) {
    if (base.size() != 3) throw std::invalid_argument("Two links require three points");
    prepare(base, out, o);
    if (o.weight <= 0) return (base.back() - target).length();
    const V first = base[1] - base[0];
    const float a = first.length(), b = (base[2] - base[1]).length();
    const V axis = unit(target - base[0], unit(base[2] - base[0], first.normalized()));
    const float c = std::cos(limit(o, 1) * 0.5f);
    const float minimum = std::sqrt((a-b)*(a-b) + 4*a*b*c*c);
    const float d = std::clamp((target - base[0]).length(), std::min(minimum, a+b), a+b);
    const float x = d > eps ? std::clamp(0.5f * (d + (a-b)*(a+b)/d), -a, a) : 0;
    out[1] = base[0] + axis*x + perpendicular(axis, o.pole)*std::sqrt(std::max(0.f, a*a-x*x));
    out[2] = base[0] + axis*d;
    return blend(base, out, target, o);
}

float solveFabrik(Chain base, V target, Output out, IKOptions o) {
    prepare(base, out, o);
    if (o.weight <= 0) return (base.back() - target).length();
    const auto last = base.size() - 1;
    const V axis = unit(target - base[0], (base[1] - base[0]).normalized());
    float reach = 0;
    bool aligned = true;
    for (std::size_t i = 1; i <= last; ++i) {
        const V link = base[i] - base[i-1];
        reach += link.length();
        aligned &= link.normalized().cross(axis).length() < eps;
    }
    if ((target - base[0]).length() >= reach) {
        for (std::size_t i = 1; i <= last; ++i)
            out[i] = out[i-1] + axis * (base[i] - base[i-1]).length();
        return blend(base, out, target, o);
    }
    // A perfectly straight chain cannot start folding without a lateral offset.
    if (aligned && (target - base.back()).length() > o.tolerance) {
        const V bend = perpendicular(axis, o.pole) * (reach * 0.15f);
        for (std::size_t i = 1; i < last; ++i)
            out[i] += bend * std::sin(pi * float(i) / float(last));
    }
    for (int pass = 0; pass < o.iterations; ++pass) {
        out[last] = target;
        for (std::size_t i = last; i > 0; --i) {
            const V link = base[i-1] - base[i];
            out[i-1] = out[i] + unit(out[i-1] - out[i], link.normalized()) * link.length();
        }
        out[0] = base[0];
        V previous = axis;
        for (std::size_t i = 1; i <= last; ++i) {
            const V link = base[i] - base[i-1];
            V dir = unit(out[i] - out[i-1], link.normalized());
            if (i > 1) dir = steer(previous, dir, 1, limit(o, i-1), o.pole);
            out[i] = out[i-1] + dir * link.length();
            previous = dir;
        }
        if ((out[last] - target).length() <= o.tolerance) break;
    }
    return blend(base, out, target, o);
}
} // namespace thengine::animation
