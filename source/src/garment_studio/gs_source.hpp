// SPDX-License-Identifier: GPL-3.0-or-later
// Modmee Garment Studio: garments from outside the game, read for fitting. Inspired by Vice City Studio's
// garment_source.rs (DVS-code, GPL-3.0): what comes out is in glTF's axes (y up, facing +z) and the file's own
// units, skinned vertices where their bones put them, each part with its colour and picture.
// Only the picked file and, for .gltf/.obj, plainly named files beside it are read. Nothing is written.
#pragma once
#include "gs_image.hpp"
#include "gs_json.hpp"
#include <tuple>

namespace mgs::src {

constexpr uint64_t MODEL_LIMIT = 192ull << 20;   // the picked file
constexpr uint64_t SIDE_LIMIT = 192ull << 20;    // all files beside it together
constexpr size_t MAX_VERTICES = 2'000'000, MAX_TRIANGLES = 2'000'000, MAX_PARTS = 1024;

struct Part {
    std::string name, material;
    std::vector<V3> pos, nrm;
    std::vector<V2> uv;                          // empty: none
    std::vector<uint32_t> idx;
    std::vector<std::array<uint16_t, 8>> joints;  // bones of Source::bones; empty: hangs on none
    std::vector<std::array<float, 8>> weights;
    std::array<uint8_t, 3> colour{160, 160, 160};  // sRGB; with a picture, what it is seen through
    int picture = -1;                              // Source::pictures
    bool skinned() const { return !joints.empty(); }
    size_t triangles() const { return idx.size() / 3; }
};
struct Bone {
    std::string name;
    int parent = -1;
    V3 at{0, 0, 0};
};
struct Source {
    std::map<std::string,std::string> resources;
    std::string credit;
    std::string format;  // glb, gltf, vrm, obj
    std::vector<Part> parts;
    std::vector<Bone> bones;
    std::vector<image::Picture> pictures;
    std::vector<std::string> notes;  // for the player: textures that could not be read, flips
};

inline uint8_t to_srgb(float v)
{
    v = std::clamp(v, 0.f, 1.f);
    const float s = v <= 0.0031308f ? v * 12.92f : 1.055f * std::pow(v, 1.f / 2.4f) - 0.055f;
    return uint8_t(std::clamp(int(std::lround(s * 255.f)), 0, 255));
}

// A name beside the picked file: no folders above it, no drive, no URL. %XX decoded.
inline bool beside(const fs::path& dir, const std::string& uri, fs::path& out)
{
    std::string name;
    for (size_t i = 0; i < uri.size(); ++i) {
        if (uri[i] == '%' && i + 2 < uri.size()) {
            uint64_t v = 0;
            if (!parse_hex(uri.substr(i + 1, 2), v))
                return false;
            name += char(v);
            i += 2;
        } else
            name += uri[i];
    }
    for (auto& c : name)
        if (c == '\\')
            c = '/';
    if (name.empty() || name.size() > 200 || name[0] == '/' || name.find(':') != std::string::npos || name.find('\0') != std::string::npos)
        return false;
    for (const auto& w : split(name, '/'))
        if (w.empty() || w == "." || w == "..")
            return false;
    out = dir / from_u8(name);
    return true;
}

inline std::vector<uint8_t> base64(const std::string& s, size_t at)
{
    static const auto table = [] {
        std::array<int8_t, 256> t;
        t.fill(-1);
        const char* a = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        for (int i = 0; i < 64; ++i)
            t[uint8_t(a[i])] = int8_t(i);
        return t;
    }();
    std::vector<uint8_t> out;
    out.reserve((s.size() - at) * 3 / 4);
    uint32_t acc = 0;
    int n = 0;
    for (size_t i = at; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == '=')
            break;
        if (c == ' ' || c == '\n' || c == '\r')
            continue;
        const int v = table[c];
        if (v < 0)
            fail("an embedded resource is damaged (base64)");
        acc = acc << 6 | uint32_t(v);
        if (++n == 4) {
            out.push_back(uint8_t(acc >> 16)), out.push_back(uint8_t(acc >> 8)), out.push_back(uint8_t(acc));
            acc = 0, n = 0;
        }
    }
    if (n == 2)
        out.push_back(uint8_t(acc >> 4));
    else if (n == 3)
        out.push_back(uint8_t(acc >> 10)), out.push_back(uint8_t(acc >> 2));
    else if (n == 1)
        fail("an embedded resource is damaged (base64)");
    return out;
}

// ---------------------------------------------------------------- glTF
class Gltf {
public:
    Gltf(const fs::path& path, const Job& job) : path_(path), dir_(path.parent_path()), job_(job) {}

    Source run()
    {
        return decode(read_file(path_, MODEL_LIMIT, "model file"));
    }
    Source decode(const std::vector<uint8_t>& file)
    {
        std::string ext = lower(u8(path_.extension()));
        out_.format = ext == ".vrm" ? "vrm" : ext == ".gltf" ? "gltf" : "glb";
        const uint8_t* jp = nullptr;
        size_t jn = 0;
        if (file.size() >= 12 && !memcmp(file.data(), "glTF", 4)) {
            Bytes b(file);
            if (b.u32(4) != 2)
                fail("only glTF 2.0 models are read");
            const size_t total = b.u32(8);
            if (total > file.size())
                fail("the model file ends early");
            size_t at = 12;
            while (at + 8 <= total) {
                const uint32_t len = b.u32(at), type = b.u32(at + 4);
                if (len > total - at - 8)
                    fail("the model file has a damaged block");
                if (type == 0x4E4F534Au && !jp)
                    jp = file.data() + at + 8, jn = len;
                else if (type == 0x004E4942u && glb_bin_.empty())
                    glb_bin_.assign(file.data() + at + 8, file.data() + at + 8 + len);
                at += 8 + ((size_t(len) + 3) & ~size_t(3));
            }
            if (!jp)
                fail("the model file has no glTF description");
        } else {
            if (out_.format != "gltf")
                fail("the file is not a GLB model");
            jp = file.data();
            jn = file.size();
        }
        job_.step(4, "reading the model");
        doc_ = json::parse(reinterpret_cast<const char*>(jp), jn);
        if (!doc_.is_obj())
            fail("the model's description is not a glTF object");
        const auto& ext1=doc_["extensions"]["VRMC_vrm"];
        const auto& ext0=doc_["extensions"]["VRM"];
        if(ext1.is_obj() || ext0.is_obj()){
            out_.format="vrm";
            if(ext1.is_obj()&&ext0.is_obj())fail("Conflicting avatar conditions. Choose a single VRM version.");
            const auto& m=ext1.is_obj()?ext1["meta"]:ext0["meta"];
            if(!m.is_obj())fail("Missing avatar conditions. Check the original VRM metadata.");
            if(!path_.empty()){
                // VRM 1 defaults are onlyAuthor, no violent use, modification prohibited.
                const auto mod=m["modification"].str();
                const auto licence=m["licenseName"].str();
                const bool permitted=ext1.is_obj()
                    ? m["avatarPermission"].str()=="everyone"&&m["allowExcessivelyViolentUsage"].b&&
                      (mod=="allowModification"||mod=="allowModificationRedistribution")
                    : m["allowedUserName"].str()=="Everyone"&&m["violentUssageName"].str()=="Allow"&&
                      (licence=="CC0"||licence=="CC_BY"||licence=="CC_BY_SA"||licence=="CC_BY_NC"||licence=="CC_BY_NC_SA");
                if(!permitted)fail("Avatar conditions need explicit avatar, editing and violent-use rights. Choose an eligible original.");
            }
            std::string author=m["author"].str();
            for(auto& person:m["authors"].items()){
                if(author.size()>256)break;
                author+=(author.empty()?"":", ")+person.str();
            }
            out_.credit="Local VRM / "+author+" / "+m["name"].str()+m["title"].str()+
                " / "+m["licenseName"].str()+m["licenseUrl"].str()+" / "+m["otherLicenseUrl"].str()+" / "+m["otherPermissionUrl"].str()+
                " / "+m["modification"].str()+" "+m["avatarPermission"].str()+m["allowedUserName"].str();
        }else if(out_.format=="vrm")fail("The selected VRM has no avatar extension.");
        else if(!doc_["asset"]["copyright"].str().empty())out_.credit=doc_["asset"]["copyright"].str();
        for(char& c:out_.credit)if((unsigned char)c<32||c=='|'||c==127)c=' ';
        if(out_.credit.size()>1100)fail("Long attribution. Check the model credits before importing.");
        out_.credit=trim(out_.credit);
        check_extensions();
        load_buffers();
        load_pictures();
        load_materials();
        job_.step(12, "reading meshes and bones");
        place_nodes();
        load_bones();
        load_meshes();
        if (out_.parts.empty())
            fail("there is no triangle mesh in the file");
        return std::move(out_);
    }

private:
    fs::path path_, dir_;
    const Job& job_;
    json::Value doc_;
    Source out_;
    std::vector<uint8_t> glb_bin_;
    std::vector<std::vector<uint8_t>> buffers_;
    uint64_t side_ = 0;
    std::vector<int> texture_picture_;  // texture -> picture (-1)
    struct Mat {
        std::string name;
        std::array<float, 4> base{1, 1, 1, 1};
        int texture = -1, set = 0;
    };
    std::vector<Mat> mats_;
    std::vector<Mat4> world_;
    std::vector<int> parent_;
    std::vector<int> bone_of_node_;
    bool vrm0_ = false;

    void check_extensions()
    {
        for (const auto& e : doc_["extensionsRequired"].items()) {
            const std::string n = e.str();
            if (n == "KHR_draco_mesh_compression" || n == "EXT_meshopt_compression" || n == "KHR_meshopt_compression")
                fail("the model is compressed (" + n + "): export it again without compression");
            if (n != "KHR_materials_pbrSpecularGlossiness" && n != "KHR_texture_transform" && n != "KHR_materials_unlit" &&
                n != "KHR_materials_emissive_strength" && n.rfind("VRM", 0) != 0)
                out_.notes.push_back("ignored required extension " + n);
        }
        for (const auto& e : doc_["extensionsUsed"].items())
            if (e.str() == "VRM")
                vrm0_ = true;
        if (vrm0_)
            out_.notes.push_back("VRM 0.x faces -z: turned to face the front");
    }
    std::vector<uint8_t> side_file(const std::string& uri, const char* what)
    {
        fs::path p;
        if (path_.empty() || !beside(dir_, uri, p))
            fail(std::string("the model refers to a ") + what + " outside its folder or by a web address");
        for(auto q=p.parent_path();q!=dir_&&!q.empty()&&q!=q.parent_path();q=q.parent_path())
            if(is_link(q))fail("Move the model and textures into a regular folder.");
        const auto d = read_file(p, SIDE_LIMIT, what);
        auto key=sha256_hex(uri),hash=sha256_hex(d);
        if(out_.resources.emplace(key,hash).first->second!=hash)fail("Resource changed during inspection.");
        side_ += d.size();
        if (side_ > SIDE_LIMIT)
            fail("the files beside the model are too large together");
        return d;
    }
    void load_buffers()
    {
        const auto& bufs = doc_["buffers"];
        if (bufs.size() > 64)
            fail("the model has too many buffers");
        for (size_t i = 0; i < bufs.size(); ++i) {
            const auto& b = bufs[i];
            const long long n = b["byteLength"].index();
            if (n < 0)
                fail("a buffer of the model has no length");
            std::vector<uint8_t> d;
            const std::string uri = b["uri"].str();
            if (!b.has("uri")) {
                if (i != 0 || glb_bin_.empty())
                    fail("the model refers to a missing binary block");
                d = glb_bin_;
            } else if (uri.rfind("data:", 0) == 0) {
                const auto comma = uri.find(',');
                if (comma == std::string::npos || uri.find(";base64") > comma)
                    fail("an embedded buffer is not base64");
                d = base64(uri, comma + 1);
            } else
                d = side_file(uri, "buffer file");
            if (d.size() < size_t(n))
                fail("a buffer of the model is shorter than it says");
            d.resize(size_t(n));
            buffers_.push_back(std::move(d));
        }
        glb_bin_.clear();
        glb_bin_.shrink_to_fit();
    }
    Bytes view(long long index)
    {
        const auto& views = doc_["bufferViews"];
        if (index < 0 || size_t(index) >= views.size())
            fail("the model refers to a missing buffer view");
        const auto& v = views[size_t(index)];
        const long long b = v["buffer"].index(), off = v.has("byteOffset") ? v["byteOffset"].index() : 0, n = v["byteLength"].index();
        if (b < 0 || size_t(b) >= buffers_.size() || off < 0 || n < 0)
            fail("a buffer view of the model is damaged");
        return Bytes(buffers_[size_t(b)]).sub(size_t(off), size_t(n));
    }
    struct Acc {
        Bytes data;
        size_t count = 0, stride = 0, size = 0;  // size: bytes of one element
        int comp = 0, n = 0;
        bool norm = false;
    };
    Acc accessor(long long index, const char* what)
    {
        const auto& accs = doc_["accessors"];
        if (index < 0 || size_t(index) >= accs.size())
            fail(std::string("the model refers to missing ") + what);
        const auto& a = accs[size_t(index)];
        if (a.has("sparse"))
            fail("the model uses sparse data (unsupported): apply its shape keys and export again");
        Acc r;
        r.comp = int(a["componentType"].num());
        r.norm = a["normalized"].kind == json::Value::Bool && a["normalized"].b;
        const std::string t = a["type"].str();
        r.n = t == "SCALAR" ? 1 : t == "VEC2" ? 2 : t == "VEC3" ? 3 : t == "VEC4" ? 4 : t == "MAT4" ? 16 : 0;
        const int cs = r.comp == 5120 || r.comp == 5121 ? 1 : r.comp == 5122 || r.comp == 5123 ? 2 : r.comp == 5125 || r.comp == 5126 ? 4 : 0;
        const long long count = a["count"].index();
        if (!r.n || !cs || count < 0 || size_t(count) > 16'000'000)
            fail(std::string("the model has damaged ") + what);
        r.count = size_t(count);
        r.size = size_t(cs) * size_t(r.n);
        if (!a.has("bufferView")) {  // all zero
            static const std::vector<uint8_t> zeros(64, 0);
            r.data = Bytes(zeros.data(), zeros.size());
            r.stride = 0;
            return r;
        }
        const long long vi = a["bufferView"].index();
        const Bytes v = view(vi);
        const long long stride = doc_["bufferViews"][size_t(vi)].has("byteStride") ? doc_["bufferViews"][size_t(vi)]["byteStride"].index() : 0;
        r.stride = stride > 0 ? size_t(stride) : r.size;
        const long long off = a.has("byteOffset") ? a["byteOffset"].index() : 0;
        if (off < 0 || r.stride < r.size || r.stride > 256)
            fail(std::string("the model has damaged ") + what);
        const size_t need = r.count ? size_t(off) + r.stride * (r.count - 1) + r.size : 0;
        if (need > v.n)
            fail(std::string("the model's ") + what + " point outside their buffer");
        r.data = v.sub(size_t(off), v.n - size_t(off));
        return r;
    }
    static float comp_f(const Acc& a, size_t i, int k)
    {
        if (!a.stride && a.data.n == 64)
            return 0.f;
        const size_t at = i * a.stride + size_t(k) * (a.size / size_t(a.n));
        switch (a.comp) {
        case 5126: return a.data.f32(at);
        case 5121: return a.norm ? a.data.u8(at) / 255.f : float(a.data.u8(at));
        case 5123: return a.norm ? a.data.u16(at) / 65535.f : float(a.data.u16(at));
        case 5120: return a.norm ? std::max(-1.f, int8_t(a.data.u8(at)) / 127.f) : float(int8_t(a.data.u8(at)));
        case 5122: return a.norm ? std::max(-1.f, int16_t(a.data.u16(at)) / 32767.f) : float(int16_t(a.data.u16(at)));
        case 5125: return float(a.data.u32(at));
        }
        return 0.f;
    }
    static uint32_t comp_u(const Acc& a, size_t i, int k)
    {
        if (!a.stride && a.data.n == 64)
            return 0;
        const size_t at = i * a.stride + size_t(k) * (a.size / size_t(a.n));
        switch (a.comp) {
        case 5121: return a.data.u8(at);
        case 5123: return a.data.u16(at);
        case 5125: return a.data.u32(at);
        }
        fail("the model stores indices in an unknown way");
    }
    void load_pictures()
    {
        const auto& images = doc_["images"];
        const auto& textures = doc_["textures"];
        std::vector<int> pic_of_image(images.size(), -1);
        std::vector<char> tried(images.size(), 0);
        auto picture = [&](long long im) -> int {
            if (im < 0 || size_t(im) >= images.size())
                return -1;
            if (tried[size_t(im)])
                return pic_of_image[size_t(im)];
            tried[size_t(im)] = 1;
            const auto& m = images[size_t(im)];
            const std::string label = m["name"].str().empty() ? "texture " + std::to_string(im) : "texture '" + label_text(m["name"].str(), 30) + "'";
            try {
                job_.check();
                std::vector<uint8_t> d;
                if (m.has("bufferView")) {
                    const Bytes b = view(m["bufferView"].index());
                    d.assign(b.p, b.p + b.n);
                } else {
                    const std::string uri = m["uri"].str();
                    if (uri.rfind("data:", 0) == 0) {
                        const auto comma = uri.find(',');
                        if (comma == std::string::npos)
                            fail("an embedded texture is damaged");
                        d = base64(uri, comma + 1);
                    } else
                        d = side_file(uri, "texture file");
                }
                const auto rgba = image::decode(d.data(), d.size());
                out_.pictures.push_back(image::Picture::from(rgba));
                pic_of_image[size_t(im)] = int(out_.pictures.size() - 1);
            } catch (const Error& e) {
                out_.notes.push_back(label + " not used: " + e.what() + "; its material colour is used instead");
            }
            return pic_of_image[size_t(im)];
        };
        texture_picture_.assign(textures.size(), -1);
        for (size_t t = 0; t < textures.size(); ++t) {
            const auto& tx = textures[t];
            if (tx.has("source"))
                texture_picture_[t] = picture(tx["source"].index());
            else if (tx["extensions"].size())
                out_.notes.push_back("texture " + std::to_string(t) + " uses a compressed or web format (unsupported); its material colour is used instead");
        }
        // The character packer includes every external glTF image, even an unused one.
        if(lower(u8(path_.extension()))==".gltf"){
            if(images.size()>256)fail("Too many glTF images.");
            for(const auto& image:images.items()){
                const auto uri=image["uri"].str();
                if(!uri.empty()&&!uri.starts_with("data:")&&!out_.resources.count(sha256_hex(uri))){
                    try{(void)side_file(uri,"texture file");}
                    catch(const Error&){out_.notes.push_back("Incomplete image list. Character conversion needs all local textures.");}
                }
            }
        }
    }
    void load_materials()
    {
        const auto& ms = doc_["materials"];
        for (size_t i = 0; i < ms.size(); ++i) {
            const auto& m = ms[i];
            Mat r;
            r.name = m["name"].str();
            const auto& pbr = m["pbrMetallicRoughness"];
            const auto& f = pbr["baseColorFactor"];
            if (f.size() == 4)
                for (int k = 0; k < 4; ++k)
                    r.base[size_t(k)] = float(f[size_t(k)].num(1));
            if (pbr.has("baseColorTexture")) {
                r.texture = int(pbr["baseColorTexture"]["index"].index());
                r.set = int(std::max(0ll, pbr["baseColorTexture"]["texCoord"].index()));
            }
            const auto& sg = m["extensions"]["KHR_materials_pbrSpecularGlossiness"];
            if (sg.is_obj() && r.texture < 0) {
                const auto& d = sg["diffuseFactor"];
                if (d.size() == 4)
                    for (int k = 0; k < 4; ++k)
                        r.base[size_t(k)] = float(d[size_t(k)].num(1));
                if (sg.has("diffuseTexture")) {
                    r.texture = int(sg["diffuseTexture"]["index"].index());
                    r.set = int(std::max(0ll, sg["diffuseTexture"]["texCoord"].index()));
                }
            }
            mats_.push_back(r);
        }
    }
    Mat4 local(const json::Value& n)
    {
        Mat4 m;
        const auto& mm = n["matrix"];
        if (mm.size() == 16) {
            for (int i = 0; i < 16; ++i)
                m.m[size_t(i)] = float(mm[size_t(i)].num(i % 5 == 0 ? 1 : 0));
            return m;
        }
        V3 t{0, 0, 0}, s{1, 1, 1};
        std::array<float, 4> q{0, 0, 0, 1};
        if (n["translation"].size() == 3)
            for (int k = 0; k < 3; ++k)
                t[size_t(k)] = float(n["translation"][size_t(k)].num());
        if (n["rotation"].size() == 4)
            for (int k = 0; k < 4; ++k)
                q[size_t(k)] = float(n["rotation"][size_t(k)].num(k == 3 ? 1 : 0));
        if (n["scale"].size() == 3)
            for (int k = 0; k < 3; ++k)
                s[size_t(k)] = float(n["scale"][size_t(k)].num(1));
        const float ql = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
        if (ql > 1e-8f)
            for (auto& c : q)
                c /= ql;
        return trs(t, q, s);
    }
    void place_nodes()
    {
        const auto& nodes = doc_["nodes"];
        if (nodes.size() > 100000)
            fail("the model has too many nodes");
        world_.assign(nodes.size(), Mat4{});
        parent_.assign(nodes.size(), -1);
        std::vector<char> seen(nodes.size(), 0);
        std::vector<int> roots;
        const auto& scenes = doc_["scenes"];
        long long sc = doc_["scene"].index();
        if (sc < 0 && scenes.size())
            sc = 0;
        if (sc >= 0 && size_t(sc) < scenes.size()) {
            for (const auto& r : scenes[size_t(sc)]["nodes"].items())
                if (r.index() >= 0 && size_t(r.index()) < nodes.size())
                    roots.push_back(int(r.index()));
        } else {
            std::vector<char> child(nodes.size(), 0);
            for (size_t i = 0; i < nodes.size(); ++i)
                for (const auto& c : nodes[i]["children"].items())
                    if (c.index() >= 0 && size_t(c.index()) < nodes.size())
                        child[size_t(c.index())] = 1;
            for (size_t i = 0; i < nodes.size(); ++i)
                if (!child[i])
                    roots.push_back(int(i));
        }
        Mat4 top;
        if (vrm0_) {  // half a turn about y
            top.at(0, 0) = -1;
            top.at(2, 2) = -1;
        }
        std::vector<std::pair<int, Mat4>> todo;
        for (int r : roots)
            todo.push_back({r, top});
        while (!todo.empty()) {
            auto [i, m] = todo.back();
            todo.pop_back();
            if (seen[size_t(i)])
                continue;  // (a cycle or a second scene root: the first place wins)
            seen[size_t(i)] = 1;
            world_[size_t(i)] = m * local(nodes[size_t(i)]);
            for (const auto& c : nodes[size_t(i)]["children"].items()) {
                const long long ci = c.index();
                if (ci >= 0 && size_t(ci) < nodes.size() && !seen[size_t(ci)]) {
                    parent_[size_t(ci)] = i;
                    todo.push_back({int(ci), world_[size_t(i)]});
                }
            }
        }
        placed_ = std::move(seen);
    }
    std::vector<char> placed_;
    void load_bones()
    {
        const auto& nodes = doc_["nodes"];
        bone_of_node_.assign(nodes.size(), -1);
        for (const auto& skin : doc_["skins"].items())
            for (const auto& j : skin["joints"].items()) {
                const long long n = j.index();
                if (n < 0 || size_t(n) >= nodes.size() || bone_of_node_[size_t(n)] >= 0)
                    continue;
                Bone b;
                b.name = nodes[size_t(n)]["name"].str();
                b.at = xform(world_[size_t(n)], V3{0, 0, 0});
                bone_of_node_[size_t(n)] = int(out_.bones.size());
                out_.bones.push_back(b);
                if (out_.bones.size() > 4096)
                    fail("the model has too many bones");
            }
        for (size_t n = 0; n < nodes.size(); ++n) {
            const int b = bone_of_node_[n];
            if (b < 0)
                continue;
            for (int up = parent_[n], guard = 0; up >= 0 && guard < 100000; up = parent_[size_t(up)], ++guard)
                if (bone_of_node_[size_t(up)] >= 0) {
                    out_.bones[size_t(b)].parent = bone_of_node_[size_t(up)];
                    break;
                }
        }
    }
    void load_meshes()
    {
        const auto& nodes = doc_["nodes"];
        const auto& meshes = doc_["meshes"];
        size_t verts = 0, tris = 0;
        for (size_t ni = 0; ni < nodes.size(); ++ni) {
            const auto& node = nodes[ni];
            const long long mi = node["mesh"].index();
            if (mi < 0 || size_t(mi) >= meshes.size() || !placed_[ni])
                continue;
            job_.check();
            const auto& mesh = meshes[size_t(mi)];
            const Mat4& M = world_[ni];
            // joints of this node's skin: (bone, joint world * inverse bind)
            std::vector<std::pair<int, Mat4>> joints;
            const long long si = node["skin"].index();
            if (si >= 0 && size_t(si) < doc_["skins"].size()) {
                const auto& skin = doc_["skins"][size_t(si)];
                std::vector<Mat4> inverse;
                if (skin.has("inverseBindMatrices")) {
                    const Acc a = accessor(skin["inverseBindMatrices"].index(), "bind matrices");
                    if (a.n != 16 || a.comp != 5126)
                        fail("the model's bind matrices are damaged");
                    for (size_t i = 0; i < a.count; ++i) {
                        Mat4 m;
                        for (int k = 0; k < 16; ++k)
                            m.m[size_t(k)] = comp_f(a, i, k);
                        inverse.push_back(m);
                    }
                }
                const auto& js = skin["joints"].items();
                for (size_t j = 0; j < js.size(); ++j) {
                    const long long n = js[j].index();
                    const bool ok = n >= 0 && size_t(n) < nodes.size();
                    const Mat4 w = ok ? world_[size_t(n)] : Mat4{};
                    joints.push_back({ok ? bone_of_node_[size_t(n)] : -1, j < inverse.size() ? w * inverse[j] : w});
                }
            }
            const auto& prims = mesh["primitives"];
            for (size_t pi = 0; pi < prims.size(); ++pi) {
                const auto& p = prims[pi];
                const long long mode = p.has("mode") ? p["mode"].index() : 4;
                if (mode != 4 && mode != 5 && mode != 6)
                    continue;  // points and lines
                if (p["extensions"].has("KHR_draco_mesh_compression"))
                    fail("the model is compressed (Draco): export it again without compression");
                const auto& at = p["attributes"];
                if (!at.has("POSITION"))
                    continue;
                const Acc pa = accessor(at["POSITION"].index(), "positions");
                if (pa.n != 3 || pa.comp != 5126 || !pa.count)
                    continue;
                Part part;
                part.name = node["name"].str().empty() ? mesh["name"].str() : node["name"].str();
                if (prims.size() > 1)
                    part.name += part.name.empty() ? "part " + std::to_string(pi) : " " + std::to_string(pi);
                if (part.name.empty())
                    part.name = "mesh " + std::to_string(out_.parts.size());
                const long long mat = p["material"].index();
                const Mat* mt = mat >= 0 && size_t(mat) < mats_.size() ? &mats_[size_t(mat)] : nullptr;
                part.material = mt ? mt->name : std::string();
                if (mt) {
                    part.colour = {to_srgb(mt->base[0]), to_srgb(mt->base[1]), to_srgb(mt->base[2])};
                    if (mt->texture >= 0 && size_t(mt->texture) < texture_picture_.size())
                        part.picture = texture_picture_[size_t(mt->texture)];
                }
                // indices (strips and fans as triangles)
                std::vector<uint32_t> raw;
                if (p.has("indices")) {
                    const Acc ia = accessor(p["indices"].index(), "indices");
                    if (ia.n != 1)
                        fail("the model's indices are damaged");
                    raw.resize(ia.count);
                    for (size_t i = 0; i < ia.count; ++i)
                        raw[i] = comp_u(ia, i, 0);
                } else {
                    raw.resize(pa.count);
                    std::iota(raw.begin(), raw.end(), 0u);
                }
                if (mode == 4)
                    part.idx = std::move(raw), part.idx.resize(part.idx.size() / 3 * 3);
                else
                    for (size_t i = 2; i < raw.size(); ++i) {
                        uint32_t a = mode == 6 ? raw[0] : raw[i - 2], b = raw[i - 1], c = raw[i];
                        if (mode == 5 && (i & 1))
                            std::swap(a, b);
                        part.idx.insert(part.idx.end(), {a, b, c});
                    }
                for (uint32_t v : part.idx)
                    if (v >= pa.count)
                        fail("a triangle of the model points past its vertices");
                // attributes
                std::vector<V3> pos(pa.count), nrm;
                for (size_t i = 0; i < pa.count; ++i)
                    pos[i] = {comp_f(pa, i, 0), comp_f(pa, i, 1), comp_f(pa, i, 2)};
                if (at.has("NORMAL")) {
                    const Acc na = accessor(at["NORMAL"].index(), "normals");
                    if (na.n == 3 && na.count == pa.count) {
                        nrm.resize(pa.count);
                        for (size_t i = 0; i < pa.count; ++i)
                            nrm[i] = {comp_f(na, i, 0), comp_f(na, i, 1), comp_f(na, i, 2)};
                    }
                }
                const std::string uvname = "TEXCOORD_" + std::to_string(mt ? mt->set : 0);
                const std::string uvkey = at.has(uvname) ? uvname : at.has("TEXCOORD_0") ? "TEXCOORD_0" : "";
                if (!uvkey.empty()) {
                    const Acc ua = accessor(at[uvkey].index(), "texture coordinates");
                    if (ua.n == 2 && ua.count == pa.count) {
                        part.uv.resize(pa.count);
                        for (size_t i = 0; i < pa.count; ++i)
                            part.uv[i] = {comp_f(ua, i, 0), comp_f(ua, i, 1)};
                    }
                }
                if (part.uv.empty())
                    part.picture = -1;
                // skin
                std::vector<std::array<uint16_t, 8>> jw;
                std::vector<std::array<float, 8>> ww;
                if (!joints.empty() && at.has("JOINTS_0") && at.has("WEIGHTS_0")) {
                    jw.assign(pa.count, {});
                    ww.assign(pa.count, {});
                    for (int set = 0; set < 2; ++set) {
                        const std::string jn = "JOINTS_" + std::to_string(set), wn = "WEIGHTS_" + std::to_string(set);
                        if (!at.has(jn) || !at.has(wn))
                            continue;
                        const Acc ja = accessor(at[jn].index(), "joints"), wa = accessor(at[wn].index(), "weights");
                        if (ja.n != 4 || wa.n != 4 || ja.count != pa.count || wa.count != pa.count)
                            fail("the model's skin data are damaged");
                        for (size_t i = 0; i < pa.count; ++i)
                            for (int k = 0; k < 4; ++k) {
                                const uint32_t j = comp_u(ja, i, k);
                                const float w = comp_f(wa, i, k);
                                jw[i][size_t(set * 4 + k)] = uint16_t(std::min<uint32_t>(j, 65535));
                                ww[i][size_t(set * 4 + k)] = j < joints.size() && std::isfinite(w) && w > 0 ? w : 0.f;
                            }
                    }
                }
                // where it is: by its bones, else by its node
                part.pos.resize(pa.count);
                if (!nrm.empty())
                    part.nrm.resize(pa.count);
                bool any_skin = false;
                for (size_t i = 0; i < pa.count; ++i) {
                    float sum = 0;
                    if (!ww.empty())
                        for (int k = 0; k < 8; ++k)
                            sum += ww[i][size_t(k)];
                    if (sum > 1e-6f) {
                        any_skin = true;
                        V3 q{0, 0, 0}, d{0, 0, 0};
                        for (int k = 0; k < 8; ++k) {
                            const float w = ww[i][size_t(k)];
                            if (w <= 0)
                                continue;
                            const Mat4& J = joints[jw[i][size_t(k)]].second;
                            q = add(q, mul(xform(J, pos[i]), w / sum));
                            if (!nrm.empty())
                                d = add(d, mul(apply_normal(J, nrm[i]), w / sum));
                        }
                        part.pos[i] = q;
                        if (!nrm.empty())
                            part.nrm[i] = unit(d);
                    } else {
                        part.pos[i] = xform(M, pos[i]);
                        if (!nrm.empty())
                            part.nrm[i] = apply_normal(M, nrm[i]);
                    }
                    if (!finite(part.pos[i]) || std::fabs(part.pos[i][0]) > 1e5f || std::fabs(part.pos[i][1]) > 1e5f || std::fabs(part.pos[i][2]) > 1e5f)
                        fail("the model has a vertex that is not a number or lies too far out");
                }
                if (any_skin) {
                    part.joints.resize(pa.count);
                    part.weights.resize(pa.count);
                    for (size_t i = 0; i < pa.count; ++i)
                        for (int k = 0; k < 8; ++k) {
                            const float w = ww[i][size_t(k)];
                            const int b = w > 0 ? joints[jw[i][size_t(k)]].first : -1;
                            part.joints[i][size_t(k)] = uint16_t(b >= 0 ? b : 0);
                            part.weights[i][size_t(k)] = b >= 0 ? w : 0.f;
                        }
                }
                if (part.idx.empty())
                    continue;
                verts += part.pos.size(), tris += part.triangles();
                if (verts > MAX_VERTICES || tris > MAX_TRIANGLES || out_.parts.size() >= MAX_PARTS)
                    fail("the model is too large (at most 2 million vertices and triangles, 1024 meshes)");
                out_.parts.push_back(std::move(part));
            }
        }
    }
};

// ---------------------------------------------------------------- OBJ
inline Source read_obj(const fs::path& path, const Job& job)
{
    Source out;
    out.format = "obj";
    const auto data = read_file(path, MODEL_LIMIT, "model file");
    const fs::path dir = path.parent_path();
    struct Mtl {
        std::array<float, 3> kd{0.63f, 0.63f, 0.63f};
        std::string map;
    };
    std::map<std::string, Mtl> mtls;
    std::map<std::string, int> pics;  // texture file -> picture
    uint64_t side = 0;
    auto side_text = [&](const std::string& name) -> std::string {
        fs::path p;
        if (!beside(dir, name, p)) {
            const auto slash = name.find_last_of("/\\");
            if (!beside(dir, name.substr(slash == std::string::npos ? 0 : slash + 1), p))
                return {};
        }
        std::error_code ec;
        if (!fs::is_regular_file(p, ec)) {  // where its maker had it: the same name here
            const auto slash = name.find_last_of("/\\");
            if (!beside(dir, name.substr(slash == std::string::npos ? 0 : slash + 1), p) || !fs::is_regular_file(p, ec))
                return {};
        }
        const auto d = read_file(p, SIDE_LIMIT, "material file");
        side += d.size();
        if (side > SIDE_LIMIT)
            fail("the files beside the model are too large together");
        return std::string(d.begin(), d.end());
    };
    auto picture = [&](const std::string& name) -> int {
        if (name.empty())
            return -1;
        if (auto it = pics.find(name); it != pics.end())
            return it->second;
        int r = -1;
        try {
            fs::path p;
            const auto slash = name.find_last_of("/\\");
            std::error_code ec;
            if (!beside(dir, name, p) || !fs::is_regular_file(p, ec))
                if (!beside(dir, name.substr(slash == std::string::npos ? 0 : slash + 1), p))
                    fail("the texture is outside the model's folder");
            const auto d = read_file(p, SIDE_LIMIT, "texture file");
            side += d.size();
            if (side > SIDE_LIMIT)
                fail("the files beside the model are too large together");
            const auto rgba = image::decode(d.data(), d.size());
            out.pictures.push_back(image::Picture::from(rgba));
            r = int(out.pictures.size() - 1);
        } catch (const Error& e) {
            out.notes.push_back("texture '" + label_text(name, 30) + "' not used: " + e.what() + "; its material colour is used instead");
        }
        pics[name] = r;
        return r;
    };
    std::vector<V3> v, vn;
    std::vector<V2> vt;
    struct Key {
        int v, t, n;
        bool operator<(const Key& o) const { return std::tie(v, t, n) < std::tie(o.v, o.t, o.n); }
    };
    struct Building {
        Part part;
        std::map<Key, uint32_t> at;
        bool any_uv = false, any_n = false;
    };
    std::vector<Building> parts;
    std::map<std::pair<std::string, std::string>, size_t> which;
    std::string object = "mesh", group, material;
    size_t current = SIZE_MAX;
    auto cur = [&]() -> Building& {
        if (current == SIZE_MAX) {
            const std::string name = group.empty() ? object : group;
            auto k = std::make_pair(name, material);
            auto it = which.find(k);
            if (it == which.end()) {
                if (parts.size() >= MAX_PARTS)
                    fail("the model has too many meshes");
                it = which.emplace(k, parts.size()).first;
                parts.emplace_back();
                parts.back().part.name = name;
                parts.back().part.material = material;
            }
            current = it->second;
        }
        return parts[current];
    };
    size_t verts = 0, tris = 0, line_no = 0;
    std::string line;
    const char* p = reinterpret_cast<const char*>(data.data());
    const char* e = p + data.size();
    auto num = [](const std::string& s, float& f) {
        char* end = nullptr;
        f = strtof(s.c_str(), &end);
        return end && *end == 0 && std::isfinite(f);
    };
    while (p < e) {
        const char* q = static_cast<const char*>(memchr(p, '\n', size_t(e - p)));
        if (!q)
            q = e;
        line.assign(p, q);
        p = q < e ? q + 1 : e;
        if ((++line_no & 0xffff) == 0)
            job.check();
        const auto w = words(line);
        if (w.empty() || w[0][0] == '#')
            continue;
        const std::string& k = w[0];
        if (k == "v" && w.size() >= 4) {
            V3 a;
            for (int i = 0; i < 3; ++i)
                if (!num(w[size_t(i + 1)], a[size_t(i)]) || std::fabs(a[size_t(i)]) > 1e5f)
                    fail("the OBJ has a bad vertex on line " + std::to_string(line_no));
            v.push_back(a);
            if (v.size() > MAX_VERTICES)
                fail("the model is too large");
        } else if (k == "vt" && w.size() >= 3) {
            V2 a{0, 0};
            if (!num(w[1], a[0]) || !num(w[2], a[1]))
                fail("the OBJ has a bad texture coordinate on line " + std::to_string(line_no));
            a[1] = 1.f - a[1];  // OBJ's v goes up, glTF's down
            vt.push_back(a);
        } else if (k == "vn" && w.size() >= 4) {
            V3 a;
            for (int i = 0; i < 3; ++i)
                if (!num(w[size_t(i + 1)], a[size_t(i)]))
                    fail("the OBJ has a bad normal on line " + std::to_string(line_no));
            vn.push_back(unit(a));
        } else if (k == "o" || k == "g") {
            std::string n = trim(line.substr(line.find(k) + k.size()));
            if (k == "o")
                object = n.empty() ? "mesh" : n, group.clear();
            else
                group = n;
            current = SIZE_MAX;
        } else if (k == "usemtl") {
            material = w.size() > 1 ? w[1] : "";
            current = SIZE_MAX;
        } else if (k == "mtllib") {
            const std::string rest = trim(line.substr(line.find("mtllib") + 6));
            const std::string text = side_text(rest);
            std::string name;
            for (const auto& ml : split(text, '\n')) {
                const auto mw = words(ml);
                if (mw.empty())
                    continue;
                if (mw[0] == "newmtl" && mw.size() > 1)
                    name = mw[1], mtls[name] = Mtl{};
                else if (mw[0] == "Kd" && mw.size() >= 4 && mtls.count(name))
                    for (int i = 0; i < 3; ++i) {
                        float f = 0;
                        if (num(mw[size_t(i + 1)], f))
                            mtls[name].kd[size_t(i)] = std::clamp(f, 0.f, 1.f);
                    }
                else if (mw[0] == "map_Kd" && mw.size() >= 2 && mtls.count(name))
                    mtls[name].map = mw.back();  // (options come before the file name)
            }
        } else if (k == "f" && w.size() >= 4) {
            Building& b = cur();
            std::vector<uint32_t> poly;
            for (size_t i = 1; i < w.size(); ++i) {
                const auto f = split(w[i], '/');
                auto idx = [&](size_t j, size_t n) -> int {
                    if (j >= f.size() || f[j].empty())
                        return -1;
                    char* end = nullptr;
                    const long x = strtol(f[j].c_str(), &end, 10);
                    if (!end || *end)
                        fail("the OBJ has a bad face on line " + std::to_string(line_no));
                    const long r = x < 0 ? long(n) + x : x - 1;
                    if (r < 0 || r >= long(n))
                        fail("a face of the OBJ points past its vertices (line " + std::to_string(line_no) + ")");
                    return int(r);
                };
                const Key key{idx(0, v.size()), idx(1, vt.size()), idx(2, vn.size())};
                if (key.v < 0)
                    fail("the OBJ has a face without a vertex (line " + std::to_string(line_no) + ")");
                auto it = b.at.find(key);
                if (it == b.at.end()) {
                    it = b.at.emplace(key, uint32_t(b.part.pos.size())).first;
                    b.part.pos.push_back(v[size_t(key.v)]);
                    b.part.uv.push_back(key.t >= 0 ? vt[size_t(key.t)] : V2{0, 0});
                    b.part.nrm.push_back(key.n >= 0 ? vn[size_t(key.n)] : V3{0, 0, 0});
                    b.any_uv |= key.t >= 0;
                    b.any_n |= key.n >= 0;
                    if (++verts > MAX_VERTICES)
                        fail("the model is too large");
                }
                poly.push_back(it->second);
            }
            for (size_t i = 2; i < poly.size(); ++i)
                b.part.idx.insert(b.part.idx.end(), {poly[0], poly[i - 1], poly[i]});
            tris += poly.size() - 2;
            if (tris > MAX_TRIANGLES)
                fail("the model is too large");
        }
    }
    for (auto& b : parts) {
        if (b.part.idx.empty())
            continue;
        if (!b.any_uv)
            b.part.uv.clear();
        if (!b.any_n)
            b.part.nrm.clear();
        if (auto it = mtls.find(b.part.material); it != mtls.end()) {
            const auto& m = it->second;
            b.part.colour = {to_srgb(m.kd[0]), to_srgb(m.kd[1]), to_srgb(m.kd[2])};
            if (!b.part.uv.empty())
                b.part.picture = picture(m.map);
            if (b.part.picture >= 0)
                b.part.colour = {255, 255, 255};
        }
        out.parts.push_back(std::move(b.part));
    }
    if (out.parts.empty())
        fail("there is no mesh in the OBJ");
    return out;
}

// ---------------------------------------------------------------- any
inline void finish(Source& s)
{
    // drop empty parts, make normals where there are none, turn round triangles facing against their normals
    s.parts.erase(std::remove_if(s.parts.begin(), s.parts.end(), [](const Part& p) { return p.idx.empty(); }), s.parts.end());
    for (auto& p : s.parts) {
        if (p.nrm.size() != p.pos.size() || std::all_of(p.nrm.begin(), p.nrm.end(), [](const V3& n) { return n[0] == 0 && n[1] == 0 && n[2] == 0; })) {
            p.nrm.assign(p.pos.size(), V3{0, 0, 0});
            for (size_t t = 0; t + 2 < p.idx.size(); t += 3) {
                const V3 f = cross(sub(p.pos[p.idx[t + 1]], p.pos[p.idx[t]]), sub(p.pos[p.idx[t + 2]], p.pos[p.idx[t]]));
                for (int k = 0; k < 3; ++k)
                    p.nrm[p.idx[t + size_t(k)]] = add(p.nrm[p.idx[t + size_t(k)]], f);
            }
            for (auto& n : p.nrm)
                n = unit(n);
        } else {
            for (size_t t = 0; t + 2 < p.idx.size(); t += 3) {
                const uint32_t a = p.idx[t], b = p.idx[t + 1], c = p.idx[t + 2];
                const V3 f = cross(sub(p.pos[b], p.pos[a]), sub(p.pos[c], p.pos[a]));
                const V3 n = add(add(p.nrm[a], p.nrm[b]), p.nrm[c]);
                if (dot(f, n) < 0)
                    std::swap(p.idx[t + 1], p.idx[t + 2]);
            }
        }
    }
}

inline Source read(const fs::path& path, const Job& job)
{
    const std::string ext = lower(u8(path.extension()));
    Source s;
    if (ext == ".glb" || ext == ".gltf" || ext == ".vrm")
        s = Gltf(path, job).run();
    else if (ext == ".obj")
        s = read_obj(path, job);
    else if (ext == ".fbx")
        fail("an .fbx is read through Blender first");
    else
        fail("the file is not a model Modmee reads (.glb, .gltf, .vrm, .obj or .fbx)");
    finish(s);
    if (s.parts.empty())
        fail("there is no mesh in the file");
    return s;
}

}  // namespace mgs::src
