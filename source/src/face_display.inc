// Present face edits on supported renderers after a verified mesh write.
constexpr uintptr_t ML_RVA_FILL0 = 0x9B1CC0;      // vertex-copy fill 0 (Larp's E9 jump to vertex_copy_filled_0)
constexpr uintptr_t ML_RVA_WIN_A = 0x9E1DAC0, ML_RVA_WIN_SIZE = 0x9E1DAC8;  // xmem_pager_cpu_window_A / _window_size
constexpr uintptr_t ML_RVA_WIN_B = 0x9E1DAD0;     // xmem_pager_gpu_window_B (Larp larp-game hooks.rs, this build's table)
// ---- route C direct: the installed Larp's own streamed::filled -----------------------------------------------------------
// The same call larp_refresh makes (hooks.rs: larp_hle::streamed::filled(pager_windows(), memory, len)), on the Larp the
// owner runs. Every fact it rests on is checked once, before the first call, against what was read offline from the file:
// the program's PE stamp and size (picks the build in ML_LARPS), the exact code of vertex_copy_filled_0 (it calls streamed::filled at +0x81 with
// rcx = &{window A, size, window B} read through WINDOW_GLOBALS, rdx = memory, r8 = len) and of streamed::filled's
// entry, the game's fill 0 detour landing on that vertex_copy_filled_0 (E9 -> relay "FF 25 0" -> it), and the three
// WINDOW_GLOBALS naming the title's own window globals. Any difference: never called (another Larp build).
// LarpCity v1.3.1-rc.4 (BUILD.txt commit 68ab8ca, 18814464 B, sha256 A8ADBCE4...9782)
static const uint8_t ML_SIG_VCF0_RC4[0x92] = {
    0x55, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8D, 0x6C, 0x24, 0x40, 0x48, 0xC7, 0x45, 0xF8, 0xFE, 0xFF, 0xFF, 0xFF, 0x48, 0x89, 0xCF, 0x48, 0x8B,
    0x05, 0x22, 0xDB, 0x0D, 0x01, 0xFF, 0xD0, 0x48, 0x89, 0xC6, 0x48, 0x8B, 0x47, 0x20, 0x48, 0x85, 0xC0, 0x74, 0x22, 0x48, 0x8B, 0x40, 0x20, 0x48, 0x85,
    0xC0, 0x74, 0x19, 0x8B, 0x48, 0x08, 0x44, 0x0F, 0xB7, 0x40, 0x0C, 0x41, 0x81, 0xE0, 0xFF, 0x0F, 0x00, 0x00, 0x4C, 0x0F, 0xAF, 0xC1, 0x48, 0x8B, 0x50,
    0x18, 0xEB, 0x05, 0x45, 0x31, 0xC0, 0x31, 0xD2, 0x48, 0x8B, 0x05, 0xAE, 0xDB, 0x0D, 0x01, 0x48, 0x8B, 0x00, 0x48, 0x8B, 0x0D, 0xAC, 0xDB, 0x0D, 0x01,
    0x48, 0x8B, 0x09, 0x4C, 0x8B, 0x0D, 0xAA, 0xDB, 0x0D, 0x01, 0x4D, 0x8B, 0x09, 0x48, 0x89, 0x45, 0xE0, 0x48, 0x89, 0x4D, 0xE8, 0x4C, 0x89, 0x4D, 0xF0,
    0x48, 0x8D, 0x4D, 0xE0, 0xE8, 0xAA, 0x0B, 0x34, 0x00, 0x90, 0x48, 0x89, 0xF0, 0x48, 0x83, 0xC4, 0x40, 0x5F, 0x5E, 0x5D, 0xC3};
static const uint8_t ML_SIG_FILLED_RC4[0x59] = {
    0x55, 0x56, 0x57, 0x48, 0x81, 0xEC, 0xC0, 0x00, 0x00, 0x00, 0x48, 0x8D, 0xAC, 0x24, 0x80, 0x00, 0x00, 0x00, 0x48, 0xC7, 0x45, 0x38, 0xFE, 0xFF, 0xFF,
    0xFF, 0x48, 0x85, 0xD2, 0x0F, 0x84, 0xB9, 0x01, 0x00, 0x00, 0x4C, 0x89, 0xC6, 0x4D, 0x85, 0xC0, 0x0F, 0x84, 0xAD, 0x01, 0x00, 0x00, 0x48, 0x89, 0xD7,
    0xE8, 0xA9, 0xFD, 0xFF, 0xFF, 0x48, 0x8B, 0x05, 0xB2, 0xE9, 0xD9, 0x00, 0x48, 0x85, 0xC0, 0x0F, 0x84, 0x95, 0x01, 0x00, 0x00, 0xB1, 0x01, 0x31, 0xC0,
    0xF0, 0x0F, 0xB0, 0x0D, 0xFD, 0xA9, 0xD5, 0x00, 0x0F, 0x85, 0x29, 0x01, 0x00, 0x00};
// CNF-Larp v1.2.0 (github gamingwithhomie/larp, commit 05e5f00; CNF-Larp\bin\larp.exe 17273344 B, sha256 8750A433...51DE =
// its BUILD.txt): read 12-11 from larp-running-6b15d2a4.exe (meshlive-xfer/re). Found by the hook install code (it stores
// base+0x9E1DAC0/AC8/AD0 into WINDOW_GLOBALS at +0x100C390/398/3A0, then detours base+0x9B1CC0 to +0x9B1F0) and by
// vertex_copy_filled_0's call (+0x81 -> +0x431890). streamed.rs and pieces.rs are the same source in 05e5f00 and 68ab8ca
// (git diff empty); the compiled filled saves rbx too (entry 0x5A bytes up to the lock's jne). Its note_windows
// (+0x431670) reads cpu/size/gpu at rcx+0/+8/+0x10: the call shape is rc.4's.
static const uint8_t ML_SIG_VCF0_120[0x92] = {
    0x55, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8D, 0x6C, 0x24, 0x40, 0x48, 0xC7, 0x45, 0xF8, 0xFE, 0xFF, 0xFF, 0xFF, 0x48, 0x89, 0xCF, 0x48, 0x8B,
    0x05, 0xE2, 0x10, 0xF7, 0x00, 0xFF, 0xD0, 0x48, 0x89, 0xC6, 0x48, 0x8B, 0x47, 0x20, 0x48, 0x85, 0xC0, 0x74, 0x22, 0x48, 0x8B, 0x40, 0x20, 0x48, 0x85,
    0xC0, 0x74, 0x19, 0x8B, 0x48, 0x08, 0x44, 0x0F, 0xB7, 0x40, 0x0C, 0x41, 0x81, 0xE0, 0xFF, 0x0F, 0x00, 0x00, 0x4C, 0x0F, 0xAF, 0xC1, 0x48, 0x8B, 0x50,
    0x18, 0xEB, 0x05, 0x45, 0x31, 0xC0, 0x31, 0xD2, 0x48, 0x8B, 0x05, 0x46, 0x11, 0xF7, 0x00, 0x48, 0x8B, 0x00, 0x48, 0x8B, 0x0D, 0x44, 0x11, 0xF7, 0x00,
    0x48, 0x8B, 0x09, 0x4C, 0x8B, 0x0D, 0x42, 0x11, 0xF7, 0x00, 0x4D, 0x8B, 0x09, 0x48, 0x89, 0x45, 0xE0, 0x48, 0x89, 0x4D, 0xE8, 0x4C, 0x89, 0x4D, 0xF0,
    0x48, 0x8D, 0x4D, 0xE0, 0xE8, 0x1A, 0x66, 0x39, 0x00, 0x90, 0x48, 0x89, 0xF0, 0x48, 0x83, 0xC4, 0x40, 0x5F, 0x5E, 0x5D, 0xC3};
static const uint8_t ML_SIG_FILLED_120[0x5A] = {
    0x55, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0xB8, 0x00, 0x00, 0x00, 0x48, 0x8D, 0xAC, 0x24, 0x80, 0x00, 0x00, 0x00, 0x48, 0xC7, 0x45, 0x30, 0xFE, 0xFF,
    0xFF, 0xFF, 0x48, 0x85, 0xD2, 0x0F, 0x84, 0xD9, 0x01, 0x00, 0x00, 0x4C, 0x89, 0xC6, 0x4D, 0x85, 0xC0, 0x0F, 0x84, 0xCD, 0x01, 0x00, 0x00, 0x48, 0x89,
    0xD7, 0xE8, 0xA8, 0xFD, 0xFF, 0xFF, 0x48, 0x8B, 0x05, 0xF1, 0x41, 0xBE, 0x02, 0x48, 0x85, 0xC0, 0x0F, 0x84, 0xB5, 0x01, 0x00, 0x00, 0xB1, 0x01, 0x31,
    0xC0, 0xF0, 0x0F, 0xB0, 0x0D, 0x6C, 0xCD, 0xBC, 0x00, 0x0F, 0x85, 0x49, 0x01, 0x00, 0x00};
struct MlLarpBuild {
    const char* name;
    uint32_t stamp, size;          // PE TimeDateStamp, SizeOfImage
    uintptr_t vcf0, filled, wins;  // RVAs in larp.exe
    const uint8_t* sig_vcf0;
    size_t n_vcf0;
    const uint8_t* sig_filled;
    size_t n_filled;
};
static const MlLarpBuild ML_LARPS[] = {
    {"LarpCity v1.3.1-rc.4", 0x6B1AD585, 0x0320A000, 0x9C6C0, 0x3DD2F0, 0x117A2C8, ML_SIG_VCF0_RC4, sizeof ML_SIG_VCF0_RC4, ML_SIG_FILLED_RC4,
     sizeof ML_SIG_FILLED_RC4},
    {"CNF-Larp v1.2.0", 0x6B15D2A4, 0x0308B000, 0x9B1F0, 0x431890, 0x100C390, ML_SIG_VCF0_120, sizeof ML_SIG_VCF0_120, ML_SIG_FILLED_120,
     sizeof ML_SIG_FILLED_120},
};
const MlLarpBuild* g_ml_larp = nullptr;  // the build matched (by stamp + size; its code bytes checked too)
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
    const uintptr_t larp = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    uint32_t lfa = 0, stamp = 0, size = 0;
    if (!larp || !g_base || !safe_read(larp + 0x3C, &lfa, 4) || lfa > 0x1000 || !safe_read(larp + lfa + 8, &stamp, 4) || !safe_read(larp + lfa + 0x50, &size, 4))
        return no("the program's header cannot be read");
    const MlLarpBuild* L = nullptr;
    for (const MlLarpBuild& k : ML_LARPS)
        if (stamp == k.stamp && size == k.size)
            L = &k;
    if (!L) {
        char b[200];
        snprintf(b, sizeof b, "not a Larp read offline (PE stamp %08x size %08x; known: %08x %08x = %s, %08x %08x = %s)", stamp, size, ML_LARPS[0].stamp,
                 ML_LARPS[0].size, ML_LARPS[0].name, ML_LARPS[1].stamp, ML_LARPS[1].size, ML_LARPS[1].name);
        g_ml_direct_why = b;
        return false;
    }
    g_ml_larp = L;
    uint8_t v[0x100], f[0x100];
    if (L->n_vcf0 > sizeof v || L->n_filled > sizeof f)
        return no("internal: signature too long");
    if (!safe_read(larp + L->vcf0, v, L->n_vcf0) || memcmp(v, L->sig_vcf0, L->n_vcf0) != 0)
        return no(L == &ML_LARPS[0] ? "vertex_copy_filled_0 is not the code read offline (rc.4 stamp)" : "vertex_copy_filled_0 is not the code read offline (v1.2.0 stamp)");
    if (!safe_read(larp + L->filled, f, L->n_filled) || memcmp(f, L->sig_filled, L->n_filled) != 0)
        return no(L == &ML_LARPS[0] ? "streamed::filled is not the code read offline (rc.4 stamp)" : "streamed::filled is not the code read offline (v1.2.0 stamp)");
    uint8_t j[5] = {}, r[14] = {};
    if (!safe_read(g_base + ML_RVA_FILL0, j, sizeof j) || j[0] != 0xE9)
        return later("the game's fill 0 is not detoured (no E9)");
    int32_t rel = 0;
    memcpy(&rel, j + 1, 4);
    // larp-loader detour.rs: the five-byte jump goes to the hook itself where it is in reach, else to a relay
    // "jmp [rip+0]; <hook>" in a page near the target
    const uintptr_t to = g_base + ML_RVA_FILL0 + 5 + static_cast<int64_t>(rel);
    uint64_t hook = to;
    if (to != larp + L->vcf0) {
        if (!safe_read(to, r, sizeof r) || r[0] != 0xFF || r[1] != 0x25 || r[2] || r[3] || r[4] || r[5])
            return later("the game's fill 0 jumps neither to vertex_copy_filled_0 nor to a relay \"jmp [rip+0]\"");
        memcpy(&hook, r + 6, 8);
    }
    if (hook != larp + L->vcf0)
        return later("the game's fill 0 does not go to this Larp's vertex_copy_filled_0");
    uint64_t wg[3] = {};
    if (!safe_read(larp + L->wins, wg, sizeof wg) || wg[0] != g_base + ML_RVA_WIN_A || wg[1] != g_base + ML_RVA_WIN_SIZE || wg[2] != g_base + ML_RVA_WIN_B)
        return later("Larp's window globals do not name the title's window globals");
    g_ml_direct_fn = larp + L->filled;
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
// 1 passed on; 0 refused (not this Larp, or the windows are not set up yet); -1 faulted.
// pieces::filled looks the range up by the title's own address (pieces::make's `system` = the buffer's +0x18, here the
// block itself), so the range need not lie in window A; a range no piece meets is a no-op there (FILLS_NO_PIECE).
// The windows are passed exactly as Larp reads them (pager_windows), so its note_windows stores what it would anyway.
int ml_direct_refresh(uintptr_t mem, size_t len)
{
    if (!ml_direct_ok() || !mem || !len || len > (256u << 20))
        return 0;
    MlWindows w{};
    if (!safe_read(g_base + ML_RVA_WIN_A, &w.cpu, 8) || !safe_read(g_base + ML_RVA_WIN_SIZE, &w.size, 8) || !safe_read(g_base + ML_RVA_WIN_B, &w.gpu, 8))
        return 0;
    if (!w.size)
        return 0;  // the pager is not open yet: Larp's own calls would pass the same nothing
    const int r = ml_call_filled(g_ml_direct_fn, &w, mem, len);
    if (r < 0) {  // (review 12-11) a fault inside Larp may leave its table lock held or its panic count up: never called
        g_ml_direct = -2;  // again this session - not by a switch, not by the give-back, not by a command
        g_ml_direct_why = "it FAULTED once - never called again until the game restarts (if the game hangs now, Larp's lock was held: restart it)";
        logf("ml route c direct: streamed::filled FAULTED over %p (+%zu) - never called again this session", reinterpret_cast<void*>(mem), len);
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
        logf("face display: refresh %d (%s)", r, r == 1 ? g_ml_larp->name :
            g_ml_direct_why.empty() ? "waiting for renderer" : g_ml_direct_why.c_str());
    }
    return r == 1 || g_ml_direct < 0;
}
