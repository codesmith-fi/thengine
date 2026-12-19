#include "thengine/view/VisibilitySolver.h"
#include <algorithm>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

#include "thengine/DebugLogger.h"
#include <chrono>

namespace thengine {

VisibilityPolygon VisibilitySolver::calculateVisibility(
    const Vector2& center,
    float radius,
    const IObstacleProvider& obstacleProvider
) {
    auto start = std::chrono::high_resolution_clock::now();
    VisibilityPolygon poly = calculateVisibility_profiled(center, radius, obstacleProvider);
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();

    static auto lastLogTime = std::chrono::steady_clock::now();
    auto now = std::chrono::steady_clock::now();
    bool shouldLog = false;
    if (std::chrono::duration_cast<std::chrono::seconds>(now - lastLogTime).count() >= 1) {
        shouldLog = true;
        lastLogTime = now;
    }

    if (shouldLog && duration > 500) {
        LOG_INFO() << "[VIS PROFILE] calculateVisibility took: " << duration << " us";
    }
    return poly;
}

namespace {

constexpr float kTwoPi = 2.0f * static_cast<float>(M_PI);

inline float wrapAngle0ToTwoPi(float angle) noexcept {
    while (angle < 0.0f) angle += kTwoPi;
    while (angle >= kTwoPi) angle -= kTwoPi;
    return angle;
}

struct PrecompSegment {
    float tx, ty;   // A - center
    float vx, vy;   // B - A
    float crossTV;  // tx * vy - ty * vx
};

struct TempVertex {
    Vector2 position;
    float angle;
    float originalDist;
};

struct VisibilityScratch {
    std::vector<PrecompSegment> precomp;
    std::vector<float> angles;
    std::vector<float> uniqueAngles;
    std::vector<TempVertex> tempVertices;
    std::vector<TempVertex> nextVertices;
};

inline TempVertex castVisibilityRay(const Vector2& center, float angle, float radius,
                                    const std::vector<PrecompSegment>& segments) noexcept {
    const float dirX = std::cos(angle);
    const float dirY = std::sin(angle);
    float closestT = radius;

    for (const auto& seg : segments) {
        const float denominator = dirX * seg.vy - dirY * seg.vx;
        if (std::abs(denominator) > 1e-6f) {
            const float invDenom = 1.0f / denominator;
            const float t = seg.crossTV * invDenom;
            if (t >= 0.0f && t < closestT) {
                const float u = (seg.tx * dirY - seg.ty * dirX) * invDenom;
                if (u >= 0.0f && u <= 1.0f) {
                    closestT = t;
                }
            }
        }
    }

    const float hitDist = (closestT < radius - 0.1f) ? (closestT + 24.0f) : closestT;
    const Vector2 extendedHit(center.x + dirX * hitDist, center.y + dirY * hitDist);
    return { extendedHit, angle, closestT };
}

} // namespace

VisibilityPolygon VisibilitySolver::calculateVisibility_profiled(
    const Vector2& center,
    float radius,
    const IObstacleProvider& obstacleProvider
) {
    thread_local VisibilityScratch scratch;

    // A. Query obstacles and precompute ray-invariant T, V, and T x V once per call.
    std::vector<LineSegment> segments = obstacleProvider.getObstacleEdges(center, radius);
    scratch.precomp.clear();
    scratch.precomp.reserve(segments.size());
    for (const auto& segment : segments) {
        const float tx = segment.start.x - center.x;
        const float ty = segment.start.y - center.y;
        const float vx = segment.end.x - segment.start.x;
        const float vy = segment.end.y - segment.start.y;
        scratch.precomp.push_back({ tx, ty, vx, vy, tx * vy - ty * vx });
    }

    // B. Extract unique endpoints and generate normalized angles in-place.
    scratch.angles.clear();
    scratch.angles.reserve(16 + segments.size() * 6);

    for (int i = 0; i < 16; ++i) {
        scratch.angles.push_back(static_cast<float>(i) * (kTwoPi / 16.0f));
    }

    for (const auto& segment : segments) {
        const Vector2 points[2] = { segment.start, segment.end };
        for (const auto& p : points) {
            const float angle = std::atan2(p.y - center.y, p.x - center.x);
            scratch.angles.push_back(wrapAngle0ToTwoPi(angle));
            scratch.angles.push_back(wrapAngle0ToTwoPi(angle + 0.0001f));
            scratch.angles.push_back(wrapAngle0ToTwoPi(angle - 0.0001f));
        }
    }

    // C. Deduplicate normalized angles.
    std::sort(scratch.angles.begin(), scratch.angles.end());
    scratch.uniqueAngles.clear();
    scratch.uniqueAngles.reserve(scratch.angles.size());
    for (float angle : scratch.angles) {
        if (scratch.uniqueAngles.empty() || std::abs(angle - scratch.uniqueAngles.back()) > 1e-5f) {
            if (scratch.uniqueAngles.empty() || std::abs(angle - scratch.uniqueAngles.front() - kTwoPi) > 1e-5f) {
                scratch.uniqueAngles.push_back(angle);
            }
        }
    }

    // D. Cast initial rays (already sorted by angle).
    scratch.tempVertices.clear();
    scratch.tempVertices.reserve(scratch.uniqueAngles.size());
    for (float angle : scratch.uniqueAngles) {
        scratch.tempVertices.push_back(castVisibilityRay(center, angle, radius, scratch.precomp));
    }

    // F. Adaptive Subdivision Step
    constexpr float kMaxEdgeLength = 40.0f;
    constexpr float kMaxEdgeLengthSq = kMaxEdgeLength * kMaxEdgeLength;
    constexpr int kMaxDepth = 3;
    bool subdivided = true;
    int depth = 0;

    while (subdivided && depth < kMaxDepth) {
        subdivided = false;
        scratch.nextVertices.clear();
        scratch.nextVertices.reserve(scratch.tempVertices.size() * 2);

        const size_t n = scratch.tempVertices.size();
        for (size_t i = 0; i < n; ++i) {
            const auto& A = scratch.tempVertices[i];
            const auto& B = scratch.tempVertices[(i + 1) % n];

            scratch.nextVertices.push_back(A);

            const float dx = B.position.x - A.position.x;
            const float dy = B.position.y - A.position.y;
            if (dx * dx + dy * dy > kMaxEdgeLengthSq) {
                float angleA = A.angle;
                float angleB = B.angle;
                if (angleB < angleA) {
                    angleB += kTwoPi;
                }
                const float midAngle = wrapAngle0ToTwoPi((angleA + angleB) * 0.5f);
                scratch.nextVertices.push_back(
                    castVisibilityRay(center, midAngle, radius, scratch.precomp));
                subdivided = true;
            }
        }
        scratch.tempVertices.swap(scratch.nextVertices);
        depth++;
    }

    // Sort by precomputed ray angle (matches atan2 order without O(V log V) trig calls).
    std::sort(scratch.tempVertices.begin(), scratch.tempVertices.end(),
              [](const TempVertex& a, const TempVertex& b) {
                  return a.angle < b.angle;
              });

    // Collect final sorted vertices and precalculate attenuation based on original unextended distance
    VisibilityPolygon polygon;
    polygon.vertices.reserve(scratch.tempVertices.size());
    polygon.attenuations.reserve(scratch.tempVertices.size());
    const float invRadius = (radius > 1e-6f) ? (1.0f / radius) : 0.0f;
    for (const auto& tv : scratch.tempVertices) {
        polygon.vertices.push_back(tv.position);
        float ratio = tv.originalDist * invRadius;
        if (ratio > 1.0f) ratio = 1.0f;
        const float att = 1.0f - ratio;
        polygon.attenuations.push_back(att * att);
    }
    return polygon;
}

} // namespace thengine
