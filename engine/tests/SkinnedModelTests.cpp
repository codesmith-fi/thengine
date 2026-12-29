#include "thengine/animation/SkinnedModel.h"
#include "thengine/vfs/PakWriter.h"
#include <cmath>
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

int main(int argc, char** argv) {
    if (argc==3) {
        VirtualFileSystem release;
        release.setMode(MountMode::PakOnly);
        CHECK(release.mountPak(argv[2]).ok);
        verify(loadSkinnedModel(path,release));
        CHECK(release.exists("assets/shaders/3d/skinned.vert.spv"));
        return 0;
    }
    CHECK(argc==2);
    VirtualFileSystem loose;
    loose.setMode(MountMode::LooseOnly);
    CHECK(loose.mountDirectory("assets",argv[1]).ok);
    verify(loadSkinnedModel(path,loose));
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
