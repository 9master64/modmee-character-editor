// ------------------------------------------------------------------------------------------------
// facemesh.inc - the protagonists' head meshes in the game's memory: found here, reshaped by the face sliders
// (sculpt.inc).
// The face skin is not on bones: the game moves it with its own blendshape network on top of the head mesh's
// positions. So a jaw or a nose can only be reshaped in the head mesh itself. Heads of the protagonists' kind
// are 64 KiB-aligned mesh blobs in the game's memory (u32 0x4042, stream table, base f32x3 at +0x60, step f32x3
// at +0x70, positions 8 bytes each from +0x80: x, y 24-bit, z 16-bit).
// ------------------------------------------------------------------------------------------------
constexpr uint64_t FM_SIG_L0 = 0x03d6c42600004042ull;  // stream table start of the protagonists' LOD0 heads
struct FmBlob {
    uintptr_t at = 0;
    uint32_t n = 0;  // vertices
    float base[3] = {}, step[3] = {};
    uint64_t nrm8 = 0;  // first 8 bytes of the normal stream (names the head)
};
struct FmFind {
    std::atomic<int> state{0};  // 0 idle, 1 running, 2 done
    HANDLE th = nullptr;
    std::vector<FmBlob> found;
    double gb = 0, secs = 0;
    bool say = false;  // asked by the command: list what was found
};
FmFind g_fmf;
std::vector<FmBlob> g_fm_blobs;
uint64_t g_fm_scan = 0;

const char* fm_name(uint64_t nrm8)
{
    switch (nrm8) {
    case 0x818109dcbfe01a02ull: return "Jason (player_story000_01_head)";
    case 0x801281ed23f92389ull:
    case 0x801281edbef24a2bull: return "Lucia (player_story000_00_head)";
    default: return "?";
    }
}
bool fm_parse(uintptr_t at, const uint8_t* b, FmBlob& o)
{
    uint32_t w0;
    memcpy(&w0, b, 4);
    if (w0 != 0x4042)
        return false;
    o.at = at;
    memcpy(o.base, b + 0x60, 12);
    memcpy(o.step, b + 0x70, 12);
    uint32_t mn = 0xFFFFFFFF;  // vertex count: positions run from 0x80 to the next stream
    for (int s = 1; s < 23; ++s) {
        uint32_t v;
        memcpy(&v, b + s * 4, 4);
        const uint32_t off = (v >> 8) * 2;
        if (v && s * 4 < 0x5c && off > 0x80 && off < mn)
            mn = off;
    }
    if (mn == 0xFFFFFFFF)
        return false;
    o.n = (mn - 0x80) / 8;
    uint32_t v2;
    memcpy(&v2, b + 2 * 4, 4);  // slot 2 = normals
    const uint32_t noff = (v2 >> 8) * 2;
    o.nrm8 = 0;
    SIZE_T got = 0;
    ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(at + noff), &o.nrm8, 8, &got);
    return o.n > 0 && o.n < 200000;
}
DWORD WINAPI fm_find_thread(void*)
{
    FmFind& J = g_fmf;
    LARGE_INTEGER t0, t1, qf;
    QueryPerformanceFrequency(&qf);
    QueryPerformanceCounter(&t0);
    const HANDLE me = GetCurrentProcess();
    uintptr_t a = 0x10000;
    MEMORY_BASIC_INFORMATION mbi{};
    uint64_t total = 0;
    while (VirtualQuery(reinterpret_cast<const void*>(a), &mbi, sizeof mbi) == sizeof mbi && J.found.size() < 64) {
        const uintptr_t base = reinterpret_cast<uintptr_t>(mbi.BaseAddress), end = base + mbi.RegionSize;
        const bool ok = mbi.State == MEM_COMMIT && !(mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) && (mbi.Protect & 0xFF) != 0;
        if (ok)
            for (uintptr_t p = (base + 0xFFFF) & ~uintptr_t(0xFFFF); p + 0x80 <= end; p += 0x10000) {
                uint64_t v = 0;
                SIZE_T got = 0;
                if (!ReadProcessMemory(me, reinterpret_cast<const void*>(p), &v, 8, &got) || got != 8)
                    continue;
                total += 8;
                if (v != FM_SIG_L0)
                    continue;
                uint8_t hdr[0x80];
                if (!ReadProcessMemory(me, reinterpret_cast<const void*>(p), hdr, sizeof hdr, &got) || got != sizeof hdr)
                    continue;
                FmBlob b;
                if (fm_parse(p, hdr, b))
                    J.found.push_back(b);
            }
        if (end <= a)
            break;
        a = end;
    }
    QueryPerformanceCounter(&t1);
    J.gb = total / 1073741824.0;
    J.secs = double(t1.QuadPart - t0.QuadPart) / double(qf.QuadPart);
    J.state.store(2);
    return 0;
}
// The face sliders' heads: 0 Lucia, 1 Jason. orig = the game's own position words, cur = ours while they are in.
struct FmHead {
    uintptr_t at = 0;
    uint32_t n = 0;
    float base[3] = {}, step[3] = {};
    std::vector<uint64_t> orig, cur;
    std::vector<double> P;      // orig decoded: model X, Y, Z per vertex
    std::vector<float> applied; // the slider values cur was made from
    bool mine = false;          // cur is in the game's memory
    // A presentation belongs to this stream and actor, including a reset.
    // Dropping the head discards any pending request with it.
    struct {
        uintptr_t actor = 0;
        double visit = 0;
        uint32_t load = 0;
        bool pending = false;
    } display;
};
FmHead g_fmh[2];
const char* FM_WHO[2] = {"Lucia", "Jason"};
bool fm_read(uintptr_t a, void* dst, size_t n)
{
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(a), dst, n, &got) && got == n;
}
void fm_dec(uint64_t q, uint32_t& a, uint32_t& b, uint32_t& c)
{
    a = static_cast<uint32_t>((((q >> 16) & 0xffff) << 8) | (q & 0xff));
    b = static_cast<uint32_t>((((q >> 32) & 0xffff) << 8) | ((q >> 8) & 0xff));
    c = static_cast<uint32_t>(q >> 48);
}
uint64_t fm_enc(uint32_t a, uint32_t b, uint32_t c)
{
    return (uint64_t(a >> 8) << 16) | uint64_t(a & 0xff) | (uint64_t((b >> 8) & 0xffff) << 32) | (uint64_t(b & 0xff) << 8) | (uint64_t(c & 0xffff) << 48);
}
// slot order in the words: slot 0 = model Z (up), slot 1 = Y (the face looks to -Y), slot 2 = X (side)
void fm_decode_all(FmHead& h)
{
    h.P.resize(size_t(h.n) * 3);
    for (uint32_t i = 0; i < h.n; ++i) {
        uint32_t a, b, c;
        fm_dec(h.orig[i], a, b, c);
        h.P[3 * i + 0] = double(h.base[2]) + double(h.step[2]) * c;
        h.P[3 * i + 1] = double(h.base[1]) + double(h.step[1]) * b;
        h.P[3 * i + 2] = double(h.base[0]) + double(h.step[0]) * a;
    }
}
uint64_t fm_encode(const FmHead& h, double x, double y, double z)
{
    auto q = [](double v, double base, double step, double hi) {
        const double t = std::round((v - base) / step);
        return static_cast<uint32_t>(t < 0 ? 0 : t > hi ? hi : t);
    };
    return fm_enc(q(z, h.base[0], h.step[0], 16777215.0), q(y, h.base[1], h.step[1], 16777215.0), q(x, h.base[2], h.step[2], 65535.0));
}
// the blob still holds the same head (stream table, size and box)
bool fm_head_there(const FmHead& h)
{
    uint8_t hdr[0x80];
    if (!h.at || !fm_read(h.at, hdr, sizeof hdr))
        return false;
    FmBlob b;
    uint64_t sig;
    memcpy(&sig, hdr, 8);
    return sig == FM_SIG_L0 && fm_parse(h.at, hdr, b) && b.n == h.n && !memcmp(b.base, h.base, 12) && !memcmp(b.step, h.step, 12);
}
bool fm_take(FmHead& h, const FmBlob& b)
{
    FmHead t;
    t.at = b.at, t.n = b.n;
    memcpy(t.base, b.base, 12), memcpy(t.step, b.step, 12);
    t.orig.resize(b.n);
    if (!fm_read(b.at + 0x80, t.orig.data(), size_t(b.n) * 8))
        return false;
    fm_decode_all(t);
    h = std::move(t);
    return true;
}
// Which head is whose is not told by the head itself: every head of this kind has the same layout, and the first normals
// only tell a man's from a woman's (12-10: with a look on, "Lucia's head" was whichever woman's head was in memory and
// "Jason's" his own, which nobody showed - the sliders did nothing). The head a character's sliders shape is the one the
// body in the editor (or the played body) wears, found from that body: fm_ped_head / fm_head_route below.
// After a search: a head the search no longer lists is gone (the game unloaded it).
void fm_assign_heads()
{
    for (int w = 0; w < 2; ++w) {
        FmHead& h = g_fmh[w];
        if (!h.at)
            continue;
        if (std::none_of(g_fm_blobs.begin(), g_fm_blobs.end(), [&](const FmBlob& x) { return x.at == h.at; })) {
            logf("face mesh: the head %s showed is no longer where it was (%p) - left alone", FM_WHO[w], reinterpret_cast<void*>(h.at));
            h = FmHead{};
        }
    }
}
void fm_find_start(bool say)
{
    if (g_fmf.state.load() != 0)
        return;
    g_fmf.found.clear();
    g_fmf.say = say;
    g_fmf.state.store(1);
    if (g_fmf.th)
        CloseHandle(g_fmf.th);
    g_fmf.th = CreateThread(nullptr, 0, fm_find_thread, nullptr, 0, nullptr);
    if (g_fmf.th)
        SetThreadPriority(g_fmf.th, THREAD_PRIORITY_BELOW_NORMAL);
    else
        g_fmf.state.store(0);
}
void fm_walk_tick();
void fm_tick()
{
    fm_walk_tick();
    if (g_fmf.state.load() != 2)
        return;
    g_fmf.state.store(0);
    bool changed = g_fmf.found.size() != g_fm_blobs.size();
    for (size_t i = 0; !changed && i < g_fm_blobs.size(); ++i)
        changed = g_fm_blobs[i].at != g_fmf.found[i].at;
    g_fm_blobs = g_fmf.found;
    ++g_fm_scan;
    if (g_fmf.say || changed) {
        logf("fm find: %zu heads of the protagonists' kind in %.1f s", g_fm_blobs.size(), g_fmf.secs);
        for (size_t i = 0; i < g_fm_blobs.size(); ++i) {
            const FmBlob& b = g_fm_blobs[i];
            logf("fm %zu: %p  %u vertices  base %.5f %.5f %.5f  step %.4g %.4g %.4g  normals %016llx = %s", i, reinterpret_cast<void*>(b.at), b.n,
                 b.base[0], b.base[1], b.base[2], b.step[0], b.step[1], b.step[2], static_cast<unsigned long long>(b.nrm8), fm_name(b.nrm8));
        }
    }
    fm_assign_heads();
}

// ---- A person's own meshes, found from the person (not by a search of the whole memory) ---------------------------
// A person's entity +0x28 is their draw handler and handler +0x150 the appearance they show (skin.inc). From there the
// game's own pointers lead to the models of the pieces they wear and on to the vertex blobs (0x4042 ...) of those
// models. The models are resources: their objects lie in the game's resource memory and point to one another there.
// So the walk goes a few steps through ordinary memory (appearance -> pieces), takes every pointer into the resource
// memory, and follows pointers inside the resource memory only. Reads only, on its own thread.
struct FmWalkHit {
    uintptr_t blob = 0;
    uint32_t n = 0;
    float lo[3] = {}, hi[3] = {};  // model X (side), Y (the face looks to -Y), Z (up)
    uint64_t nrm8 = 0;
    int depth = 0;
    std::string path;
};
struct FmWalk {
    std::atomic<int> state{0};  // 0 idle, 1 running, 2 done
    HANDLE th = nullptr;
    uintptr_t ped = 0, seed = 0;  // seed: an address known to lie in the resource memory
    bool say = false;
    std::vector<FmWalkHit> hits;
    std::vector<std::string> notes;
    size_t heap_nodes = 0, res_nodes = 0, res_ptrs = 0;
    uintptr_t res_lo = 0, res_hi = 0;
    double secs = 0;
};
FmWalk g_fmw;
bool fm_copy(void* dst, uintptr_t src, size_t n)
{
    __try {
        memcpy(dst, reinterpret_cast<const void*>(src), n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
DWORD WINAPI fm_walk_thread(void*)
{
    FmWalk& W = g_fmw;
    LARGE_INTEGER t0, t1, qf;
    QueryPerformanceFrequency(&qf);
    QueryPerformanceCounter(&t0);
    struct Reg {
        uintptr_t lo, hi;
    };
    std::vector<Reg> regs;  // committed, readable, not an image's
    {
        uintptr_t a = 0x10000;
        MEMORY_BASIC_INFORMATION mbi{};
        while (VirtualQuery(reinterpret_cast<const void*>(a), &mbi, sizeof mbi) == sizeof mbi) {
            const uintptr_t base = reinterpret_cast<uintptr_t>(mbi.BaseAddress), end = base + mbi.RegionSize;
            if (mbi.State == MEM_COMMIT && !(mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) && (mbi.Protect & 0xFF) != 0 && mbi.Type != MEM_IMAGE) {
                if (!regs.empty() && regs.back().hi == base)
                    regs.back().hi = end;
                else
                    regs.push_back({base, end});
            }
            if (end <= a)
                break;
            a = end;
        }
    }
    const auto room = [&](uintptr_t v) -> size_t {  // readable bytes from v on (0: not readable)
        size_t lo = 0, hi = regs.size();
        while (lo < hi) {
            const size_t mid = (lo + hi) / 2;
            if (regs[mid].hi <= v)
                lo = mid + 1;
            else
                hi = mid;
        }
        return lo < regs.size() && regs[lo].lo <= v ? regs[lo].hi - v : 0;
    };
    // the resource memory: the whole reservation the seed lies in
    {
        MEMORY_BASIC_INFORMATION mbi{};
        if (W.seed && VirtualQuery(reinterpret_cast<const void*>(W.seed), &mbi, sizeof mbi) == sizeof mbi && mbi.AllocationBase) {
            const uintptr_t ab = reinterpret_cast<uintptr_t>(mbi.AllocationBase);
            uintptr_t a = ab;
            MEMORY_BASIC_INFORMATION m2{};
            while (VirtualQuery(reinterpret_cast<const void*>(a), &m2, sizeof m2) == sizeof m2 && reinterpret_cast<uintptr_t>(m2.AllocationBase) == ab)
                a = reinterpret_cast<uintptr_t>(m2.BaseAddress) + m2.RegionSize;
            W.res_lo = ab, W.res_hi = a;
        }
    }
    const auto in_res = [&](uintptr_t v) { return v >= W.res_lo && v < W.res_hi; };
    struct Node {
        uintptr_t at;
        int parent;
        uint32_t off;
        uint16_t depth;
        bool res;
    };
    std::vector<Node> nodes;
    std::unordered_set<uintptr_t> seen;
    const auto path_of = [&](int i, uint32_t off) {
        std::vector<std::string> parts;
        char b[40];
        snprintf(b, sizeof b, "+%x", off);
        parts.push_back(b);
        while (i >= 0) {
            const Node& nd = nodes[i];
            if (nd.parent < 0)
                snprintf(b, sizeof b, "%s", nd.off == 1 ? "handler" : nd.off == 2 ? "appearance" : "person");
            else
                snprintf(b, sizeof b, "+%x%s", nd.off, nd.res ? "r" : "");
            parts.push_back(b);
            i = nd.parent;
        }
        std::string s;
        for (size_t k = parts.size(); k-- > 0;)
            s += parts[k] + (k ? " > " : "");
        return s;
    };
    uintptr_t handler = 0, app = 0;
    if (W.ped && room(W.ped) >= 0x30)
        fm_copy(&handler, W.ped + 0x28, 8);
    if (handler && room(handler) >= 0x158)
        fm_copy(&app, handler + 0x150, 8);
    if (handler && room(handler))
        nodes.push_back({handler, -1, 1, 0, in_res(handler)}), seen.insert(handler);
    if (app && room(app) && seen.insert(app).second)
        nodes.push_back({app, -1, 2, 0, in_res(app)});
    constexpr size_t NODE = 0x400, MAX_HEAP = 30000, MAX_RES = 400000;
    constexpr int HEAP_DEPTH = 4, RES_DEPTH = 12;
    std::vector<uint64_t> buf(NODE / 8);
    for (size_t qi = 0; qi < nodes.size() && W.hits.size() < 200; ++qi) {
        const Node nd = nodes[qi];
        const size_t len = std::min<size_t>(NODE, room(nd.at)) & ~size_t(7);
        if (len < 8 || !fm_copy(buf.data(), nd.at, len))
            continue;
        (nd.res ? W.res_nodes : W.heap_nodes)++;
        for (size_t o = 0; o < len; o += 8) {
            const uintptr_t v = buf[o / 8];
            if (v < 0x10000 || (v & 7) || v > 0x00007FFFFFFFFFFFull)
                continue;
            const bool vr = in_res(v);
            if (!vr && nd.res)
                continue;  // out of the resource memory again: not followed
            if (vr && !nd.res)
                ++W.res_ptrs;
            if ((v & 0xFFFF) == 0 && room(v) >= 0x80) {  // a vertex blob?
                uint8_t hdr[0x80];
                FmBlob b;
                if (fm_copy(hdr, v, sizeof hdr) && fm_parse(v, hdr, b)) {
                    if (seen.insert(v).second) {
                        FmWalkHit h;
                        h.blob = v, h.n = b.n, h.nrm8 = b.nrm8, h.depth = nd.depth + 1, h.path = path_of(static_cast<int>(qi), static_cast<uint32_t>(o));
                        std::vector<uint64_t> w(b.n);
                        if (room(v + 0x80) >= size_t(b.n) * 8 && fm_copy(w.data(), v + 0x80, size_t(b.n) * 8)) {
                            for (int k = 0; k < 3; ++k)
                                h.lo[k] = 1e9f, h.hi[k] = -1e9f;
                            for (uint32_t i = 0; i < b.n; ++i) {
                                const uint64_t q = w[i];
                                const uint32_t qa = static_cast<uint32_t>((((q >> 16) & 0xffff) << 8) | (q & 0xff)), qb = static_cast<uint32_t>((((q >> 32) & 0xffff) << 8) | ((q >> 8) & 0xff)),
                                               qc = static_cast<uint32_t>(q >> 48);
                                const float p[3] = {b.base[2] + b.step[2] * qc, b.base[1] + b.step[1] * qb, b.base[0] + b.step[0] * qa};
                                for (int k = 0; k < 3; ++k)
                                    h.lo[k] = std::min(h.lo[k], p[k]), h.hi[k] = std::max(h.hi[k], p[k]);
                            }
                        }
                        W.hits.push_back(std::move(h));
                    }
                    continue;
                }
            }
            if (!room(v))
                continue;
            const int depth = nd.depth + 1;
            if (vr ? (depth > HEAP_DEPTH + RES_DEPTH || W.res_nodes + nodes.size() > MAX_RES) : (depth > HEAP_DEPTH || nodes.size() > MAX_HEAP))
                continue;
            if (!seen.insert(v).second)
                continue;
            if (vr && !nd.res && W.notes.size() < 24)
                W.notes.push_back(path_of(static_cast<int>(qi), static_cast<uint32_t>(o)));
            nodes.push_back({v, static_cast<int>(qi), static_cast<uint32_t>(o), static_cast<uint16_t>(depth), vr});
        }
    }
    QueryPerformanceCounter(&t1);
    W.secs = double(t1.QuadPart - t0.QuadPart) / double(qf.QuadPart);
    W.state.store(2);
    return 0;
}
void fm_walk_start(uintptr_t ped, uintptr_t seed, bool say)
{
    if (g_fmw.state.load() != 0 || !ped)
        return;
    if (g_fmw.th)
        CloseHandle(g_fmw.th), g_fmw.th = nullptr;
    g_fmw.hits.clear(), g_fmw.notes.clear();
    g_fmw.heap_nodes = g_fmw.res_nodes = g_fmw.res_ptrs = 0;
    g_fmw.res_lo = g_fmw.res_hi = 0;
    g_fmw.ped = ped, g_fmw.seed = seed, g_fmw.say = say;
    g_fmw.state.store(1);
    g_fmw.th = CreateThread(nullptr, 0, fm_walk_thread, nullptr, 0, nullptr);
    if (g_fmw.th)
        SetThreadPriority(g_fmw.th, THREAD_PRIORITY_BELOW_NORMAL);
    else
        g_fmw.state.store(0);
}
void fm_walk_tick()
{
    if (g_fmw.state.load() != 2)
        return;
    FmWalk& W = g_fmw;
    if (W.say) {
        logf("fm ped: person %p - %zu vertex blobs in %.3f s; %zu ordinary and %zu resource objects read, %zu pointers into the resource memory (%p .. %p)", reinterpret_cast<void*>(W.ped),
             W.hits.size(), W.secs, W.heap_nodes, W.res_nodes, W.res_ptrs, reinterpret_cast<void*>(W.res_lo), reinterpret_cast<void*>(W.res_hi));
        for (size_t i = 0; i < W.notes.size(); ++i)
            logf("fm ped: into the resource memory at %s", W.notes[i].c_str());
        for (size_t i = 0; i < W.hits.size() && i < 60; ++i) {
            const FmWalkHit& h = W.hits[i];
            logf("fm ped %zu: %p %u vertices, x %.3f..%.3f y %.3f..%.3f z %.3f..%.3f, normals %016llx%s, depth %d: %s", i, reinterpret_cast<void*>(h.blob), h.n, h.lo[0], h.hi[0], h.lo[1], h.hi[1],
                 h.lo[2], h.hi[2], static_cast<unsigned long long>(h.nrm8), fm_name(h.nrm8)[0] == '?' ? "" : " (a story head)", h.depth, h.path.c_str());
        }
    }
    W.state.store(0);
}
bool fm_write(uintptr_t at, const uint8_t* src, size_t n)
{
    __try {
        memcpy(reinterpret_cast<void*>(at), src, n);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
// the head still holds exactly these position words (checked right before every write: a blob the game has freed
// keeps its header for a while, and parts of it are handed to other objects - 12-10, two crashes)
bool fm_holds(const FmHead& h, const std::vector<uint64_t>& words)
{
    if (!h.at || !h.n || words.size() != h.n || !fm_head_there(h))
        return false;
    std::vector<uint64_t> now(h.n);
    return fm_read(h.at + 0x80, now.data(), size_t(h.n) * 8) && !memcmp(now.data(), words.data(), size_t(h.n) * 8);
}
// Heads our words are in: the game's own words and ours, by address. A head taken again while ours are still in it
// (another character's sliders, the same head found anew) starts from the game's own words, not from our shape.
struct FmOurs {
    std::vector<uint64_t> orig, cur;
};
std::map<uintptr_t, FmOurs> g_fm_ours;
#include "face_display.inc"
// the game's resource memory: the whole reservation a listed head lies in (found once)
bool fm_res_range(uintptr_t seed, uintptr_t& lo, uintptr_t& hi)
{
    static uintptr_t slo = 0, shi = 0;
    static uint64_t cached_scan = 0;
    if (cached_scan != g_fm_scan || !(seed >= slo && seed < shi)) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (!seed || VirtualQuery(reinterpret_cast<const void*>(seed), &mbi, sizeof mbi) != sizeof mbi || !mbi.AllocationBase)
            return false;
        const uintptr_t ab = reinterpret_cast<uintptr_t>(mbi.AllocationBase);
        uintptr_t a = ab;
        MEMORY_BASIC_INFORMATION m2{};
        for (int guard = 0; guard < 400000 && VirtualQuery(reinterpret_cast<const void*>(a), &m2, sizeof m2) == sizeof m2 && reinterpret_cast<uintptr_t>(m2.AllocationBase) == ab; ++guard)
            a = reinterpret_cast<uintptr_t>(m2.BaseAddress) + m2.RegionSize;
        slo = ab, shi = a, cached_scan = g_fm_scan;
    }
    lo = slo, hi = shi;
    return shi > slo;
}
// The head of the story kind the person wears: 0 when they wear none (a head of another kind, or nothing found).
// A person's entity +0x28 is the draw handler, handler +0x150 the appearance; appearance +0x28 the count and +0x30 the
// list of the pieces they show, 0x50 bytes each with up to three models (one per level of detail, 0x18 apart, the
// model's address first). A model and what it points to lie in the resource memory, and its vertex blob is one or two
// steps away. Reads only; game thread (about a millisecond).
uintptr_t fm_ped_head(uintptr_t ped)
{
    if (!ped || g_fm_blobs.empty())
        return 0;
    // A search can find heads in different allocations. Only follow resources in
    // allocations containing a listed head. Never bridge the gaps between them.
    struct Range { uintptr_t lo, hi; };
    static std::vector<Range> ranges;
    static uint64_t scan = 0;
    const auto covered = [](uintptr_t v) {
        return std::any_of(ranges.begin(), ranges.end(), [v](const Range& r) { return v >= r.lo && v < r.hi; });
    };
    if (scan != g_fm_scan || ranges.empty()) {
        ranges.clear();
        for (const FmBlob& b : g_fm_blobs) {
            uintptr_t lo = 0, hi = 0;
            if (!covered(b.at) && fm_res_range(b.at, lo, hi) && b.at >= lo && b.at < hi)
                ranges.push_back({lo, hi});
        }
        scan = g_fm_scan;
    }
    const auto in_res = [&](uint64_t v) { return !(v & 7) && covered(v); };
    const auto is_head = [&](uint64_t v) { return std::any_of(g_fm_blobs.begin(), g_fm_blobs.end(), [&](const FmBlob& x) { return x.at == v; }); };
    const auto plain = [](uint64_t v) { return v >= 0x10000 && v < 0x00007FFFFFFFFFFFull && !(v & 7); };
    uint64_t handler = 0, app = 0, arr = 0;
    uint32_t cnt = 0;
    if (!fm_copy(&handler, ped + 0x28, 8) || !plain(handler) || !fm_copy(&app, handler + 0x150, 8) || !plain(app))
        return 0;
    if (!fm_copy(&cnt, app + 0x28, 4) || !fm_copy(&arr, app + 0x30, 8) || cnt == 0 || cnt > 64 || !plain(arr))
        return 0;
    std::vector<uint64_t> el(size_t(cnt) * 10);
    if (!fm_copy(el.data(), arr, el.size() * 8))
        return 0;
    const auto node = [](uintptr_t at, uint64_t* out) -> size_t {  // up to 0x400 bytes of an object; never past the end of its page when the next cannot be read
        if (fm_copy(out, at, 0x400))
            return 0x400 / 8;
        const size_t len = std::min<size_t>(0x1000 - (at & 0xFFF), 0x400) & ~size_t(7);
        return len >= 8 && fm_copy(out, at, len) ? len / 8 : 0;
    };
    uint64_t a[128], b[128];
    // A model previously read as a child was checked only for direct head
    // pointers. As a root it still needs its own second step.
    std::unordered_set<uint64_t> roots, seen;
    for (uint32_t e = 0; e < cnt; ++e)
        for (int l = 0; l < 3; ++l) {
            const uint64_t res = el[size_t(e) * 10 + size_t(l) * 3];
            if (!in_res(res) || !roots.insert(res).second)
                continue;
            seen.insert(res);
            const size_t na = node(res, a);
            for (size_t i = 0; i < na; ++i) {
                if (is_head(a[i]))
                    return a[i];
                if (!in_res(a[i]) || seen.size() > 8000 || !seen.insert(a[i]).second)
                    continue;
                const size_t nb = node(a[i], b);
                for (size_t k = 0; k < nb; ++k)
                    if (is_head(b[k]))
                        return b[k];
            }
        }
    return 0;
}
// ---- headmesh (12-15): the head a person wears, of ANY kind, read off the person ------------------------------------
// A copied NPC head on Lucia shows her gums at its nostrils and
// below its lips. The teeth fit (teeth_fit.inc) only measured heads the finder above lists - the protagonists' kind
// (FM_SIG_L0, the 8983-vertex story heads); test22/23 listed only those two, so Andy's and Ali's heads were never measured.
// Here the head is read from the person, whatever its kind (reads only, guarded; game thread, a few ms; teeth_fit_game.inc
// asks at most once a second while a copied head waits to be measured, then never again for that head):
//  - PROVEN (fm ped walks 12-10, fm_ped_head in game): the person's appearance list (fm_ped_head above) holds the pieces
//    shown, 0x50 bytes each with up to three model pointers 0x18 apart, lowest detail first (Lucia's head: 599 / 2958 /
//    8983 vertices, her top 2365 / 5821 / 10440); a model's vertex blob lies two pointer steps from the model inside the
//    game's resource memory (her head: model +0xb0, then +0x368).
//  - GUESS (T-HM1): an NPC head is a piece of the same kind - its model leads in two steps to a 0x4042 blob with the same
//    0x80-byte header - only with its own vertex count, stream table and quantisation, so the signature finder never
//    lists it. Every blob of every piece is decoded by its axis mode (+0x6C, teethfit::decode) and the one shaped like a
//    head is taken (teethfit::pick_head: a face measured, a head's size, not the own story head).
//  - GUESS (T-HM2): one body's pieces share the body's model space (metres, Z up, the face to -Y: the story heads sit at
//    0.42..0.71 m in it, Jason's 8 cm higher than Lucia's). Where a head sits in it does not matter to the fit (each head's
//    mouth is taken from its own eye line); the logged eye-line offset to the own head says where it sits.
#include "teeth_fit.inc"
struct FmWorn {
    uintptr_t at = 0;      // the head's vertex blob
    uint32_t n = 0, mode = 0;
    int piece = -1;        // its place in the appearance list
    uint32_t pieces = 0;   // pieces in the list
    uint64_t nrm8 = 0;
    float lo[3] = {}, hi[3] = {}, cx = 0;
    teethfit::Mouth m;
    size_t blobs = 0;      // blobs looked at (of every piece)
    bool own_only = false; // nothing found but the own story head (the copied head not on the body yet)
    bool deep = false;     // found three pointer steps from its piece (GUESS T-HM1b), not two
    std::string why;       // nothing found: why
};
// The reservation `seed` lies in (no cache: fm_res_range's cache stays the listed heads' for clothmesh.inc and fm_ped_head)
bool fm_reservation(uintptr_t seed, uintptr_t& lo, uintptr_t& hi)
{
    MEMORY_BASIC_INFORMATION mbi{};
    if (!seed || VirtualQuery(reinterpret_cast<const void*>(seed), &mbi, sizeof mbi) != sizeof mbi || !mbi.AllocationBase || mbi.State != MEM_COMMIT)
        return false;
    const uintptr_t ab = reinterpret_cast<uintptr_t>(mbi.AllocationBase);
    uintptr_t a = ab;
    MEMORY_BASIC_INFORMATION m2{};
    for (int guard = 0; guard < 400000 && VirtualQuery(reinterpret_cast<const void*>(a), &m2, sizeof m2) == sizeof m2 && reinterpret_cast<uintptr_t>(m2.AllocationBase) == ab; ++guard)
        a = reinterpret_cast<uintptr_t>(m2.BaseAddress) + m2.RegionSize;
    lo = ab, hi = a;
    return hi > lo;
}
// The head the person `ped` wears, measured (any kind). The played character's own story head is never taken (own_w: 0
// Lucia, 1 Jason): the piece holding the blob at own_at (where `own` was measured), or a piece whose head has exactly the
// own head's shape (it moved), or - own_at not known - one whose first normals name it (fm_name: they only tell a woman's
// head of this kind from a man's, 12-10). own also tells the head among several head-shaped pieces (teethfit::pick_head).
bool fm_worn_head(uintptr_t ped, int own_w, const teethfit::Mouth& own, uintptr_t own_at, FmWorn& out)
{
    out = FmWorn{};
    const auto plain = [](uint64_t v) { return v >= 0x10000 && v < 0x00007FFFFFFFFFFFull && !(v & 7); };
    uint64_t handler = 0, app = 0, arr = 0;
    uint32_t cnt = 0;
    if (!ped || !fm_copy(&handler, ped + 0x28, 8) || !plain(handler) || !fm_copy(&app, handler + 0x150, 8) || !plain(app)) {
        out.why = "no appearance on the body";
        return false;
    }
    if (!fm_copy(&cnt, app + 0x28, 4) || !fm_copy(&arr, app + 0x30, 8) || cnt == 0 || cnt > 64 || !plain(arr)) {
        out.why = "no list of pieces on the body";
        return false;
    }
    out.pieces = cnt;
    std::vector<uint64_t> el(size_t(cnt) * 10);
    if (!fm_copy(el.data(), arr, el.size() * 8)) {
        out.why = "the list of pieces could not be read";
        return false;
    }
    const auto node = [](uintptr_t at, uint64_t* dst) -> size_t {  // as fm_ped_head: up to 0x400 bytes, never past an unreadable page
        if (fm_copy(dst, at, 0x400))
            return 0x400 / 8;
        const size_t len = std::min<size_t>(0x1000 - (at & 0xFFF), 0x400) & ~size_t(7);
        return len >= 8 && fm_copy(dst, at, len) ? len / 8 : 0;
    };
    struct Hit {
        uintptr_t at;
        uint32_t n, mode;
        int piece;
        float base[3], step[3];
        uint64_t nrm8;
    };
    std::vector<Hit> hits;
    std::unordered_set<uint64_t> seen;
    uint64_t a[128], b[128];
    // the game's resource memory: one reservation of gigabytes (0x2F00000000..0x3500000000 in the logs), found once
    static uintptr_t lo = 0, hi = 0;
    const auto in_res = [&](uint64_t v) { return v >= lo && v < hi && !(v & 7); };
    const auto probe = [&](uint64_t v, int piece) {  // a vertex blob of any kind at v?
        if ((v & 0xF) || !in_res(v))
            return;
        uint32_t w0 = 0;
        if (!fm_copy(&w0, v, 4) || w0 != 0x4042)
            return;
        uint8_t hdr[0x80];
        FmBlob blob;
        if (!fm_copy(hdr, v, sizeof hdr) || !fm_parse(v, hdr, blob) || blob.n < 800)
            return;
        uint32_t mode = 0;
        memcpy(&mode, hdr + 0x6c, 4);
        int sx, sy, sz;
        if (!teethfit::axes(mode, sx, sy, sz) || std::any_of(hits.begin(), hits.end(), [&](const Hit& x) { return x.at == v; }))
            return;
        Hit h{v, blob.n, mode, piece, {}, {}, blob.nrm8};
        memcpy(h.base, blob.base, 12), memcpy(h.step, blob.step, 12);
        hits.push_back(h);
    };
    // the walk from piece e's models: `steps` pointer steps inside the resource memory (2: the chain proven for the story
    // heads; 3: the fallback below), at most `budget` objects read in all
    uint64_t c3[128];
    size_t budget = 12000;
    const auto walk = [&](uint32_t e, int steps) {
        bool modelled = false;
        for (int l = 0; l < 3; ++l) {
            const uint64_t model = el[size_t(e) * 10 + size_t(l) * 3];
            if (!plain(model) || !seen.insert(model).second)
                continue;
            if (!in_res(model)) {
                uintptr_t rlo = 0, rhi = 0;
                if (!fm_reservation(model, rlo, rhi) || rhi - rlo < (uintptr_t(1) << 30) || !(model >= rlo && model < rhi))
                    continue;  // not in the game's resource memory
                lo = rlo, hi = rhi;
            }
            modelled = true;
            const size_t na = node(model, a);
            for (size_t i = 0; i < na; ++i) {
                probe(a[i], int(e));
                if (!in_res(a[i]) || seen.size() > budget || !seen.insert(a[i]).second)
                    continue;
                const size_t nb = node(a[i], b);
                for (size_t k = 0; k < nb; ++k) {
                    probe(b[k], int(e));
                    if (steps < 3 || !in_res(b[k]) || seen.size() > budget || !seen.insert(b[k]).second)
                        continue;
                    const size_t nc = node(b[k], c3);
                    for (size_t j = 0; j < nc; ++j)
                        probe(c3[j], int(e));
                }
            }
        }
        return modelled;
    };
    std::vector<uint32_t> bare;  // pieces with a model in the resource memory but no blob of 800+ vertices two steps from it
    for (uint32_t e = 0; e < cnt && hits.size() < 64; ++e) {
        const size_t before = hits.size();
        if (walk(e, 2) && hits.size() == before)
            bare.push_back(e);
    }
    std::string no_blob;
    for (size_t i = 0; i < bare.size() && i < 16; ++i)
        no_blob += (i ? " " : "; pieces with no blob of 800+ vertices two steps away: ") + std::to_string(bare[i]);
    // the blobs found: which is the head (index into hits, -1 none; why_not: the reason)
    std::vector<teethfit::Cand> cands;
    const auto judge = [&](std::string& why_not, bool& own_seen, bool& faceless) -> int {
        // the own story head's piece (all its details): the blob where its measure was taken, else (not known) its normals
        std::unordered_set<int> own_pieces;
        for (const Hit& h : hits)
            if (own_at ? h.at == own_at : own_w >= 0 && own_w < 2 && !strncmp(fm_name(h.nrm8), FM_WHO[own_w], strlen(FM_WHO[own_w])))
                own_pieces.insert(h.piece);
        cands.assign(hits.size(), teethfit::Cand{});
        std::vector<double> P;
        std::vector<uint64_t> words;
        for (size_t i = 0; i < hits.size(); ++i) {
            const Hit& h = hits[i];
            teethfit::Cand& c = cands[i];
            c.n = h.n, c.piece = h.piece;
            words.assign(h.n, 0);
            if (!fm_copy(words.data(), h.at + 0x80, size_t(h.n) * 8))
                continue;
            if (const auto it = g_fm_ours.find(h.at); it != g_fm_ours.end() && it->second.cur == words && it->second.orig.size() == words.size())
                words = it->second.orig;  // our face-slider shape is in it: the game's own words are measured
            if (!teethfit::decode(words.data(), h.n, h.base, h.step, h.mode, P, c.lo, c.hi) || !teethfit::head_box(c.lo, c.hi))
                continue;  // (only head-sized blobs are measured: the rest is clothes, hair, body)
            c.m = teethfit::measure_at(P, h.n, c.lo, c.hi, c.cx);
        }
        // a piece whose most detailed head has exactly the own head's shape is the own head (moved to another address)
        for (const teethfit::Cand& c : cands)
            if (c.m.ok && teethfit::same_shape(c.m, own) &&
                std::none_of(cands.begin(), cands.end(), [&](const teethfit::Cand& x) { return x.piece == c.piece && x.m.ok && x.n > c.n; }))
                own_pieces.insert(c.piece);
        std::string sized;  // head-sized blobs that are not the own head (for the log when none is taken)
        for (size_t i = 0; i < hits.size(); ++i) {
            const Hit& h = hits[i];
            teethfit::Cand& c = cands[i];
            c.own = own_pieces.count(c.piece) > 0;
            if (!c.own && !c.m.ok && teethfit::head_box(c.lo, c.hi) && sized.size() < 400) {
                char t[200];
                snprintf(t, sizeof t, "%s%p %u vertices mode %u piece %d x %.3f..%.3f y %.3f..%.3f z %.3f..%.3f", sized.empty() ? "" : "; ", reinterpret_cast<void*>(h.at), h.n,
                         h.mode, h.piece, c.lo[0], c.hi[0], c.lo[1], c.hi[1], c.lo[2], c.hi[2]);
                sized += t;
            }
        }
        const int k = teethfit::pick_head(cands, own);
        own_seen = std::any_of(cands.begin(), cands.end(), [](const teethfit::Cand& c) { return c.own; });
        faceless = !sized.empty();
        if (k < 0)
            why_not = std::to_string(hits.size()) + " vertex blobs on " + std::to_string(cnt) + " pieces, none shaped like a head" +
                      (own_seen ? " other than the own story head" : "") + (sized.empty() ? std::string() : " - head-sized but no face found in: " + sized);
        return k;
    };
    std::string why_not;
    bool own_seen = false, faceless = false;
    int k = hits.empty() ? -1 : judge(why_not, own_seen, faceless);
    if (hits.empty())
        why_not = "no vertex blob two steps from any of the " + std::to_string(cnt) + " pieces";
    // GUESS (T-HM1b): no head two steps from any piece - one step more from the pieces that had no blob at all (a head kept in
    // another kind of resource, a dictionary of heads), within its own budget of objects read
    // test29: also when the own story head is still listed on the body - live (test28, Ali's head worn per the rig check) the
    // own head stayed listed for 40 s, so this never ran
    if (k < 0 && !bare.empty()) {
        const size_t before = hits.size();
        seen.clear(), budget = 20000;  // (the objects of the first walk are read again from these pieces)
        for (uint32_t e : bare)
            if (hits.size() < 64)
                walk(e, 3);
        if (hits.size() > before) {
            std::string why3;
            if ((k = judge(why3, own_seen, faceless)) >= 0)
                out.deep = true;
            else
                why_not = why3 + " (three steps from the pieces without one)";
        }
    }
    out.blobs = hits.size();
    if (k < 0) {
        out.own_only = own_seen && !faceless;
        out.why = why_not + no_blob;
        return false;
    }
    const Hit& h = hits[size_t(k)];
    const teethfit::Cand& c = cands[size_t(k)];
    out.at = h.at, out.n = h.n, out.mode = h.mode, out.piece = h.piece, out.nrm8 = h.nrm8, out.cx = c.cx, out.m = c.m;
    memcpy(out.lo, c.lo, 12), memcpy(out.hi, c.hi, 12);
    return true;
}
// Character w's sliders shape the head at `at` from now on (0: none). A head given up gets the game's own words back
// if ours are still in it; a head taken starts from the game's own words.
void fm_head_route(int w, uintptr_t at)
{
    FmHead& h = g_fmh[w];
    if (h.at == at)
        return;
    const auto give_up = [](FmHead& x, const char* who) {
        if (x.at && x.mine && fm_holds(x, x.cur) && fm_write(x.at + 0x80, reinterpret_cast<const uint8_t*>(x.orig.data()), size_t(x.n) * 8)) {
            fm_present(x, x.orig);
            g_fm_ours.erase(x.at);
            logf("face mesh: the head at %p is no longer the one %s shows - it is back as the game made it", reinterpret_cast<void*>(x.at), who);
        }
        x = FmHead{};
    };
    give_up(h, FM_WHO[w]);
    if (!at)
        return;
    if (g_fmh[1 - w].at == at)
        give_up(g_fmh[1 - w], FM_WHO[1 - w]);  // the other character's sliders were in this head (both show the same person)
    for (const auto& b : g_fm_blobs) {
        if (b.at != at)
            continue;
        if (!fm_take(h, b))
            break;
        const auto it = g_fm_ours.find(at);
        if (it != g_fm_ours.end()) {
            if (it->second.cur.size() == h.n && h.orig == it->second.cur) {  // our own shape is still in it: the game's words are the ones kept
                h.cur = it->second.cur;
                h.orig = it->second.orig;
                h.mine = true;
                fm_decode_all(h);
            } else
                g_fm_ours.erase(it);  // the game loaded it anew
        }
        logf("face mesh: the head %s shows is at %p, %u vertices (%s)%s", FM_WHO[w], reinterpret_cast<void*>(h.at), h.n, fm_name(b.nrm8), h.mine ? " - our shape is still in it" : "");
        break;
    }
}
void fm_shutdown()
{
    if (g_fmw.th) {
        WaitForSingleObject(g_fmw.th, 60000);
        CloseHandle(g_fmw.th);
        g_fmw.th = nullptr;
    }
    if (g_fmf.th) {
        WaitForSingleObject(g_fmf.th, 60000);
        CloseHandle(g_fmf.th);
        g_fmf.th = nullptr;
    }
    // A reload keeps the game running: the shapes written stay until the game reloads the head. Undo first.
    for (FmHead& h : g_fmh) {  // the face sliders' shapes: the game's own words back (the next copy puts them on again)
        if (h.mine && fm_holds(h, h.cur))  // only into a head that still holds exactly our words
            if (fm_write(h.at + 0x80, reinterpret_cast<const uint8_t*>(h.orig.data()), size_t(h.n) * 8))
                fm_present(h, h.orig);
        h = FmHead{};
    }
}
