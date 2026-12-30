#include "View3D.h"
#include "CritterArt.h"

#include "thengine/Renderer.h"
#include "thengine/graphics/Shader.h"
#include "thengine/graphics3d/Primitives3D.h"

#include <algorithm>
#include <cmath>

namespace ottiaiset {
namespace {

using thengine::Color;
using thengine::Matrix4x4;
using thengine::Vector3;
using namespace thengine::g3d;

constexpr float kPi = 3.14159265f;

float groundHeight(float h) { return h < 0.0f ? h * 90.0f : h * 70.0f; }

Matrix4x4 place(Vector3 at, float heading, float scale) {
    const float c = std::cos(heading) * scale, s = std::sin(heading) * scale;
    Matrix4x4 m;
    const float values[16] = {c, 0, s, 0, 0, scale, 0, 0, -s, 0, c, 0, at.x, at.y, at.z, 1};
    std::copy(values, values + 16, m.m);
    return m;
}

// ---- the one mesh every critter wears -----------------------------------------

struct Builder {
    MeshData3D data;
    std::uint32_t add(Vector3 p, Vector3 n, int bone, int kind) {
        Vertex3D v;
        v.position = p;
        v.normal = n;
        v.localPos = {static_cast<float>(bone), static_cast<float>(kind), 0};
        data.vertices.push_back(v);
        return static_cast<std::uint32_t>(data.vertices.size() - 1);
    }
    void triangle(std::uint32_t a, std::uint32_t b, std::uint32_t c) {
        data.indices.insert(data.indices.end(), {a, b, c});
    }
    // A tube along x from 0 to 1, for a leg segment.
    void limb(int bone, int kind) {
        constexpr int kSides = 5;
        const auto base = static_cast<std::uint32_t>(data.vertices.size());
        for (int end = 0; end < 2; ++end)
            for (int i = 0; i < kSides; ++i) {
                const float a = 2 * kPi * i / kSides;
                const Vector3 n{0, std::cos(a), std::sin(a)};
                const float r = end == 0 ? 1.0f : 0.75f;
                add({end == 0 ? -0.03f : 1.03f, n.y * r, n.z * r}, n, bone, kind);
            }
        for (int i = 0; i < kSides; ++i) {
            const std::uint32_t a = base + i, b = base + (i + 1) % kSides;
            triangle(a, a + kSides, b);
            triangle(b, a + kSides, b + kSides);
        }
    }
    void ball(int bone, int kind, Vector3 centre, float radius) {
        const MeshData3D sphere = Primitives3D::createIcosphere(1, 1.0f);
        const auto base = static_cast<std::uint32_t>(data.vertices.size());
        for (const Vertex3D& v : sphere.vertices) {
            const Vector3 n = v.normal;
            add(centre + n * radius, n, bone, kind);
        }
        for (std::uint32_t i : sphere.indices) data.indices.push_back(base + i);
    }
    // A pointed horn along x.
    void spike(int bone, int kind) {
        const auto tip = add({1, 0, 0}, {1, 0, 0}, bone, kind);
        std::uint32_t ring[4];
        for (int i = 0; i < 4; ++i) {
            const float a = 2 * kPi * i / 4;
            const Vector3 n{0.3f, std::cos(a), std::sin(a)};
            ring[i] = add({0, std::cos(a), std::sin(a)}, n, bone, kind);
        }
        for (int i = 0; i < 4; ++i) triangle(ring[i], tip, ring[(i + 1) % 4]);
    }
    void flat(int bone, int kind, Vector3 a, Vector3 b, Vector3 c, Vector3 normal) {
        const auto i = add(a, normal, bone, kind);
        const auto j = add(b, normal, bone, kind);
        const auto k = add(c, normal, bone, kind);
        triangle(i, j, k);
    }
};

MeshData3D critterMesh() {
    Builder m;
    // Skin: a ring on every spine bone, joined to the next.
    constexpr int kSides = 12;
    for (int ring = 0; ring < kRings; ++ring)
        for (int i = 0; i < kSides; ++i) {
            const float a = 2 * kPi * i / kSides;
            const Vector3 n{0, std::cos(a), std::sin(a)};
            // The belly is flatter and the two ends close to a point.
            const float y = n.y < 0 ? n.y * 0.8f : n.y;
            m.add({0, y, n.z}, n, kSpine + ring, 0);
        }
    for (int ring = 0; ring + 1 < kRings; ++ring)
        for (int i = 0; i < kSides; ++i) {
            const std::uint32_t a = ring * kSides + i, b = ring * kSides + (i + 1) % kSides;
            m.triangle(a, a + kSides, b);
            m.triangle(b, a + kSides, b + kSides);
        }
    for (int end : {0, kRings - 1})
        for (int i = 1; i + 1 < kSides; ++i)
            m.triangle(end * kSides, end * kSides + i, end * kSides + i + 1);

    // Tail fin stands upright; side fins lie flat.
    m.flat(kTailFin, 4, {0, 0, 0}, {-1, 1, 0}, {-0.6f, 0, 0}, {0, 1, 0});
    m.flat(kTailFin, 4, {0, 0, 0}, {-0.6f, 0, 0}, {-1, -1, 0}, {0, 1, 0});
    for (int s = 0; s < 2; ++s) m.flat(kSideFin + s, 4, {0.5f, 0, 0}, {-0.7f, 0, 1}, {-0.4f, 0, 0}, {0, 1, 0});
    for (int s = 0; s < 2; ++s) {
        m.ball(kEye + s, 1, {0, 0, 0}, 1.0f);
        m.ball(kEye + s, 2, {0.65f, 0.2f, 0}, 0.55f);
        m.spike(kJaw + s, 3);
        for (int i = 0; i < 3; ++i) {
            const float x = -0.25f * i;
            m.flat(kGill + s, 3, {x, 0.3f, 0}, {x - 0.25f, 0.15f, 0.55f}, {x - 0.1f, -0.25f, 0}, {0, 0, 1});
        }
    }
    for (int leg = 0; leg < kMaxLegs; ++leg)
        for (int k = 0; k < kMaxSegments; ++k) m.limb(kLegBone + leg * kMaxSegments + k, 4);
    return std::move(m.data);
}

Color groundColour(float h) {
    const auto mix = [](Color a, Color b, float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        const auto channel = [t](int x, int y) { return static_cast<std::uint8_t>(x + (y - x) * t); };
        return Color{channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b)};
    };
    if (h < 0.0f) return mix({120, 120, 90}, {30, 50, 80}, -h * 2.0f);
    if (h < 0.07f) return mix({190, 170, 110}, {130, 140, 80}, h / 0.07f);
    return mix({90, 135, 70}, {70, 95, 60}, (h - 0.07f) * 1.6f);
}

MeshData3D groundMesh(const Terrain& terrain) {
    MeshData3D data;
    constexpr int kW = Terrain::kColumns + 1, kH = Terrain::kRows + 1;
    constexpr float kCell = Terrain::kCell;
    data.vertices.reserve(kW * kH);
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) {
            const float h = terrain.corner(x, y);
            const auto at = [&](int i, int j) {
                return groundHeight(terrain.corner(std::clamp(i, 0, kW - 1), std::clamp(j, 0, kH - 1)));
            };
            Vertex3D v;
            v.position = {x * kCell, groundHeight(h), y * kCell};
            v.normal = Vector3{at(x - 1, y) - at(x + 1, y), 2 * kCell, at(x, y - 1) - at(x, y + 1)}.normalized();
            v.localPos = v.position;
            const Color c = groundColour(h);
            v.r = c.r / 255.0f;
            v.g = c.g / 255.0f;
            v.b = c.b / 255.0f;
            data.vertices.push_back(v);
        }
    for (int y = 0; y + 1 < kH; ++y)
        for (int x = 0; x + 1 < kW; ++x) {
            const std::uint32_t a = y * kW + x, b = a + 1, c = a + kW, d = c + 1;
            data.indices.insert(data.indices.end(), {a, c, b, b, c, d});
        }
    return data;
}

MeshData3D sheet(float width, float depth) {
    MeshData3D data;
    for (int i = 0; i < 4; ++i) {
        Vertex3D v;
        v.position = {i % 2 ? width : 0.0f, 0, i / 2 ? depth : 0.0f};
        v.normal = {0, 1, 0};
        data.vertices.push_back(v);
    }
    data.indices = {0, 2, 1, 1, 2, 3};
    return data;
}

std::shared_ptr<Mesh3D> upload(thengine::Renderer& r, MeshData3D data) {
    return Mesh3D::create(r, std::move(data.vertices), std::move(data.indices));
}

} // namespace

bool View3D::load(thengine::Renderer& renderer) {
    // Room for a skeleton upload for every critter there can be.
    m_meshes = std::make_unique<MeshRenderer3D>(renderer, 8192);
    const auto frag = thengine::Shader::loadFromFile(renderer, "assets/shaders/3d/mesh3d.frag", 0, 2);
    const auto skin = thengine::Shader::loadFromFile(renderer, "assets/shaders/critter.vert", 0, 3);
    const auto plain = thengine::Shader::loadFromFile(renderer, "assets/shaders/3d/mesh3d.vert", 0, 2);
    const auto many = thengine::Shader::loadFromFile(renderer, "assets/shaders/3d/mesh3d_instanced.vert", 0, 1);
    if (!frag || !skin || !plain || !many) return false;
    PipelineOptions3D options;
    options.cullMode = CullMode3D::None;
    m_skinned = m_meshes->createPipeline(skin, frag, options);
    options.instanced = true;
    m_instanced = m_meshes->createPipeline(many, frag, options);
    options.instanced = false;
    options.blendMode = thengine::BlendMode::Alpha;
    options.depthWrite = false;
    m_water = m_meshes->createPipeline(plain, frag, options);
    m_body = upload(renderer, critterMesh());
    m_sea = upload(renderer, sheet(kWorldWidth, kWorldHeight));
    m_floor = upload(renderer, sheet(1.0f, 1.0f));
    m_plant = upload(renderer, Primitives3D::createIcosphere(0, 1.0f));
    m_marker = upload(renderer, Primitives3D::createIcosphere(2, 1.0f));
    for (auto& list : m_plants) list.reserve(Ecosystem::kMaxPlants + Ecosystem::kMaxFood);
#ifdef __EMSCRIPTEN__
    m_visible.reserve(Ecosystem::kMaxCritters);
    m_proxies.reserve(Ecosystem::kMaxCritters);
#endif
    return m_skinned && m_instanced && m_water && m_body && m_sea && m_plant && m_marker && m_floor;
}

void View3D::build(thengine::Renderer& renderer, const Terrain& terrain) {
    m_ground = upload(renderer, groundMesh(terrain));
}

const Camera3D& View3D::aim(const Orbit& requested, float aspect) {
    const Orbit o = validOrbit(requested) ? requested : Orbit{};
    if (!std::isfinite(aspect) || aspect <= 0) aspect = 16.0f / 9.0f;
    const Vector3 target{o.x, 0, o.z};
    const Vector3 back{std::sin(o.yaw) * std::cos(o.pitch), std::sin(o.pitch), std::cos(o.yaw) * std::cos(o.pitch)};
    m_camera.setPerspective(0.8f, aspect, 4.0f, 12000.0f);
    m_camera.position = target + back * o.distance;
    m_camera.lookAt(target);
    return m_camera;
}

Vector3 View3D::position(const Terrain& terrain, const Critter& c) {
    const float h = terrain.height(c.pos);
    float y = groundHeight(h);
    if (h < 0.0f) { // swimming, a little under the surface but above the bed
        const float r = c.radius() * kScale;
        y = std::max(y + r * 0.8f, -std::max(5.0f, r * 0.9f));
    }
    return {c.pos.x, y, c.pos.y};
}

void View3D::critter(const Critter& c, Gait gait, float stride, const Matrix4x4& model) {
    pose(c.genes, c.body, gait, stride, m_skeleton);
    const Color colour = familyColour(c.genes[kHue]);
    Matrix4x4& paint = m_skeleton.bones[thengine::animation::MaxBones - 1];
    paint.m[0] = colour.r / 255.0f;
    paint.m[1] = colour.g / 255.0f;
    paint.m[2] = colour.b / 255.0f;
    // The palette is copied at once, so one buffer serves every critter.
    m_meshes->drawMesh(*m_body, model, {}, m_skinned, nullptr, 0, 2, m_skeleton.bones.data(),
                       sizeof(m_skeleton.bones), 2, true);
}

void View3D::draw(const Ecosystem& world, float ahead, float time, std::uint32_t selected, const FavoritePair& favorites) {
    if (!m_ground) return;
    StarLight3D sun;
    sun.position = {m_camera.position.x + 1500.0f, 4000.0f, m_camera.position.z + 900.0f};
    sun.ambientColor = {120, 140, 190, 255};
    sun.ambientIntensity = 0.55f;
    m_meshes->setStarLight(sun);
    if (!m_meshes->begin(m_camera, false, true)) return;
    m_meshes->drawMesh(*m_ground, Matrix4x4::identity(), {}, nullptr, nullptr, 0, 2, nullptr, 0, 1, true);

    // Nothing behind the camera or well off the screen.
    const auto seen = [&](Vector3 p) {
        float x = 0, y = 0, depth = 0;
        return m_camera.projectWorldToNdc(p, x, y, depth) && std::abs(x) < 1.25f && std::abs(y) < 1.35f;
    };
    for (auto& list : m_plants) list.clear();
    for (const Plant& plant : world.plants()) {
        if (!plant.alive) continue;
        const bool wet = world.terrain().water(plant.pos);
        const float ground = groundHeight(world.terrain().height(plant.pos));
        const Vector3 at{plant.pos.x, ground + (wet ? 3.0f : 5.0f), plant.pos.y};
        if (!seen(at)) continue;
        MeshInstance3D item;
        item.model = Matrix4x4::createTranslation(at.x, at.y, at.z) *
                     Matrix4x4::createScale(plant.supplemental ? 6.0f : 3.0f, wet ? 4.0f : 7.0f, plant.supplemental ? 6.0f : 3.0f);
        item.color = plant.supplemental ? Color{255, 195, 65} : (wet ? Color{60, 210, 160} : Color{150, 215, 70});
        m_plants[wet].push_back(item);
    }
    for (const auto& list : m_plants)
        for (std::size_t i = 0; i < list.size(); i += kMaxMeshInstances3D)
            m_meshes->drawMeshInstanced(*m_plant, list.data() + i,
                                        static_cast<std::uint32_t>(std::min(kMaxMeshInstances3D, list.size() - i)),
                                        {}, m_instanced);

    const auto drawDetailed = [&](const Critter& c, Vector3 at, float run) {
        const bool wet = world.terrain().water(c.pos);
        const float size = c.radius() * kScale;
        critter(c, gaitIn(c.body, wet), c.stride + run / c.stepLength() * kPi, place(at, c.heading, size));
        const int favorite = favorites.slotOf(c.id);
        if (c.id == selected || favorite >= 0) { // a glowing bead overhead
            Material3D glow;
            glow.baseColor = favorite == 0 ? Color{255, 115, 210} :
                favorite == 1 ? Color{120, 255, 190} : Color{255, 250, 180};
            glow.emissive = 1.0f;
            const float bob = m_skeleton.height * size + size * 1.6f + std::sin(time * 5.0f);
            m_meshes->drawMesh(*m_marker,
                               Matrix4x4::createTranslation(at.x, at.y + bob, at.z) *
                                   Matrix4x4::createScale(size * 0.35f, size * 0.35f, size * 0.35f),
                               glow);
        }
    };
#ifdef __EMSCRIPTEN__
    m_visible.clear();
    m_proxies.clear();
#endif
    for (const Critter& c : world.critters()) {
        const float run = c.speed * ahead;
        Critter moved;
        moved.pos = {c.pos.x + std::cos(c.heading) * run, c.pos.y + std::sin(c.heading) * run};
        moved.genes = c.genes;
        const Vector3 at = position(world.terrain(), moved);
        if (!seen(at)) continue;
#ifdef __EMSCRIPTEN__
        const Vector3 d = at - m_camera.position;
        m_visible.push_back({&c, at, run, d.x*d.x + d.y*d.y + d.z*d.z});
#else
        drawDetailed(c, at, run);
#endif
    }
#ifdef __EMSCRIPTEN__
    // Selected and favorite creatures get full anatomy. Otherwise favour nearby
    // creatures; render the remainder as inexpensive, coloured instances.
    const auto detailed = std::min(kWebDetailedCritters, m_visible.size());
    if (detailed < m_visible.size()) {
        std::partial_sort(m_visible.begin(), m_visible.begin() + detailed, m_visible.end(),
            [selected, &favorites](const VisibleCritter& a, const VisibleCritter& b) {
                const bool as = a.critter->id == selected || favorites.slotOf(a.critter->id) >= 0;
                const bool bs = b.critter->id == selected || favorites.slotOf(b.critter->id) >= 0;
                if (as != bs) return as;
                if (a.distanceSquared != b.distanceSquared) return a.distanceSquared < b.distanceSquared;
                return a.critter->id < b.critter->id;
            });
    }
    for (std::size_t i = 0; i < m_visible.size(); ++i) {
        const auto& v = m_visible[i];
        const auto& c = *v.critter;
        if (i < detailed) {
            drawDetailed(c, v.at, v.run);
        } else {
            const float size = c.radius() * kScale;
            MeshInstance3D proxy;
            proxy.model = place({v.at.x, v.at.y + size * 0.3f, v.at.z}, c.heading, size) *
                          Matrix4x4::createScale(1.0f + c.genes[kSlender], 0.45f, 0.55f);
            proxy.color = familyColour(c.genes[kHue]);
            m_proxies.push_back(proxy);
        }
    }
    for (std::size_t i = 0; i < m_proxies.size(); i += kMaxMeshInstances3D)
        m_meshes->drawMeshInstanced(*m_plant, m_proxies.data() + i,
                                   static_cast<std::uint32_t>(std::min(kMaxMeshInstances3D, m_proxies.size() - i)),
                                   {}, m_instanced);
#endif

    Material3D water;
    water.baseColor = {40, 130, 200, 105};
    water.specular = 0.7f;
    water.shininess = 90.0f;
    m_meshes->drawMesh(*m_sea, Matrix4x4::identity(), water, m_water, nullptr, 0, 2, nullptr, 0, 1, true);
    m_meshes->end();
}

void View3D::drawLineUp(const std::vector<Critter>& critters, float time) {
    StarLight3D sun;
    sun.position = {1500.0f, 4000.0f, 2500.0f};
    sun.ambientColor = {120, 140, 190, 255};
    sun.ambientIntensity = 0.55f;
    m_meshes->setStarLight(sun);
    if (!m_meshes->begin(m_camera, false, true)) return;
    Material3D floor;
    floor.baseColor = {52, 66, 92};
    floor.specular = 0.0f;
    m_meshes->drawMesh(*m_floor,
                       Matrix4x4::createTranslation(-3000, -0.5f, -3000) * Matrix4x4::createScale(6000, 1, 6000), floor,
                       nullptr, nullptr, 0, 2, nullptr, 0, 1, true);
    for (std::size_t i = 0; i < critters.size(); ++i) {
        const Critter& c = critters[i];
        const float x = (static_cast<float>(i % 4) - 1.5f) * 210.0f;
        const float z = (static_cast<float>(i / 4) - 1.0f) * 190.0f;
        // Swimmers show what they are; the others walk or crawl.
        const Gait gait = c.genes[kGills] > 0.5f ? Gait::Swim : gaitIn(c.body, false);
        critter(c, gait, time * 4.0f + static_cast<float>(i), place({x, gait == Gait::Swim ? 30.0f : 0.0f, z}, 0.6f, 30.0f));
    }
    m_meshes->end();
}

} // namespace ottiaiset
