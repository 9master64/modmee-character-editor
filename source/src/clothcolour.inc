// The stock wardrobe represents colourways as separate catalogue IDs. This view
// only chooses between those IDs. The standard A_WD_PIECE action already handles
// try-on, Undo and the selected character's save. Never touch shared materials.
constexpr int A_CLOTH_VIEW = 906;
struct ClothColourView {
    int kind = -1;
    uint32_t who = 0;
    bool cross = false;
} g_clothcolour;

bool clothcolour_available(int k)
{
    return !g_pe.on && (g_cc_who == PERSCHAR_LUCIA || g_cc_who == PERSCHAR_JASON) &&
           ((k >= 0 && k <= 16) || (k >= 26 && k <= 28));
}

void clothcolour_press(int k, int chip)
{
    if (!clothcolour_available(k) || !cc_is_wd(g_cc.page) || cc_wd_index(g_cc.page) != 3 ||
        g_wd_sel[3] != k || chip > 1)
        return;
    const bool show = chip < 0 ? g_clothcolour.kind != k : chip == 1;
    g_clothcolour = {show ? k : -1, g_cc_who, g_wear_cross};
    g_cc.search.clear();
    ++g_cc.top;
}

// A shop item is an exact anchor. Inferring a kit from just one of its internal
// items can select a different garment, so ambiguous and unknown items stay out.
const wd::Piece* clothcolour_current(const WearSet& w, int k, int sex)
{
    const auto& on = w.has(k) ? w.kinds.at(k) : g_wd_seen;
    const wd::Piece* result = nullptr;
    for (const auto& x : on) {
        const wd::Piece* p = wd_find(x.h);
        if (!p || p->cat != k)
            continue;
        if (!p->name || p->name >= std::size(wd::STR) || !wd_fits(*p, sex) || !wd_usable(*p) ||
            (result && p != result))
            return nullptr;
        result = p;
    }
    return result;
}

bool clothcolour_rows(CcView& v, int k, int sex, const WearSet& w)
{
    if (!clothcolour_available(k) || g_clothcolour.who != g_cc_who || g_clothcolour.cross != g_wear_cross ||
        g_clothcolour.kind != k)
        g_clothcolour = {};
    if (!clothcolour_available(k))
        return false;
    const bool show = g_clothcolour.kind == k;
    cc_row(v, 5, "All pieces|Colours & patterns", A_CLOTH_VIEW, k, cc_flags(2, show ? 1 : 0));
    if (!show)
        return false;

    v.keys = "Type to filter   Up/Down choose   Enter keeps a preset   Home restores default   Esc or F5 close";
    cc_row(v, 0, "Default", A_WD_DEFAULT, k, cr_default_word());
    if (!wd_kits_ready() || !g_wd_slots_done) {
        cc_row(v, 4, "Reading the game's wardrobe...");
        return true;
    }
    const wd::Piece* base = clothcolour_current(w, k, sex);
    if (!base) {
        cc_row(v, 4, "Choose a named item in All pieces and press Enter to see its game presets.");
        return true;
    }
    // Some accepted shirts have no direct slot in the loaded table. Compare
    // their kit parts too. A missing slot can join a design only if its known
    // variants agree. This must stay symmetric when a preview becomes the base.
    auto places = [](uint32_t h) {
        auto ids = wd_places(h);
        std::sort(ids.begin(), ids.end());
        return ids;
    };
    const auto slots = places(base->h);
    std::vector<uint32_t> known;
    bool split = false;
    std::vector<uint16_t> presets;
    for (uint16_t i : wd_kind_list(k)) {
        const wd::Piece& p = wd::PIECES[i];
        if (p.name != base->name || p.sex != base->sex || !wd_usable(p))
            continue;
        presets.push_back(i);
        const auto ids = places(p.h);
        if (!ids.empty()) {
            if (known.empty()) known = ids;
            else if (known != ids) split = true;
        }
    }
    if (split)
        presets.erase(std::remove_if(presets.begin(), presets.end(), [&](uint16_t i) {
            const auto h = wd::PIECES[i].h;
            return h != base->h && (slots.empty() || places(h) != slots);
        }), presets.end());
    cc_row(v, 2, cc_upper(wd::STR[base->name]) + " - " + std::to_string(presets.size()) +
             (presets.size() == 1 ? " GAME PRESET" : " GAME PRESETS"));
    const WdSearch q(g_cc.search);
    size_t visible = 0;
    for (uint16_t i : presets) {
        const wd::Piece& p = wd::PIECES[i];
        if (!q.shop(i))
            continue;
        std::string label = p.var && p.var < std::size(wd::STR) ? wd::STR[p.var] : "Original";
        // Different IDs sometimes have identical translated colour names.
        int n = 0, pos = 0;
        for (uint16_t j : presets)
            if (wd::PIECES[j].var == p.var) {
                ++n;
                if (i == j) pos = n;
            }
        if (n > 1)
            label += " (" + std::to_string(pos) + "/" + std::to_string(n) + ")";
        const bool on = p.h == base->h && wd_marked(w.has(k) ? w.kinds.at(k) : g_wd_seen, wd_catalog_item(p.h));
        // Wear and the click-to-preview path both require a list row (kind 6).
        cc_row(v, 6, label, A_WD_PIECE, i, on ? "on now" : "", on);
        ++visible;
    }
    if (!visible)
        cc_row(v, 4, "No matching presets. Clear the search to see all colours.");
    else if (presets.size() == 1)
        cc_row(v, 4, "This design has one listed preset. Choose All pieces for other designs.");
    return true;
}
