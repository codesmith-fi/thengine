#include "thengine/animation/PoseMixer.h"
#include <array>
#include <cmath>
#include <stdexcept>
#include <string>

using namespace thengine;
using namespace thengine::animation;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while (false)

int main() {
    std::array<Pose,2> a{}, b{}, c{}, reference{};
    b[0].position.x = 8;
    b[1].position.y = 4;
    b[1].scale.z = 3;
    c[0].position.x = -6;
    auto p = a;
    applyLayer(p,b,{0});
    CHECK(p[0].position.x == 0);
    constexpr float mask[]{0,0.5f};
    applyLayer(p,b,{1,mask});
    CHECK(p[0].position.x == 0 && p[1].position.y == 2 && p[1].scale.z == 2);
    applyLayer(p,b,{1});
    CHECK(p[0].position.x == 8 && p[1].position.y == 4);

    PoseMixer mixer(a);
    mixer.startFade(1);
    mixer.update(0.5,a,b);
    CHECK(mixer.local()[0].position.x == 4);
    mixer.apply(b,{0.25f,{},reference});
    CHECK(mixer.local()[0].position.x == 6);
    mixer.startFade(1);
    mixer.update(0,b,c);
    mixer.apply(b,{0.25f,{},reference});
    CHECK(mixer.local()[0].position.x == 6);
    mixer.update(1,b,c);
    CHECK(!mixer.fading() && mixer.local()[0].position.x == -6);
    mixer.startFade(0);
    mixer.update(0,c,b);
    CHECK(!mixer.fading() && mixer.local()[0].position.x == 8);

    const Vector3 x{1,0,0}, y{0,1,0};
    a[0].rotation = Quaternion::fromAxisAngle(y,3.1f);
    b[0].rotation = Quaternion::fromAxisAngle(y,-3.1f);
    mixer.startFade(1);
    Vector3 previous = a[0].rotation.rotate(x);
    for (int i=0; i<100; ++i) {
        mixer.update(0.01,a,b);
        const auto v = mixer.local()[0].rotation.rotate(x);
        CHECK(v.x < -0.99f && (v-previous).length() < 0.002f);
        previous = v;
    }
    reference[0].rotation = Quaternion::fromAxisAngle(x,0.4f);
    const auto delta = Quaternion::fromAxisAngle(x,1.2f);
    b[0].rotation = reference[0].rotation * delta;
    const auto expected = a[0].rotation.rotate(delta.rotate(y));
    applyLayer(a,b,{1,{},reference});
    CHECK((a[0].rotation.rotate(y)-expected).length() < 1e-5f);
}
