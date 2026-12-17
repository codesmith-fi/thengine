#include "thengine/graphics3d/CubeSphereQuadtree.h"
#include "thengine/math/Quaternion.h"
#include "thengine/math/Vector3.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

using namespace thengine;
using namespace thengine::g3d;

int g_failures = 0;

void expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "[FAIL] %s\n", msg);
        ++g_failures;
    }
}

bool near(float a, float b, float eps = 1.0e-4f) {
    return std::fabs(a - b) <= eps;
}

bool nearD(double a, double b, double eps = 1.0e-9) {
    return std::fabs(a - b) <= eps;
}

void testTerrainPatchUboSize() {
    expect(sizeof(TerrainPatchVertUBO) == 256u, "TerrainPatchVertUBO is 256-byte std140");
}

void testFaceUvContinuityAcrossCubeEdges() {
    // Shared edge between +Z (face 0) and +X (face 2): s=+1 on +Z maps to s=-1 on +X at same t
    double a[3] = {0.0, 0.0, 0.0};
    double b[3] = {0.0, 0.0, 0.0};
    CubeSphereQuadtree::faceUvToUnitSphereDouble(0u, 1.0, 0.25, a);
    CubeSphereQuadtree::faceUvToUnitSphereDouble(2u, -1.0, 0.25, b);
    const double dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    expect(nearD(dot, 1.0, 1.0e-9), "+Z/+X shared edge samples coincide");

    CubeSphereQuadtree::faceUvToUnitSphereDouble(0u, 0.0, 1.0, a);
    CubeSphereQuadtree::faceUvToUnitSphereDouble(4u, 0.0, -1.0, b);
    const double dot2 = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    expect(nearD(dot2, 1.0, 1.0e-9), "+Z/+Y shared edge samples coincide");
}

void testUnitSphereNormalization() {
    for (uint8_t face = 0; face < 6u; ++face) {
        for (int i = 0; i <= 8; ++i) {
            const double s = -1.0 + 0.25 * static_cast<double>(i);
            for (int j = 0; j <= 8; ++j) {
                const double t = -1.0 + 0.25 * static_cast<double>(j);
                double u[3] = {0.0, 0.0, 0.0};
                CubeSphereQuadtree::faceUvToUnitSphereDouble(face, s, t, u);
                const double len =
                    std::sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
                expect(nearD(len, 1.0, 1.0e-12), "faceUvToUnitSphereDouble yields unit vectors");
            }
        }
    }
}

void testPatchGridMeshTopology() {
    const MeshData3D data = CubeSphereQuadtree::createPatchGridMeshData(32u);
    // 33x33 interior + 4 * 33 skirt verts = 1089 + 132 = 1221
    expect(data.vertices.size() == 1221u, "33x33 + skirt vertex count (1221)");
    expect(!data.indices.empty(), "patch grid has indices");
    expect((data.indices.size() % 3u) == 0u, "indices form triangles");

    // Interior verts have isSkirt=0; skirt verts have isSkirt=1
    std::size_t skirtCount = 0u;
    for (const auto& v : data.vertices) {
        if (v.position.z > 0.5f) {
            ++skirtCount;
        }
    }
    expect(skirtCount == 4u * 33u, "four skirt rings of 33 verts");

    // Even-indexed parent snap coords: odd grid verts snap toward even parents
    bool foundOddSnap = false;
    for (uint32_t iy = 0; iy < 33u; ++iy) {
        for (uint32_t ix = 0; ix < 33u; ++ix) {
            const auto& v = data.vertices[iy * 33u + ix];
            if ((ix & 1u) != 0u || (iy & 1u) != 0u) {
                expect(std::fabs(v.localPos.x - v.position.x) > 1.0e-6f ||
                           std::fabs(v.localPos.y - v.position.y) > 1.0e-6f,
                       "odd verts carry parent snap UV distinct from self");
                foundOddSnap = true;
            } else {
                expect(near(v.localPos.x, v.position.x) && near(v.localPos.y, v.position.y),
                       "even verts snap to themselves");
            }
        }
    }
    expect(foundOddSnap, "grid contains odd-index geomorph verts");
}

void testQuadtreeProducesLeavesNearSurface() {
    CubeSphereQuadtree tree;
    CubeSphereLODParams params{};
    params.baseRadius = 1000000.0;
    params.maxReliefMeters = 8000.0;
    params.planetCenterD[0] = 5.0e7;
    params.planetCenterD[1] = -2.0e7;
    params.planetCenterD[2] = 1.0e8;
    params.planetOrientation = Quaternion::identity();
    params.maxDepth = 10u;
    params.splitDistanceMultiplier = 2.35f;
    params.enableFrustumCull = false;

    // Camera 2 km above the north pole surface
    params.cameraPosD[0] = params.planetCenterD[0];
    params.cameraPosD[1] = params.planetCenterD[1] + params.baseRadius + 2000.0;
    params.cameraPosD[2] = params.planetCenterD[2];

    tree.update(params);
    expect(tree.leafCount() > 6u, "near-surface LOD emits more than 6 root faces");
    expect(tree.leafCount() <= CubeSphereQuadtree::kMaxLeaves, "leaf count respects fixed pool");
    expect(tree.maxReachedDepth() >= 4u, "near-surface reaches deeper LOD");

    // Far camera (beyond terrain engagement ~2.2 R) should stay coarse without minDepth
    params.cameraPosD[1] = params.planetCenterD[1] + params.baseRadius * 5.0;
    params.minDepth = 0u;
    tree.update(params);
    expect(tree.leafCount() >= 1u, "far camera still emits some leaves");
    expect(tree.maxReachedDepth() <= 4u, "far camera stays coarse");
}

void testMinDepthForcesTessellation() {
    CubeSphereQuadtree tree;
    CubeSphereLODParams params{};
    params.baseRadius = 1000000.0;
    params.maxReliefMeters = 8000.0;
    params.planetCenterD[0] = 0.0;
    params.planetCenterD[1] = 0.0;
    params.planetCenterD[2] = 0.0;
    params.cameraPosD[0] = 0.0;
    params.cameraPosD[1] = params.baseRadius * 1.4;
    params.cameraPosD[2] = 0.0;
    params.maxDepth = 10u;
    params.minDepth = 4u;
    params.splitDistanceMultiplier = 2.35f;
    params.enableFrustumCull = false;

    tree.update(params);
    expect(tree.maxReachedDepth() >= 4u, "minDepth forces at least depth-4 tessellation");
    expect(tree.leafCount() > 24u, "minDepth emits more than coarse face leaves");
}

void testDoublePrecisionPatchCenterRelCam() {
    CubeSphereQuadtree tree;
    CubeSphereLODParams params{};
    params.baseRadius = 1400000.0;
    params.maxReliefMeters = 11000.0;
    // Huge solar-system offset where float32 would lose sub-meter precision
    params.planetCenterD[0] = 1.5e11;
    params.planetCenterD[1] = -8.0e10;
    params.planetCenterD[2] = 2.2e11;
    params.cameraPosD[0] = params.planetCenterD[0];
    params.cameraPosD[1] = params.planetCenterD[1] + params.baseRadius + 12.0;
    params.cameraPosD[2] = params.planetCenterD[2];
    params.maxDepth = 12u;
    params.enableFrustumCull = false;

    tree.update(params);
    expect(tree.leafCount() > 0u, "close approach over distant planet emits leaves");

    bool sawSmallRelCenter = false;
    for (std::size_t i = 0; i < tree.leafCount(); ++i) {
        const CubeSpherePatch& leaf = tree.leafAt(i);
        const float len = leaf.patchCenterRelCam.length();
        // Camera-relative patch centers must be O(planet radius), not O(1e11)
        expect(len < static_cast<float>(params.baseRadius) * 3.0f,
               "patchCenterRelCam stays camera-relative (no huge world coords)");
        if (len < 50000.0f) {
            sawSmallRelCenter = true;
        }

        TerrainPatchVertUBO ubo{};
        CubeSphereQuadtree::fillPatchVertexUBO(leaf, Quaternion::identity(), params.baseRadius,
                                               1.75f, 11000.0f, 210.0f, 15.0f, 0.51f, 0.0f, ubo);
        expect(near(ubo.patchCenterRelCam[0], leaf.patchCenterRelCam.x),
               "UBO packs patchCenterRelCam.x");
        expect(ubo.localUnitCenter[3] == static_cast<float>(params.baseRadius),
               "UBO packs baseRadius");
        expect(sizeof(ubo) == 256u, "filled UBO remains 256 bytes");
    }
    expect(sawSmallRelCenter, "at least one leaf near the camera has small rel-center");
}

void testHorizonCullRemovesBackFaces() {
    CubeSphereQuadtree tree;
    CubeSphereLODParams params{};
    params.baseRadius = 1000000.0;
    params.maxReliefMeters = 5000.0;
    params.planetCenterD[0] = 0.0;
    params.planetCenterD[1] = 0.0;
    params.planetCenterD[2] = 0.0;
    params.cameraPosD[0] = 0.0;
    params.cameraPosD[1] = 0.0;
    params.cameraPosD[2] = params.baseRadius + 50000.0;
    params.maxDepth = 6u;
    params.enableFrustumCull = false;

    tree.update(params);
    expect(tree.horizonCulledCount() > 0u, "horizon cull removes opposite-hemisphere patches");
    expect(tree.leafCount() > 0u, "visible hemisphere still emits leaves");
}

void testRestrictedNeighborBalanceAtMidAltitude() {
    CubeSphereQuadtree tree;
    CubeSphereLODParams params{};
    params.baseRadius = 1400000.0;
    params.maxReliefMeters = 11480.0;
    params.planetCenterD[0] = 0.0;
    params.planetCenterD[1] = 0.0;
    params.planetCenterD[2] = 0.0;
    params.cameraPosD[0] = 0.0;
    params.cameraPosD[1] = 0.0;
    params.cameraPosD[2] = params.baseRadius + 8000.0; // 8 km ASL — seam altitude band
    params.maxDepth = 14u;
    params.minDepth = 3u;
    params.splitDistanceMultiplier = 2.75f;
    params.enableFrustumCull = false;

    tree.update(params);
    expect(tree.leafCount() > 64u, "mid-altitude emit leaves");

    constexpr float kEps = 2.0e-5f;
    int violations = 0;
    for (std::size_t i = 0; i < tree.leafCount(); ++i) {
        const CubeSpherePatch& a = tree.leafAt(i);
        for (std::size_t j = i + 1; j < tree.leafCount(); ++j) {
            const CubeSpherePatch& b = tree.leafAt(j);
            if (a.face != b.face) {
                continue;
            }
            const bool tOverlap = (a.tMin < b.tMax - kEps) && (b.tMin < a.tMax - kEps);
            const bool sOverlap = (a.sMin < b.sMax - kEps) && (b.sMin < a.sMax - kEps);
            const bool shareS =
                (std::fabs(a.sMax - b.sMin) <= kEps || std::fabs(b.sMax - a.sMin) <= kEps) &&
                tOverlap;
            const bool shareT =
                (std::fabs(a.tMax - b.tMin) <= kEps || std::fabs(b.tMax - a.tMin) <= kEps) &&
                sOverlap;
            if (!(shareS || shareT)) {
                continue;
            }
            if (std::abs(static_cast<int>(a.depth) - static_cast<int>(b.depth)) > 1) {
                ++violations;
            }
        }
    }
    expect(violations == 0, "same-face edge neighbors obey 2:1 restricted LOD");
}

void testWatertightSixFaceShellAtLowAltitudeAndBudgetStress() {
    CubeSphereQuadtree tree;
    CubeSphereLODParams params{};
    params.baseRadius = 1400000.0;
    params.maxReliefMeters = 11480.0;
    params.planetCenterD[0] = -4.2e8;
    params.planetCenterD[1] = 1.5e7;
    params.planetCenterD[2] = 3.1e8;
    params.planetOrientation = Quaternion::identity();
    params.enableFrustumCull = false;

    // 1. At ALT = 5.1 km, 100 m, and 1 m (inside rPeak so horizon cull is inactive),
    //    the 6 cube faces must be 100% watertight: every face [0..5] sums to area 4.0 in [-1,1]^2!
    const double testAltitudes[3] = {5100.0, 100.0, 1.0};
    for (double alt : testAltitudes) {
        params.cameraPosD[0] = params.planetCenterD[0];
        params.cameraPosD[1] = params.planetCenterD[1];
        params.cameraPosD[2] = params.planetCenterD[2] + params.baseRadius + alt;
        params.maxDepth = 16u;
        params.minDepth = 3u;
        params.splitDistanceMultiplier = 2.45f;

        tree.update(params);
        expect(tree.leafCount() >= 384u, "low-altitude shell emits dense multi-face patch set");

        double faceArea[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
        for (std::size_t i = 0; i < tree.leafCount(); ++i) {
            const CubeSpherePatch& p = tree.leafAt(i);
            expect(p.face < 6u, "valid cube face index");
            if (p.face < 6u) {
                faceArea[p.face] +=
                    static_cast<double>(p.sMax - p.sMin) * static_cast<double>(p.tMax - p.tMin);
            }
        }
        for (int f = 0; f < 6; ++f) {
            expect(nearD(faceArea[f], 4.0, 1.0e-5),
                   "every cube face [0..5] has 100% gap-free [-1,1]^2 patch coverage");
        }
    }

    // 2. Extreme budget stress test (forcing minDepth=8 -> 393,216 requested leaves > kMaxLeaves):
    //    inductive stack headroom invariant must STILL keep all 6 faces 100% watertight with zero holes!
    params.cameraPosD[2] = params.planetCenterD[2] + params.baseRadius + 5100.0;
    params.maxDepth = 15u;
    params.minDepth = 8u;
    tree.update(params);
    double stressFaceArea[6] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
    for (std::size_t i = 0; i < tree.leafCount(); ++i) {
        const CubeSpherePatch& p = tree.leafAt(i);
        stressFaceArea[p.face] +=
            static_cast<double>(p.sMax - p.sMin) * static_cast<double>(p.tMax - p.tMin);
    }
    for (int f = 0; f < 6; ++f) {
        expect(nearD(stressFaceArea[f], 4.0, 1.0e-5),
               "even under extreme leaf budget saturation, zero cube faces or patches are dropped");
    }
}

} // namespace

int main() {
    testTerrainPatchUboSize();
    testFaceUvContinuityAcrossCubeEdges();
    testUnitSphereNormalization();
    testPatchGridMeshTopology();
    testQuadtreeProducesLeavesNearSurface();
    testMinDepthForcesTessellation();
    testDoublePrecisionPatchCenterRelCam();
    testHorizonCullRemovesBackFaces();
    testRestrictedNeighborBalanceAtMidAltitude();
    testWatertightSixFaceShellAtLowAltitudeAndBudgetStress();

    if (g_failures == 0) {
        std::printf("[PASS] PlanetaryTerrainLodTests\n");
        return 0;
    }
    std::fprintf(stderr, "[FAIL] PlanetaryTerrainLodTests: %d failure(s)\n", g_failures);
    return 1;
}
