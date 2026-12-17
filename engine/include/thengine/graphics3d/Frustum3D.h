#pragma once

#include "thengine/math/Matrix4x4.h"
#include "thengine/math/Vector3.h"

#include <array>
#include <cmath>

namespace thengine::g3d {

/**
 * 6-plane view frustum for fast CPU bounding-sphere culling.
 * Planes have unit inward-pointing normals (normal.dot(p) + d >= 0 is inside).
 */
struct Frustum3D {
    struct Plane {
        Vector3 normal{0.0f, 0.0f, 0.0f};
        float d = 0.0f;

        void normalize() noexcept {
            const float len = normal.length();
            if (len > 1.0e-7f) {
                const float inv = 1.0f / len;
                normal = normal * inv;
                d *= inv;
            } else {
                // Degenerate / infinite far plane (e.g. Infinite Reversed-Z row2 = (0,0,0,nearZ)):
                // keep zero normal and sign-normalized constant so 0 + 1 >= -radius always passes.
                normal = Vector3(0.0f, 0.0f, 0.0f);
                d = (d >= 0.0f) ? 1.0f : -1.0f;
            }
        }
    };

    // Order: Left, Right, Bottom, Top, Near, Far
    std::array<Plane, 6> planes{};

    /** Extract 6 frustum planes from a Reversed-Z [1..0] ViewProjection matrix. */
    [[nodiscard]] static Frustum3D fromViewProjectionReversedZ(const Matrix4x4& vp) noexcept {
        auto makePlane = [](float a, float b, float c, float d) {
            Plane p{Vector3(a, b, c), d};
            p.normalize();
            return p;
        };

        // Column-major vp.m[col*4 + row]: row r is (m[r], m[4+r], m[8+r], m[12+r])
        Frustum3D f;
        // Left: row3 + row0
        f.planes[0] = makePlane(vp.m[3] + vp.m[0], vp.m[7] + vp.m[4], vp.m[11] + vp.m[8], vp.m[15] + vp.m[12]);
        // Right: row3 - row0
        f.planes[1] = makePlane(vp.m[3] - vp.m[0], vp.m[7] - vp.m[4], vp.m[11] - vp.m[8], vp.m[15] - vp.m[12]);
        // Bottom: row3 + row1
        f.planes[2] = makePlane(vp.m[3] + vp.m[1], vp.m[7] + vp.m[5], vp.m[11] + vp.m[9], vp.m[15] + vp.m[13]);
        // Top: row3 - row1
        f.planes[3] = makePlane(vp.m[3] - vp.m[1], vp.m[7] - vp.m[5], vp.m[11] - vp.m[9], vp.m[15] - vp.m[13]);
        // Near (Reversed-Z: z_clip <= w_clip -> row3 - row2)
        f.planes[4] = makePlane(vp.m[3] - vp.m[2], vp.m[7] - vp.m[6], vp.m[11] - vp.m[10], vp.m[15] - vp.m[14]);
        // Far (Reversed-Z: z_clip >= 0 -> row2)
        f.planes[5] = makePlane(vp.m[2], vp.m[6], vp.m[10], vp.m[14]);
        return f;
    }

    /** Returns true if sphere (center, radius) is at least partially inside the frustum. */
    [[nodiscard]] bool intersectsSphere(const Vector3& center, float radius) const noexcept {
        for (const Plane& p : planes) {
            if (p.normal.dot(center) + p.d < -radius) {
                return false;
            }
        }
        return true;
    }
};

} // namespace thengine::g3d
