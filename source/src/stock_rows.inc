// Native states observed in stock outfits. No speculative inserts, generated
// hashes, tint calls, or new owners. The original must already be available.
void wd_stock_build()
{
    for (const auto& s : WD_STATES) {
        if (!s.item || !s.original || !s.state || s.original == s.state || !s.slot ||
            s.caption.empty() || !s.family || (s.sex != 1 && s.sex != 2) ||
            !((s.kind >= 0 && s.kind <= 21) || (s.kind >= 26 && s.kind <= 28)) ||
            wd_slot(s.item) != s.slot || wd_kind_of(s.item) != s.kind) continue;
        const auto* p = wd_find(s.item);
        const auto* x = wd_extra(s.item);
        if (s.shop) {
            if (!p || x || s.owner || p->sex != s.sex || wd_catalog_item(s.item).v != s.original) continue;
            const size_t i = static_cast<size_t>(p - wd::PIECES);
            if (i >= g_wd_kits.size() || g_wd_kits[i].items.size() != 1 ||
                g_wd_kits[i].items.front() != s.item) continue;
        } else if (p || !x || x->kind != s.kind || x->model != s.owner ||
                   x->v != s.original || (x->sex && x->sex != s.sex) ||
                   (x->model && !x->sex) || g_wd_item_piece.count(s.item)) continue;
        auto& states = g_wd_states[s.item];
        if (states.empty()) states.push_back(s.original);
        if (states.front() != s.original || std::find(states.begin(), states.end(), s.state) != states.end()) continue;
        states.push_back(s.state);
        WdExtra row;
        row.h = s.item;
        row.v = s.state;
        row.sex = static_cast<uint8_t>(s.sex);
        row.kind = s.kind;
        row.model = s.owner;
        row.stock = &s;
        row.title = p ? wd_label(*p) : x->label;
        row.label = row.title + " - " + s.caption;
        char id[24];
        snprintf(id, sizeof id, " state %08x", s.state);
        row.low = wd_lower(row.label) + id;
        g_wd_extra.push_back(std::move(row));
    }
}
