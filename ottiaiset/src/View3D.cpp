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

Vector3 lampPosition(std::size_t i) {
    return {(i%2?1.f:-1.f)*480,166,(i/2?1.f:-1.f)*245};
}
Vector3 lampTarget(std::size_t i) {
    return {(i%2?1.f:-1.f)*265,18,(i/2?1.f:-1.f)*105};
}
Matrix4x4 lampTransform(Vector3 at, Vector3 up) {
    up=up.normalized();
    const auto right=up.cross({0,0,1}).normalized();
    const auto back=right.cross(up).normalized();
    Matrix4x4 m;
    const float values[16]={right.x,right.y,right.z,0,up.x,up.y,up.z,0,back.x,back.y,back.z,0,at.x,at.y,at.z,1};
    std::copy(values,values+16,m.m);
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

// A single deterministic shoreline shared by floor, water and critters.
// The simulation's land/water movement limits leave this narrow beach clear.
float habitatShore(float z) {
    return 32.f*std::sin(z*.014f)+14.f*std::cos(z*.031f);
}
float habitatGround(float x,float z) {
    const float d=x-habitatShore(z);
    if(d<0) return 18.f-60.f*std::clamp(-d/115.f,0.f,1.f);
    return 18.f+std::clamp(d/55.f,0.f,1.f)*(5.f+3.f*std::sin(x*.029f)*std::cos(z*.033f));
}
MeshData3D habitatTerrain(bool water) {
    MeshData3D m;
    constexpr int nx=48,nz=32;
    const auto vertex=[&](Vector3 p,Vector3 n,Color c) {
        Vertex3D v;v.position=p;v.normal=n;v.localPos=p;
        v.r=c.r/255.f;v.g=c.g/255.f;v.b=c.b/255.f;
        m.vertices.push_back(v);
        return static_cast<std::uint32_t>(m.vertices.size()-1);
    };
    for(int j=0;j<=nz;++j) for(int i=0;i<=nx;++i) {
        const float z=-250.f+500.f*j/nz;
        const float shore=habitatShore(z);
        // Keep the shoreline exactly on a grid column in the ground mesh.
        const float x=water?-500.f+(shore+500.f)*i/nx:
            i<=nx/2?-500.f+(shore+500.f)*i/(nx/2):shore+(500.f-shore)*(i-nx/2)/(nx/2);
        const float d=x-shore;
        const float y=water?18.f:habitatGround(x,z);
        const float grain=.5f+.5f*std::sin(x*.071f+std::cos(z*.09f))*std::cos(z*.081f);
        const auto channel=[](float v){return static_cast<std::uint8_t>(std::clamp(v,0.f,255.f));};
        Color c{255,255,255};
        if(!water) {
            if(d<0) {
                const float shallow=std::clamp(1+d/120.f,0.f,1.f);
                c={channel(42+95*shallow+10*grain),channel(71+48*shallow+12*grain),channel(73+16*shallow)};
            } else {
                const float grass=std::clamp((d-12)/54.f,0.f,1.f);
                c={channel(146-60*grass+24*grain),channel(120+4*grass+36*grain),channel(72-15*grass+15*grain)};
            }
        }
        const Vector3 n=water?Vector3{0,1,0}:Vector3{habitatGround(x-1,z)-habitatGround(x+1,z),2,habitatGround(x,z-1)-habitatGround(x,z+1)}.normalized();
        vertex({x,y,z},n,c);
    }
    for(int j=0;j<nz;++j)for(int i=0;i<nx;++i) {
        const std::uint32_t a=j*(nx+1)+i,b=a+1,c=a+nx+1,d=c+1;
        m.indices.insert(m.indices.end(),{a,c,b,b,c,d});
    }
    if(!water) {
        const auto side=[&](std::uint32_t a,std::uint32_t b,Vector3 normal) {
            const auto p=m.vertices[a].position,q=m.vertices[b].position;
            const auto i=vertex(p,normal,{94,86,67}),j=vertex(q,normal,{94,86,67}),
                k=vertex({p.x,-70,p.z},normal,{53,48,42}),l=vertex({q.x,-70,q.z},normal,{53,48,42});
            m.indices.insert(m.indices.end(),{i,j,k,j,l,k,i,k,j,j,k,l});
        };
        for(int i=0;i<nx;++i) {side(i,i+1,{0,0,-1});side(nz*(nx+1)+i,nz*(nx+1)+i+1,{0,0,1});}
        for(int j=0;j<nz;++j) {side(j*(nx+1),(j+1)*(nx+1),{-1,0,0});side(j*(nx+1)+nx,(j+1)*(nx+1)+nx,{1,0,0});}
    }
    return m;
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
    const auto ripple = thengine::Shader::loadFromFile(renderer, "assets/shaders/habitat_water.frag", 0, 2);
    if (ripple) m_habitatWaterPipeline=m_meshes->createPipeline(plain,ripple,options);
    m_habitatGround=upload(renderer,habitatTerrain(false));
    m_habitatWater=upload(renderer,habitatTerrain(true));
    m_cube = upload(renderer, Primitives3D::createCube(1.0f));
    m_lamp = upload(renderer, Primitives3D::createCylinder(0.5f,1.0f,20,true));
    auto beamMesh=Primitives3D::createCone(1.0f,1.0f,24,false);
    for(auto& v:beamMesh.vertices) v.a=v.position.y>0?1.0f:0.0f;
    m_beamMesh=upload(renderer,std::move(beamMesh));
    options.blendMode=thengine::BlendMode::Additive;
    m_beam=m_meshes->createPipeline(plain,frag,options);
    const auto flareVert = thengine::Shader::loadFromFile(renderer, "assets/shaders/3d/lensflare.vert", 0, 0);
    const auto flareFrag = thengine::Shader::loadFromFile(renderer, "assets/shaders/habitat_flare.frag", 0, 2);
    if (flareVert && flareFrag) {
        PipelineOptions3D flare;
        flare.hasVertexInput = false; flare.depthTest = false; flare.depthWrite = false;
        flare.cullMode = CullMode3D::None; flare.blendMode = thengine::BlendMode::SoftAdditive;
        m_flare = m_meshes->createPipeline(flareVert, flareFrag, flare);
    }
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
    const Vector3 target{o.x, o.elevation, o.z};
    const Vector3 back{std::sin(o.yaw) * std::cos(o.pitch), std::sin(o.pitch), std::cos(o.yaw) * std::cos(o.pitch)};
    m_camera.setPerspective(kOrbitFov, aspect, 4.0f, 12000.0f);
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

void View3D::draw(const Ecosystem& world, float ahead, float time, std::uint32_t selected, const FavoritePair& favorites, bool showMarkers) {
    if (!m_ground) return;
    StarLight3D sun;
    sun.position = {m_camera.position.x + 1500.0f, 4000.0f, m_camera.position.z + 900.0f};
    sun.ambientColor = {120, 140, 190, 255};
    sun.ambientIntensity = 0.55f;
    m_meshes->setStarLight(sun);
    if (!m_meshes->begin(m_camera, true, true)) return;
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
        if (showMarkers && (c.id == selected || favorite >= 0)) { // a glowing bead overhead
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

Vector3 View3D::habitatPosition(const TerrariumHabitat::Agent& a) {
    return {a.critter.pos.x, a.wet ? -12.f : habitatGround(a.critter.pos.x,a.critter.pos.y), a.critter.pos.y};
}
void View3D::drawHabitat(const TerrariumHabitat& habitat, float aspect,float time) {
    StarLight3D sun;
    sun.position = {300,1400,600}; sun.ambientIntensity = .50f; sun.intensity=.50f;
    sun.ambientColor = {160,180,210};
    m_meshes->setStarLight(sun);
    if (!m_meshes->begin(m_camera,true,true)) return;
    for(std::size_t i=0;i<habitat.lights();++i) {
        const Vector3 at=lampPosition(i);
        const auto c=habitat.light(i);
        const Color col{static_cast<std::uint8_t>(255*c.r),static_cast<std::uint8_t>(255*c.g),static_cast<std::uint8_t>(255*c.b)};
        m_meshes->addLight(makeConeLight(at,lampTarget(i)-at,col,4.0f,680.f,.22f,.55f));
    }
    const auto solid = [&](Vector3 p,Vector3 scale,Color color,float glow=0.f,bool transparent=false) {
        if(!m_cube) return;
        Material3D mat; mat.baseColor=color; mat.emissive=glow;
        m_meshes->drawMesh(*m_cube,Matrix4x4::createTranslation(p.x,p.y,p.z)*Matrix4x4::createScale(scale.x,scale.y,scale.z),
            mat,transparent?m_water:nullptr);
    };
    solid({0,-100,0},{1000,60,520},{42,52,60});
    if(m_habitatGround) m_meshes->drawMesh(*m_habitatGround,Matrix4x4::identity());
    else {solid({250,-25,0},{500,90,500},{113,125,70});solid({-250,-55,0},{500,30,500},{95,104,79});}
    // A rocky shoreline and scattered low-poly plants.
    std::array<MeshInstance3D,192> scenery{};
    std::size_t sceneryCount=0;
    const auto decoration=[&](Vector3 p,Vector3 scale,Color color) {
        if(sceneryCount==scenery.size())return;
        auto& item=scenery[sceneryCount++];
        item.model=Matrix4x4::createTranslation(p.x,p.y,p.z)*Matrix4x4::createScale(scale.x,scale.y,scale.z);
        item.color=color;
    };
    // Rocks gather along the banks and at the corners, not in a uniform grid.
    for(int i=0;i<22;++i) {
        const float z=-224+std::fmod(i*83.f,448.f);
        const float x=(i%3==0)?habitatShore(z)-24.f: (i%2?465.f:habitatShore(z)+42.f);
        const float y=habitatGround(x,z);
        const float r=10.f+std::fmod(i*7.f,22.f);
        decoration({x,y+r*.25f,z},{r,r*.68f,r*.85f},{103,114,106});
        decoration({x+r*.7f,y+r*.1f,z-12},{r*.65f,r*.44f,r*.7f},{76,87,83});
        if(i%3==0)continue;
        for(int leaf=0;leaf<5;++leaf) {
            const float a=leaf*2.39996f+i;
            const float tall=25.f+std::fmod(i*7.f+leaf*11.f,29.f);
            decoration({x+std::cos(a)*10,y+tall*.55f,z+std::sin(a)*10},
                {5.f+leaf%2*4.f,tall,6.f},{static_cast<std::uint8_t>(55+leaf*9),static_cast<std::uint8_t>(113+leaf*9),65});
        }
    }
    for(int i=0;i<18;++i) {
        const float x=110+std::fmod(i*113.f,325.f),z=-215+std::fmod(i*79.f,430.f);
        const float y=habitatGround(x,z);
        decoration({x,y+3,z},{12.f+i%4*3,5,9},{114,119,99});
        if(i%3==0)decoration({x+9,y+8,z+4},{13,13,12},{69,126,56});
    }
    m_meshes->drawMeshInstanced(*m_plant,scenery.data(),static_cast<std::uint32_t>(sceneryCount),{},m_instanced);
    for(std::size_t i=0;i<habitat.size();++i) {
        const auto& a=habitat.at(i); if(!a.active) continue;
        const auto& c=a.critter;
        critter(c,gaitIn(c.body,a.wet),c.stride,place(habitatPosition(a),c.heading,c.radius()*2.2f));
    }
    // Corner posts and glass tank rim; transparent side panels are rendered last.
    for(float x:{-505.f,505.f}) for(float z:{-260.f,260.f})
        solid({x,0,z},{12,180,12},{104,143,156});
    for(float z:{-260.f,260.f}) solid({0,90,z},{1020,10,10},{104,143,156});
    for(float x:{-505.f,505.f}) solid({x,90,0},{10,10,520},{104,143,156});
    for(std::size_t i=0;i<habitat.lights();++i) {
        const Vector3 at=lampPosition(i);
        const auto c=habitat.light(i);
        const Color col{static_cast<std::uint8_t>(255*c.r),static_cast<std::uint8_t>(255*c.g),static_cast<std::uint8_t>(255*c.b)};
        const Vector3 target=lampTarget(i), delta=target-at, up=(-delta).normalized();
        // Dark cylindrical housing, a small luminous lens, and a tapered
        // translucent beam. Actual cone light illuminates the surfaces below.
        solid({at.x,125,at.z},{9,72,9},{44,56,64});
        if(m_lamp) {
            Material3D housing; housing.baseColor={38,46,54}; housing.specular=.35f;
            m_meshes->drawMesh(*m_lamp,lampTransform(at+up*10,up)*Matrix4x4::createScale(29,23,29),housing);
            Material3D lens; lens.baseColor=col; lens.emissive=.14f;
            m_meshes->drawMesh(*m_lamp,lampTransform(at,up)*Matrix4x4::createScale(21,4,21),lens);
        } else solid(at,{12,6,12},col,.14f);
        if(m_beam&&m_beamMesh) {
            const float length=delta.length(), radius=length*std::tan(.46f);
            Material3D mist; mist.baseColor={col.r,col.g,col.b,32}; mist.emissive=.08f;
            m_meshes->drawMesh(*m_beamMesh,lampTransform(at+delta*.5f,up)*Matrix4x4::createScale(radius,length,radius),mist,m_beam);
        }
        if(m_flare&&habitat.flares()) {
            float x=0,y=0,z=0;
            if(m_camera.projectWorldToNdc(at,x,y,z)&&std::abs(x)<1.05f&&std::abs(y)<1.05f) {
                const float data[8]={(x+1)*.5f,(1-y)*.5f,aspect,.85f,c.r,c.g,c.b,0};
                m_meshes->drawFullscreen(m_flare,nullptr,0,1,data,sizeof(data),1);
            }
        }
    }
    Material3D water; water.baseColor={42,145,204,120}; water.specular=.7f;water.shininess=90;water.time=time;
    if(m_habitatWater) m_meshes->drawMesh(*m_habitatWater,Matrix4x4::identity(),water,
        m_habitatWaterPipeline?m_habitatWaterPipeline:m_water,nullptr,0,2,nullptr,0,1,true);
    else m_meshes->drawMesh(*m_floor,Matrix4x4::createTranslation(-500,18,-250)*Matrix4x4::createScale(500,1,500),water,m_water,nullptr,0,2,nullptr,0,1,true);
    for(float z:{-260.f,260.f}) solid({0,0,z},{1010,175,3},{105,180,210,25},0,true);
    for(float x:{-505.f,505.f}) solid({x,0,0},{3,175,520},{105,180,210,25},0,true);
    m_meshes->end();
    m_meshes->clearLights();
}

void View3D::drawLineUp(const std::vector<Critter>& critters, float time) {
    StarLight3D sun;
    sun.position = {1500.0f, 4000.0f, 2500.0f};
    sun.ambientColor = {120, 140, 190, 255};
    sun.ambientIntensity = 0.55f;
    m_meshes->setStarLight(sun);
    if (!m_meshes->begin(m_camera, true, true)) return;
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
