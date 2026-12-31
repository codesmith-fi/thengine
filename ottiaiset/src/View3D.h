// The world in 3D: hills and water, plants, and critters skinned over the
// skeletons their genes build.
#pragma once

#include "Ecosystem.h"
#include "FavoritePair.h"
#include "Rig.h"
#include "WorldCamera.h"
#include "TerrariumHabitat.h"

#include "thengine/graphics3d/Camera3D.h"
#include "thengine/graphics3d/Mesh3D.h"
#include "thengine/graphics3d/MeshRenderer3D.h"

#include <array>
#include <cmath>
#include <memory>
#include <vector>

namespace ottiaiset {

// SDL's WebGPU backend currently has a fixed 1 MiB uniform arena per slot.
// Keep 25% headroom; one skinned critter uses one aligned palette in slot 2.
inline constexpr std::size_t kWebUniformBudget = 768 * 1024;
inline constexpr std::size_t kSkinUniformBytes = (sizeof(thengine::animation::BonePalette) + 255) & ~std::size_t{255};
inline constexpr std::size_t kWebDetailedCritters = kWebUniformBudget / kSkinUniformBytes;
static_assert(kWebDetailedCritters > 12);

class View3D {
public:
    static constexpr float kScale = 1.6f; // critters are drawn larger than they are

    // False when a shader is missing.
    bool load(thengine::Renderer& renderer);
    // Call between frames: the ground of a new world.
    void build(thengine::Renderer& renderer, const Terrain& terrain);
    [[nodiscard]] const thengine::g3d::Camera3D& aim(const Orbit& orbit, float aspect);

    // `ahead`: the part of a step not yet simulated, in seconds.
    void draw(const Ecosystem& world, float ahead, float time, std::uint32_t selected, const FavoritePair& favorites, bool showMarkers = true);
    // A line-up of different critters stepping on the spot.
    void drawLineUp(const std::vector<Critter>& critters, float time);

    [[nodiscard]] bool hasHabitat() const { return static_cast<bool>(m_cube); }
    [[nodiscard]] bool hasFlares() const { return static_cast<bool>(m_flare); }
    void drawHabitat(const TerrariumHabitat& habitat, float aspect,float time);
    [[nodiscard]] static thengine::Vector3 habitatPosition(const TerrariumHabitat::Agent& a);
    [[nodiscard]] static thengine::Vector3 position(const Terrain& terrain, const Critter& critter);

private:
    void critter(const Critter& c, Gait gait, float stride, const thengine::Matrix4x4& model);

    std::unique_ptr<thengine::g3d::MeshRenderer3D> m_meshes;
    std::shared_ptr<thengine::g3d::Pipeline3D> m_skinned, m_water, m_instanced, m_flare, m_beam, m_habitatWaterPipeline;
    std::shared_ptr<thengine::g3d::Mesh3D> m_body, m_ground, m_sea, m_plant, m_floor, m_marker, m_cube, m_lamp, m_beamMesh, m_habitatGround, m_habitatWater;
    std::array<std::vector<thengine::g3d::MeshInstance3D>, 2> m_plants; // on land, in water
#ifdef __EMSCRIPTEN__
    struct VisibleCritter {
        const Critter* critter;
        thengine::Vector3 at;
        float run, distanceSquared;
    };
    std::vector<VisibleCritter> m_visible;
    std::vector<thengine::g3d::MeshInstance3D> m_proxies;
#endif
    thengine::g3d::Camera3D m_camera;
    Skeleton m_skeleton;
};

} // namespace ottiaiset
