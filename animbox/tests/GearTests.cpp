#include "../src/GearGraph.h"
#include <cmath>
#include <stdexcept>

#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while (false)

int main() {
    thengine::animation::AnimationMachine gear(demo::gearGraph());
    CHECK(gear.state().name=="Stowed");
    gear.setParameter(0,true);
    CHECK(gear.advance(1) && gear.state().name=="Opening");
    const auto upper = gear.resolve()[0];
    const auto lower = gear.resolve()[1];
    gear.setParameter(0,false);
    CHECK(gear.advance(0) && gear.state().name=="Closing");
    const auto after = gear.resolve();
    for (int i=0; i<16; ++i) {
        CHECK(std::abs(after[0].m[i]-upper.m[i])<1e-6f);
        CHECK(std::abs(after[1].m[i]-lower.m[i])<1e-6f);
    }
    CHECK(gear.advance(0.25) && gear.time()==0.75);
    gear.setParameter(0,true);
    CHECK(gear.advance(0) && gear.time()==0.75);
    CHECK(gear.advance(5) && gear.state().name=="Extended");
    gear.setParameter(0,false);
    CHECK(gear.advance(2) && gear.state().name=="Stowed");
}
