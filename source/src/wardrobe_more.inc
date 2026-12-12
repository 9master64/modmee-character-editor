// Collect unlisted pieces without trying anything on a character. The running
// table is authoritative. Additional measured IDs still need a successful
// round trip in an empty outfit. Request the base state and check the item
// identity on readback, as the game can normalize the state.
struct WdLibraryEntry {
    uint32_t h, slot;
    const char* name = nullptr;
    uint8_t featured = 0;
};
#include "wardrobe_index.inc"
constexpr uint32_t WD_MASK = 0x7505EF42u, WD_WRAP = 0xBF718B3Au, WD_BAND = 0xB8F8D0AEu, WD_PIGMENT = 0x83BC550Au;
int wd_library_group(uint32_t sl)
{
    return sl == WD_MASK ? 0 : sl == WD_WRAP ? 1 : sl == WD_BAND ? 2 : sl == WD_PIGMENT ? 3 : -1;
}
struct WdLibrary {
    bool started = false;
    size_t next = 0;
    std::vector<WdLibraryEntry> pending, accepted;
    size_t counts[4] = {};
};
WdLibrary g_wd_library;
bool wd_library_tick(int budget)
{
    auto& r = g_wd_library;
    if (!r.started) {
        r.started = true;
        std::unordered_set<uint32_t> skip;
        for (const auto& p : pp::PIECES)
            skip.insert(p.h);  // named people still need the owner and adult checks
        skip.insert(0x764295ABu);  // the empty parent for the mascot family
        auto consider = [&](WdLibraryEntry e) {
            if (!e.h || wd_library_group(e.slot) < 0 || skip.count(e.h) || wd_find(e.h) ||
                g_wd_item_piece.count(e.h) || in(zt::CHILD_ITEMS, e.h) || in(zt::HEADS, e.h) ||
                is_body_mesh(e.h) || in(zt::BARE_LAYERS, e.h) || in(zt::PUBIC, e.h))
                return;
            skip.insert(e.h);
            const auto live = g_wd_slot.find(e.h);
            if (live != g_wd_slot.end() && live->second != e.slot)
                return;
            r.pending.push_back(e);
        };
        for (const auto& e : WD_LIBRARY)
            consider(e);
        for (const auto& [h, sl] : g_wd_slot)
            consider({h, sl});
    }
    while (budget-- > 0 && r.next < r.pending.size()) {
        const auto& e = r.pending[r.next];
        const uint32_t c = coll_new();
        if (!coll_valid(c))
            return false;
        bool accepted = false;
        if (coll_insert(c, e.h, WD_BASE)) {
            const auto a = coll_items(c);
            accepted = a.size() == 1 && a.front().h == e.h;
        }
        coll_release(c);
        if (accepted) {
            r.accepted.push_back(e);
            ++r.counts[wd_library_group(e.slot)];
        }
        if (e.featured)
            logf("mask library: %s %08x, live slot %08x, scratch %s", e.name, e.h, wd_slot(e.h), accepted ? "accepted" : "refused");
        ++r.next;
    }
    return r.next == r.pending.size();
}
std::string wd_library_label(const WdLibraryEntry& e)
{
    const char* base = e.name ? e.name : e.slot == WD_MASK ? "Full mask" : e.slot == WD_WRAP ? "Face cover" :
                       e.slot == WD_BAND ? "Head wrap" : "Hair tint";
    char label[80];
    snprintf(label, sizeof label, "%s %08X", base, e.h);
    return label;
}
