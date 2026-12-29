#include "thengine/animation/SkinnedModel.h"
#include "thengine/nlohmann/json.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace thengine::animation {
namespace {
using Json = nlohmann::json;
using Bytes = std::vector<uint8_t>;
void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
uint32_t integer(const uint8_t* p) {
    return p[0] | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
Bytes read(const vfs::VirtualFileSystem& fs, const std::string& path) {
    Bytes bytes;
    std::string error;
    if (!fs.readBytes(path, bytes, &error)) throw std::runtime_error(path + ": " + error);
    return bytes;
}

struct Accessor {
    const uint8_t* data;
    size_t count, stride, width;
    bool floating;
    float get(size_t row, size_t col = 0) const {
        const auto* p = data + stride*row + width*col;
        if (!floating) return width == 1 ? p[0] : p[0] + 256*p[1];
        float f = std::bit_cast<float>(integer(p));
        require(std::isfinite(f), "nonfinite attribute");
        return f;
    }
    Vector3 vec(size_t i) const { return {get(i),get(i,1),get(i,2)}; }
};

struct Source {
    Json doc;
    Bytes bin;

    Accessor access(size_t id, const char* type, size_t components, bool floating = true) const {
        const auto& a = doc.at("accessors").at(id);
        const auto& v = doc.at("bufferViews").at(a.at("bufferView").get<size_t>());
        int format = a.at("componentType");
        require(a.at("type") == type && !a.contains("sparse") && !a.value("normalized",false)
                && v.at("buffer") == 0, "unsupported accessor");
        require(floating ? format == 5126 : format == 5121 || format == 5123 ||
                (format == 5125 && components == 1), "unsupported component type");
        size_t width = format == 5121 ? 1 : format == 5123 ? 2 : 4;
        size_t start = v.value("byteOffset",size_t{}), length = v.at("byteLength");
        size_t offset = a.value("byteOffset",size_t{}), count = a.at("count");
        size_t row = width*components, stride = v.value("byteStride",row);
        require(start <= bin.size() && length <= bin.size()-start && offset <= length
                && row <= length-offset && stride >= row && count > 0
                && count-1 <= (length-offset-row)/stride, "accessor outside buffer");
        return {bin.data()+start+offset,count,stride,width,floating};
    }

    void open(const std::string& path, const vfs::VirtualFileSystem& fs) {
        auto bytes = read(fs,path);
        if (bytes.size() >= 12 && integer(bytes.data()) == 0x46546c67) {
            require(integer(bytes.data()+4)==2 && integer(bytes.data()+8)==bytes.size(), "invalid GLB header");
            size_t pos = 12;
            for (uint32_t type : {0x4e4f534au,0x004e4942u}) {
                require(bytes.size()-pos >= 8 && integer(bytes.data()+pos+4)==type, "missing GLB chunk");
                size_t len = integer(bytes.data()+pos);
                pos += 8;
                require(len <= bytes.size()-pos, "truncated GLB");
                if (type == 0x4e4f534au) doc = Json::parse(bytes.data()+pos,bytes.data()+pos+len);
                else bin.assign(bytes.begin()+pos,bytes.begin()+pos+len);
                pos += len;
            }
        } else doc = Json::parse(bytes);
        require(doc.at("asset").at("version") == "2.0" && doc.at("buffers").size()==1
                && !doc.contains("extensionsRequired"), "expected core glTF 2.0 with one buffer");
        const auto& buffer = doc.at("buffers").at(0);
        if (bin.empty()) {
            auto uri = buffer.at("uri").get<std::string>();
            require(!uri.empty() && uri.front()!='/' && uri.find("..")==std::string::npos
                    && uri.find_first_of(":\\%")==std::string::npos && uri.find('\0')==std::string::npos,
                    "expected relative buffer URI");
            bin = read(fs,path.substr(0,path.find_last_of('/')+1)+uri);
        }
        size_t length = buffer.at("byteLength");
        require(length <= bin.size(), "short glTF buffer");
        bin.resize(length);
    }

    void geometry(SkinnedModel& m) const {
        const auto& meshes = doc.at("meshes");
        require(meshes.size()==1 && meshes.at(0).at("primitives").size()==1, "expected one primitive");
        const auto& p = meshes.at(0).at("primitives").at(0);
        const auto& a = p.at("attributes");
        require(p.value("mode",4)==4 && !a.contains("JOINTS_1") && !p.contains("targets"), "expected skinned triangles");
        auto pos = access(a.at("POSITION"),"VEC3",3);
        auto norm = access(a.at("NORMAL"),"VEC3",3);
        auto joints = access(a.at("JOINTS_0"),"VEC4",4,false);
        auto weights = access(a.at("WEIGHTS_0"),"VEC4",4);
        require(pos.count==norm.count && pos.count==joints.count && pos.count==weights.count,"attribute count mismatch");
        if (p.contains("material")) {
            const auto& mat = doc.at("materials").at(p.at("material").get<size_t>());
            if (mat.contains("pbrMetallicRoughness"))
                m.color = mat.at("pbrMetallicRoughness").value("baseColorFactor",m.color);
        }
        m.vertices.reserve(pos.count);
        for (size_t i=0; i<pos.count; ++i) {
            uint32_t packed = 0;
            float w[4], sum = 0;
            for (int k=0; k<4; ++k) {
                auto j = uint32_t(joints.get(i,k));
                require(j < m.joints.size(),"invalid joint index");
                packed |= j << (6*k);
                w[k] = weights.get(i,k);
                require(w[k]>=0,"negative weight");
                sum += w[k];
            }
            require(sum>0 && std::isfinite(sum),"invalid weights");
            m.vertices.push_back({pos.vec(i),norm.vec(i),{float(packed),0,0},
                                  w[0]/sum,w[1]/sum,w[2]/sum,w[3]/sum});
        }
        auto idx = access(p.at("indices"),"SCALAR",1,false);
        require(idx.count%3==0,"incomplete triangle");
        for (size_t i=0; i<idx.count; ++i) {
            uint32_t j = idx.width==4 ? integer(idx.data+i*idx.stride) : uint32_t(idx.get(i));
            require(j<pos.count,"invalid vertex index");
            m.indices.push_back(j);
        }
    }

    void skeleton(SkinnedModel& m) const {
        const auto& nodes = doc.at("nodes");
        require(nodes.is_array() && nodes.size()<=4096 && doc.at("skins").size()==1,"invalid node or skin count");
        std::vector<int> parent(nodes.size(),-1);
        std::vector<size_t> order, remap(nodes.size());
        int instances = 0;
        for (size_t i=0; i<nodes.size(); ++i) {
            const auto& n = nodes.at(i);
            require(!n.contains("matrix"),"expected TRS nodes");
            if (n.contains("mesh")) {
                require(n.at("mesh")==0 && n.at("skin")==0,"expected skin 0");
                ++instances;
            }
            if (n.contains("children")) for (size_t child : n.at("children")) {
                require(parent.at(child)==-1,"multiple parents");
                parent[child] = int(i);
            }
        }
        require(instances==1,"expected one skinned mesh node");
        for (size_t i=0; i<nodes.size(); ++i) if (parent[i]<0) order.push_back(i);
        for (size_t i=0; i<order.size(); ++i) {
            const auto& n = nodes.at(order[i]);
            if (n.contains("children")) for (size_t child : n.at("children")) order.push_back(child);
        }
        require(order.size()==nodes.size(),"cyclic hierarchy");
        std::vector<Part> parts(order.size());
        for (size_t i=0; i<order.size(); ++i) {
            const auto& n = nodes.at(order[i]);
            remap[order[i]] = i;
            int p = parent[order[i]];
            if (p>=0) parts[i].parent = int(remap[p]);
            auto vec = [&](const char* key) {
                auto v = n.at(key).get<std::array<float,3>>();
                return Vector3{v[0],v[1],v[2]};
            };
            auto& rest = parts[i].rest;
            if (n.contains("translation")) rest.position = vec("translation");
            if (n.contains("scale")) rest.scale = vec("scale");
            if (n.contains("rotation")) {
                auto q = n.at("rotation").get<std::array<float,4>>();
                rest.rotation = {q[3],q[0],q[1],q[2]};
            }
        }
        const auto& skin = doc.at("skins").at(0);
        const auto& joints = skin.at("joints");
        require(!joints.empty() && joints.size()<=MaxBones,"invalid joint count");
        for (size_t j : joints) m.joints.push_back(remap.at(j));
        m.inverseBind.assign(joints.size(),Matrix4x4::identity());
        if (skin.contains("inverseBindMatrices")) {
            auto ib = access(skin.at("inverseBindMatrices"),"MAT4",16);
            require(ib.count==joints.size(),"invalid bind count");
            for (size_t i=0; i<ib.count; ++i)
                for (int k=0; k<16; ++k) m.inverseBind[i].m[k] = ib.get(i,k);
        }
        m.clips.emplace("@rest",std::make_shared<RigidClip>(1,parts));
        if (!doc.contains("animations")) return;
        for (const auto& anim : doc.at("animations")) {
            auto tracks = parts;
            double end = 0;
            for (const auto& ch : anim.at("channels")) {
                const auto& s = anim.at("samplers").at(ch.at("sampler").get<size_t>());
                require(s.value("interpolation","LINEAR")=="LINEAR","expected LINEAR sampler");
                const auto& target = ch.at("target");
                auto& part = tracks.at(remap.at(target.at("node").get<size_t>()));
                auto path = target.at("path").get<std::string>();
                bool rot = path=="rotation";
                require(rot || path=="translation" || path=="scale","unsupported track");
                auto t = access(s.at("input"),"SCALAR",1);
                auto v = access(s.at("output"),rot?"VEC4":"VEC3",rot?4:3);
                require(t.count==v.count,"key count mismatch");
                for (size_t i=0; i<t.count; ++i) {
                    double time = t.get(i);
                    end = std::max(end,time);
                    if (rot) part.rotations.push_back({time,{v.get(i,3),v.get(i),v.get(i,1),v.get(i,2)}});
                    else (path=="scale"?part.scales:part.positions).push_back({time,v.vec(i)});
                }
            }
            auto name = anim.value("name","clip"+std::to_string(m.clips.size()));
            require(m.clips.emplace(name,std::make_shared<RigidClip>(end>0?end:1,std::move(tracks))).second,
                    "duplicate clip name");
        }
    }
};
}

SkinnedModel loadSkinnedModel(const std::string& path, const vfs::VirtualFileSystem& fs) {
    try {
        Source src;
        src.open(path,fs);
        SkinnedModel model;
        src.skeleton(model);
        src.geometry(model);
        return model;
    } catch (const std::exception& e) {
        throw std::runtime_error(path + ": " + e.what());
    }
}

void SkinnedModel::palette(std::span<const Matrix4x4> pose, BonePalette& output) const {
    for (size_t i=0; i<joints.size(); ++i) {
        require(joints[i]<pose.size(),"missing joint pose");
        output.at(i) = pose[joints[i]] * inverseBind.at(i);
    }
}
}
