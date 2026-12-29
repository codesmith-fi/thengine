#include "thengine/animation/AnimationMachine.h"
#include <cmath>
#include <stdexcept>

using namespace thengine::animation;
#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while (false)

int main() {
    Part part;
    part.positions = {{0,{}}, {1,{1,0,0}}};
    auto clip = std::make_shared<RigidClip>(1, std::vector<Part>{part});
    std::vector<AnimationState> states{
        {"idle",clip,0}, {"forward",clip}, {"backward",clip,-1}, {"loop",clip,1,true}};
    auto graph = [&](std::vector<Transition> edges) {
        return std::make_shared<AnimationGraph>(states,edges,1,1);
    };
    auto shared = graph({{0,1,Trigger::ParameterOn}, {0,2,Trigger::Event,0,5},
                         {1,2,Trigger::Finished}, {2,3,Trigger::Finished}});
    AnimationMachine a(shared), b(shared);
    a.setParameter(0,true);
    a.fire(0);
    a.paused = true;
    CHECK(a.advance(50) && a.stateId()==0);
    a.paused = false;
    CHECK(a.advance(0.25) && a.stateId()==2 && a.time()==0.75);
    CHECK(b.stateId()==0 && b.time()==0);
    b.setParameter(0,true);
    CHECK(b.advance(102.25) && b.stateId()==3 && b.time()==0.25);

    AnimationMachine once(graph({{0,1,Trigger::Event},{1,2,Trigger::Event}}));
    once.fire(0);
    CHECK(once.advance(0) && once.stateId()==1);
    CHECK(once.advance(0) && once.stateId()==1);
    once.fire(0);
    CHECK(once.advance(0) && once.stateId()==2);

    AnimationMachine fade(graph({{0,2,Trigger::Event,0,0,1},
                                 {2,1,Trigger::Event,0,0,0.5}}));
    fade.fire(0);
    CHECK(fade.advance(0.5));
    const auto x = fade.local()[0].position.x;
    CHECK(std::abs(x-0.25f)<1e-5f);
    fade.fire(0);
    CHECK(fade.advance(0) && fade.local()[0].position.x==x);
    CHECK(fade.advance(0.5) && fade.local()[0].position.x==0.5f);

    AnimationMachine cycle(graph({{0,1,Trigger::ParameterOff},{1,0,Trigger::ParameterOff}}));
    CHECK(!cycle.advance(0));
    try {
        graph({{0,4,Trigger::Finished}});
        return 1;
    } catch (const std::invalid_argument&) {}
}
