// How the world and its critters look. The genes show on the body.
#pragma once

#include "Ecosystem.h"

#include "thengine/graphics/VectorBatch.h"

#include <vector>

namespace ottiaiset {

// The ground never changes, so its triangles are worked out once per world.
class Ground {
public:
    void build(const Terrain& terrain);
    void draw(thengine::VectorBatch& batch, thengine::Vector2 min, thengine::Vector2 max, float time) const;

private:
    struct Triangle { thengine::Vector2 a, b, c; thengine::Color color; };
    struct Shore { thengine::Vector2 a, b; };
    std::vector<Triangle> m_triangles;
    std::vector<Shore> m_shores;
    std::vector<thengine::Vector2> m_ripples;
};

[[nodiscard]] thengine::Color familyColour(float hue);
// Drawn `scale` times its true radius, `ahead` world units further along its
// course than the simulation has it. `wet`: it is in the water.
void drawCritter(thengine::VectorBatch& batch, const Critter& critter, bool wet, float ahead, float scale);

} // namespace ottiaiset
