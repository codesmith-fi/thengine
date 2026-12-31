#pragma once

#include "Terrarium.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace ottiaiset {

// Runtime copies; only explicitly enabled friendly fire can remove saved specimens.
class TerrariumHabitat {
public:
    struct Agent {
        Critter critter;
        bool wet = false, active = true;
        std::uint64_t collectionId = 0;
        SpecimenName name;
        std::uint64_t seed = 0;
    };
    struct MealIdentity {
        std::uint64_t collectionId = 0;
        SpecimenName name;
        int generation = 0;
        std::uint64_t seed = 0;
        std::uint32_t critterId = 0;
        Genome genes{};
    };
    struct MealEvent {
        MealIdentity predator, prey;
        std::uint64_t sequence = 0;
    };
    static constexpr std::size_t kLogCapacity = 8;
    static constexpr std::size_t kHeadlineBytes = 200;
    using Headline = std::array<char,kHeadlineBytes>;
    [[nodiscard]] static Headline headline(const MealEvent& meal) {
        const auto display=[](const MealIdentity& identity) {
            std::array<char,64> name{};
            if(identity.name.empty()) std::snprintf(name.data(),name.size(),"Specimen #%llu",static_cast<unsigned long long>(identity.collectionId));
            else std::snprintf(name.data(),name.size(),"%s",identity.name.c_str());
            return name;
        };
        const auto hunter=display(meal.predator), prey=display(meal.prey);
        Headline result{};
        const char* phrases[] = {
            "%s just digested %s and it was obviously delicious.",
            "%s filed %s under Dietary Adjustments.",
            "%s made an executive summary of %s."
        };
        std::snprintf(result.data(),result.size(),phrases[meal.sequence%3],hunter.data(),prey.data());
        return result;
    }
    [[nodiscard]] std::size_t logSize() const { return m_logCount; }
    [[nodiscard]] const MealEvent& latestMeal(std::size_t i) const {
        return m_log[(m_logNext+kLogCapacity-1-i)%kLogCapacity];
    }
    // A replay can reuse an ID with different genes; do not mark that
    // unrelated critter as eaten. This is intentionally a session-only log.
    [[nodiscard]] const MealIdentity* eatenAncestor(std::uint64_t seed,const BirthRecord& record) const {
        if(!record.id)return nullptr;
        for(std::size_t i=0;i<m_logCount;++i) {
            const auto& prey=latestMeal(i).prey;
            if(prey.seed==seed&&prey.critterId==record.id&&prey.genes==record.genes)return &prey;
        }
        return nullptr;
    }
    static constexpr std::size_t kMaxLights = TerrariumLighting::kMaxLights;
    struct Lamp { float r,g,b; };
    static constexpr std::array<Lamp,TerrariumLighting::kColorCount> kColors{{{1,.79f,.48f},{.43f,.8f,1},{.8f,.45f,1},{.44f,1,.65f},{1,.35f,.45f}}};
    void reset(const Terrarium& collection) {
        m_lighting=collection.lighting();
        m_count = collection.size(); m_chaos = false; m_time = 0; m_pendingCount = 0;
        for (std::size_t i=0;i<m_count;++i) {
            const auto& s = collection.at(i);
            Rng rng(s.collectionId);
            auto& a = m_agents[i];
            a = {s.critter,s.wet,true,s.collectionId,s.name,s.seed};
            a.critter.pos = {rng.range(s.wet?-440.f:65.f,s.wet?-65.f:440.f),rng.range(-220.f,220.f)};
            a.critter.heading = rng.range(-3.14f,3.14f);
        }
    }
    void toggleChaos() { m_chaos = !m_chaos; }
    // Call only from the habitat controller after an explicitly confirmed
    // friendly-fire step. Match immutable IDs before deleting a saved specimen.
    std::size_t pruneKilled(Terrarium& collection) {
        if (!m_chaos) return 0;
        std::size_t removed=0;
        // Pending events retain identities even after the collection is compacted.
        // Publish only events whose victim really was removed, once, in bite order.
        for(std::size_t i=0;i<m_pendingCount;++i) {
            auto event=m_pending[i];
            for(std::size_t j=0;j<collection.size();++j) {
                if(collection.at(j).collectionId!=event.prey.collectionId) continue;
                if(collection.remove(j)) {
                    ++removed;
                    event.sequence=m_mealSequence++;
                    m_log[m_logNext]=event;
                    m_logNext=(m_logNext+1)%kLogCapacity;
                    m_logCount=std::min(m_logCount+1,kLogCapacity);
                }
                break;
            }
        }
        m_pendingCount=0;
        std::size_t live=0;
        for(std::size_t i=0;i<m_count;++i) if(m_agents[i].active) m_agents[live++]=m_agents[i];
        m_count=live;
        return removed;
    }
    [[nodiscard]] bool chaos() const { return m_chaos; }
    [[nodiscard]] std::size_t size() const { return m_count; }
    [[nodiscard]] const Agent& at(std::size_t i) const { return m_agents[i]; }
    [[nodiscard]] std::size_t active() const {
        return std::count_if(m_agents.begin(),m_agents.begin()+m_count,[](const Agent& a){return a.active;});
    }
    [[nodiscard]] std::size_t lights() const { return m_lighting.count; }
    [[nodiscard]] Lamp light(std::size_t i) const { return kColors[m_lighting.colors[i]]; }
    void addLight() { if (m_lighting.count<kMaxLights) { m_lighting.colors[m_lighting.count]=m_lighting.nextColor; ++m_lighting.count; } }
    void removeLight() { if (m_lighting.count) --m_lighting.count; }
    void cycleLight() {
        auto& l=m_lighting;
        l.nextColor=(l.count?l.colors[l.count-1]+1:l.nextColor+1)%kColors.size();
        if (l.count) l.colors[l.count-1]=l.nextColor;
    }
    [[nodiscard]] bool flares() const { return m_lighting.flares; }
    void toggleFlares() { m_lighting.flares = !m_lighting.flares; }
    [[nodiscard]] const TerrariumLighting& lighting() const { return m_lighting; }
    void step(float dt) {
        dt=std::clamp(dt,0.f,.05f); m_time+=dt;
        for (std::size_t i=0;i<m_count;++i) {
            auto& a=m_agents[i]; if (!a.active) continue;
            auto& c=a.critter;
            float dx=std::cos(c.heading+.35f*std::sin(m_time*.8f+i*2.7f));
            float dz=std::sin(c.heading+.35f*std::sin(m_time*.8f+i*2.7f));
            const float lo=a.wet?-445.f:55.f, hi=a.wet?-55.f:445.f;
            const auto steer=[&](float x,float z,float strength){dx+=x*strength;dz+=z*strength;};
            if(c.pos.x<lo+65) steer(1,0,2);
            if(c.pos.x>hi-65) steer(-1,0,2);
            if(c.pos.y<-225+65) steer(0,1,2);
            if(c.pos.y>225-65) steer(0,-1,2);
            std::size_t prey=m_count; float best=220.f*220.f;
            for(std::size_t j=0;j<m_count;++j) {
                if(i==j||!m_agents[j].active||m_agents[j].wet!=a.wet) continue;
                auto& b=m_agents[j].critter;
                const float x=b.pos.x-c.pos.x,z=b.pos.y-c.pos.y,d2=x*x+z*z;
                const float d=std::sqrt(std::max(d2,1.f));
                const bool hunts=m_chaos&&c.genes[kDiet]>.5f&&b.genes[kDiet]<=.5f;
                if(hunts&&d2<best) {best=d2;prey=j;}
                else if(d<48) steer(-x/d,-z/d,1.3f*(1-d/48));
            }
            if(prey<m_count) {
                auto& b=m_agents[prey].critter;
                if(best<28.f*28.f) {
                    auto& victim=m_agents[prey];
                    if(m_pendingCount<m_pending.size()) {
                        m_pending[m_pendingCount++]={{a.collectionId,a.name,c.generation,a.seed,c.id,c.genes},{victim.collectionId,victim.name,b.generation,victim.seed,b.id,b.genes},0};
                        victim.active=false;
                    }
                }
                else { const float d=std::sqrt(best); steer((b.pos.x-c.pos.x)/d,(b.pos.y-c.pos.y)/d,3); }
            }
            const float angle=std::atan2(dz,dx);
            c.heading+=std::clamp(std::remainder(angle-c.heading,6.2831853f),-3*dt,3*dt);
            c.speed=(22+28*c.genes[kRhythm])*(prey<m_count?1.5f:1.f);
            c.pos.x=std::clamp(c.pos.x+std::cos(c.heading)*c.speed*dt,lo,hi);
            c.pos.y=std::clamp(c.pos.y+std::sin(c.heading)*c.speed*dt,-225.f,225.f);
            c.stride=std::fmod(c.stride+c.speed*dt/std::max(1.f,c.stepLength())*3.14159f,6.2831853f);
        }
    }
private:
    std::array<Agent,Terrarium::kCapacity> m_agents{};
    std::array<MealEvent,Terrarium::kCapacity> m_pending{};
    std::array<MealEvent,kLogCapacity> m_log{};
    std::size_t m_pendingCount=0,m_logCount=0,m_logNext=0;
    std::uint64_t m_mealSequence=0;
    TerrariumLighting m_lighting;
    std::size_t m_count=0;
    float m_time=0;
    bool m_chaos=false;
};
}
