#pragma once

// Optional, session-local goals. This observer never writes a genome, consumes
// random numbers or affects the simulation. Only successful assisted births
// while a wish is selected count toward that wish.
#include "Ecosystem.h"
#include <array>
#include <cstddef>
#include <cstdint>

namespace ottiaiset {

enum class Wish : std::size_t { Off, BlueLegs, ReefGlider, TinyGrazer, GiantHunter, ManyLegs, Count };

struct WishDescription {
    const char* name;
    const char* criteria;
};
inline constexpr std::array<WishDescription,static_cast<std::size_t>(Wish::Count)> kWishes{{
    {"Off","Choose a breeding wish"},
    {"Blue legs","Hue .68-.88 + at least 1 leg pair"},
    {"Reef glider","Fins >= .70 + gills >= .70"},
    {"Tiny grazer","Size <= .35 + diet <= .35"},
    {"Giant hunter","Size >= .70 + diet >= .70"},
    {"Many legs","4 leg pairs + leg length >= .60"}
}};

struct WishTraits {
    bool first=false,second=false;
    [[nodiscard]] int score() const { return static_cast<int>(first)+static_cast<int>(second); }
    [[nodiscard]] bool matches() const { return first&&second; }
};
inline WishTraits wishTraits(Wish wish,const Genome& g) {
    switch(wish) {
        // The blue section of familyColour's cosine palette.
        case Wish::BlueLegs:return {g[kHue]>=.68f&&g[kHue]<=.88f,buildBody(g).legPairs>=1};
        case Wish::ReefGlider:return {g[kFins]>=.70f,g[kGills]>=.70f};
        case Wish::TinyGrazer:return {g[kSize]<=.35f,g[kDiet]<=.35f};
        case Wish::GiantHunter:return {g[kSize]>=.70f,g[kDiet]>=.70f};
        case Wish::ManyLegs:return {buildBody(g).legPairs==4,g[kLegLength]>=.60f};
        default:return {};
    }
}

class BreedingWishes {
public:
    struct Progress {
        unsigned births=0;
        int best=0;
        std::uint32_t achievedId=0;
        std::uint32_t lastId=0; // deduplicate repeated delivery; IDs increase within a world
    };
    [[nodiscard]] Wish current() const { return m_current; }
    [[nodiscard]] bool active() const { return m_current!=Wish::Off; }
    [[nodiscard]] const WishDescription& description() const { return kWishes[static_cast<std::size_t>(m_current)]; }
    [[nodiscard]] const Progress& progress() const { return m_progress[static_cast<std::size_t>(m_current)]; }
    void cycle() { m_current=static_cast<Wish>((static_cast<std::size_t>(m_current)+1)%kWishes.size()); }
    // Return true exactly once on the successful matching birth.
    bool record(const Critter& offspring) {
        if(!active()||!offspring.id||offspring.dead||!offspring.assisted||!offspring.parentA||!offspring.parentB)return false;
        auto& p=m_progress[static_cast<std::size_t>(m_current)];
        if(p.achievedId||offspring.id<=p.lastId)return false;
        p.lastId=offspring.id;
        ++p.births;
        const auto traits=wishTraits(m_current,offspring.genes);
        p.best=std::max(p.best,traits.score());
        if(!traits.matches())return false;
        p.achievedId=offspring.id;
        return true;
    }
    void reset() { m_progress={}; }
private:
    Wish m_current=Wish::Off;
    std::array<Progress,kWishes.size()> m_progress{};
};

} // namespace ottiaiset
