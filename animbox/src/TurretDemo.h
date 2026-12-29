#pragma once
#include "thengine/primitives/Color.h"
#include "thengine/animation/PoseMixer.h"
#include <array>
#include <cmath>

namespace demo {
class TurretDemo {
    using V = thengine::Vector3;
    using M = thengine::Matrix4x4;
    using Clip = thengine::animation::RigidClip;
    using Part = thengine::animation::Part;
    using Frame = std::array<thengine::animation::Pose, 3>;
    // Carriage -> aiming joint -> sliding barrel, pointing along local +Y.
    static Clip travel(float direction) {
        Part carriage, joint, barrel;
        carriage.positions = {{0, {0,-1,0}}, {1, {direction,-1,0}}, {2, {0,-1,0}}};
        joint.parent = 0;
        barrel.parent = 1;
        barrel.rest.position = {0,0.68f,0};
        return Clip(2, {carriage, joint, barrel});
    }
    static Clip shot() {
        Part barrel;
        barrel.positions = {{0, {}}, {0.06, {0,-0.28f,0}}, {0.38, {}}};
        return Clip(0.38, {Part{}, Part{}, barrel});
    }
    Clip left = travel(-0.85f), right = travel(0.85f), recoil = shot();
    Frame a{}, b{}, aim{}, kick{}, reference{};
    thengine::animation::PoseMixer mixer{a};
    std::array<M,3> world{};
    V target{};
    double time = 0;
    bool useRight = false, nextRight = false;
public:
    TurretDemo() { update(0); }
    void reverse() {
        nextRight = !nextRight;
        mixer.startFade(0.7);
    }
    void update(double dt) {
        time += dt;
        left.sample(std::fmod(time,2.),a);
        right.sample(std::fmod(time,2.),b);
        mixer.update(dt, useRight ? b : a, nextRight ? b : a);
        if (!mixer.fading()) useRight = nextRight;

        target = {1.6f*std::sin(float(time)), 1.17f+0.22f*std::cos(float(time)*2), 0};
        const V delta = target - mixer.local()[0].position;
        aim[1].rotation = thengine::Quaternion::fromAxisAngle({0,0,1},std::atan2(-delta.x,delta.y));
        constexpr float jointMask[]{0,1,0}, barrelMask[]{0,0,1};
        mixer.apply(aim, {1, jointMask});
        recoil.sample(std::fmod(time,0.95),kick);
        mixer.apply(kick, {1, barrelMask, reference});
        left.resolve(mixer.local(),world);
    }

    template<class Draw>
    void render(Draw draw) const {
        using thengine::Color;
        const Color steel{96,150,192,255}, gold{248,164,50,255};
        draw(false, M::createTranslation(0,-1.43f,0), V{3.6f,0.12f,0.6f}, steel);
        draw(false, world[0]*M::createTranslation(0,-0.23f,0), V{1,0.28f,0.64f}, steel);
        draw(true, world[1], V{0.65f,0.65f,0.72f}, gold);
        draw(false, world[2], V{0.19f,1.12f,0.2f}, steel);
        draw(false, world[2]*M::createTranslation(0,0.51f,0), V{0.27f,0.2f,0.28f}, gold);
        draw(true, M::createTranslation(target.x,target.y,target.z), V{0.25f,0.25f,0.25f}, Color{255,68,72,255});
    }
};
}
