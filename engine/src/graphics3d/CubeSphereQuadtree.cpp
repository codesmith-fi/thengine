#include "thengine/graphics3d/CubeSphereQuadtree.h"

#include "thengine/math/Matrix4x4.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace thengine::g3d {

namespace {

constexpr double kQuarterPi = 0.78539816339744830962;
constexpr double kFourOverPi = 1.27323954473516268615;

void rotateLocalToWorldDouble(const double localD[3],
                              const Quaternion& qNorm,
                              double outWorldD[3]) noexcept {
    const double qw = static_cast<double>(qNorm.w);
    const double qx = static_cast<double>(qNorm.x);
    const double qy = static_cast<double>(qNorm.y);
    const double qz = static_cast<double>(qNorm.z);

    const double vx = localD[0];
    const double vy = localD[1];
    const double vz = localD[2];

    const double tx = 2.0 * (qy * vz - qz * vy);
    const double ty = 2.0 * (qz * vx - qx * vz);
    const double tz = 2.0 * (qx * vy - qy * vx);

    outWorldD[0] = vx + qw * tx + (qy * tz - qz * ty);
    outWorldD[1] = vy + qw * ty + (qz * tx - qx * tz);
    outWorldD[2] = vz + qw * tz + (qx * ty - qy * tx);
}

void rotateWorldToLocalDouble(const double worldD[3],
                              const Quaternion& qNorm,
                              double outLocalD[3]) noexcept {
    const Quaternion qConj(qNorm.w, -qNorm.x, -qNorm.y, -qNorm.z);
    rotateLocalToWorldDouble(worldD, qConj, outLocalD);
}

/**
 * Project a body-local point onto the closest (s, t) inside [sMin, sMax] x [tMin, tMax] on `face`
 * so distance-to-patch evaluation is exact even right across cube edges and corners.
 */
void closestFaceUvToLocalPoint(uint8_t face,
                               const double localPtD[3],
                               double sMin, double sMax,
                               double tMin, double tMax,
                               double& outS, double& outT) noexcept {
    double major = 0.0;
    double axisS = 0.0;
    double axisT = 0.0;
    switch (face) {
    case 0u: // +Z: (wx, wy, +1)
        major = localPtD[2];
        axisS = localPtD[0];
        axisT = localPtD[1];
        break;
    case 1u: // -Z: (-wx, wy, -1)
        major = -localPtD[2];
        axisS = -localPtD[0];
        axisT = localPtD[1];
        break;
    case 2u: // +X: (+1, wy, -wx)
        major = localPtD[0];
        axisS = -localPtD[2];
        axisT = localPtD[1];
        break;
    case 3u: // -X: (-1, wy, wx)
        major = -localPtD[0];
        axisS = localPtD[2];
        axisT = localPtD[1];
        break;
    case 4u: // +Y: (wx, +1, -wy)
        major = localPtD[1];
        axisS = localPtD[0];
        axisT = -localPtD[2];
        break;
    case 5u: // -Y: (wx, -1, wy)
    default:
        major = -localPtD[1];
        axisS = localPtD[0];
        axisT = localPtD[2];
        break;
    }

    if (major > 1.0e-6) {
        const double sCam = kFourOverPi * std::atan(axisS / major);
        const double tCam = kFourOverPi * std::atan(axisT / major);
        outS = std::clamp(sCam, sMin, sMax);
        outT = std::clamp(tCam, tMin, tMax);
        return;
    }

    // Camera is on the opposite hemisphere of this cube face: pick nearest corner/center
    const double candS[5] = {0.5 * (sMin + sMax), sMin, sMax, sMin, sMax};
    const double candT[5] = {0.5 * (tMin + tMax), tMin, tMin, tMax, tMax};
    double bestDot = -1.0e30;
    outS = candS[0];
    outT = candT[0];
    for (int i = 0; i < 5; ++i) {
        double u[3] = {0.0, 0.0, 1.0};
        CubeSphereQuadtree::faceUvToUnitSphereDouble(face, candS[i], candT[i], u);
        const double d = u[0] * localPtD[0] + u[1] * localPtD[1] + u[2] * localPtD[2];
        if (d > bestDot) {
            bestDot = d;
            outS = candS[i];
            outT = candT[i];
        }
    }
}

inline void faceTanToUnitSphereDouble(uint8_t face, double wx, double wy,
                                      double outUnitD[3]) noexcept {
    double x = 0.0, y = 0.0, z = 1.0;
    switch (face % 6u) {
    case 0u: x = wx;  y = wy;  z = 1.0;  break; // +Z
    case 1u: x = -wx; y = wy;  z = -1.0; break; // -Z
    case 2u: x = 1.0; y = wy;  z = -wx;  break; // +X
    case 3u: x = -1.0; y = wy; z = wx;   break; // -X
    case 4u: x = wx;  y = 1.0; z = -wy;  break; // +Y
    case 5u: x = wx;  y = -1.0; z = wy;  break; // -Y
    }
    const double invLen = 1.0 / std::sqrt(std::max(x * x + y * y + z * z, 1.0e-24));
    outUnitD[0] = x * invLen;
    outUnitD[1] = y * invLen;
    outUnitD[2] = z * invLen;
}

} // namespace

void CubeSphereQuadtree::faceUvToUnitSphereDouble(uint8_t face, double s, double t,
                                                  double outUnitD[3]) noexcept {
    const double wx = std::tan(kQuarterPi * std::clamp(s, -1.0, 1.0));
    const double wy = std::tan(kQuarterPi * std::clamp(t, -1.0, 1.0));

    double x = 0.0, y = 0.0, z = 1.0;
    switch (face % 6u) {
    case 0u: x = wx;  y = wy;  z = 1.0;  break; // +Z
    case 1u: x = -wx; y = wy;  z = -1.0; break; // -Z
    case 2u: x = 1.0; y = wy;  z = -wx;  break; // +X
    case 3u: x = -1.0; y = wy; z = wx;   break; // -X
    case 4u: x = wx;  y = 1.0; z = -wy;  break; // +Y
    case 5u: x = wx;  y = -1.0; z = wy;  break; // -Y
    }
    const double invLen = 1.0 / std::sqrt(std::max(x * x + y * y + z * z, 1.0e-24));
    outUnitD[0] = x * invLen;
    outUnitD[1] = y * invLen;
    outUnitD[2] = z * invLen;
}

Vector3 CubeSphereQuadtree::faceUvToUnitSphere(uint8_t face, float s, float t) noexcept {
    double u[3] = {0.0, 0.0, 1.0};
    faceUvToUnitSphereDouble(face, static_cast<double>(s), static_cast<double>(t), u);
    return Vector3(static_cast<float>(u[0]),
                   static_cast<float>(u[1]),
                   static_cast<float>(u[2]));
}

MeshData3D CubeSphereQuadtree::createPatchGridMeshData(uint32_t gridResolution) {
    // Enforce even grid resolution >= 4 so even-indexed child vertices coincide with parent grid
    uint32_t res = std::clamp(gridResolution, 4u, 128u);
    if ((res & 1u) != 0u) {
        ++res;
    }

    const uint32_t side = res + 1u;
    const uint32_t interiorVertCount = side * side;
    const uint32_t skirtVertCount = 4u * side;
    const uint32_t quadCount = res * res + 4u * res;

    MeshData3D out;
    out.vertices.reserve(interiorVertCount + skirtVertCount);
    out.indices.reserve(quadCount * 6u);

    const float invRes = 1.0f / static_cast<float>(res);

    auto makeVertex = [&](uint32_t ix, uint32_t iy, bool isSkirt) -> Vertex3D {
        const float u = -1.0f + 2.0f * static_cast<float>(ix) * invRes;
        const float v = -1.0f + 2.0f * static_cast<float>(iy) * invRes;
        const uint32_t snapIx = ix & ~1u;
        const uint32_t snapIy = iy & ~1u;
        const float snapU = -1.0f + 2.0f * static_cast<float>(snapIx) * invRes;
        const float snapV = -1.0f + 2.0f * static_cast<float>(snapIy) * invRes;

        Vertex3D vert{};
        vert.position = Vector3(u, v, isSkirt ? 1.0f : 0.0f);
        vert.normal = Vector3(0.0f, 0.0f, 1.0f);
        vert.localPos = Vector3(snapU, snapV, 0.0f);
        vert.r = 1.0f;
        vert.g = 1.0f;
        vert.b = 1.0f;
        vert.a = 1.0f;
        return vert;
    };

    // 1. Interior grid [0..res] x [0..res]
    for (uint32_t iy = 0u; iy < side; ++iy) {
        for (uint32_t ix = 0u; ix < side; ++ix) {
            out.vertices.push_back(makeVertex(ix, iy, false));
        }
    }

    for (uint32_t iy = 0u; iy < res; ++iy) {
        for (uint32_t ix = 0u; ix < res; ++ix) {
            const uint32_t i00 = iy * side + ix;
            const uint32_t i10 = i00 + 1u;
            const uint32_t i01 = i00 + side;
            const uint32_t i11 = i01 + 1u;
            // Outward CCW winding matching faceUvToUnitSphereDouble
            out.indices.push_back(i00);
            out.indices.push_back(i10);
            out.indices.push_back(i11);

            out.indices.push_back(i00);
            out.indices.push_back(i11);
            out.indices.push_back(i01);
        }
    }

    // 2. Four geometric edge skirts (prevent T-junction cracks between neighboring LOD depths)
    // 2a. Bottom edge (iy = 0, ix = 0..res)
    const uint32_t botBase = static_cast<uint32_t>(out.vertices.size());
    for (uint32_t ix = 0u; ix < side; ++ix) {
        out.vertices.push_back(makeVertex(ix, 0u, true));
    }
    for (uint32_t ix = 0u; ix < res; ++ix) {
        const uint32_t b0 = ix;
        const uint32_t b1 = ix + 1u;
        const uint32_t s0 = botBase + ix;
        const uint32_t s1 = botBase + ix + 1u;
        out.indices.push_back(b0);
        out.indices.push_back(s0);
        out.indices.push_back(s1);
        out.indices.push_back(b0);
        out.indices.push_back(s1);
        out.indices.push_back(b1);
    }

    // 2b. Top edge (iy = res, ix = 0..res)
    const uint32_t topBase = static_cast<uint32_t>(out.vertices.size());
    for (uint32_t ix = 0u; ix < side; ++ix) {
        out.vertices.push_back(makeVertex(ix, res, true));
    }
    for (uint32_t ix = 0u; ix < res; ++ix) {
        const uint32_t b0 = res * side + ix;
        const uint32_t b1 = b0 + 1u;
        const uint32_t s0 = topBase + ix;
        const uint32_t s1 = topBase + ix + 1u;
        out.indices.push_back(b1);
        out.indices.push_back(s1);
        out.indices.push_back(s0);
        out.indices.push_back(b1);
        out.indices.push_back(s0);
        out.indices.push_back(b0);
    }

    // 2c. Left edge (ix = 0, iy = 0..res)
    const uint32_t leftBase = static_cast<uint32_t>(out.vertices.size());
    for (uint32_t iy = 0u; iy < side; ++iy) {
        out.vertices.push_back(makeVertex(0u, iy, true));
    }
    for (uint32_t iy = 0u; iy < res; ++iy) {
        const uint32_t b0 = iy * side;
        const uint32_t b1 = (iy + 1u) * side;
        const uint32_t s0 = leftBase + iy;
        const uint32_t s1 = leftBase + iy + 1u;
        out.indices.push_back(b1);
        out.indices.push_back(s1);
        out.indices.push_back(s0);
        out.indices.push_back(b1);
        out.indices.push_back(s0);
        out.indices.push_back(b0);
    }

    // 2d. Right edge (ix = res, iy = 0..res)
    const uint32_t rightBase = static_cast<uint32_t>(out.vertices.size());
    for (uint32_t iy = 0u; iy < side; ++iy) {
        out.vertices.push_back(makeVertex(res, iy, true));
    }
    for (uint32_t iy = 0u; iy < res; ++iy) {
        const uint32_t b0 = iy * side + res;
        const uint32_t b1 = (iy + 1u) * side + res;
        const uint32_t s0 = rightBase + iy;
        const uint32_t s1 = rightBase + iy + 1u;
        out.indices.push_back(b0);
        out.indices.push_back(s0);
        out.indices.push_back(s1);
        out.indices.push_back(b0);
        out.indices.push_back(s1);
        out.indices.push_back(b1);
    }

    return out;
}

std::shared_ptr<Mesh3D> CubeSphereQuadtree::createPatchGridMesh(Renderer& renderer,
                                                                uint32_t gridResolution) {
    MeshData3D data = createPatchGridMeshData(gridResolution);
    return Mesh3D::create(renderer, std::move(data.vertices), std::move(data.indices));
}

void CubeSphereQuadtree::update(const CubeSphereLODParams& params) noexcept {
    m_leafCount = 0u;
    m_maxReachedDepth = 0u;
    m_horizonCulledCount = 0u;
    m_frustumCulledCount = 0u;

    const double R = std::max(params.baseRadius, 1.0);
    const double reliefPad = std::max(params.maxReliefMeters, 0.0);
    const uint32_t maxDepth = std::min(params.maxDepth, kMaxSupportedDepth);
    const uint32_t minDepth = std::min(params.minDepth, maxDepth);
    const Quaternion qOri = params.planetOrientation.normalized();
    const double splitMult = static_cast<double>(std::max(params.splitDistanceMultiplier, 0.5f));
    const std::size_t leafCap =
        (params.maxLeaves == 0u)
            ? kMaxLeaves
            : std::min(kMaxLeaves, static_cast<std::size_t>(params.maxLeaves));

    // Camera position in body-local coordinates (double precision)
    const double camRelPlanetWorldD[3] = {
        params.cameraPosD[0] - params.planetCenterD[0],
        params.cameraPosD[1] - params.planetCenterD[1],
        params.cameraPosD[2] - params.planetCenterD[2]
    };
    double camLocalD[3] = {0.0, 0.0, 0.0};
    rotateWorldToLocalDouble(camRelPlanetWorldD, qOri, camLocalD);

    const double camDistSq = camLocalD[0] * camLocalD[0] +
                             camLocalD[1] * camLocalD[1] +
                             camLocalD[2] * camLocalD[2];
    const double camDist = std::sqrt(std::max(camDistSq, 1.0e-12));
    const double camUnitLocalD[3] = {
        camLocalD[0] / camDist,
        camLocalD[1] / camDist,
        camLocalD[2] / camDist
    };

    // Horizon culling threshold: cos(theta_cam + theta_peak + patchHalfAngle + margin).
    // A mountain peak of radius rPeak remains visible over a valley limb of radius rMin up to
    // central angle acos(rMin / camDist) + acos(rMin / rPeak). Disable completely inside rPeak.
    const double rMin = std::max(1.0, R - std::max(reliefPad * 1.15, 5500.0));
    const double rPeak = R + reliefPad * 1.65;
    const bool allowHorizonCull = (camDist > rPeak);
    const double thetaHorizonCam =
        allowHorizonCull ? std::acos(std::clamp(rMin / camDist, -1.0, 1.0)) : 3.14159265;
    const double thetaHorizonPeak = std::acos(std::clamp(rMin / std::max(rPeak, rMin), -1.0, 1.0));

    // Seed stack with the 6 root cube faces (push in reverse so face 0 pops first)
    std::size_t sp = 0u;
    for (int f = 5; f >= 0; --f) {
        m_stack[sp++] = StackEntry{static_cast<uint8_t>(f), 0u, -1.0, 1.0, -1.0, 1.0};
    }

    while (sp > 0u) {
        const StackEntry node = m_stack[--sp];
        const double sMid = 0.5 * (node.sMin + node.sMax);
        const double tMid = 0.5 * (node.tMin + node.tMax);
        const double halfSpan = 0.5 * (node.sMax - node.sMin);
        // Angular half-diagonal of this patch on the unit sphere (max ~0.955 rad at root cube corner)
        const double patchHalfAngle = std::min(1.08, halfSpan * kQuarterPi * 1.52);
        const double patchEdgeMeters = (2.0 * halfSpan * kQuarterPi) * R;

        double uCenterLocalD[3] = {0.0, 0.0, 1.0};
        faceUvToUnitSphereDouble(node.face, sMid, tMid, uCenterLocalD);

        // 1. Conservative planetary horizon culling (skip back-hemisphere patches invisible behind limb)
        if (allowHorizonCull && node.depth >= 2u) {
            const double cosCenter = uCenterLocalD[0] * camUnitLocalD[0] +
                                     uCenterLocalD[1] * camUnitLocalD[1] +
                                     uCenterLocalD[2] * camUnitLocalD[2];
            const double maxVisibleAngle =
                std::min(3.14159265,
                         thetaHorizonCam + thetaHorizonPeak + patchHalfAngle * 1.20 + 0.14);
            if (cosCenter < std::cos(maxVisibleAngle)) {
                ++m_horizonCulledCount;
                continue;
            }
        }

        // 2. Exact closest-point distance on the spherical patch for crack-free LOD selection
        double sNear = sMid;
        double tNear = tMid;
        closestFaceUvToLocalPoint(node.face, camLocalD, node.sMin, node.sMax,
                                  node.tMin, node.tMax, sNear, tNear);
        double uNearLocalD[3] = {0.0, 0.0, 1.0};
        faceUvToUnitSphereDouble(node.face, sNear, tNear, uNearLocalD);
        const double dxNear = camLocalD[0] - uNearLocalD[0] * R;
        const double dyNear = camLocalD[1] - uNearLocalD[1] * R;
        const double dzNear = camLocalD[2] - uNearLocalD[2] * R;
        const double distToBaseSphere =
            std::sqrt(dxNear * dxNear + dyNear * dyNear + dzNear * dzNear);
        const double distToSurface = std::max(0.0, distToBaseSphere - reliefPad);

        const double splitThreshold = patchEdgeMeters * splitMult;
        const bool forceMinDepth = (node.depth < minDepth);
        // Inductive watertight invariant: reserve stack slots + children + balance headroom.
        // Full-pool tests need a large reserve so 2:1 can finish; View soft-caps keep it tight.
        const std::size_t balanceReserve =
            (params.maxLeaves == 0u)
                ? std::min<std::size_t>(768u, leafCap / 3u + 64u)
                : std::min<std::size_t>(96u, leafCap / 8u + 24u);
        const bool wantSplit =
            (node.depth < maxDepth) &&
            (forceMinDepth || distToSurface < splitThreshold) &&
            (sp + 4u <= kMaxStackEntries) &&
            (m_leafCount + sp + 4u + balanceReserve <= leafCap);

        if (wantSplit) {
            // Push 4 children; push nearest quadrant LAST so DFS pops closest patches first!
            const uint8_t nextDepth = static_cast<uint8_t>(node.depth + 1u);
            StackEntry kids[4] = {
                {node.face, nextDepth, node.sMin, sMid, node.tMin, tMid},
                {node.face, nextDepth, sMid, node.sMax, node.tMin, tMid},
                {node.face, nextDepth, node.sMin, sMid, tMid, node.tMax},
                {node.face, nextDepth, sMid, node.sMax, tMid, node.tMax}
            };
            // Sort far-to-near wrt (sNear, tNear) so LIFO stack visits near-to-far
            double kidDistSq[4]{};
            for (int k = 0; k < 4; ++k) {
                const double ks = 0.5 * (kids[k].sMin + kids[k].sMax) - sNear;
                const double kt = 0.5 * (kids[k].tMin + kids[k].tMax) - tNear;
                kidDistSq[k] = ks * ks + kt * kt;
            }
            for (int i = 0; i < 3; ++i) {
                for (int j = i + 1; j < 4; ++j) {
                    if (kidDistSq[i] < kidDistSq[j]) {
                        std::swap(kidDistSq[i], kidDistSq[j]);
                        std::swap(kids[i], kids[j]);
                    }
                }
            }
            for (int k = 0; k < 4; ++k) {
                m_stack[sp++] = kids[k];
            }
            continue;
        }

        // 3. Leaf patch: compute double-precision patch center & 3x3 biquadratic offsets
        double uCenterWorldD[3] = {0.0, 0.0, 1.0};
        rotateLocalToWorldDouble(uCenterLocalD, qOri, uCenterWorldD);
        const double s00WorldD[3] = {
            uCenterWorldD[0] * R,
            uCenterWorldD[1] * R,
            uCenterWorldD[2] * R
        };
        const Vector3 centerRelCam(
            static_cast<float>((params.planetCenterD[0] + s00WorldD[0]) - params.cameraPosD[0]),
            static_cast<float>((params.planetCenterD[1] + s00WorldD[1]) - params.cameraPosD[1]),
            static_cast<float>((params.planetCenterD[2] + s00WorldD[2]) - params.cameraPosD[2]));

        const float skirtDepth = std::max(8.0f, static_cast<float>(patchEdgeMeters) * 0.055f);
        const float baseChordRadius = static_cast<float>(2.0 * R * std::sin(0.5 * patchHalfAngle));

        // Fast conservative frustum reject before computing 3x3 biquadratic offsets
        // (diagonal corner radius is at most ~1.45 * half-edge chord).
        if (params.enableFrustumCull) {
            const float preBoundRadius =
                baseChordRadius * 1.48f + static_cast<float>(reliefPad) * 1.65f + skirtDepth + 256.0f;
            const float preGuardRadius =
                preBoundRadius * 1.12f + static_cast<float>(patchEdgeMeters) * 0.22f;
            if (!params.frustum.intersectsSphere(centerRelCam, preGuardRadius)) {
                ++m_frustumCulledCount;
                continue;
            }
        }

        float tmpOffsets[9][3]{};
        float maxCornerDistSq = 0.0f;
        const double tanS[3] = {
            std::tan(kQuarterPi * std::clamp(node.sMin, -1.0, 1.0)),
            std::tan(kQuarterPi * std::clamp(sMid, -1.0, 1.0)),
            std::tan(kQuarterPi * std::clamp(node.sMax, -1.0, 1.0))
        };
        const double tanT[3] = {
            std::tan(kQuarterPi * std::clamp(node.tMin, -1.0, 1.0)),
            std::tan(kQuarterPi * std::clamp(tMid, -1.0, 1.0)),
            std::tan(kQuarterPi * std::clamp(node.tMax, -1.0, 1.0))
        };
        for (int row = 0; row < 3; ++row) {
            for (int col = 0; col < 3; ++col) {
                const int idx = row * 3 + col;
                if (row == 1 && col == 1) {
                    continue;
                }
                double uLoc[3] = {0.0, 0.0, 1.0};
                faceTanToUnitSphereDouble(node.face, tanS[col], tanT[row], uLoc);
                double uWld[3] = {0.0, 0.0, 1.0};
                rotateLocalToWorldDouble(uLoc, qOri, uWld);
                const float ox = static_cast<float>(uWld[0] * R - s00WorldD[0]);
                const float oy = static_cast<float>(uWld[1] * R - s00WorldD[1]);
                const float oz = static_cast<float>(uWld[2] * R - s00WorldD[2]);
                tmpOffsets[idx][0] = ox;
                tmpOffsets[idx][1] = oy;
                tmpOffsets[idx][2] = oz;
                maxCornerDistSq = std::max(maxCornerDistSq, ox * ox + oy * oy + oz * oz);
            }
        }

        const float chordRadius = std::max(
            baseChordRadius,
            std::sqrt(maxCornerDistSq) * 1.08f);
        const float boundRadius =
            chordRadius + static_cast<float>(reliefPad) * 1.65f + skirtDepth + 256.0f;
        const float frustumGuardRadius =
            boundRadius * 1.12f + static_cast<float>(patchEdgeMeters) * 0.22f;

        if (params.enableFrustumCull &&
            !params.frustum.intersectsSphere(centerRelCam, frustumGuardRadius)) {
            ++m_frustumCulledCount;
            continue;
        }

        if (m_leafCount >= leafCap) {
            continue;
        }

        CubeSpherePatch& leaf = m_leaves[m_leafCount++];
        leaf.face = node.face;
        leaf.depth = node.depth;
        leaf.sMin = static_cast<float>(node.sMin);
        leaf.sMax = static_cast<float>(node.sMax);
        leaf.tMin = static_cast<float>(node.tMin);
        leaf.tMax = static_cast<float>(node.tMax);
        leaf.patchEdgeMeters = static_cast<float>(patchEdgeMeters);
        leaf.skirtDepthMeters = skirtDepth;
        leaf.boundingRadiusMeters = boundRadius;
        leaf.patchCenterRelCam = centerRelCam;
        leaf.localUnitCenter = Vector3(static_cast<float>(uCenterLocalD[0]),
                                       static_cast<float>(uCenterLocalD[1]),
                                       static_cast<float>(uCenterLocalD[2]));
        leaf.worldUnitCenter = Vector3(static_cast<float>(uCenterWorldD[0]),
                                       static_cast<float>(uCenterWorldD[1]),
                                       static_cast<float>(uCenterWorldD[2]));

        constexpr double kTilePeriodMeters = 65536.0;
        const double lxD = uCenterLocalD[0] * R;
        const double lyD = uCenterLocalD[1] * R;
        const double lzD = uCenterLocalD[2] * R;
        leaf.localMetersMod65536 = Vector3(
            static_cast<float>(lxD - kTilePeriodMeters * std::round(lxD / kTilePeriodMeters)),
            static_cast<float>(lyD - kTilePeriodMeters * std::round(lyD / kTilePeriodMeters)),
            static_cast<float>(lzD - kTilePeriodMeters * std::round(lzD / kTilePeriodMeters)));

        // Extra-wide morph band stitches neighboring LOD depths (kills hard leaf seams).
        if (node.depth <= minDepth) {
            leaf.morphFactor = 0.0f;
        } else {
            const double parentCollapseDist = splitThreshold * 3.20;
            const double morphStart = splitThreshold * 1.45;
            const double m = (distToSurface - morphStart) /
                             std::max(parentCollapseDist - morphStart, 1.0);
            const float mf = static_cast<float>(std::clamp(m, 0.0, 1.0));
            leaf.morphFactor = mf * mf * (3.0f - 2.0f * mf);
        }

        for (int idx = 0; idx < 9; ++idx) {
            leaf.sphereOffsets[idx][0] = tmpOffsets[idx][0];
            leaf.sphereOffsets[idx][1] = tmpOffsets[idx][1];
            leaf.sphereOffsets[idx][2] = tmpOffsets[idx][2];
            leaf.sphereOffsets[idx][3] = 0.0f;
        }

        if (node.depth > m_maxReachedDepth) {
            m_maxReachedDepth = node.depth;
        }
    }

    enforceRestrictedNeighborBalance(params);
}

void CubeSphereQuadtree::refreshLeafCameraRelative(const CubeSphereLODParams& params) noexcept {
    if (m_leafCount == 0u) {
        return;
    }
    const double R = std::max(params.baseRadius, 1.0);
    const double reliefPad = std::max(params.maxReliefMeters, 0.0);
    const uint32_t minDepth = std::min(params.minDepth, std::min(params.maxDepth, kMaxSupportedDepth));
    const double splitMult = static_cast<double>(std::max(params.splitDistanceMultiplier, 0.5f));
    const Quaternion qOri = params.planetOrientation.normalized();

    const double camRelPlanetWorldD[3] = {
        params.cameraPosD[0] - params.planetCenterD[0],
        params.cameraPosD[1] - params.planetCenterD[1],
        params.cameraPosD[2] - params.planetCenterD[2]
    };
    double camLocalD[3] = {0.0, 0.0, 0.0};
    rotateWorldToLocalDouble(camRelPlanetWorldD, qOri, camLocalD);

    for (std::size_t i = 0; i < m_leafCount; ++i) {
        CubeSpherePatch& leaf = m_leaves[i];
        const double sMin = static_cast<double>(leaf.sMin);
        const double sMax = static_cast<double>(leaf.sMax);
        const double tMin = static_cast<double>(leaf.tMin);
        const double tMax = static_cast<double>(leaf.tMax);
        const double sMid = 0.5 * (sMin + sMax);
        const double tMid = 0.5 * (tMin + tMax);
        const double halfSpan = 0.5 * (sMax - sMin);
        const double patchEdgeMeters = (2.0 * halfSpan * kQuarterPi) * R;

        double uCenterLocalD[3] = {0.0, 0.0, 1.0};
        faceUvToUnitSphereDouble(leaf.face, sMid, tMid, uCenterLocalD);
        double uCenterWorldD[3] = {0.0, 0.0, 1.0};
        rotateLocalToWorldDouble(uCenterLocalD, qOri, uCenterWorldD);
        const double s00WorldD[3] = {
            uCenterWorldD[0] * R, uCenterWorldD[1] * R, uCenterWorldD[2] * R
        };
        leaf.patchCenterRelCam = Vector3(
            static_cast<float>((params.planetCenterD[0] + s00WorldD[0]) - params.cameraPosD[0]),
            static_cast<float>((params.planetCenterD[1] + s00WorldD[1]) - params.cameraPosD[1]),
            static_cast<float>((params.planetCenterD[2] + s00WorldD[2]) - params.cameraPosD[2]));
        leaf.localUnitCenter = Vector3(static_cast<float>(uCenterLocalD[0]),
                                       static_cast<float>(uCenterLocalD[1]),
                                       static_cast<float>(uCenterLocalD[2]));
        leaf.worldUnitCenter = Vector3(static_cast<float>(uCenterWorldD[0]),
                                       static_cast<float>(uCenterWorldD[1]),
                                       static_cast<float>(uCenterWorldD[2]));

        const double tanS[3] = {
            std::tan(kQuarterPi * std::clamp(sMin, -1.0, 1.0)),
            std::tan(kQuarterPi * std::clamp(sMid, -1.0, 1.0)),
            std::tan(kQuarterPi * std::clamp(sMax, -1.0, 1.0))
        };
        const double tanT[3] = {
            std::tan(kQuarterPi * std::clamp(tMin, -1.0, 1.0)),
            std::tan(kQuarterPi * std::clamp(tMid, -1.0, 1.0)),
            std::tan(kQuarterPi * std::clamp(tMax, -1.0, 1.0))
        };
        for (int row = 0; row < 3; ++row) {
            for (int col = 0; col < 3; ++col) {
                const int idx = row * 3 + col;
                if (row == 1 && col == 1) {
                    leaf.sphereOffsets[idx][0] = 0.0f;
                    leaf.sphereOffsets[idx][1] = 0.0f;
                    leaf.sphereOffsets[idx][2] = 0.0f;
                    continue;
                }
                double uLoc[3] = {0.0, 0.0, 1.0};
                faceTanToUnitSphereDouble(leaf.face, tanS[col], tanT[row], uLoc);
                double uWld[3] = {0.0, 0.0, 1.0};
                rotateLocalToWorldDouble(uLoc, qOri, uWld);
                leaf.sphereOffsets[idx][0] = static_cast<float>(uWld[0] * R - s00WorldD[0]);
                leaf.sphereOffsets[idx][1] = static_cast<float>(uWld[1] * R - s00WorldD[1]);
                leaf.sphereOffsets[idx][2] = static_cast<float>(uWld[2] * R - s00WorldD[2]);
            }
        }

        double sNear = sMid;
        double tNear = tMid;
        closestFaceUvToLocalPoint(leaf.face, camLocalD, sMin, sMax, tMin, tMax, sNear, tNear);
        double uNearLocalD[3] = {0.0, 0.0, 1.0};
        faceUvToUnitSphereDouble(leaf.face, sNear, tNear, uNearLocalD);
        const double dxNear = camLocalD[0] - uNearLocalD[0] * R;
        const double dyNear = camLocalD[1] - uNearLocalD[1] * R;
        const double dzNear = camLocalD[2] - uNearLocalD[2] * R;
        const double distToBaseSphere =
            std::sqrt(dxNear * dxNear + dyNear * dyNear + dzNear * dzNear);
        const double distToSurface = std::max(0.0, distToBaseSphere - reliefPad);
        const double splitThreshold = patchEdgeMeters * splitMult;
        if (leaf.depth <= minDepth) {
            leaf.morphFactor = 0.0f;
        } else {
            const double parentCollapseDist = splitThreshold * 3.20;
            const double morphStart = splitThreshold * 1.45;
            const double m = (distToSurface - morphStart) /
                             std::max(parentCollapseDist - morphStart, 1.0);
            const float mf = static_cast<float>(std::clamp(m, 0.0, 1.0));
            leaf.morphFactor = mf * mf * (3.0f - 2.0f * mf);
        }
    }
}

namespace {

[[nodiscard]] bool sameFaceEdgeAdjacent(const CubeSpherePatch& a,
                                        const CubeSpherePatch& b) noexcept {
    if (a.face != b.face) {
        return false;
    }
    constexpr float kEps = 1.5e-5f;
    const bool tOverlap =
        (a.tMin < b.tMax - kEps) && (b.tMin < a.tMax - kEps);
    const bool sOverlap =
        (a.sMin < b.sMax - kEps) && (b.sMin < a.sMax - kEps);
    const bool shareS =
        (std::fabs(a.sMax - b.sMin) <= kEps || std::fabs(b.sMax - a.sMin) <= kEps) && tOverlap;
    const bool shareT =
        (std::fabs(a.tMax - b.tMin) <= kEps || std::fabs(b.tMax - a.tMin) <= kEps) && sOverlap;
    return shareS || shareT;
}

} // namespace

void CubeSphereQuadtree::enforceRestrictedNeighborBalance(
    const CubeSphereLODParams& params) noexcept {
    const double R = std::max(params.baseRadius, 1.0);
    const double reliefPad = std::max(params.maxReliefMeters, 0.0);
    const uint32_t minDepth = std::min(params.minDepth, std::min(params.maxDepth, kMaxSupportedDepth));
    const double splitMult = static_cast<double>(std::max(params.splitDistanceMultiplier, 0.5f));
    const Quaternion qOri = params.planetOrientation.normalized();
    const std::size_t leafCap =
        (params.maxLeaves == 0u)
            ? kMaxLeaves
            : std::min(kMaxLeaves, static_cast<std::size_t>(params.maxLeaves));
    const int passLimit =
        (params.maxBalancePasses == 0u) ? 24 : static_cast<int>(std::min(params.maxBalancePasses, 24u));
    const std::size_t splitBudget =
        (params.maxBalanceSplits == 0u) ? kMaxLeaves
                                        : static_cast<std::size_t>(params.maxBalanceSplits);
    std::size_t splitsDone = 0u;

    const double camRelPlanetWorldD[3] = {
        params.cameraPosD[0] - params.planetCenterD[0],
        params.cameraPosD[1] - params.planetCenterD[1],
        params.cameraPosD[2] - params.planetCenterD[2]
    };
    double camLocalD[3] = {0.0, 0.0, 0.0};
    rotateWorldToLocalDouble(camRelPlanetWorldD, qOri, camLocalD);

    auto fillLeafFromBounds = [&](CubeSpherePatch& leaf, uint8_t face, uint8_t depth,
                                  double sMin, double sMax, double tMin,
                                  double tMax) noexcept {
        const double sMid = 0.5 * (sMin + sMax);
        const double tMid = 0.5 * (tMin + tMax);
        const double halfSpan = 0.5 * (sMax - sMin);
        const double patchHalfAngle = std::min(1.08, halfSpan * kQuarterPi * 1.52);
        const double patchEdgeMeters = (2.0 * halfSpan * kQuarterPi) * R;

        double uCenterLocalD[3] = {0.0, 0.0, 1.0};
        faceUvToUnitSphereDouble(face, sMid, tMid, uCenterLocalD);
        double uCenterWorldD[3] = {0.0, 0.0, 1.0};
        rotateLocalToWorldDouble(uCenterLocalD, qOri, uCenterWorldD);
        const double s00WorldD[3] = {
            uCenterWorldD[0] * R, uCenterWorldD[1] * R, uCenterWorldD[2] * R
        };
        const Vector3 centerRelCam(
            static_cast<float>((params.planetCenterD[0] + s00WorldD[0]) - params.cameraPosD[0]),
            static_cast<float>((params.planetCenterD[1] + s00WorldD[1]) - params.cameraPosD[1]),
            static_cast<float>((params.planetCenterD[2] + s00WorldD[2]) - params.cameraPosD[2]));

        float tmpOffsets[9][3]{};
        float maxCornerDistSq = 0.0f;
        const double sSamples[3] = {sMin, sMid, sMax};
        const double tSamples[3] = {tMin, tMid, tMax};
        for (int row = 0; row < 3; ++row) {
            for (int col = 0; col < 3; ++col) {
                const int idx = row * 3 + col;
                if (row == 1 && col == 1) {
                    continue;
                }
                double uLoc[3] = {0.0, 0.0, 1.0};
                faceUvToUnitSphereDouble(face, sSamples[col], tSamples[row], uLoc);
                double uWld[3] = {0.0, 0.0, 1.0};
                rotateLocalToWorldDouble(uLoc, qOri, uWld);
                const float ox = static_cast<float>(uWld[0] * R - s00WorldD[0]);
                const float oy = static_cast<float>(uWld[1] * R - s00WorldD[1]);
                const float oz = static_cast<float>(uWld[2] * R - s00WorldD[2]);
                tmpOffsets[idx][0] = ox;
                tmpOffsets[idx][1] = oy;
                tmpOffsets[idx][2] = oz;
                maxCornerDistSq = std::max(maxCornerDistSq, ox * ox + oy * oy + oz * oz);
            }
        }

        double sNear = sMid;
        double tNear = tMid;
        closestFaceUvToLocalPoint(face, camLocalD, sMin, sMax, tMin, tMax, sNear, tNear);
        double uNearLocalD[3] = {0.0, 0.0, 1.0};
        faceUvToUnitSphereDouble(face, sNear, tNear, uNearLocalD);
        const double dxNear = camLocalD[0] - uNearLocalD[0] * R;
        const double dyNear = camLocalD[1] - uNearLocalD[1] * R;
        const double dzNear = camLocalD[2] - uNearLocalD[2] * R;
        const double distToBaseSphere =
            std::sqrt(dxNear * dxNear + dyNear * dyNear + dzNear * dzNear);
        const double distToSurface = std::max(0.0, distToBaseSphere - reliefPad);
        const double splitThreshold = patchEdgeMeters * splitMult;

        const float skirtDepth = std::max(8.0f, static_cast<float>(patchEdgeMeters) * 0.055f);
        const float chordRadius = std::max(
            static_cast<float>(2.0 * R * std::sin(0.5 * patchHalfAngle)),
            std::sqrt(maxCornerDistSq) * 1.08f);
        const float boundRadius =
            chordRadius + static_cast<float>(reliefPad) * 1.65f + skirtDepth + 256.0f;

        leaf.face = face;
        leaf.depth = depth;
        leaf.sMin = static_cast<float>(sMin);
        leaf.sMax = static_cast<float>(sMax);
        leaf.tMin = static_cast<float>(tMin);
        leaf.tMax = static_cast<float>(tMax);
        leaf.patchEdgeMeters = static_cast<float>(patchEdgeMeters);
        leaf.skirtDepthMeters = skirtDepth;
        leaf.boundingRadiusMeters = boundRadius;
        leaf.patchCenterRelCam = centerRelCam;
        leaf.localUnitCenter = Vector3(static_cast<float>(uCenterLocalD[0]),
                                       static_cast<float>(uCenterLocalD[1]),
                                       static_cast<float>(uCenterLocalD[2]));
        leaf.worldUnitCenter = Vector3(static_cast<float>(uCenterWorldD[0]),
                                       static_cast<float>(uCenterWorldD[1]),
                                       static_cast<float>(uCenterWorldD[2]));
        constexpr double kTilePeriodMeters = 65536.0;
        const double lxD = uCenterLocalD[0] * R;
        const double lyD = uCenterLocalD[1] * R;
        const double lzD = uCenterLocalD[2] * R;
        leaf.localMetersMod65536 = Vector3(
            static_cast<float>(lxD - kTilePeriodMeters * std::round(lxD / kTilePeriodMeters)),
            static_cast<float>(lyD - kTilePeriodMeters * std::round(lyD / kTilePeriodMeters)),
            static_cast<float>(lzD - kTilePeriodMeters * std::round(lzD / kTilePeriodMeters)));
        if (depth <= minDepth) {
            leaf.morphFactor = 0.0f;
        } else {
            const double parentCollapseDist = splitThreshold * 3.20;
            const double morphStart = splitThreshold * 1.45;
            const double m = (distToSurface - morphStart) /
                             std::max(parentCollapseDist - morphStart, 1.0);
            const float mf = static_cast<float>(std::clamp(m, 0.0, 1.0));
            leaf.morphFactor = mf * mf * (3.0f - 2.0f * mf);
        }
        for (int idx = 0; idx < 9; ++idx) {
            leaf.sphereOffsets[idx][0] = tmpOffsets[idx][0];
            leaf.sphereOffsets[idx][1] = tmpOffsets[idx][1];
            leaf.sphereOffsets[idx][2] = tmpOffsets[idx][2];
            leaf.sphereOffsets[idx][3] = 0.0f;
        }
        if (depth > m_maxReachedDepth) {
            m_maxReachedDepth = depth;
        }
    };

    for (int pass = 0; pass < passLimit; ++pass) {
        if (splitsDone >= splitBudget) {
            break;
        }
        std::array<uint8_t, kMaxLeaves> splitMask{};
        bool any = false;

        // Same-face adjacency only (6 independent partitions).
        std::array<std::size_t, kMaxLeaves> faceIdx{};
        std::array<std::size_t, 6> faceCount{};
        std::array<std::size_t, 7> faceOff{};
        for (std::size_t i = 0; i < m_leafCount; ++i) {
            const uint8_t f = m_leaves[i].face;
            if (f < 6u) {
                ++faceCount[f];
            }
        }
        faceOff[0] = 0u;
        for (int f = 0; f < 6; ++f) {
            faceOff[static_cast<std::size_t>(f) + 1u] =
                faceOff[static_cast<std::size_t>(f)] + faceCount[static_cast<std::size_t>(f)];
            faceCount[static_cast<std::size_t>(f)] = 0u;
        }
        for (std::size_t i = 0; i < m_leafCount; ++i) {
            const uint8_t f = m_leaves[i].face;
            if (f >= 6u) {
                continue;
            }
            faceIdx[faceOff[f] + faceCount[f]++] = i;
        }

        for (int f = 0; f < 6; ++f) {
            const std::size_t begin = faceOff[static_cast<std::size_t>(f)];
            const std::size_t end = faceOff[static_cast<std::size_t>(f) + 1u];
            // Sweep-and-prune by sMin: any leaf with sMin > leaf[i].sMax + eps
            // cannot share a vertical or horizontal edge with leaf[i].
            std::sort(faceIdx.begin() + static_cast<std::ptrdiff_t>(begin),
                      faceIdx.begin() + static_cast<std::ptrdiff_t>(end),
                      [this](std::size_t lhs, std::size_t rhs) {
                          return m_leaves[lhs].sMin < m_leaves[rhs].sMin;
                      });
            for (std::size_t a = begin; a < end; ++a) {
                const std::size_t i = faceIdx[a];
                const float sMaxLimit = m_leaves[i].sMax + 1.0e-4f;
                for (std::size_t b = a + 1u; b < end; ++b) {
                    const std::size_t j = faceIdx[b];
                    if (m_leaves[j].sMin > sMaxLimit) {
                        break;
                    }
                    if (!sameFaceEdgeAdjacent(m_leaves[i], m_leaves[j])) {
                        continue;
                    }
                    const int di = static_cast<int>(m_leaves[i].depth);
                    const int dj = static_cast<int>(m_leaves[j].depth);
                    if (std::abs(di - dj) <= 1) {
                        continue;
                    }
                    if (di < dj) {
                        splitMask[i] = 1u;
                    } else {
                        splitMask[j] = 1u;
                    }
                    any = true;
                }
            }
        }
        if (!any) {
            break;
        }

        // Prefer splitting coarse near-camera leaves first (smaller patchEdgeMeters).
        std::array<std::size_t, kMaxLeaves> order{};
        std::size_t orderCount = 0u;
        for (std::size_t i = 0; i < m_leafCount; ++i) {
            if (splitMask[i] != 0u) {
                order[orderCount++] = i;
            }
        }
        for (std::size_t a = 1u; a < orderCount; ++a) {
            const std::size_t key = order[a];
            const float keyEdge = m_leaves[key].patchEdgeMeters;
            std::size_t b = a;
            while (b > 0u && m_leaves[order[b - 1u]].patchEdgeMeters > keyEdge) {
                order[b] = order[b - 1u];
                --b;
            }
            order[b] = key;
        }

        bool splitOne = false;
        // Split marked coarse leaves (near-first) until frame split budget is exhausted.
        for (std::size_t oi = 0; oi < orderCount; ++oi) {
            if (splitsDone >= splitBudget) {
                break;
            }
            const std::size_t idx = order[oi];
            if (idx >= m_leafCount || splitMask[idx] == 0u) {
                continue;
            }
            if (m_leafCount + 3u > leafCap) {
                break;
            }
            const CubeSpherePatch parent = m_leaves[idx];
            if (parent.depth >= kMaxSupportedDepth) {
                continue;
            }
            const double sMin = static_cast<double>(parent.sMin);
            const double sMax = static_cast<double>(parent.sMax);
            const double tMin = static_cast<double>(parent.tMin);
            const double tMax = static_cast<double>(parent.tMax);
            const double sMid = 0.5 * (sMin + sMax);
            const double tMid = 0.5 * (tMin + tMax);
            const uint8_t childDepth = static_cast<uint8_t>(parent.depth + 1u);

            fillLeafFromBounds(m_leaves[idx], parent.face, childDepth, sMin, sMid, tMin, tMid);
            fillLeafFromBounds(m_leaves[m_leafCount++], parent.face, childDepth, sMid, sMax, tMin,
                               tMid);
            fillLeafFromBounds(m_leaves[m_leafCount++], parent.face, childDepth, sMin, sMid, tMid,
                               tMax);
            fillLeafFromBounds(m_leaves[m_leafCount++], parent.face, childDepth, sMid, sMax, tMid,
                               tMax);
            splitMask[idx] = 0u;
            splitOne = true;
            ++splitsDone;
        }
        if (!splitOne) {
            break;
        }
    }
}

void CubeSphereQuadtree::fillPatchVertexUBO(const CubeSpherePatch& patch,
                                            const Quaternion& bodyOrientation,
                                            double baseRadius,
                                            float seedOffset,
                                            float maxReliefMeters,
                                            float mesoReliefMeters,
                                            float fineReliefMeters,
                                            float seaLevel,
                                            float profileKind,
                                            TerrainPatchVertUBO& outUbo,
                                            const Vector3& bodyColorTint,
                                            float moonArchetype,
                                            float hasAtmosphere) noexcept {
    outUbo.patchCenterRelCam[0] = patch.patchCenterRelCam.x;
    outUbo.patchCenterRelCam[1] = patch.patchCenterRelCam.y;
    outUbo.patchCenterRelCam[2] = patch.patchCenterRelCam.z;
    outUbo.patchCenterRelCam[3] = patch.morphFactor;

    outUbo.localUnitCenter[0] = patch.localUnitCenter.x;
    outUbo.localUnitCenter[1] = patch.localUnitCenter.y;
    outUbo.localUnitCenter[2] = patch.localUnitCenter.z;
    outUbo.localUnitCenter[3] = static_cast<float>(baseRadius);

    outUbo.worldUnitCenter[0] = patch.worldUnitCenter.x;
    outUbo.worldUnitCenter[1] = patch.worldUnitCenter.y;
    outUbo.worldUnitCenter[2] = patch.worldUnitCenter.z;
    outUbo.worldUnitCenter[3] = patch.skirtDepthMeters;

    // Matrix4x4 is column-major (m[col * 4 + row]): row r of qConj rotation is (m[0+r], m[4+r], m[8+r])
    const Matrix4x4 invRot = bodyOrientation.normalized().conjugate().toMatrix4x4();
    outUbo.invRotRow0[0] = invRot.m[0];
    outUbo.invRotRow0[1] = invRot.m[4];
    outUbo.invRotRow0[2] = invRot.m[8];
    outUbo.invRotRow0[3] = seedOffset;

    outUbo.invRotRow1[0] = invRot.m[1];
    outUbo.invRotRow1[1] = invRot.m[5];
    outUbo.invRotRow1[2] = invRot.m[9];
    outUbo.invRotRow1[3] = maxReliefMeters;

    outUbo.invRotRow2[0] = invRot.m[2];
    outUbo.invRotRow2[1] = invRot.m[6];
    outUbo.invRotRow2[2] = invRot.m[10];
    outUbo.invRotRow2[3] = mesoReliefMeters;

    const float halfArcRad =
        patch.patchEdgeMeters / std::max(2.0f * static_cast<float>(baseRadius), 1.0f);
    outUbo.terrainParams[0] = fineReliefMeters;
    outUbo.terrainParams[1] = seaLevel;
    outUbo.terrainParams[2] = profileKind;
    outUbo.terrainParams[3] = halfArcRad;

    for (int i = 0; i < 9; ++i) {
        outUbo.sphereOffsets[i][0] = patch.sphereOffsets[i][0];
        outUbo.sphereOffsets[i][1] = patch.sphereOffsets[i][1];
        outUbo.sphereOffsets[i][2] = patch.sphereOffsets[i][2];
        outUbo.sphereOffsets[i][3] = 0.0f;
    }
    // Pack sub-centimeter wrapped body-local patch origin + tint/archetype in unused .w slots
    outUbo.sphereOffsets[0][3] = patch.localMetersMod65536.x;
    outUbo.sphereOffsets[1][3] = patch.localMetersMod65536.y;
    outUbo.sphereOffsets[2][3] = patch.localMetersMod65536.z;
    outUbo.sphereOffsets[3][3] = bodyColorTint.x;
    outUbo.sphereOffsets[4][3] = bodyColorTint.y;
    outUbo.sphereOffsets[5][3] = bodyColorTint.z;
    outUbo.sphereOffsets[6][3] = moonArchetype;
    outUbo.sphereOffsets[7][3] = hasAtmosphere;
}

inline void faceTanToUnitSphereDouble(uint8_t face, double wx, double wy,
                                      double outUnitD[3]) noexcept {
    double x = 0.0, y = 0.0, z = 1.0;
    switch (face % 6u) {
    case 0u: x = wx;  y = wy;  z = 1.0;  break; // +Z
    case 1u: x = -wx; y = wy;  z = -1.0; break; // -Z
    case 2u: x = 1.0; y = wy;  z = -wx;  break; // +X
    case 3u: x = -1.0; y = wy; z = wx;   break; // -X
    case 4u: x = wx;  y = 1.0; z = -wy;  break; // +Y
    case 5u: x = wx;  y = -1.0; z = wy;  break; // -Y
    }
    const double invLen = 1.0 / std::sqrt(std::max(x * x + y * y + z * z, 1.0e-24));
    outUnitD[0] = x * invLen;
    outUnitD[1] = y * invLen;
    outUnitD[2] = z * invLen;
}

} // namespace thengine::g3d
