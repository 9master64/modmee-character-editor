// SPDX-License-Identifier: GPL-3.0-only
// Contains code adapted from Vice City Studio (DVS-code, https://github.com/DVS-code/Vice-City-Studio, commit
// a4d5a7ef85ecdc10bc4aae551194da0930841b69, backend/src/garment.rs), GPL-3.0. See NOTICE-vicecitystudio.md.
// Modmee Garment Studio: fitting a garment to the lead's body.
//  1. Pose: bones of the source are told by their names and every vertex goes with them to where the body has that
//     joint (ported from Vice City Studio's garment.rs joint/ways/make, DVS-code, GPL-3.0). Garments without usable
//     bones are laid over the region of their kind by their boxes, in the file's units or resized; long sleeves held
//     out to the side are lowered onto the arm angle of the body.
//  2. The player's own adjustments: size, width, depth, length, position and turn, about the garment's middle.
//  3. Clearance: points inside or too near the body are pushed out along its surface normal, the push spread over the
//     garment's surface so it keeps its shape. Hats and glasses move as one piece.
//  4. Weights: each point follows the joints of the nearest body points of the same limb (a sleeve never follows the
//     hip beside it), smoothed over the garment; hats and glasses follow the head only.
#pragma once
#include "gs_colour.hpp"

namespace mgs::fit {
using namespace mgs::body;

// ---------------------------------------------------------------- bones by their names
inline std::optional<Key> joint(const std::string& full)
{
    std::string name = full;
    const auto cut = name.find_last_of(":|");
    if (cut != std::string::npos)
        name = name.substr(cut + 1);
    std::vector<std::string> ws(1);
    bool low = false;
    for (char c : name) {
        const bool alpha = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        const bool upper = c >= 'A' && c <= 'Z';
        if (!alpha || (upper && low))
            ws.emplace_back();
        if (alpha)
            ws.back() += char(upper ? c - 'A' + 'a' : c);
        low = c >= 'a' && c <= 'z';
    }
    int side = 0;
    static const char* const skip[] = {"skel", "bip", "bone", "def", "mixamorig", "cc", "base", "j", "c", "org", "jnt", "joint"};
    std::vector<std::string> kept;
    bool end_word = false;
    for (const auto& w : ws) {
        if (w == "l" || w == "left") {
            side = 1;
            continue;
        }
        if (w == "r" || w == "right") {
            side = 2;
            continue;
        }
        if (w.empty() || std::find_if(std::begin(skip), std::end(skip), [&](const char* s) { return w == s; }) != std::end(skip))
            continue;
        end_word |= w == "ik" || w == "end" || w == "nub";
        kept.push_back(w);
    }
    std::string all;
    for (const auto& w : kept)
        all += w;
    if (side == 0) {
        if (all.rfind("left", 0) == 0)
            side = 1;
        else if (all.rfind("right", 0) == 0)
            side = 2;
    }
    auto has = [&](std::initializer_list<const char*> list) {
        for (const char* w : list)
            if (all.find(w) != std::string::npos)
                return true;
        return false;
    };
    if (end_word || has({"twist", "corrective", "helper", "cloth", "dress", "skirt", "pole", "target", "prop", "roll", "thumb", "index", "middle", "ring",
                         "pinky", "little", "finger", "eye", "jaw", "breast", "hair", "acromion", "scapula"}))
        return std::nullopt;
    int found;
    if (has({"forearm", "lowerarm", "lowarm", "elbow"}))
        found = Forearm;
    else if (has({"shoulder", "clavicle", "collar"}))
        found = Clavicle;
    else if (has({"arm"}) && !has({"armature"}))
        found = Arm;
    else if (has({"hand", "wrist"}))
        found = Hand;
    else if (has({"thigh", "upleg", "upperleg"}) || (side > 0 && has({"hip"})))
        found = Thigh;
    else if (has({"calf", "shin", "knee", "leg"}))
        found = Calf;
    else if (has({"foot", "ankle"}))
        found = Foot;
    else if (has({"toe", "ball"}))
        found = Toe;
    else if (has({"pelvis", "hips", "hip"}))
        found = Hips;
    else if (has({"spine", "chest", "torso", "abdomen", "waist"}))
        found = Spine;
    else if (has({"neck"}))
        found = Neck;
    else if (has({"head"}))
        found = Head;
    else
        return std::nullopt;
    const bool paired = found == Clavicle || found == Arm || found == Forearm || found == Hand || found == Thigh || found == Calf || found == Foot || found == Toe;
    if (paired != (side > 0))
        return std::nullopt;
    return Key{found, side};
}

// ---------------------------------------------------------------- how each bone's part goes onto the body
struct Way {
    bool trunk = false;
    // limb
    V3 from{0, 0, 0}, to{0, 0, 0}, along{0, 0, 1};
    float lng = 1, wide = 1;
    M3 turn = straight();
    // trunk: start and end of the middle line, own width and depth
    std::pair<V3, V3> tf, tt;
    float deep = 1;
    V3 place(const V3& v) const
    {
        if (!trunk) {
            const V3 d = sub(v, from);
            const float a = dot(d, along);
            const V3 side = sub(d, mul(along, a));
            const V3 t = turned(turn, add(mul(side, wide), mul(along, a * lng)));
            return add(to, t);
        }
        const float h = tf.second[2] - tf.first[2];
        const float t = h != 0 ? (v[2] - tf.first[2]) / h : 0.f;
        const float tc = std::clamp(t, -0.3f, 1.2f);
        auto on = [&](const std::pair<V3, V3>& l, int k) { return l.first[size_t(k)] + (l.second[size_t(k)] - l.first[size_t(k)]) * tc; };
        return {on(tt, 0) + (v[0] - on(tf, 0)) * wide, on(tt, 1) + (v[1] - on(tf, 1)) * deep, tt.first[2] + (tt.second[2] - tt.first[2]) * t};
    }
    V3 direct(const V3& n) const { return trunk ? n : turned(turn, n); }
};
using Ways = std::map<Key, Way>;

inline std::optional<std::pair<V3, V3>> trunk_of(const Joints& j)
{
    auto get = [&](int a, int s) -> std::optional<V3> {
        auto it = j.find({a, s});
        if (it == j.end())
            return std::nullopt;
        return it->second;
    };
    auto pair = [&](int a) -> std::optional<V3> {
        auto l = get(a, 1), r = get(a, 2);
        if (!l || !r)
            return std::nullopt;
        return mid(*l, *r);
    };
    auto start = pair(Thigh);
    if (!start)
        start = get(Hips, 0);
    auto end = get(Neck, 0);
    if (!end)
        end = pair(Arm);
    if (!end)
        end = get(Head, 0);
    if (!start || !end)
        return std::nullopt;
    return std::make_pair(*start, *end);
}

inline std::optional<Ways> ways(const Joints& from, const Joints& to)
{
    const auto a = trunk_of(from), b = trunk_of(to);
    if (!a || !b)
        return std::nullopt;
    const float la = a->second[2] - a->first[2], lb = b->second[2] - b->first[2];
    if (std::fabs(la) < 1e-6f)
        return std::nullopt;
    auto get = [](const Joints& j, int x, int s, V3& out) {
        auto it = j.find({x, s});
        if (it == j.end())
            return false;
        out = it->second;
        return true;
    };
    double s0 = std::fabs(la), s1 = lb;
    for (auto [p, q] : {std::pair{Arm, Forearm}, std::pair{Forearm, Hand}, std::pair{Thigh, Calf}, std::pair{Calf, Foot}})
        for (int s : {1, 2}) {
            V3 fp, fq, tp, tq;
            if (get(from, p, s, fp) && get(from, q, s, fq) && get(to, p, s, tp) && get(to, q, s, tq))
                s0 += len(sub(fq, fp)), s1 += len(sub(tq, tp));
        }
    const float whole = float(s1 / s0);
    float wide = whole;
    {
        V3 fl, fr, tl, tr;
        if (get(from, Arm, 1, fl) && get(from, Arm, 2, fr) && get(to, Arm, 1, tl) && get(to, Arm, 2, tr) && len(sub(fl, fr)) > 1e-6f)
            wide = std::clamp(len(sub(tl, tr)) / len(sub(fl, fr)), whole * 0.85f, whole * 1.15f);
    }
    auto still = [&](const V3& at, const V3& there) {
        Way w;
        w.from = at, w.to = there, w.along = {0, 0, 1}, w.lng = whole, w.wide = whole;
        return w;
    };
    Ways out;
    Way middle;
    middle.trunk = true, middle.tf = *a, middle.tt = *b, middle.wide = wide, middle.deep = whole;
    out[{Hips, 0}] = middle, out[{Spine, 0}] = middle;
    for (int j : {Neck, Head}) {
        V3 x, y;
        if (get(from, j, 0, x) && get(to, j, 0, y))
            out[{j, 0}] = still(x, y);
    }
    for (int s : {1, 2}) {
        V3 x, y;
        if (get(from, Arm, s, x) && get(to, Arm, s, y))
            out[{Clavicle, s}] = still(x, y);
        struct Seg {
            int p, q;
            bool last;
        };
        for (const Seg g : {Seg{Arm, Forearm, false}, Seg{Forearm, Hand, true}, Seg{Thigh, Calf, false}, Seg{Calf, Foot, false}, Seg{Foot, Toe, true}}) {
            V3 xp, yp, xq, yq;
            if (!get(from, g.p, s, xp) || !get(to, g.p, s, yp) || !get(from, g.q, s, xq) || !get(to, g.q, s, yq))
                continue;
            const V3 d = sub(xq, xp), e = sub(yq, yp);
            if (len(d) < 1e-6f)
                continue;
            auto way = [&](const V3& f, const V3& t, float l) {
                Way w;
                w.from = f, w.to = t, w.along = unit(d), w.lng = l, w.wide = whole, w.turn = turn_to(d, e);
                return w;
            };
            out[{g.p, s}] = way(xp, yp, len(e) / len(d));
            if (g.last)
                out[{g.q, s}] = way(xq, yq, whole);
        }
        V3 fx, fy;
        if (!out.count({Foot, s}) && get(from, Foot, s, fx) && get(to, Foot, s, fy))
            out[{Foot, s}] = still(fx, fy);
    }
    return out;
}
inline const Way& way_for(const Ways& ways, Key j)
{
    for (int guard = 0; guard < 8; ++guard) {
        auto it = ways.find(j);
        if (it != ways.end())
            return it->second;
        switch (j.first) {
        case Hand: j = {Forearm, j.second}; break;
        case Forearm: j = {Arm, j.second}; break;
        case Arm: j = {Clavicle, j.second}; break;
        case Toe: j = {Foot, j.second}; break;
        case Foot: j = {Calf, j.second}; break;
        case Calf: j = {Thigh, j.second}; break;
        default: j = {Spine, 0};
        }
    }
    return ways.at({Spine, 0});
}
inline int limb_of_joint(Key j)
{
    switch (j.first) {
    case Arm: case Forearm: case Hand: return j.second;
    case Thigh: case Calf: case Foot: case Toe: return 2 + j.second;
    }
    return 0;
}

// ---------------------------------------------------------------- the plan's adjustments
struct Adjust {
    float size = 1, width = 1, depth = 1, length = 1;  // multipliers
    V3 offset{0, 0, 0};                                // metres: +x the wearer's left, -y forward, +z up
    float yaw = 0, pitch = 0, roll = 0;                // degrees
    bool identity() const
    {
        return size == 1 && width == 1 && depth == 1 && length == 1 && offset == V3{0, 0, 0} && yaw == 0 && pitch == 0 && roll == 0;
    }
};
inline void adjust(std::vector<V3>& pos, std::vector<V3>& nrm, const Adjust& a)
{
    if (a.identity() || pos.empty())
        return;
    const V3 c = box_of(pos.begin(), pos.end()).centre();
    const V3 s{a.size * a.width, a.size * a.depth, a.size * a.length};
    const M3 r = rot_euler(a.yaw, a.pitch, a.roll);
    for (size_t v = 0; v < pos.size(); ++v) {
        const V3 d = sub(pos[v], c);
        pos[v] = add(add(c, turned(r, V3{d[0] * s[0], d[1] * s[1], d[2] * s[2]})), a.offset);
        if (v < nrm.size())
            nrm[v] = unit(turned(r, V3{nrm[v][0] / std::max(1e-3f, s[0]), nrm[v][1] / std::max(1e-3f, s[1]), nrm[v][2] / std::max(1e-3f, s[2])}));
    }
}

// ---------------------------------------------------------------- automatic placement
struct Placement {
    bool posed = false;
    std::vector<std::string> notes;
};
// glTF axes (y up, facing +z) -> the clothing mesh space (z up, facing -y)
inline V3 to_clothing(const V3& v) { return {v[0], -v[2], v[1]}; }

inline Placement pose(Work& w, const src::Source& s, const Body& body)
{
    Placement r;
    if (!w.skinned || s.bones.empty())
        return r;
    std::vector<std::optional<Key>> own(s.bones.size());
    Joints from;
    for (size_t b = 0; b < s.bones.size(); ++b) {
        own[b] = joint(s.bones[b].name);
        if (own[b] && !from.count(*own[b]))
            from[*own[b]] = to_clothing(s.bones[b].at);
    }
    const auto ways_ = ways(from, body.joints);
    if (!ways_) {
        r.notes.push_back("bones not recognised: fitted by size instead");
        return r;
    }
    std::vector<Key> known(s.bones.size(), Key{Spine, 0});
    for (size_t b = 0; b < s.bones.size(); ++b) {
        int i = int(b);
        for (size_t guard = 0; guard <= s.bones.size() && i >= 0; ++guard) {
            if (own[size_t(i)]) {
                known[b] = *own[size_t(i)];
                break;
            }
            i = s.bones[size_t(i)].parent;
        }
    }
    w.limb.assign(w.pos.size(), -1);
    for (size_t v = 0; v < w.pos.size(); ++v) {
        float sum = 0;
        for (int k = 0; k < 8; ++k)
            sum += w.sw[v][size_t(k)];
        if (sum <= 0) {
            const Way& m = way_for(*ways_, {Spine, 0});
            w.pos[v] = m.place(w.pos[v]);
            w.nrm[v] = m.direct(w.nrm[v]);
            continue;
        }
        V3 q{0, 0, 0}, d{0, 0, 0};
        float votes[5] = {0, 0, 0, 0, 0};
        for (int k = 0; k < 8; ++k) {
            const float wt = w.sw[v][size_t(k)];
            if (wt <= 0 || w.sj[v][size_t(k)] >= known.size())
                continue;
            const Key j = known[w.sj[v][size_t(k)]];
            const Way& m = way_for(*ways_, j);
            q = add(q, mul(m.place(w.pos[v]), wt / sum));
            d = add(d, mul(m.direct(w.nrm[v]), wt / sum));
            votes[limb_of_joint(j)] += wt;
        }
        w.pos[v] = q;
        w.nrm[v] = unit(d);
        w.limb[v] = int8_t(std::max_element(votes, votes + 5) - votes);
    }
    r.posed = true;
    r.notes.push_back("fitted by its bones (" + std::to_string(from.size()) + " joints recognised)");
    return r;
}

// the body's region for a kind: (box the garment should take, the side it hangs from)
struct Target {
    Box box;
    enum Anchor { Top, Bottom, Centre } anchor = Top;
    int axis = 2;  // the extent compared for units: 0 width, 1 depth, 2 height
};
inline Target target(Kind k, const Body& b)
{
    auto j = [&](int a, int s) { auto it = b.joints.find({a, s}); return it == b.joints.end() ? V3{0, 0, 0} : it->second; };
    Target t;
    const float neck = j(Neck, 0)[2], hip = j(Thigh, 1)[2], knee = j(Calf, 1)[2], ankle = j(Foot, 1)[2];
    const float head_top = b.top, head_w = 0.17f * (b.sex == 2 ? 0.93f : 1.f);
    switch (k) {
    case Kind::Top:
    case Kind::Vest:
        t.box.add({-b.chest_hw - 0.04f, -0.15f, hip - 0.02f});
        t.box.add({b.chest_hw + 0.04f, 0.15f, neck + 0.04f});
        break;
    case Kind::Full:
        t.box.add({-b.chest_hw - 0.06f, -0.16f, knee - 0.05f});
        t.box.add({b.chest_hw + 0.06f, 0.16f, neck + 0.04f});
        break;
    case Kind::Bottom:
        t.box.add({-b.hip_hw - 0.04f, -0.14f, ankle});
        t.box.add({b.hip_hw + 0.04f, 0.14f, hip + 0.12f});
        break;
    case Kind::Shoes:
        t.box.add({j(Foot, 2)[0] - 0.06f, -0.20f, b.floor});
        t.box.add({j(Foot, 1)[0] + 0.06f, 0.09f, ankle + 0.06f});
        t.anchor = Target::Bottom;
        t.axis = 1;
        break;
    case Kind::Hat:
        t.box.add({-head_w * 0.62f, -0.14f, head_top - 0.12f});
        t.box.add({head_w * 0.62f, 0.12f, head_top + 0.03f});
        t.anchor = Target::Bottom;
        t.axis = 0;
        break;
    case Kind::Glasses:
        t.box.add({-head_w * 0.55f, -0.13f, j(Head, 0)[2] + 0.045f});
        t.box.add({head_w * 0.55f, -0.06f, j(Head, 0)[2] + 0.095f});
        t.anchor = Target::Centre;
        t.axis = 0;
        break;
    case Kind::Bag:
        t.box.add({-0.17f, 0.10f, j(Spine, 0)[2] - 0.22f});
        t.box.add({0.17f, 0.32f, neck - 0.02f});
        t.anchor = Target::Centre;
        break;
    default: break;
    }
    return t;
}

inline Placement by_box(Work& w, Kind kind, const Body& body)
{
    Placement r;
    if (w.pos.empty())
        return r;
    const Target t = target(kind, body);
    const Box g = box_of(w.pos.begin(), w.pos.end());
    const float have = g.size()[size_t(t.axis)], want = t.box.size()[size_t(t.axis)];
    if (!(have > 1e-9f))
        fail("the chosen meshes are flat or empty");
    const float same = want / have;
    float k = same;
    bool unit_found = false;
    for (float u : {1.f, 0.01f, 0.0254f, 0.1f, 0.001f})
        if (same / u >= 0.55f && same / u < 1.8f) {
            k = u, unit_found = true;
            break;
        }
    r.notes.push_back(unit_found ? (k == 1.f ? "size kept (metres)" : k == 0.01f ? "size kept (centimetres)" : k == 0.0254f ? "size kept (inches)" : "size kept (file units)")
                                 : "resized to the body (" + fmt("%.0f", double(same * 100)) + "%)");
    const V3 a = g.centre(), b = t.box.centre();
    float from = g.hi[2], to = t.box.hi[2];
    if (t.anchor == Target::Bottom)
        from = g.lo[2], to = t.box.lo[2];
    else if (t.anchor == Target::Centre)
        from = a[2], to = b[2];
    for (auto& p : w.pos)
        p = {b[0] + (p[0] - a[0]) * k, b[1] + (p[1] - a[1]) * k, to + (p[2] - from) * k};
    // shoes: one shoe -> a mirrored pair; a pair -> spread to the feet
    if (kind == Kind::Shoes) {
        const Box s = box_of(w.pos.begin(), w.pos.end());
        std::vector<float> xs;
        for (const auto& p : w.pos)
            xs.push_back(p[0]);
        std::sort(xs.begin(), xs.end());
        float gap = 0;
        for (size_t i = 1; i < xs.size(); ++i)
            if (xs[i - 1] < s.centre()[0] && xs[i] > s.centre()[0])
                gap = std::max(gap, xs[i] - xs[i - 1]);
        const float lx = body.joints.at({Foot, 1})[0], rx = body.joints.at({Foot, 2})[0];
        if (gap < 0.02f && s.size()[0] < 0.7f * s.size()[1]) {
            const size_t n = w.pos.size(), nt = w.idx.size();
            const float cx = s.centre()[0];
            for (size_t v = 0; v < n; ++v) {
                w.pos[v][0] = lx + (w.pos[v][0] - cx);
                V3 m = w.pos[v];
                m[0] = rx - (w.pos[v][0] - lx);
                w.pos.push_back(m);
                V3 nm = w.nrm[v];
                nm[0] = -nm[0];
                w.nrm.push_back(nm);
                if (!w.uv.empty())
                    w.uv.push_back(w.uv[v]);
                w.part.push_back(w.part[v]);
                if (w.skinned)
                    w.sj.push_back(w.sj[v]), w.sw.push_back(w.sw[v]);
                if (!w.limb.empty())
                    w.limb.push_back(w.limb[v]);
            }
            for (size_t i = 0; i + 2 < nt; i += 3)
                w.idx.insert(w.idx.end(), {uint32_t(w.idx[i] + n), uint32_t(w.idx[i + 2] + n), uint32_t(w.idx[i + 1] + n)});
            for (size_t i = 0; i < nt / 3; ++i)
                if (i < w.tri_colour.size())
                    w.tri_colour.push_back(w.tri_colour[i]);
            r.notes.push_back("one shoe: mirrored into a pair");
        } else if (gap >= 0.02f) {
            const float cx = s.centre()[0];
            float lc = 0, rc = 0;
            int ln = 0, rn = 0;
            for (const auto& p : w.pos)
                (p[0] > cx ? (lc += p[0], ++ln) : (rc += p[0], ++rn));
            lc /= std::max(1, ln), rc /= std::max(1, rn);
            for (auto& p : w.pos)
                p[0] += p[0] > cx ? lx - lc : rx - rc;
        }
    }
    // tops: long sleeves held out (a T pose) are lowered onto the body's arm angle
    if ((kind == Kind::Top || kind == Kind::Full || kind == Kind::Vest) && body.joints.count({Arm, 1})) {
        for (int side : {1, 2}) {
            const float sx = side == 1 ? 1.f : -1.f;
            const V3 sh = body.joints.at({Arm, side}), el = body.joints.at({Forearm, side});
            const float target_down = std::atan2(sh[2] - el[2], std::fabs(el[0] - sh[0]));
            const float pivot_x = sx * (body.chest_hw + 0.02f);
            double cx = 0, cz = 0;
            int n = 0;
            for (const auto& p : w.pos)
                if (p[0] * sx > std::fabs(pivot_x) + 0.10f && p[2] > sh[2] - 0.25f)
                    cx += p[0] * sx, cz += p[2], ++n;
            if (n < 8)
                continue;
            cx /= n, cz /= n;
            const float have_down = std::atan2(float(sh[2] - cz), float(cx - std::fabs(pivot_x)));
            const float turn = target_down - have_down;
            if (turn < 0.17f)  // within 10 degrees: leave it
                continue;
            const V3 pivot{pivot_x, 0, sh[2]};
            for (size_t v = 0; v < w.pos.size(); ++v) {
                const float out = (w.pos[v][0] * sx - std::fabs(pivot_x)) / 0.08f;
                if (out <= 0)
                    continue;
                const float a = turn * std::clamp(out, 0.f, 1.f);
                const float dx = (w.pos[v][0] - pivot[0]) * sx, dz = w.pos[v][2] - pivot[2];
                const float c = std::cos(a), sn = std::sin(a);
                w.pos[v][0] = pivot[0] + sx * (dx * c + dz * sn);
                w.pos[v][2] = pivot[2] + (-dx * sn + dz * c);
                const float nx = w.nrm[v][0] * sx, nz = w.nrm[v][2];
                w.nrm[v][0] = sx * (nx * c + nz * sn);
                w.nrm[v][2] = -nx * sn + nz * c;
            }
            r.notes.push_back(std::string(side == 1 ? "left" : "right") + " sleeve lowered by " + fmt("%.0f", double(turn * 57.2958f)) + " degrees");
        }
    }
    return r;
}

// limbs for weights when no bones told them: by the kind and where the point lies on the body
inline void limbs_by_place(Work& w, Kind kind, const Body& body)
{
    w.limb.assign(w.pos.size(), int8_t(-1));
    auto j = [&](int a, int s) { return body.joints.at({a, s}); };
    const float hip = j(Thigh, 1)[2];
    for (size_t v = 0; v < w.pos.size(); ++v) {
        const V3& p = w.pos[v];
        const int side = p[0] >= 0 ? 1 : 2;
        switch (kind) {
        case Kind::Top:
        case Kind::Vest:
            w.limb[v] = int8_t(std::fabs(p[0]) > std::max(body.chest_hw, body.shoulder_hw * 0.9f) + 0.03f && p[2] > hip ? side : 0);
            break;
        case Kind::Full: w.limb[v] = int8_t(p[2] > hip ? (std::fabs(p[0]) > body.chest_hw + 0.05f ? side : 0) : -1); break;
        case Kind::Bottom: w.limb[v] = int8_t(p[2] < hip - 0.06f ? 2 + side : 0); break;
        case Kind::Shoes: w.limb[v] = int8_t(2 + side); break;
        case Kind::Bag: w.limb[v] = 0; break;
        default: break;
        }
    }
}

// ---------------------------------------------------------------- clearance
struct Clearance {
    int pushed = 0, inside_after = 0;
    float max_push = 0, min_gap = 1e9f;
};
inline Clearance push_out(Work& w, const Grid& grid, Kind kind, const Job& job, float clear = 0.0035f, float gap = 0.0055f)
{
    Clearance c;
    std::vector<V3> P(w.nweld, V3{0, 0, 0});
    std::vector<V3> N(w.nweld, V3{0, 0, 0});
    for (size_t v = 0; v < w.pos.size(); ++v)
        P[w.weld[v]] = w.pos[v], N[w.weld[v]] = add(N[w.weld[v]], w.nrm[v]);
    const std::vector<V3> start = P;
    if (rigid(kind)) {
        // one piece: move it up (a hat) or forward (glasses) until nothing is inside
        const V3 dir = kind == Kind::Hat ? V3{0, 0, 1} : V3{0, -1, 0};
        float most = 0;
        for (int round = 0; round < 8; ++round) {
            float need = 0;
            for (const auto& p : P) {
                const auto h = grid.closest(p, 0.08f);
                if (h.tri >= 0 && h.sd < clear)
                    need = std::max(need, (gap - h.sd) / std::max(0.25f, std::fabs(dot(h.n, dir))));
            }
            if (need <= 0)
                break;
            need = std::min(need, 0.05f);
            for (auto& p : P)
                p = add(p, mul(dir, need));
            most += need;
        }
        c.max_push = most;
    } else {
        std::vector<std::vector<uint32_t>> nb(w.nweld);
        for (const auto& e : welded_edges(w))
            nb[e.first].push_back(e.second), nb[e.second].push_back(e.first);
        for (int round = 0; round < 8; ++round) {
            job.check();
            std::vector<V3> d(w.nweld, V3{0, 0, 0});
            std::vector<char> fixed(w.nweld, 0);
            int bad = 0;
            for (uint32_t i = 0; i < w.nweld; ++i) {
                const auto h = grid.closest(P[i], 0.15f);
                if (h.tri < 0 || h.sd >= clear)
                    continue;
                // a point deep inside (more than 12 cm) is a wrong placement, not a clearance problem
                if (h.sd < -0.12f)
                    continue;
                d[i] = mul(h.n, gap - h.sd);
                fixed[i] = 1;
                ++bad;
            }
            if (!bad)
                break;
            c.pushed = std::max(c.pushed, bad);
            // spread the push to the neighbours (Jacobi), keeping the pushed points' own moves
            for (int it = 0; it < 10; ++it) {
                std::vector<V3> nd = d;
                for (uint32_t i = 0; i < w.nweld; ++i) {
                    if (fixed[i] || nb[i].empty())
                        continue;
                    V3 s{0, 0, 0};
                    for (uint32_t q : nb[i])
                        s = add(s, d[q]);
                    nd[i] = mul(s, 0.92f / float(nb[i].size()));
                }
                d.swap(nd);
            }
            for (uint32_t i = 0; i < w.nweld; ++i)
                P[i] = add(P[i], d[i]);
        }
    }
    for (uint32_t i = 0; i < w.nweld; ++i) {
        c.max_push = std::max(c.max_push, len(sub(P[i], start[i])));
        const auto h = grid.closest(P[i], 0.1f);
        if (h.tri >= 0) {
            c.min_gap = std::min(c.min_gap, h.sd);
            c.inside_after += h.sd < 0;
        }
    }
    for (size_t v = 0; v < w.pos.size(); ++v)
        w.pos[v] = P[w.weld[v]];
    return c;
}

// ---------------------------------------------------------------- weights
struct Skin {
    std::vector<std::array<uint32_t, 4>> joint;  // per vertex, joint ids
    std::vector<std::array<float, 4>> weight;    // sum 1
};
inline uint32_t head_joint(const Body& b)
{
    // the joint with the most weight on the back of the crown (autokit.skinning for hats and glasses)
    std::map<uint32_t, double> mass;
    for (size_t v = 0; v < b.pos.size(); ++v)
        if (b.region[v] == HeadRegion && b.pos[v][2] > b.top - 0.075f && b.pos[v][1] > 0)
            for (int k = 0; k < 4; ++k)
                mass[b.joint[v][size_t(k)]] += b.weight[v][size_t(k)];
    uint32_t best = joaat("BM_Head");
    double most = 0;
    for (const auto& [j, m] : mass)
        if (m > most && j)
            most = m, best = j;
    return best;
}
inline Skin weigh(const Work& w, const Body& body, const Grid& grid, Kind kind, const Job& job)
{
    Skin s;
    s.joint.resize(w.pos.size());
    s.weight.resize(w.pos.size());
    if (rigid(kind)) {
        const uint32_t h = head_joint(body);
        for (size_t v = 0; v < w.pos.size(); ++v)
            s.joint[v] = {h, 0, 0, 0}, s.weight[v] = {1, 0, 0, 0};
        return s;
    }
    // per welded point: a sparse map joint -> weight
    std::vector<std::vector<std::pair<uint32_t, float>>> field(w.nweld);
    std::vector<V3> P(w.nweld), N(w.nweld, V3{0, 0, 0});
    std::vector<int> L(w.nweld, -1);
    for (size_t v = 0; v < w.pos.size(); ++v) {
        P[w.weld[v]] = w.pos[v];
        N[w.weld[v]] = add(N[w.weld[v]], w.nrm[v]);
        if (v < w.limb.size() && w.limb[v] >= 0)
            L[w.weld[v]] = w.limb[v];
    }
    // (no "near" or "far" names: Windows headers define them as macros)
    std::vector<std::pair<float, uint32_t>> found;
    for (uint32_t i = 0; i < w.nweld; ++i) {
        if ((i & 1023) == 0)
            job.check();
        const V3 n = unit(N[i]);
        grid.nearest(P[i], 16, 0.35f, found);
        if (found.empty())
            grid.nearest(P[i], 16, 1.5f, found);
        std::vector<std::pair<float, uint32_t>> best;
        for (const auto& [d2, bv] : found) {
            float cost = d2 + 0.0004f * (1.f - dot(n, body.nrm[bv]));
            const int bl = body.limb(bv);
            if (L[i] >= 0 && L[i] != bl)
                cost += (L[i] == 0 || bl == 0) ? 0.0025f : 0.25f;
            best.push_back({cost, bv});
        }
        std::sort(best.begin(), best.end());
        if (best.size() > 4)
            best.resize(4);
        std::map<uint32_t, float> sum;
        for (const auto& [cost, bv] : best)
            for (int k = 0; k < 4; ++k)
                if (body.weight[bv][size_t(k)] > 0)
                    sum[body.joint[bv][size_t(k)]] += body.weight[bv][size_t(k)] / (cost + 1e-5f);
        double total = 0;
        for (const auto& x : sum)
            total += x.second;
        for (const auto& [j, x] : sum)
            if (total > 0)
                field[i].push_back({j, float(x / total)});
    }
    // smooth twice over the garment (a seam never gets a step), within one limb
    {
        std::vector<std::vector<uint32_t>> nb(w.nweld);
        for (const auto& e : welded_edges(w))
            if (L[e.first] == L[e.second] || L[e.first] < 0 || L[e.second] < 0)
                nb[e.first].push_back(e.second), nb[e.second].push_back(e.first);
        for (int pass = 0; pass < 2; ++pass) {
            auto next = field;
            for (uint32_t i = 0; i < w.nweld; ++i) {
                if (nb[i].empty())
                    continue;
                std::map<uint32_t, float> m;
                for (const auto& [j, x] : field[i])
                    m[j] += 0.5f * x;
                for (uint32_t q : nb[i])
                    for (const auto& [j, x] : field[q])
                        m[j] += 0.5f * x / float(nb[i].size());
                next[i].assign(m.begin(), m.end());
            }
            field.swap(next);
        }
    }
    for (size_t v = 0; v < w.pos.size(); ++v) {
        auto f = field[w.weld[v]];
        std::sort(f.begin(), f.end(), [](auto& a, auto& b) { return a.second != b.second ? a.second > b.second : a.first < b.first; });
        if (f.size() > 4)
            f.resize(4);
        float t = 0;
        for (const auto& x : f)
            t += x.second;
        for (size_t k = 0; k < f.size(); ++k)
            s.joint[v][k] = f[k].first, s.weight[v][k] = t > 0 ? f[k].second / t : 0;
        if (f.empty())
            s.joint[v] = {joaat("SKEL_Pelvis"), 0, 0, 0}, s.weight[v] = {1, 0, 0, 0};
    }
    return s;
}

// ---------------------------------------------------------------- lighter, when too many triangles
// Merge points within a grid cell (same region, same welded side), drop the triangles that collapse.
inline void lighten(Work& w, Skin& skin, size_t most, const Job& job)
{
    if (w.triangles() <= most)
        return;
    const Box b = box_of(w.pos.begin(), w.pos.end());
    if (!(b.most() > 1e-6f) || !std::isfinite(b.most()))
        fail("the garment is flat or empty");
    float lo = b.most() / 2000.f, hi = b.most() / 10.f;
    std::vector<uint32_t> best_map;
    size_t best_count = 0;
    for (int iter = 0; iter < 18; ++iter) {
        job.check();
        const float cell = (lo + hi) / 2;
        std::unordered_map<uint64_t, uint32_t> key;
        std::vector<uint32_t> map(w.pos.size());
        for (size_t v = 0; v < w.pos.size(); ++v) {
            uint64_t k = uint64_t(w.region.empty() ? 0 : w.region[v]) + 1469598103934665603ull;
            for (int a = 0; a < 3; ++a)
                k = (k ^ uint64_t(int64_t(std::floor((w.pos[v][size_t(a)] - b.lo[size_t(a)]) / cell)))) * 1099511628211ull;
            auto it = key.find(k);
            if (it == key.end())
                it = key.emplace(k, uint32_t(key.size())).first;
            map[v] = it->second;
        }
        size_t count = 0;
        for (size_t t = 0; t + 2 < w.idx.size(); t += 3) {
            const uint32_t a = map[w.idx[t]], c = map[w.idx[t + 1]], d = map[w.idx[t + 2]];
            count += a != c && c != d && a != d;
        }
        if (count <= most) {
            best_map = map, best_count = count, hi = cell;
        } else
            lo = cell;
    }
    if (best_map.empty() || !best_count)
        fail("the garment cannot be made light enough: choose fewer meshes");
    const uint32_t n = 1 + *std::max_element(best_map.begin(), best_map.end());
    Work o;
    o.any_uv = w.any_uv, o.skinned = false;
    o.pos.assign(n, V3{0, 0, 0});
    o.nrm.assign(n, V3{0, 0, 0});
    o.uv.assign(n, V2{0, 0});
    o.part.assign(n, 0);
    o.limb.assign(n, -1);
    o.region.assign(n, 0);
    std::vector<int> count(n, 0);
    std::vector<std::map<uint32_t, float>> wmap(n);
    for (size_t v = 0; v < w.pos.size(); ++v) {
        const uint32_t m = best_map[v];
        o.pos[m] = add(o.pos[m], w.pos[v]);
        o.nrm[m] = add(o.nrm[m], w.nrm[v]);
        if (!count[m]) {
            o.uv[m] = w.uv.empty() ? V2{0, 0} : w.uv[v];
            o.part[m] = w.part[v];
            o.limb[m] = v < w.limb.size() ? w.limb[v] : int8_t(-1);
            o.region[m] = w.region.empty() ? 0 : w.region[v];
        }
        ++count[m];
        for (int k = 0; k < 4; ++k)
            if (skin.weight[v][size_t(k)] > 0)
                wmap[m][skin.joint[v][size_t(k)]] += skin.weight[v][size_t(k)];
    }
    Skin s2;
    s2.joint.resize(n), s2.weight.resize(n);
    for (uint32_t m = 0; m < n; ++m) {
        if (count[m])
            o.pos[m] = mul(o.pos[m], 1.f / float(count[m]));
        o.nrm[m] = unit(o.nrm[m]);
        std::vector<std::pair<uint32_t, float>> f(wmap[m].begin(), wmap[m].end());
        std::sort(f.begin(), f.end(), [](auto& a, auto& b) { return a.second > b.second; });
        if (f.size() > 4)
            f.resize(4);
        float t = 0;
        for (const auto& x : f)
            t += x.second;
        for (size_t k = 0; k < f.size(); ++k)
            s2.joint[m][k] = f[k].first, s2.weight[m][k] = t > 0 ? f[k].second / t : 0;
    }
    std::set<std::array<uint32_t, 3>> seen;
    for (size_t t = 0; t + 2 < w.idx.size(); t += 3) {
        const uint32_t a = best_map[w.idx[t]], c = best_map[w.idx[t + 1]], d = best_map[w.idx[t + 2]];
        if (a == c || c == d || a == d)
            continue;
        std::array<uint32_t, 3> key{a, c, d};
        std::rotate(key.begin(), std::min_element(key.begin(), key.end()), key.end());
        if (!seen.insert(key).second)
            continue;
        o.idx.insert(o.idx.end(), {a, c, d});
        o.tri_colour.push_back(t / 3 < w.tri_colour.size() ? w.tri_colour[t / 3] : std::array<uint8_t, 3>{160, 160, 160});
    }
    // drop the points no triangle uses
    std::vector<uint32_t> keep(n, UINT32_MAX);
    Work c;
    c.any_uv = o.any_uv;
    Skin s3;
    for (auto& i : o.idx) {
        if (keep[i] == UINT32_MAX) {
            keep[i] = uint32_t(c.pos.size());
            c.pos.push_back(o.pos[i]), c.nrm.push_back(o.nrm[i]), c.uv.push_back(o.uv[i]), c.part.push_back(o.part[i]);
            c.limb.push_back(o.limb[i]), c.region.push_back(o.region[i]);
            s3.joint.push_back(s2.joint[i]), s3.weight.push_back(s2.weight[i]);
        }
        c.idx.push_back(keep[i]);
    }
    c.tri_colour = std::move(o.tri_colour);
    w = std::move(c);
    skin = std::move(s3);
    weld(w);
}

}  // namespace mgs::fit
