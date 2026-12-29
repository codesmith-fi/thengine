#include "thengine/animation/SkinnedModel.h"
#include "thengine/vfs/PakWriter.h"
#include <cmath>
#include <cstring>
#include "thengine/nlohmann/json.hpp"
#include <filesystem>
#include <stdexcept>

using namespace thengine;
using namespace thengine::animation;
using namespace thengine::vfs;

#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while (false)
constexpr auto path = "assets/models/fish.gltf";
constexpr auto binary = "assets/models/fish.bin";

void verify(const SkinnedModel& fish) {
    CHECK(fish.vertices.size()==132 && fish.joints.size()==3);
    CHECK(std::abs(fish.color[1]-0.82f)<1e-5f);
    CHECK(fish.parts.size()==1 && fish.parts[0].texture==-1 && fish.textures.empty());
    CHECK(fish.parts[0].vertexCount==132 && fish.parts[0].indexCount==fish.indices.size());
    for (const auto& v : fish.vertices) CHECK(v.localPos.y==0 && v.localPos.z==0);
    RigidPlayer rest(fish.clips.at("@rest")), a(fish.clips.at("Cruise")), b(fish.clips.at("Sprint"));
    BonePalette bones{};
    fish.palette(rest.resolve(),bones);
    for (size_t j=0; j<3; ++j)
        for (int k=0; k<16; ++k)
            CHECK(std::abs(bones[j].m[k]-Matrix4x4::identity().m[k])<1e-5f);
    a.advance(0.5);
    fish.palette(a.resolve(),bones);
    const auto point = bones[1].transformPoint({-1.25f,0,0});
    CHECK(std::abs(point.x+0.25f+std::cos(0.4f))<1e-5f);
    CHECK(b.time()==0);
    b.advance(0.2);
    fish.palette(b.resolve(),bones);
    CHECK(std::abs(bones[1].m[0]-std::cos(0.72f))<1e-5f);
    CHECK(a.time()==0.5);
}

std::vector<uint8_t> asGlb(const std::vector<uint8_t>& json, const std::vector<uint8_t>& data) {
    auto doc = nlohmann::json::parse(json);
    doc["buffers"][0].erase("uri");
    auto text = doc.dump();
    while (text.size()%4) text.push_back(' ');
    std::vector<uint8_t> bytes;
    auto word = [&](uint32_t value) {
        for (int shift=0; shift<32; shift+=8) bytes.push_back(uint8_t(value >> shift));
    };
    word(0x46546c67);
    word(2);
    word(uint32_t(28 + text.size() + data.size()));
    word(uint32_t(text.size()));
    word(0x4e4f534a);
    bytes.insert(bytes.end(),text.begin(),text.end());
    word(uint32_t(data.size()));
    word(0x004e4942);
    bytes.insert(bytes.end(),data.begin(),data.end());
    return bytes;
}

struct Glb {
    nlohmann::json doc;
    std::vector<uint8_t> bin;
    explicit Glb(const std::vector<uint8_t>& bytes) {
        auto word = [&](size_t at) { uint32_t w; std::memcpy(&w,&bytes.at(at),4); return size_t(w); };
        const size_t json = word(12);
        doc = nlohmann::json::parse(bytes.begin()+20,bytes.begin()+20+json);
        bin.assign(bytes.begin()+28+json,bytes.end());
    }
};

// Several skinned meshes, an embedded texture and meshes hanging from bones.
void verifyRobot(const VirtualFileSystem& loose) {
    const auto part = [](const SkinnedModel& m, const std::string& name) -> const ModelPart& {
        for (const auto& p : m.parts) if (p.name==name) return p;
        throw std::runtime_error("no part "+name);
    };
    // Where a vertex lands in the given clip.
    const auto posed = [](const SkinnedModel& m, const std::string& clip, uint32_t vertex) {
        RigidPlayer player(m.clips.at(clip));
        player.advance(0.25);
        BonePalette bones{};
        m.palette(player.resolve(),bones);
        const auto& v = m.vertices.at(vertex);
        return bones.at(uint32_t(v.localPos.x) & 63).transformPoint(v.position);
    };
    const auto close = [](Vector3 a, Vector3 b) { return (a-b).length()<1e-4f; };

    const auto robot = loadSkinnedModel("assets/models/robot.glb",loose);
    CHECK(robot.parts.size()==8 && robot.joints.size()==8);
    CHECK(robot.textures.size()==1 && robot.textures[0].linearFilter && robot.textures[0].repeat);
    CHECK(robot.textures[0].image.size()>8 && robot.textures[0].image[1]=='P' && robot.textures[0].image[2]=='N');
    uint32_t vertices = 0, indices = 0;
    for (const auto& p : robot.parts) {
        CHECK(p.firstVertex==vertices && p.firstIndex==indices);
        for (uint32_t i=0; i<p.indexCount; ++i) {
            const auto v = robot.indices.at(p.firstIndex+i);
            CHECK(v>=p.firstVertex && v<p.firstVertex+p.vertexCount);
        }
        vertices += p.vertexCount;
        indices += p.indexCount;
        CHECK((p.texture==0) == (p.name!="Robot_Sword"));
    }
    CHECK(vertices==robot.vertices.size() && indices==robot.indices.size());
    CHECK(part(robot,"Robot_Sword").material=="gold" && std::abs(part(robot,"Robot_Sword").color[1]-0.78f)<1e-5f);
    bool textured = false;
    for (uint32_t i=0; i<24; ++i) textured |= robot.vertices[part(robot,"Robot_Head").firstVertex+i].localPos.y>0.25f;
    CHECK(textured);

    // The first corner of the hat: scaled, moved up and put under the head bone.
    const auto hat = part(robot,"Robot_Hat").firstVertex;
    const Vector3 corner(0.231f,1.55f+0.52f,0.231f);
    CHECK(close(posed(robot,"@rest",hat),corner));
    CHECK(!close(posed(robot,"Walk",hat),corner));

    std::vector<uint8_t> bytes;
    CHECK(loose.readBytes("assets/models/robot.glb",bytes));
    const auto load = [&](const Glb& glb, const std::vector<uint8_t>* image = nullptr) {
        PakWriter writer;
        std::string err;
        const auto text = glb.doc.dump();
        CHECK(writer.addMemory("models/r.glb",asGlb({text.begin(),text.end()},glb.bin),CompressionPolicy::None,false,&err));
        if (image) CHECK(writer.addMemory("models/skin.png",*image,CompressionPolicy::None,false,&err));
        CHECK(writer.writeToFile("robot-test.pak",{},nullptr,&err));
        VirtualFileSystem pak;
        pak.setMode(MountMode::PakOnly);
        CHECK(pak.mountPak("robot-test.pak").ok);
        struct Cleanup {
            VirtualFileSystem& pak;
            ~Cleanup() { pak.unmountAll(); std::filesystem::remove("robot-test.pak"); }
        } cleanup{pak};
        return loadSkinnedModel("models/r.glb",pak);
    };

    // The image as its own file beside the model, with a nearest, clamped sampler.
    Glb external(bytes);
    external.doc["images"][0] = {{"uri","skin.png"}};
    external.doc["samplers"][0] = {{"magFilter",9728},{"wrapS",33071}};
    auto model = load(external,&robot.textures[0].image);
    CHECK(model.textures.size()==1 && model.textures[0].image==robot.textures[0].image);
    CHECK(!model.textures[0].linearFilter && !model.textures[0].repeat);

    // Without that file, or with an unsafe path, the model still loads.
    CHECK(load(external).textures.empty() && load(external).parts[0].texture==-1);
    external.doc["images"][0]["uri"] = "../skin.png";
    model = load(external,&robot.textures[0].image);
    CHECK(model.textures.empty() && model.vertices.size()==robot.vertices.size());
    for (const auto& v : model.vertices) CHECK(v.localPos.y==0);

    // An animated node between the bone and the mesh gets a joint of its own.
    Glb moving(bytes);
    size_t hatNode = 0;
    while (moving.doc["nodes"][hatNode].value("name","")!="Robot_Hat") ++hatNode;
    for (auto& channel : moving.doc["animations"][0]["channels"])
        if (channel["target"]["node"]==3) channel["target"]["node"] = hatNode; // From the head bone.
    model = load(moving);
    CHECK(model.joints.size()==9);
    CHECK(close(posed(model,"@rest",part(model,"Robot_Hat").firstVertex),corner));
    CHECK(!close(posed(model,"Walk",part(model,"Robot_Hat").firstVertex),corner));

    // A static model without a skin or animations.
    Glb still(bytes);
    still.doc.erase("skins");
    still.doc.erase("animations");
    for (auto& node : still.doc["nodes"]) if (node.contains("skin")) { node.erase("skin"); node.erase("mesh"); }
    model = load(still);
    CHECK(model.parts.size()==2 && model.textures.size()==1);
    CHECK(close(posed(model,"@rest",part(model,"Robot_Hat").firstVertex),corner));

    // Clips from another file, matched by bone name: the order of nodes may differ.
    Glb character(bytes);
    character.doc.erase("animations");
    model = load(character);
    CHECK(model.clips.size()==1 && model.node("handslot.r")>=0 && model.node("tail")==-1 && model.node("")==-1);
    CHECK(model.skeleton.size()==model.nodes.size());
    loadClips(model,"assets/models/robot.glb",loose);
    CHECK(model.clips.size()==3);
    for (const char* clip : {"Walk","Wave"})
        for (uint32_t v=0; v<model.vertices.size(); v+=7) CHECK(close(posed(model,clip,v),posed(robot,clip,v)));
    const auto kept = model.clips.at("Walk");
    loadClips(model,"assets/models/robot.glb",loose);
    CHECK(model.clips.size()==3 && model.clips.at("Walk")==kept);
    bool refused = false;
    try { loadClips(model,path,loose); } // Has a "body", which the robot lacks.
    catch (const std::runtime_error&) { refused = true; }
    CHECK(refused && model.clips.size()==3);

    // Morph targets are ignored, the base shape stays.
    Glb morph(bytes);
    morph.doc["meshes"][0]["primitives"][0]["targets"] = {{{"POSITION",0}}};
    CHECK(load(morph).vertices.size()==robot.vertices.size());

    // A mirrored mesh keeps its triangles facing outwards.
    Glb mirror(bytes);
    mirror.doc["nodes"][hatNode]["scale"] = {-1.1,1.0,1.1};
    model = load(mirror);
    const auto& m = part(model,"Robot_Hat");
    const auto at = [&](uint32_t i) { return model.vertices[model.indices[m.firstIndex+i]]; };
    const auto face = (at(1).position-at(0).position).cross(at(2).position-at(0).position);
    CHECK(face.dot(at(0).normal)>0);
}

int main(int argc, char** argv) {
    if (argc==3) {
        VirtualFileSystem release;
        release.setMode(MountMode::PakOnly);
        CHECK(release.mountPak(argv[2]).ok);
        verify(loadSkinnedModel(path,release));
        const auto robot = loadSkinnedModel("assets/models/robot.glb",release);
        CHECK(robot.parts.size()==8 && robot.textures.size()==1 && robot.textures[0].image.size()>8);
        // Three files: the model, its buffer and its texture.
        const auto floor = loadSkinnedModel("assets/models/floor.gltf",release);
        CHECK(floor.parts.size()==1 && floor.parts[0].texture==0 && floor.textures[0].image.size()>8);
        for (const char* shader : {"skinned.vert","skinned_textured.vert","mesh3d_textured.frag"})
            for (const char* format : {".spv",".dxil"})
                CHECK(release.exists(std::string("assets/shaders/3d/")+shader+format));
        return 0;
    }
    CHECK(argc==2);
    VirtualFileSystem loose;
    loose.setMode(MountMode::LooseOnly);
    CHECK(loose.mountDirectory("assets",argv[1]).ok);
    verify(loadSkinnedModel(path,loose));
    verifyRobot(loose);
    std::vector<uint8_t> json, data;
    CHECK(loose.readBytes(path,json) && loose.readBytes(binary,data));
    for (bool bad : {false,true}) {
        PakWriter writer;
        std::string err;
        if (bad) data[132*2*3*sizeof(float)] = 3; // First JOINTS_0 index.
        CHECK(writer.addMemory(path,json,CompressionPolicy::None,false,&err));
        CHECK(writer.addMemory(binary,data,CompressionPolicy::None,false,&err));
        CHECK(writer.addMemory("fish.glb",asGlb(json,data),CompressionPolicy::None,false,&err));
        const auto file = bad ? "invalid-skin.pak" : "skin.pak";
        CHECK(writer.writeToFile(file,{},nullptr,&err));
        VirtualFileSystem pak;
        pak.setMode(MountMode::PakOnly);
        CHECK(pak.mountPak(file).ok);
        if (!bad) {
            verify(loadSkinnedModel(path,pak));
            verify(loadSkinnedModel("fish.glb",pak));
        }
        else {
            bool rejected = false;
            try { loadSkinnedModel(path,pak); }
            catch (const std::runtime_error& e) {
                rejected = std::string(e.what()).find("invalid joint index")!=std::string::npos;
            }
            CHECK(rejected);
        }
        pak.unmountAll();
        std::filesystem::remove(file);
    }
}
