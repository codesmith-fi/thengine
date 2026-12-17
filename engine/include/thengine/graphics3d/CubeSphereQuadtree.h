#pragma once

#include "thengine/graphics3d/Frustum3D.h"
#include "thengine/graphics3d/Mesh3D.h"
#include "thengine/graphics3d/Primitives3D.h"
#include "thengine/math/Quaternion.h"
#include "thengine/math/Vector3.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace thengine {
class Renderer;
}

namespace thengine::g3d {

/**
 * std140 per-patch vertex UBO (set = 1, binding = 1, 256 bytes) consumed by planetary
 * Cube-Sphere terrain shaders (`planet_terrain.vert`).
 * All world/camera subtractions are evaluated in IEEE-754 double precision on the CPU before
 * packing these small patch-relative float32 offsets, eliminating vertex jitter down to < 0.01 mm
 * at 1 meter AGL even when the planet orbits hundreds of millions of meters from the origin.
 */
struct TerrainPatchVertUBO {
    float patchCenterRelCam[4]; // xyz = (planetCenterD + S00_D - camPosD), w = morphFactor [0..1]
    float localUnitCenter[4];   // xyz = body-local unit sphere dir at patch center, w = baseRadius
    float worldUnitCenter[4];   // xyz = world-space unit sphere dir at patch center, w = skirtDepth
    float invRotRow0[4];        // xyz = row 0 of bodyOrientation.conjugate() matrix, w = seedOffset
    float invRotRow1[4];        // xyz = row 1 of bodyOrientation.conjugate() matrix, w = maxRelief
    float invRotRow2[4];        // xyz = row 2 of bodyOrientation.conjugate() matrix, w = mesoRelief
    float terrainParams[4];     // x = fineRelief, y = seaLevel, z = profileKind, w = patchHalfArcRad
    float sphereOffsets[9][4];  // 3x3 biquadratic world base-sphere offsets (S_ij - S_00)
};
static_assert(sizeof(TerrainPatchVertUBO) == 256u, "TerrainPatchVertUBO must be 256 bytes (std140)");

/** Parameters for one Cube-Sphere Quadtree LOD traversal (Zero-Alloc POD). */
struct CubeSphereLODParams {
    double planetCenterD[3] = {0.0, 0.0, 0.0};
    double cameraPosD[3] = {0.0, 0.0, 0.0};
    Quaternion planetOrientation = Quaternion::identity();
    double baseRadius = 1000000.0;
    double maxReliefMeters = 12000.0;
    uint32_t maxDepth = 14u;
    /** Force subdivision to at least this depth so mid-range approach never shows cube faces. */
    uint32_t minDepth = 0u;
    float splitDistanceMultiplier = 2.35f;
    bool enableFrustumCull = true;
    Frustum3D frustum{};
    /** Soft leaf cap for this update (0 = use kMaxLeaves). Near-surface View uses ~384–512. */
    uint32_t maxLeaves = 0u;
    /** Cap 2:1 balance work (0 = default 24). Frame-budgeted View uses 4–8. */
    uint32_t maxBalancePasses = 0u;
    /** Cap new balance child leaves this update (0 = unlimited). View budgets 4–8. */
    uint32_t maxBalanceSplits = 0u;
};

/** One visible subdivided Cube-Sphere leaf patch emitted by CubeSphereQuadtree::update(). */
struct CubeSpherePatch {
    uint8_t face = 0u;
    uint8_t depth = 0u;
    float sMin = -1.0f;
    float sMax = 1.0f;
    float tMin = -1.0f;
    float tMax = 1.0f;
    float morphFactor = 0.0f;
    float patchEdgeMeters = 0.0f;
    float skirtDepthMeters = 0.0f;
    float boundingRadiusMeters = 0.0f;
    Vector3 patchCenterRelCam{0.0f, 0.0f, 0.0f};
    Vector3 localUnitCenter{0.0f, 0.0f, 1.0f};
    Vector3 worldUnitCenter{0.0f, 0.0f, 1.0f};
    Vector3 localMetersMod65536{0.0f, 0.0f, 0.0f}; // fmod(uCenterLocalD * R, 65536.0) for 4mm-precise meter noise
    float sphereOffsets[9][4]{}; // [row * 3 + col][0..3], row/col in {-1, 0, +1}
};

/**
 * Reusable Zero-Allocation 6-face Cube-Sphere Quadtree LOD generator for planetary rendering.
 * - Zero heap allocations in `update()` (fixed pre-reserved stack & leaf array).
 * - Equal-angle tangent projection (`tan(pi/4 * uv)`) with outward CCW winding on all 6 faces.
 * - Headless `createPatchGridMeshData` + GPU `createPatchGridMesh` (`33x33` interior + 4 skirts).
 */
class CubeSphereQuadtree {
public:
    /** Absolute leaf pool size (View soft-caps lower via CubeSphereLODParams::maxLeaves). */
    static constexpr std::size_t kMaxLeaves = 2048u;
    static constexpr uint32_t kMaxSupportedDepth = 16u;

    CubeSphereQuadtree() = default;

    /** Map cube face [0..5] and equal-angle [-1..1]^2 coordinates to a double unit sphere vector. */
    static void faceUvToUnitSphereDouble(uint8_t face, double s, double t,
                                         double outUnitD[3]) noexcept;

    /** Map cube face [0..5] and equal-angle [-1..1]^2 coordinates to a float32 unit sphere vector. */
    [[nodiscard]] static Vector3 faceUvToUnitSphere(uint8_t face, float s, float t) noexcept;

    /**
     * Build the static shared patch grid MeshData3D (CPU-only, testable headlessly).
     * Vertex layout:
     * - `position`: `(u, v, isSkirt)` where `u, v` in `[-1, 1]` and `isSkirt` is `0.0` or `1.0`.
     * - `localPos`: `(snapU, snapV, 0.0)` even-grid parent snap coordinates for smooth geomorphing.
     * - `normal`: `(0, 0, 1)` placeholder (displaced world normal is computed in vertex shader).
     */
    [[nodiscard]] static MeshData3D createPatchGridMeshData(uint32_t gridResolution = 32u);

    /** Upload the static shared patch grid once at initialization (never per-frame). */
    [[nodiscard]] static std::shared_ptr<Mesh3D> createPatchGridMesh(Renderer& renderer,
                                                                     uint32_t gridResolution = 32u);

    /**
     * Perform Zero-Allocation quadtree subdivision + horizon/frustum culling for one planet/moon.
     * Populates `leaves()` (`0 .. leafCount()-1`).
     */
    void update(const CubeSphereLODParams& params) noexcept;

    /**
     * Cheap per-frame path: keep cached leaf topology, only refresh camera-relative centers
     * and morph factors (no DFS rebuild, no 2:1 balance).
     */
    void refreshLeafCameraRelative(const CubeSphereLODParams& params) noexcept;

    /** Pack a `CubeSpherePatch` + surface elevation parameters into a 256-byte std140 vertex UBO. */
    static void fillPatchVertexUBO(const CubeSpherePatch& patch,
                                   const Quaternion& bodyOrientation,
                                   double baseRadius,
                                   float seedOffset,
                                   float maxReliefMeters,
                                   float mesoReliefMeters,
                                   float fineReliefMeters,
                                   float seaLevel,
                                   float profileKind,
                                   TerrainPatchVertUBO& outUbo,
                                   const Vector3& bodyColorTint = Vector3(1.0f, 1.0f, 1.0f),
                                   float moonArchetype = 0.0f,
                                   float hasAtmosphere = 1.0f) noexcept;

    [[nodiscard]] std::size_t leafCount() const noexcept { return m_leafCount; }
    [[nodiscard]] const CubeSpherePatch& leafAt(std::size_t i) const noexcept {
        return m_leaves[i < m_leafCount ? i : 0u];
    }
    [[nodiscard]] const std::array<CubeSpherePatch, kMaxLeaves>& leaves() const noexcept {
        return m_leaves;
    }
    [[nodiscard]] uint8_t maxReachedDepth() const noexcept { return m_maxReachedDepth; }
    [[nodiscard]] uint32_t horizonCulledCount() const noexcept { return m_horizonCulledCount; }
    [[nodiscard]] uint32_t frustumCulledCount() const noexcept { return m_frustumCulledCount; }

    /**
     * Restricted quadtree 2:1 neighbor balance (same cube face).
     * Splits any leaf whose same-face edge neighbor is more than one depth finer,
     * removing T-junction LOD seams between smooth and detailed patches.
     */
    void enforceRestrictedNeighborBalance(const CubeSphereLODParams& params) noexcept;

private:
    struct StackEntry {
        uint8_t face = 0u;
        uint8_t depth = 0u;
        double sMin = -1.0;
        double sMax = 1.0;
        double tMin = -1.0;
        double tMax = 1.0;
    };

    static constexpr std::size_t kMaxStackEntries = 1024u;

    std::array<CubeSpherePatch, kMaxLeaves> m_leaves{};
    std::array<StackEntry, kMaxStackEntries> m_stack{};
    std::size_t m_leafCount = 0u;
    uint8_t m_maxReachedDepth = 0u;
    uint32_t m_horizonCulledCount = 0u;
    uint32_t m_frustumCulledCount = 0u;
};

} // namespace thengine::g3d
