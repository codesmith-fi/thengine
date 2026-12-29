#include "thengine/animation/SkinnedModel.h"
#include "thengine/DebugLogger.h"
#include "thengine/nlohmann/json.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <optional>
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
    float scale; // Turns normalized integers into 0..1.
    float get(size_t row, size_t col = 0) const {
        const auto* p = data + stride*row + width*col;
        if (!floating) return scale * float(width == 1 ? p[0] : p[0] + 256*p[1]);
        float f = std::bit_cast<float>(integer(p));
        require(std::isfinite(f), "nonfinite attribute");
        return f;
    }
    Vector3 vec(size_t i) const { return {get(i),get(i,1),get(i,2)}; }
};

Matrix4x4 affineInverse(const Matrix4x4& a) {
    const float* m = a.m;
    const float c0 = m[5]*m[10]-m[9]*m[6], c1 = m[9]*m[2]-m[1]*m[10], c2 = m[1]*m[6]-m[5]*m[2];
    const float det = m[0]*c0 + m[4]*c1 + m[8]*c2;
    require(std::isfinite(det) && std::abs(det)>1e-12f,"singular bind matrix");
    auto r = Matrix4x4::identity();
    r.m[0] = c0/det;                       r.m[1] = c1/det;                       r.m[2] = c2/det;
    r.m[4] = (m[8]*m[6]-m[4]*m[10])/det;   r.m[5] = (m[0]*m[10]-m[8]*m[2])/det;   r.m[6] = (m[4]*m[2]-m[0]*m[6])/det;
    r.m[8] = (m[4]*m[9]-m[8]*m[5])/det;    r.m[9] = (m[8]*m[1]-m[0]*m[9])/det;    r.m[10] = (m[0]*m[5]-m[4]*m[1])/det;
    for (int i=0; i<3; ++i) r.m[12+i] = -(r.m[i]*m[12] + r.m[4+i]*m[13] + r.m[8+i]*m[14]);
    return r;
}

struct Source {
    Json doc;
    Bytes bin;
    std::string folder;             // With a trailing slash, or empty.
    std::vector<size_t> remap;      // glTF node -> part of the hierarchy.
    std::vector<Part> rest;
    std::vector<bool> animated;     // By part.
    std::map<size_t,int> textures;  // glTF texture -> SkinnedModel::textures, -1 = unusable.

    std::string relative(const std::string& uri) const {
        require(!uri.empty() && uri.front()!='/' && uri.find("..")==std::string::npos
                && uri.find_first_of(":\\%")==std::string::npos && uri.find('\0')==std::string::npos,
                "expected relative buffer URI");
        return folder + uri;
    }

    Accessor access(size_t id, const char* type, size_t components, bool floating = true,
                    bool normalized = false) const {
        const auto& a = doc.at("accessors").at(id);
        const auto& v = doc.at("bufferViews").at(a.at("bufferView").get<size_t>());
        int format = a.at("componentType");
        require(a.at("type") == type && !a.contains("sparse") && a.value("normalized",false)==normalized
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
        return {bin.data()+start+offset,count,stride,width,floating,
                !normalized ? 1.0f : width==1 ? 1/255.0f : 1/65535.0f};
    }
    // Floats, or integers that stand for 0..1.
    Accessor fraction(size_t id, const char* type, size_t components) const {
        int format = doc.at("accessors").at(id).at("componentType");
        require(format==5126 || format==5121 || format==5123,"unsupported component type");
        return access(id,type,components,format==5126,format!=5126);
    }

    void open(const std::string& path, const vfs::VirtualFileSystem& fs) {
        folder = path.substr(0,path.find_last_of('/')+1);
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
            bin = read(fs,relative(buffer.at("uri").get<std::string>()));
        }
        size_t length = buffer.at("byteLength");
        require(length <= bin.size(), "short glTF buffer");
        bin.resize(length);
    }

    // A texture that cannot be used is no reason to reject the model.
    int texture(size_t id, SkinnedModel& m, const vfs::VirtualFileSystem& fs) {
        if (auto known = textures.find(id); known != textures.end()) return known->second;
        int& result = textures[id] = -1;
        try {
            const auto& t = doc.at("textures").at(id);
            const auto& image = doc.at("images").at(t.at("source").get<size_t>());
            ModelTexture out;
            if (image.contains("uri")) {
                out.name = image.at("uri").get<std::string>();
                out.image = read(fs,relative(out.name));
            } else {
                const auto& v = doc.at("bufferViews").at(image.at("bufferView").get<size_t>());
                size_t start = v.value("byteOffset",size_t{}), length = v.at("byteLength");
                require(v.at("buffer")==0 && start<=bin.size() && length<=bin.size()-start,"image outside buffer");
                out.name = image.value("name",std::string{});
                out.image.assign(bin.begin()+start,bin.begin()+start+length);
            }
            if (t.contains("sampler")) {
                const auto& s = doc.at("samplers").at(t.at("sampler").get<size_t>());
                out.linearFilter = s.value("magFilter",9729) != 9728;
                out.repeat = s.value("wrapS",10497) != 33071;
            }
            m.textures.push_back(std::move(out));
            result = int(m.textures.size()-1);
        } catch (const std::exception& e) {
            LOG_WARN() << "glTF texture " << id << " skipped: " << e.what();
        }
        return result;
    }

    // Colour, texture and texture coordinates of one primitive.
    std::vector<std::array<float,2>> material(const Json& p, size_t vertices, ModelPart& part,
                                              SkinnedModel& m, const vfs::VirtualFileSystem& fs) {
        std::vector<std::array<float,2>> uv;
        if (!p.contains("material")) return uv;
        const auto& mat = doc.at("materials").at(p.at("material").get<size_t>());
        part.material = mat.value("name",std::string{});
        if (!mat.contains("pbrMetallicRoughness")) return uv;
        const auto& pbr = mat.at("pbrMetallicRoughness");
        part.color = pbr.value("baseColorFactor",part.color);
        if (!pbr.contains("baseColorTexture")) return uv;
        try {
            const auto& info = pbr.at("baseColorTexture");
            const auto set = "TEXCOORD_" + std::to_string(info.value("texCoord",0));
            auto coords = fraction(p.at("attributes").at(set),"VEC2",2);
            require(coords.count==vertices,"attribute count mismatch");
            uv.reserve(vertices);
            for (size_t i=0; i<vertices; ++i) uv.push_back({coords.get(i),coords.get(i,1)});
            part.texture = texture(info.at("index"),m,fs);
        } catch (const std::exception& e) {
            LOG_WARN() << "glTF texture of " << part.name << " skipped: " << e.what();
        }
        if (part.texture<0) uv.clear();
        return uv;
    }

    // An unskinned mesh follows the nearest bone above it. Returns that joint
    // and moves the mesh into the bone's bind space.
    size_t attach(size_t node, SkinnedModel& m, Matrix4x4& place) const {
        size_t at = remap[node];
        place = Matrix4x4::identity();
        for (;;) {
            auto found = std::find(m.joints.begin(),m.joints.end(),at);
            if (found != m.joints.end()) {
                const auto joint = size_t(found-m.joints.begin());
                place = affineInverse(m.inverseBind[joint]) * place;
                return joint;
            }
            if (animated[at] || rest[at].parent<0) break;
            RigidClip local(1,{Part{-1,{},rest[at].rest,{},{},{}}});
            Matrix4x4 own;
            local.resolve(std::span(&rest[at].rest,1),std::span(&own,1));
            place = own * place;
            at = size_t(rest[at].parent);
        }
        require(m.joints.size()<MaxBones,"too many joints with the attached meshes");
        m.joints.push_back(at);
        m.inverseBind.push_back(Matrix4x4::identity());
        return m.joints.size()-1;
    }

    void primitive(const Json& p, ModelPart part, std::optional<size_t> node, size_t skinJoints,
                   SkinnedModel& m, const vfs::VirtualFileSystem& fs) {
        const auto& a = p.at("attributes");
        require(p.value("mode",4)==4 && !a.contains("JOINTS_1"), "expected skinned triangles");
        if (p.contains("targets")) LOG_WARN() << "glTF: morph targets of " << part.name << " ignored";
        auto pos = access(a.at("POSITION"),"VEC3",3);
        auto norm = access(a.at("NORMAL"),"VEC3",3);
        require(pos.count==norm.count,"attribute count mismatch");
        const auto uv = material(p,pos.count,part,m,fs);
        part.firstVertex = uint32_t(m.vertices.size());
        part.vertexCount = uint32_t(pos.count);
        m.vertices.reserve(m.vertices.size()+pos.count);
        auto texcoord = [&](size_t i) { return uv.empty() ? std::array<float,2>{} : uv[i]; };
        bool mirrored = false;
        if (node) {
            Matrix4x4 place;
            const auto joint = uint32_t(attach(*node,m,place));
            const auto normals = Matrix4x4::computeNormalMatrix(place);
            const float* t = place.m;
            mirrored = t[0]*(t[5]*t[10]-t[9]*t[6]) + t[4]*(t[9]*t[2]-t[1]*t[10]) + t[8]*(t[1]*t[6]-t[5]*t[2]) < 0;
            for (size_t i=0; i<pos.count; ++i) {
                const auto [u,v] = texcoord(i);
                m.vertices.push_back({place.transformPoint(pos.vec(i)),
                                      normals.transformDirection(norm.vec(i)).normalized(),
                                      {float(joint),u,v},1,0,0,0});
            }
        } else {
            auto joints = access(a.at("JOINTS_0"),"VEC4",4,false);
            auto weights = fraction(a.at("WEIGHTS_0"),"VEC4",4);
            require(pos.count==joints.count && pos.count==weights.count,"attribute count mismatch");
            for (size_t i=0; i<pos.count; ++i) {
                uint32_t packed = 0;
                float w[4], sum = 0;
                for (int k=0; k<4; ++k) {
                    auto j = uint32_t(joints.get(i,k));
                    require(j < skinJoints,"invalid joint index");
                    packed |= j << (6*k);
                    w[k] = weights.get(i,k);
                    require(w[k]>=0,"negative weight");
                    sum += w[k];
                }
                require(sum>0 && std::isfinite(sum),"invalid weights");
                const auto [u,v] = texcoord(i);
                m.vertices.push_back({pos.vec(i),norm.vec(i),{float(packed),u,v},
                                      w[0]/sum,w[1]/sum,w[2]/sum,w[3]/sum});
            }
        }
        auto idx = access(p.at("indices"),"SCALAR",1,false);
        require(idx.count%3==0,"incomplete triangle");
        part.firstIndex = uint32_t(m.indices.size());
        part.indexCount = uint32_t(idx.count);
        for (size_t i=0; i<idx.count; ++i) {
            uint32_t j = idx.width==4 ? integer(idx.data+i*idx.stride) : uint32_t(idx.get(i));
            require(j<pos.count,"invalid vertex index");
            m.indices.push_back(part.firstVertex+j);
        }
        if (mirrored)
            for (size_t i=part.firstIndex; i<m.indices.size(); i+=3) std::swap(m.indices[i],m.indices[i+1]);
        m.parts.push_back(std::move(part));
    }

    void geometry(SkinnedModel& m, const vfs::VirtualFileSystem& fs) {
        const auto& nodes = doc.at("nodes");
        const size_t skinJoints = m.joints.size();
        for (size_t i=0; i<nodes.size(); ++i) {
            const auto& n = nodes.at(i);
            if (!n.contains("mesh")) continue;
            const auto& mesh = doc.at("meshes").at(n.at("mesh").get<size_t>());
            ModelPart part;
            part.name = n.value("name",mesh.value("name",std::string{}));
            for (const auto& p : mesh.at("primitives"))
                primitive(p,part,n.contains("skin") ? std::nullopt : std::optional(i),skinJoints,m,fs);
        }
        require(!m.parts.empty(),"expected a mesh");
        m.color = m.parts.front().color;
    }

    void skeleton(SkinnedModel& m) {
        const auto& nodes = doc.at("nodes");
        require(nodes.is_array() && nodes.size()<=4096
                && (!doc.contains("skins") || doc.at("skins").size()==1),"invalid node or skin count");
        std::vector<int> parent(nodes.size(),-1);
        std::vector<size_t> order;
        remap.resize(nodes.size());
        for (size_t i=0; i<nodes.size(); ++i) {
            const auto& n = nodes.at(i);
            require(!n.contains("matrix"),"expected TRS nodes");
            if (n.contains("skin")) require(n.at("skin")==0 && doc.contains("skins"),"expected skin 0");
            if (n.contains("children")) for (size_t child : n.at("children")) {
                require(parent.at(child)==-1,"multiple parents");
                parent[child] = int(i);
            }
        }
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
            auto& pose = parts[i].rest;
            if (n.contains("translation")) pose.position = vec("translation");
            if (n.contains("scale")) pose.scale = vec("scale");
            if (n.contains("rotation")) {
                auto q = n.at("rotation").get<std::array<float,4>>();
                pose.rotation = {q[3],q[0],q[1],q[2]};
            }
        }
        if (doc.contains("skins")) {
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
        }
        rest = parts;
        animated.assign(parts.size(),false);
        m.clips.emplace("@rest",std::make_shared<RigidClip>(1,parts));
        m.skeleton = std::move(parts);
        m.nodes.resize(nodes.size());
        for (size_t i=0; i<nodes.size(); ++i) m.nodes[remap[i]] = nodes.at(i).value("name",std::string{});
        animations(m,{remap.begin(),remap.end()});
    }

    // Adds the clips. to: glTF node -> part of the model, -1 = not in the model.
    void animations(SkinnedModel& m, const std::vector<int>& to, bool keepExisting = false) {
        if (!doc.contains("animations")) return;
        for (const auto& anim : doc.at("animations")) {
            auto name = anim.value("name","clip"+std::to_string(m.clips.size()));
            if (keepExisting && m.clips.contains(name)) continue;
            auto tracks = m.skeleton;
            double end = 0;
            for (const auto& ch : anim.at("channels")) {
                const auto& s = anim.at("samplers").at(ch.at("sampler").get<size_t>());
                require(s.value("interpolation","LINEAR")=="LINEAR","expected LINEAR sampler");
                const auto& target = ch.at("target");
                const int moved = to.at(target.at("node").get<size_t>());
                if (moved<0) continue;
                auto& part = tracks.at(size_t(moved));
                if (!animated.empty()) animated.at(size_t(moved)) = true;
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
        src.geometry(model,fs);
        return model;
    } catch (const std::exception& e) {
        throw std::runtime_error(path + ": " + e.what());
    }
}

void loadClips(SkinnedModel& model, const std::string& path, const vfs::VirtualFileSystem& fs) {
    try {
        Source src;
        src.open(path,fs);
        std::vector<int> to;
        for (const auto& node : src.doc.at("nodes")) to.push_back(model.node(node.value("name",std::string{})));
        require(std::any_of(to.begin(),to.end(),[](int i) { return i>=0; }),"no bone names in common");
        SkinnedModel result; // Leaves the model alone if a clip is malformed.
        result.skeleton = model.skeleton;
        result.clips = model.clips;
        src.animations(result,to,true);
        model.clips = std::move(result.clips);
    } catch (const std::exception& e) {
        throw std::runtime_error(path + ": " + e.what());
    }
}

int SkinnedModel::node(std::string_view name) const {
    const auto found = name.empty() ? nodes.end() : std::find(nodes.begin(),nodes.end(),name);
    return found==nodes.end() ? -1 : int(found-nodes.begin());
}

void SkinnedModel::palette(std::span<const Matrix4x4> pose, BonePalette& output) const {
    for (size_t i=0; i<joints.size(); ++i) {
        require(joints[i]<pose.size(),"missing joint pose");
        output.at(i) = pose[joints[i]] * inverseBind.at(i);
    }
}
}
