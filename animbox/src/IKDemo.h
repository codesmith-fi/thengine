#pragma once
#include "thengine/animation/InverseKinematics.h"
#include "thengine/math/Matrix4x4.h"
#include <array>
#include <cmath>

namespace demo {
using namespace thengine;
using M = Matrix4x4;
using V = Vector3;

inline M at(V v) { return M::createTranslation(v.x, v.y, v.z); }

template<class Draw>
void renderIK(int scene, float time, Draw draw) {
    auto links = [&](const auto& points) {
        for (std::size_t i = 1; i < points.size(); ++i) {
            const V delta = points[i] - points[i-1];
            draw(false, at((points[i] + points[i-1])*0.5f)
                 * M::createRotationZ(std::atan2(delta.y, delta.x)),
                 V{delta.length(), 0.13f, 0.15f}, Color{242, 151, 42, 255});
        }
        for (V p : points)
            draw(true, at(p), V{0.23f, 0.23f, 0.27f}, Color{164, 199, 222, 255});
    };
    const Color blue{57, 134, 194, 255};
    if (scene == 1) {
        const float slope = 0.26f * std::sin(time);
        const V normal{-std::sin(slope), std::cos(slope), 0};
        const V ground{0, -1.05f, 0};
        draw(false, at(ground - normal*0.08f) * M::createRotationZ(slope),
             V{4.6f, 0.16f, 1}, Color{73, 100, 120, 255});
        const float height = 0.52f + 0.12f * std::sin(time*1.7f);
        draw(false, at({0, height+0.15f, 0}), V{2.6f, 0.3f, 0.7f}, blue);
        for (float side : {-1.f, 1.f}) {
            const V hip{side*0.77f, height, 0};
            const std::array base{hip, hip+V{0,-1,0}, hip+V{0,-2,0}};
            const V foot = ground + V{side, side*std::tan(slope), 0} + normal*0.08f;
            std::array<V, 3> joints;
            animation::IKOptions options;
            options.pole = {side, 0, 0};
            animation::solveTwoBone(base, foot, joints, options);
            links(joints);
            draw(false, at(joints.back()) * M::createRotationZ(std::atan2(-normal.x, normal.y)),
                 V{0.59f, 0.16f, 0.36f}, blue);
        }
    } else {
        const std::array base{V{-1.4f,-0.9f,0}, V{-1.4f,0.1f,0}, V{-1,1,0},
                              V{0,1.3f,0}, V{1,1.3f,0}};
        std::array<V, 5> joints;
        const V target{1.1f + 0.7f*std::cos(time), 0.15f + 0.86f*std::sin(time*1.4f), 0};
        animation::solveFabrik(base, target, joints);
        draw(false, at(base.front()), V{0.65f, 0.35f, 0.5f}, blue);
        links(joints);
        draw(true, at(target), V{0.35f, 0.35f, 0.35f}, Color{63, 244, 154, 255});
    }
}
}
