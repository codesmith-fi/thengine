#pragma once
// The game's shapes, drawn with VectorBatch: Glenz solids, jellies and neon outlines.
#include "thengine/graphics/VectorBatch.h"
#include "thengine/physics/SoftBody2D.h"
#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"

namespace linkotahti {

// A turning, see-through octahedron with spikes: the classic Glenz vector.
// spike 1 gives a plain octahedron, larger values a star.
void drawGlenz(thengine::VectorBatch& batch, thengine::Vector2 centre, float radius, float spike,
               float time, thengine::Color a, thengine::Color b);

// The outline and body of a soft body made with createRegularPolygon.
void drawJelly(thengine::VectorBatch& batch, const thengine::SoftBody2D& body, thengine::Color color);

void drawRing(thengine::VectorBatch& batch, thengine::Vector2 centre, float radius, float thickness,
              thengine::Color color);

} // namespace linkotahti
