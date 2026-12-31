#pragma once

#include "Ecosystem.h"
#include <algorithm>
#include <cmath>

namespace ottiaiset {

struct Orbit {
    float x = kWorldWidth / 2, z = kWorldHeight / 2;
    float yaw = 0.0f, pitch = 0.85f, distance = 700.0f, elevation = 0.0f;
};
inline bool validOrbit(const Orbit& o) {
    return std::isfinite(o.x) && std::isfinite(o.z) && std::isfinite(o.yaw) &&
           std::isfinite(o.pitch) && std::isfinite(o.distance) && o.distance > 0 && std::isfinite(o.elevation);
}
struct Footprint { float minX, maxX, minZ, maxZ; };
inline constexpr float kOrbitFov = 0.8f;

// The ray segment from the camera to the lowest possible ground must stay
// within the rectangular world. Check all four corners, for the full range
// of possible target elevations, so hills cannot expose an outer edge.
inline Footprint orbitFootprint(const Orbit& o, float aspect, float minY, float maxElevation) {
    const float sy = std::sin(o.yaw), cy = std::cos(o.yaw);
    const float sp = std::sin(o.pitch), cp = std::cos(o.pitch);
    const float ox = sy*cp*o.distance, oz = cy*cp*o.distance;
    Footprint f{ox,ox,oz,oz};
    const float tangent = std::tan(kOrbitFov/2);
    for (float elevation : {0.0f, maxElevation}) for (float v : {-1.0f, 1.0f}) for (float u : {-1.0f, 1.0f}) {
        const float dx = -sy*cp + cy*u*tangent*aspect - sy*sp*v*tangent;
        const float dy = -sp + cp*v*tangent;
        const float dz = -cy*cp - sy*u*tangent*aspect - cy*sp*v*tangent;
        const float t = (minY - elevation - sp*o.distance)/std::min(-0.001f, dy);
        const float x = ox+dx*t, z = oz+dz*t;
        f.minX = std::min(f.minX,x); f.maxX = std::max(f.maxX,x);
        f.minZ = std::min(f.minZ,z); f.maxZ = std::max(f.maxZ,z);
    }
    return f;
}
inline Orbit constrainWorldOrbit(Orbit o, float aspect, const Terrain& terrain, float minY, float maxY) {
    if (!validOrbit(o)) o = {};
    if (!std::isfinite(aspect) || aspect <= 0) aspect = 16.0f/9.0f;
    o.yaw = std::remainder(o.yaw, 6.2831853f);
    o.pitch = std::clamp(o.pitch, 0.75f, 1.45f);
    o.distance = std::clamp(o.distance, 50.0f, 3000.0f);
    constexpr float border = 4;
    const auto fits = [&](const Orbit& candidate) {
        const auto f = orbitFootprint(candidate, aspect, minY, maxY+16);
        return f.maxX-f.minX <= kWorldWidth-2*border && f.maxZ-f.minZ <= kWorldHeight-2*border;
    };
    if (!fits(o)) {
        const float wanted = o.distance;
        o.distance = 50;
        if (!fits(o)) o.pitch = 1.45f;
        float low = o.distance, high = wanted;
        for (int i = 0; i < 18; ++i) {
            o.distance = (low+high)*0.5f;
            if (fits(o)) low = o.distance;
            else high = o.distance;
        }
        o.distance = low;
    }
    const auto f = orbitFootprint(o, aspect, minY, maxY+16);
    const auto clampAxis = [](float at, float low, float high, float world) {
        return low <= high ? std::clamp(at,low,high) : world*0.5f;
    };
    o.x = clampAxis(o.x, border-f.minX, kWorldWidth-border-f.maxX,kWorldWidth);
    o.z = clampAxis(o.z, border-f.minZ, kWorldHeight-border-f.maxZ,kWorldHeight);
    const auto ground = [&](float x,float z) { return std::max(0.0f, terrain.height({x,z})*70); };
    o.elevation = ground(o.x,o.z);
    const float cx = o.x+std::sin(o.yaw)*std::cos(o.pitch)*o.distance;
    const float cz = o.z+std::cos(o.yaw)*std::cos(o.pitch)*o.distance;
    float clearance = 0;
    for (float dx : {-12.0f,0.0f,12.0f}) for (float dz : {-12.0f,0.0f,12.0f})
        clearance = std::max(clearance,ground(cx+dx,cz+dz)+16);
    o.elevation = std::max(o.elevation, clearance-std::sin(o.pitch)*o.distance);
    return o;
}

} // namespace ottiaiset
