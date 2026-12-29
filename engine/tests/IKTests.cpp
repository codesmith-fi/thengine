#include "thengine/animation/InverseKinematics.h"
#include <array>
#include <cmath>
#include <stdexcept>
#include <string>

using namespace thengine::animation;
using V = thengine::Vector3;

void check(bool ok, int line) {
    if (!ok) throw std::runtime_error("IK check failed at line " + std::to_string(line));
}
#define CHECK(x) check((x), __LINE__)

template<class Points>
void lengths(const Points& points) {
    CHECK(points.front().length() < 1e-5f);
    for (std::size_t i = 1; i < points.size(); ++i)
        CHECK(std::abs((points[i] - points[i-1]).length() - 1) < 1e-4f);
}

int main() {
    const std::array base{V{}, V{1,0,0}, V{2,0,0}};
    std::array<V,3> leg;
    IKOptions opts;
    opts.pole = {0,0,-1};
    CHECK(solveTwoBone(base, {1,0,0}, leg, opts) < 1e-5f);
    CHECK(leg[1].z < -0.8f);
    lengths(leg);
    solveTwoBone(base, {}, leg);
    lengths(leg);
    CHECK(solveTwoBone(base, {0,5,0}, leg) == 3);
    lengths(leg);
    const float knee[]{1.f};
    opts.maxBend = knee;
    solveTwoBone(base, {}, leg, opts);
    CHECK(leg[2].length() > 1.75f);
    lengths(leg);
    const std::array arm{V{}, V{1,0,0}, V{2,0,0}, V{3,0,0}};
    std::array<V,4> out;
    CHECK(solveFabrik(arm, {1.5f,0,0}, out) < 0.001f);
    lengths(out);
    CHECK(solveFabrik(arm, {0,0,6}, out) == 3);
    lengths(out);
    opts = {};
    for (float weight : {0.f, 0.5f, 1.f}) {
        opts.weight = weight;
        const V target{0,1,1};
        const float err = solveFabrik(arm, target, out, opts);
        CHECK(weight != 1 || err < opts.tolerance);
        lengths(out);
        solveTwoBone(base, target, leg, opts);
        lengths(leg);
        if (weight == 0) CHECK(out.back().x == 3 && leg.back().x == 2);
    }
    const float limits[]{0.4f, 0.25f};
    opts.maxBend = limits;
    opts.iterations = 2;
    solveFabrik(arm, {0,1,0}, out, opts);
    lengths(out);
    for (int i = 1; i <= 2; ++i)
        CHECK((out[i]-out[i-1]).dot(out[i+1]-out[i]) >= std::cos(limits[i-1])-1e-5f);
}
