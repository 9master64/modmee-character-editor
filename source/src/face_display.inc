// The face editor updates a position stream. Prefer the renderer's range refresh API.
// Older renderers can have the same operation behind the game's active vertex-copy
// callback. Validate the call layout there, without identifying the runner or scanning it.
constexpr uintptr_t ML_RVA_FILL0 = 0x9B1CC0;
constexpr uintptr_t ML_RVA_WIN_A = 0x9E1DAC0, ML_RVA_WIN_SIZE = 0x9E1DAC8, ML_RVA_WIN_B = 0x9E1DAD0;
namespace face_display {
using Refresh = uint32_t(__stdcall*)(size_t, size_t);
using Contract = uint32_t(__stdcall*)();
static Refresh api = nullptr;
static bool checked = false;
static bool fault = false;
static int contract(Contract query)
{
    __try { return query() == 1 ? 1 : 0; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
static int refresh(Refresh fn, uintptr_t ptr, size_t n)
{
    __try { return fn(ptr, n) ? 1 : 0; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
// Only instruction displacements can vary. The argument registers, field offsets,
// memory loads, validation, call and return sequence must still match.
constexpr uint16_t any = 256;
static constexpr uint16_t vertexCopy[] = {
    0x55, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8D, 0x6C, 0x24, 0x40, 0x48, 0xC7, 0x45, 0xF8,
    0xFE, 0xFF, 0xFF, 0xFF, 0x48, 0x89, 0xCF, 0x48, 0x8B, 0x05, any, any, any, any, 0xFF, 0xD0,
    0x48, 0x89, 0xC6, 0x48, 0x8B, 0x47, 0x20, 0x48, 0x85, 0xC0, 0x74, 0x22, 0x48, 0x8B, 0x40, 0x20,
    0x48, 0x85, 0xC0, 0x74, 0x19, 0x8B, 0x48, 0x08, 0x44, 0x0F, 0xB7, 0x40, 0x0C, 0x41, 0x81, 0xE0,
    0xFF, 0x0F, 0x00, 0x00, 0x4C, 0x0F, 0xAF, 0xC1, 0x48, 0x8B, 0x50, 0x18, 0xEB, 0x05, 0x45, 0x31,
    0xC0, 0x31, 0xD2, 0x48, 0x8B, 0x05, any, any, any, any, 0x48, 0x8B, 0x00, 0x48, 0x8B, 0x0D,
    any, any, any, any, 0x48, 0x8B, 0x09, 0x4C, 0x8B, 0x0D, any, any, any, any, 0x4D, 0x8B,
    0x09, 0x48, 0x89, 0x45, 0xE0, 0x48, 0x89, 0x4D, 0xE8, 0x4C, 0x89, 0x4D, 0xF0, 0x48, 0x8D, 0x4D,
    0xE0, 0xE8, any, any, any, any, 0x90, 0x48, 0x89, 0xF0, 0x48, 0x83, 0xC4, 0x40, 0x5F, 0x5E,
    0x5D, 0xC3
};
static constexpr uint16_t update[] = {
    0x55, 0x56, 0x57, 0x48, 0x81, 0xEC, 0xC0, 0x00, 0x00, 0x00, 0x48, 0x8D, 0xAC, 0x24, 0x80, 0x00,
    0x00, 0x00, 0x48, 0xC7, 0x45, 0x38, 0xFE, 0xFF, 0xFF, 0xFF, 0x48, 0x85, 0xD2, 0x0F, 0x84, 0xB9,
    0x01, 0x00, 0x00, 0x4C, 0x89, 0xC6, 0x4D, 0x85, 0xC0, 0x0F, 0x84, 0xAD, 0x01, 0x00, 0x00, 0x48,
    0x89, 0xD7, 0xE8, any, any, any, any, 0x48, 0x8B, 0x05, any, any, any, any, 0x48, 0x85,
    0xC0, 0x0F, 0x84, 0x95, 0x01, 0x00, 0x00, 0xB1, 0x01, 0x31, 0xC0, 0xF0, 0x0F, 0xB0, 0x0D, any,
    any, any, any, 0x0F, 0x85, 0x29, 0x01, 0x00, 0x00
};
static constexpr uint16_t updateWithRbx[] = {
    0x55, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0xB8, 0x00, 0x00, 0x00, 0x48, 0x8D, 0xAC, 0x24, 0x80,
    0x00, 0x00, 0x00, 0x48, 0xC7, 0x45, 0x30, 0xFE, 0xFF, 0xFF, 0xFF, 0x48, 0x85, 0xD2, 0x0F, 0x84,
    0xD9, 0x01, 0x00, 0x00, 0x4C, 0x89, 0xC6, 0x4D, 0x85, 0xC0, 0x0F, 0x84, 0xCD, 0x01, 0x00, 0x00,
    0x48, 0x89, 0xD7, 0xE8, any, any, any, any, 0x48, 0x8B, 0x05, any, any, any, any, 0x48,
    0x85, 0xC0, 0x0F, 0x84, 0xB5, 0x01, 0x00, 0x00, 0xB1, 0x01, 0x31, 0xC0, 0xF0, 0x0F, 0xB0, 0x0D,
    any, any, any, any, 0x0F, 0x85, 0x49, 0x01, 0x00, 0x00
};

// Vodka 0.6.3 uses the same vertex-copy caller and window triplet, but
// its longer update saves r12-r15 and keeps the stream pointer in r15.
// Match through the lock branch, as for both Larp layouts above.
static constexpr uint16_t updateWithR15[] = {
    0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0x98,
    0x00, 0x00, 0x00, 0x48, 0x8D, 0xAC, 0x24, 0x80, 0x00, 0x00, 0x00, 0x48, 0xC7, 0x45, 0x10, 0xFE,
    0xFF, 0xFF, 0xFF, 0x48, 0x85, 0xD2, 0x0F, 0x84, 0x7F, 0x04, 0x00, 0x00, 0x4C, 0x89, 0xC6, 0x4D,
    0x85, 0xC0, 0x0F, 0x84, 0x73, 0x04, 0x00, 0x00, 0x49, 0x89, 0xD7, 0xE8, any, any, any, any,
    0x48, 0x8B, 0x05, any, any, any, any, 0x48, 0x85, 0xC0, 0x0F, 0x84, 0x5B, 0x04, 0x00, 0x00,
    0xB1, 0x01, 0x31, 0xC0, 0xF0, 0x0F, 0xB0, 0x0D, any, any, any, any, 0x0F, 0x85, 0xEC, 0x03,
    0x00, 0x00
};

template<size_t N>
bool matches(const uint8_t* code, const uint16_t (&layout)[N])
{
    for (size_t i = 0; i < N; ++i)
        if (layout[i] != any && layout[i] != code[i]) return false;
    return true;
}
static uintptr_t target(uintptr_t src, const uint8_t* bytes, size_t offset)
{
    int32_t rel;
    memcpy(&rel, bytes + offset, sizeof rel);
    return src + offset + 4 + static_cast<int64_t>(rel);
}
static bool local(uintptr_t a, size_t n, bool code)
{
    MEMORY_BASIC_INFORMATION m{};
    if (!VirtualQuery(reinterpret_cast<void*>(a), &m, sizeof m) || m.AllocationBase != GetModuleHandleW(nullptr) ||
        m.State != MEM_COMMIT || m.Type != MEM_IMAGE || (m.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return false;
    const DWORD access = m.Protect & 0xff;
    const bool executable = access == PAGE_EXECUTE_READ || access == PAGE_EXECUTE || access == PAGE_EXECUTE_WRITECOPY || access == PAGE_EXECUTE_READWRITE;
    return executable == code && n <= m.RegionSize && a - reinterpret_cast<uintptr_t>(m.BaseAddress) <= m.RegionSize - n;
}
template<size_t N>
static bool matchesUpdate(uintptr_t addr, const uint16_t (&layout)[N])
{
    uint8_t code[N]{};
    return local(addr, N, true) && safe_read(addr, code, N) && matches(code, layout);
}
} // namespace face_display
struct MlWindows {
    uint64_t cpu, size, gpu;
};
int g_ml_direct = 0;  // 0 not checked (or looked at again later), 1 usable, -1 not this Larp, -2 it faulted once: never again
std::string g_ml_direct_why;
uintptr_t g_ml_direct_fn = 0;
double g_ml_direct_again = 0;  // a check that failed for a reason that may pass later (the detour / window globals not in place yet)
bool ml_direct_ok()
{
    if (g_ml_direct)
        return g_ml_direct > 0;
    if (g_now < g_ml_direct_again)
        return false;
    g_ml_direct = -1;
    const auto no = [](const char* why) {
        g_ml_direct_why = why;
        return false;
    };
    const auto later = [](const char* why) {  // (review 12-11: not cached for good - Larp may not have put these in yet)
        g_ml_direct = 0;
        g_ml_direct_again = g_now + 2.0;
        g_ml_direct_why = std::string(why) + " (looked at again in 2 s)";
        return false;
    };

    if (!g_base) return later("waiting for game memory");
    uint8_t j[5] = {}, r[14] = {};
    if (!safe_read(g_base + ML_RVA_FILL0, j, sizeof j) || j[0] != 0xE9)
        return later("the game's fill 0 is not detoured (no E9)");
    int32_t rel = 0;
    memcpy(&rel, j + 1, 4);
    // larp-loader detour.rs: the five-byte jump goes to the hook itself where it is in reach, else to a relay
    // "jmp [rip+0]; <hook>" in a page near the target
    const uintptr_t to = g_base + ML_RVA_FILL0 + 5 + static_cast<int64_t>(rel);
    uint64_t hook = to;

    using namespace face_display;
    if (!local(hook, sizeof(vertexCopy) / sizeof(uint16_t), true)) {
        if (!safe_read(to, r, sizeof r) || r[0] != 0xFF || r[1] != 0x25 || r[2] || r[3] || r[4] || r[5])
            return later("waiting for the renderer callback");
        memcpy(&hook, r + 6, 8);
    }
    uint8_t v[sizeof(vertexCopy) / sizeof(uint16_t)]{};
    if (!local(hook, sizeof v, true) || !safe_read(hook, v, sizeof v) || !matches(v, vertexCopy))
        return no("renderer has no compatible vertex-copy callback or refresh API");
    const uintptr_t globals = target(hook, v, 0x56);
    if (!local(globals, 24, false) || target(hook, v, 0x60) != globals + 8 || target(hook, v, 0x6a) != globals + 16)
        return no("renderer window layout differs");
    const uintptr_t filled = target(hook, v, 0x82);
    if (!matchesUpdate(filled, update) && !matchesUpdate(filled, updateWithRbx) && !matchesUpdate(filled, updateWithR15))
        return no("renderer range update has a different calling sequence");
    uint64_t wg[3] = {};
    if (!safe_read(globals, wg, sizeof wg) || wg[0] != g_base + ML_RVA_WIN_A || wg[1] != g_base + ML_RVA_WIN_SIZE || wg[2] != g_base + ML_RVA_WIN_B)
        return later("Larp's window globals do not name the title's window globals");
    g_ml_direct_fn = filled;
    g_ml_direct = 1;
    g_ml_direct_why.clear();
    return true;
}
int ml_call_filled(uintptr_t fn, const MlWindows* w, uintptr_t mem, size_t len)
{
    using Filled = void(__fastcall*)(const void*, uint64_t, uint64_t);
    __try {
        reinterpret_cast<Filled>(fn)(w, mem, len);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

// 1 delivered, 0 temporarily unavailable or unsupported, -1 fault. Never retry a fault.
int ml_direct_refresh(uintptr_t mem, size_t len)
{
    using namespace face_display;
    if (fault || !mem || !len || len > (256u << 20) || mem + len < mem) return 0;
    if (!checked) {
        checked = true;
        const auto host = GetModuleHandleW(nullptr);
        auto fn = reinterpret_cast<Refresh>(GetProcAddress(host, "larp_refresh"));
        auto query = reinterpret_cast<Contract>(GetProcAddress(host, "larp_refresh_version"));
        if (fn && query) {
            const int ok = contract(query);
            if (ok < 0) {
                fault = true;
                g_ml_direct = -2;
                g_ml_direct_why = "renderer API query failed";
                return -1;
            }
            if (ok > 0) api = fn;
        }
    }
    if (api) {
        const int result = refresh(api, mem, len);
        if (result < 0) {
            fault = true;
            g_ml_direct = -2;
            g_ml_direct_why = "renderer API failed";
        }
        return result;
    }
    if (!ml_direct_ok()) return 0;
    MlWindows w{};
    if (!safe_read(g_base + ML_RVA_WIN_A, &w.cpu, 8) || !safe_read(g_base + ML_RVA_WIN_SIZE, &w.size, 8) || !safe_read(g_base + ML_RVA_WIN_B, &w.gpu, 8))
        return 0;
    if (!w.size)
        return 0;  // the pager is not open yet: Larp's own calls would pass the same nothing
    const int r = ml_call_filled(g_ml_direct_fn, &w, mem, len);
    if (r < 0) {  // (review 12-11) a fault inside Larp may leave its table lock held or its panic count up: never called
        g_ml_direct = -2;  // again this session - not by a switch, not by the give-back, not by a command
        g_ml_direct_why = "it FAULTED once - never called again until the game restarts (if the game hangs now, Larp's lock was held: restart it)";
        logf("face display: renderer refresh failed over %p (+%zu) - never called again this session", reinterpret_cast<void*>(mem), len);
    }
    return r;
}

// Forward only the position stream just written by the face editor. The
// renderer may hold a separate copy. Never replay bytes from an old actor.
bool fm_present(const FmHead& h, const std::vector<uint64_t>& words)
{
    if (!fm_holds(h, words)) return false;
    const int r = ml_direct_refresh(h.at, 0x80 + sizeof(uint64_t) * h.n);
    static int reported = -100;
    if (r != reported) {
        reported = r;
        logf("face display: refresh %d (%s)", r, r == 1 ? (face_display::api ? "renderer API" : "renderer callback") :
            g_ml_direct_why.empty() ? "waiting for renderer" : g_ml_direct_why.c_str());
    }
    return r == 1 || g_ml_direct < 0;
}
