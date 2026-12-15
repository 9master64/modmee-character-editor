#include "garment_rgb.hpp"
namespace clothing_rgb
{
constexpr int toggle = 972, next = 973, apply = 974, reset = 975, prev = 976;
bool &open = material_rgb::garmentPage;
std::vector<Snapshot> worn;
std::vector<Preview> edits;
size_t current = 0;
int revision = 1;
uint32_t session = 1;
void prime();
bool valid(uintptr_t a)
{
    return a >= 0x10000 && a < 0x7ffffffff000ULL && !(a & 7);
}
bool ptrAt(uintptr_t a, uintptr_t &p)
{
    return rd(a, p) && valid(p);
}
// A layout mismatch disables dyeing independently of preset selection.
// Check both the request path and the code consuming the layer colours.
bool profile()
{
    static const Site request{0x4d36f0, {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53,
                                         0x48, 0x81, 0xec, 0x90, 0,    0,    0,    0x48, 0x89, 0xce}};
    static const Site setup{0x35b55d5, {0x0f, 0xb6, 0x54, 0x08, 0x25, 0x44, 0x0f, 0xb6, 0x4c, 0x08, 0x24,
                                        0x48, 0x89, 0xf1, 0x89, 0x54, 0x24, 0x20, 0x44, 0x89, 0xf2}};
    static const Site populate{0x4d3b83,
                               {0x4c, 0x89, 0xf1, 0xe8, 0xf5, 0x7e, 0x2f, 0x01, 0xba, 0, 0x0f, 0, 0, 0x4c, 0x89, 0xf1}};
    static const Site commit{0x4d3910, {0x89, 0xd0, 0x48, 0xc1, 0xe0, 0x07, 0x44, 0x89, 0x44, 0x01, 0x74, 0xc3}};
    return site_ok(request) && site_ok(setup) && site_ok(populate) && site_ok(commit);
}
bool offsetOk(uint32_t v)
{
    return v > 0 && !(v % 0xf00) && v < 320 * 0xf00;
}
// Read one bounded slot only after all parallel arrays cover it. The renderer
// owns offset. The stock material table must never be modified in place.
bool sample(uintptr_t ped, unsigned i, Snapshot &s)
{
    auto &g = s.g;
    g.actor = ped;
    g.slot = i;
    uint32_t count = 0, n = 0, gate = 0, capacity = 0;
    uintptr_t state = 0, models = 0, model = 0;
    uint8_t ready = 0;
    if (!valid(ped) || i >= 64 || !ptrAt(ped + 0x28, g.handler) || !ptrAt(g.handler + 0x150, g.appearance) ||
        !rd(g.appearance + 0x1c, count) || count > 64 || i >= count || !ptrAt(g.appearance + 0x20, g.list) ||
        !rd(g.appearance + 0x28, n) || n > 64 || i >= n || !ptrAt(g.appearance + 0x30, models) ||
        !ptrAt(g.handler + 0x300, g.render) || !ptrAt(g.handler + 0x870, state) || !rd(state + 12, capacity) ||
        capacity > 128 || i >= capacity || !ptrAt(state + 16, g.textureList))
        return false;
    auto rec = g.list + 0x110 * i;
    if (!rd(rec + 0x26, ready) || ready != 1 || !rd(g.handler + 0x318 + i * 4, gate) || !gate ||
        !ptrAt(rec + 8, g.preset) || !ptrAt(g.preset + 8, g.table) || !rd(rec + 0x24, g.wear) || !rd(rec + 0x25, g.blend) ||
        !rd(g.render + i * 128 + 0x74, s.offset) || !rd(rec + 0x10, g.item) || !g.item || g.item == 0xffffffffu ||
        !rd(rec + 0x1c, g.place) || !rd(g.table + 4, g.flags) ||
        !rd(g.table + 0x7c, g.size) || !g.size || g.size > 512 || !ptrAt(g.table + 0x80, g.colours))
        return false;
    for (int k : {48, 24, 0})
        if (ptrAt(models + i * 80 + k, model))
        {
            g.piece = model;
            break;
        }
    if (!g.piece)
        return false;
    s.params.resize(g.size);
    if (!safe_read(g.colours, s.params.data(), g.size * sizeof(Parameter)))
        return false;
    auto t = std::find_if(s.params.begin(), s.params.end(), usable);
    return offsetOk(s.offset) && t != s.params.end();
}
uintptr_t actor()
{
    if (!g_cc.open || g_cc.cmp || g_load_screen || g_load_now)
        return 0;
    if (g_pe.on)
    {
        // An Any person edit is local to its current copy, including on close.
        auto p = cc_doll_ptr();
        if (!p || !g_doll.want || cc_doll_unseen() || g_doll.mir || g_pe.session <= 0 || !g_pe.base_ok || g_pe.look_apply ||
            !g_pe.model || g_pe.model != g_doll.model || g_pe.who != g_doll.who || g_doll.want_who != g_doll.who)
            return 0;
        auto real = real_player_ptr();
        return real && real != p && ped_ptr_by_handle(g_doll.h) == p ? p : 0;
    }
    if (g_npc_browse || (g_cc_who != PERSCHAR_LUCIA && g_cc_who != PERSCHAR_JASON))
        return 0;
    return cc_pose_target();
}
void refresh()
{
    static double due = 0;
    static uintptr_t last = 0;
    if (open && !material_rgb::garmentActive())
        open = false;
    // Discover editable pieces before offering the button. Avoid moving
    // the catalogue rows under the cursor while a temporary outfit is on.
    auto p = g_cc.open && (g_cc.page == P_WHO || material_rgb::clothes()) ? actor() : 0;
    if (!open && p && last == p && su_tryon_on())
        return;
    if (!g_cc.open)
        edits.clear();
    if (!p)
    {
        open = false;
        if (last || !worn.empty())
        {
            worn.clear();
            current = 0;
            last = 0;
            ++revision;
            ++session;
        }
        return;
    }
    if (last == p && g_now < due)
        return;
    due = g_now + 0.35;
    bool changed = last != p;
    last = p;
    std::vector<Snapshot> now;
    bool ok = profile();
    if (ok)
        for (unsigned i = 0; i < 64; ++i)
        {
            Snapshot s;
            if (sample(p, i, s))
                now.push_back(std::move(s));
        }
    if (now.empty()) open = false;
    if (changed || now != worn)
    {
        // A card opens the controls for a single item. Never silently point
        // its wheel at the next piece when the outfit is rebuilt.
        if (open && !g_pe.on && (changed || current >= now.size() || current >= worn.size() ||
            worn[current].g.item != now[current].g.item || worn[current].g.place != now[current].g.place))
            open = false;
        edits.erase(std::remove_if(edits.begin(), edits.end(),
                                   [&](auto &e) {
                                       return std::none_of(now.begin(), now.end(), [&](auto &s) { return e.matches(s); });
                                   }),
                    edits.end());
        if (current >= now.size())
            current = 0;
        worn = std::move(now);
        ++session;
        if (open) prime();
        ++revision;
    }
}
bool invoke(const Garment &g, uintptr_t arg)
{
    using Request = void (*)(uintptr_t, uint32_t, uintptr_t, uint32_t, uint32_t);
    __try
    {
        reinterpret_cast<Request>(g_base + 0x4d36f0)(g.handler, g.slot, arg, g.wear, g.blend);
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return false;
    }
}
std::vector<Choice> choices;
bool fault = false;
void remember(const Snapshot &source, uint32_t rgb, bool restore)
{
    auto owner = g_cc_who;
    for (auto &choice : choices)
        if (choice.who == owner && sameDesign(source, choice.source))
        {
            choice.rgb = rgb;
            choice.restore = restore;
            choice.doll = source;
            choice.retries = 0;
            choice.since = -1;
            choice.pending = true;
            return;
        }
    if (!restore)
        choices.push_back({owner, source, rgb, false, {}, source});
}
bool busy();
bool eligibleWorld();
void sync()
{
    static double due = 0;
    static uintptr_t last = 0;
    static std::vector<Snapshot> previous;
    if (fault || choices.empty() || g_pe.on || g_load_screen || g_load_now)
    {
        last = 0;
        return;
    }
    if (g_now < due)
        return;
    due = g_now + 0.45;
    bool editor = g_cc.open;
    auto ped = editor ? actor() : eligibleWorld() ? real_player_ptr() : 0;
    static double reportAt = 0;
    const bool report = !editor && g_now >= reportAt;
    if (report)
        reportAt = g_now + 30;
    if (!ped || busy() || !profile())
    {
        if (report)
            logf("Garment RGB waiting for player %d, busy %d, profile %d", !!ped, busy(), profile());
        last = 0;
        return;
    }
    auto owner = editor ? g_cc_who : g_who_played;
    std::vector<Snapshot> all;
    for (unsigned i = 0; i < 64; ++i)
    {
        Snapshot s;
        if (sample(ped, i, s))
            all.push_back(std::move(s));
    }
    if (report)
        logf("Garment RGB player %08x, %zu layered items, %zu choices, stable %d", owner, all.size(), choices.size(),
             last == ped && all == previous);
    if (last != ped || all != previous)
    {
        last = ped;
        previous = all;
        return;
    }
    for (auto it = choices.begin(); it != choices.end();)
    {
        auto &pick = *it;
        if (pick.who != owner || !pick.allow(g_now) || (editor && pick.restore))
        {
            ++it;
            continue;
        }
        const auto *selected = uniqueMatch(all, pick.source);
        auto &bound = editor ? pick.doll : pick.world;
        // Reset only a world material that is still in the exact state we left it in.
        if (pick.restore && (!selected || !bound.g.actor || *selected != bound))
        {
            it = choices.erase(it);
            continue;
        }
        if (!selected)
        {
            if (report)
                logf("Garment RGB no unique match for %08x at %08x", pick.source.g.item, pick.source.g.place);
            ++it;
            continue;
        }
        auto &s = *selected;
        if (!pick.restore && (editor || !pick.pending) && bound == s)
        {
            if (editor && std::none_of(edits.begin(), edits.end(), [&](const auto &e) { return e.matches(s); }))
                edits.push_back({s, s.offset, pick.rgb});
            ++it;
            continue;
        }
        Copy copy;
        if (!pick.restore && !copy.prepare(s, pick.rgb, safe_read))
        {
            ++it;
            continue;
        }
        Snapshot before, after;
        if (!sample(ped, s.g.slot, before) || before != s)
            return;
        if (!invoke(s.g, pick.restore ? s.g.preset : uintptr_t(copy.preset.data())) || !sample(ped, s.g.slot, after) ||
            after.g != s.g || after.params != s.params)
        {
            fault = true;
            logf("Garment RGB stopped after a failed refresh");
            return;
        }
        logf("Garment RGB %s %s %u #%06x %u -> %u", editor ? "preview" : "world", pick.restore ? "restore" : "wear",
             s.g.slot, pick.rgb, s.offset, after.offset);
        if (pick.restore)
        {
            choices.erase(it);
            return;
        }
        if (editor)
        {
            edits.erase(std::remove_if(edits.begin(), edits.end(), [&](const auto &e) {
                return e.base.g.slot == s.g.slot;
            }), edits.end());
            edits.push_back({s, after.offset, pick.rgb});
        }
        else
            pick.pending = false;
        bound = after;
        ++pick.retries;
    }
}

void press(int action, int rev, bool live = false)
{
    if ((g_cc.page != P_WHO && !material_rgb::clothes()) || !actor() || g_cc.cmp)
        return;
    if (action == toggle)
    {
        if (!open && (fault || worn.empty() || worn.front().g.actor != actor()))
            return;
        open = !material_rgb::garmentActive();
        ++session;
        material_rgb::garmentHost = g_cc.page;
        if (material_rgb::clothes())
        {
            if (open)
            {
                const int kind = g_wd_sel[cc_wd_index(g_cc.page)];
                for (size_t i = 0; i < worn.size(); ++i)
                    if (wd_kind_of(worn[i].g.item) == kind) { current = i; break; }
            }
            g_cc.top = g_cc.sel = 0;
            g_cc.search.clear();
            g_clothcolour.kind = -1;
        }
        if (open) prime();
        ++revision;
        return;
    }
    if ((!material_rgb::garmentActive() && !(live && material_rgb::clothes())) ||
        worn.empty() || current >= worn.size() || rev != revision)
        return;
    if (action == next || action == prev)
    {
        current = (current + (action == next ? 1 : worn.size() - 1)) % worn.size();
        ++session;
        prime();
        ++revision;
        return;
    }

    static double due = 0;
    if (fault || !profile())
    {
        g_cc_note = "Garment RGB unavailable on this build.";
        return;
    }
    if (busy() || (!live && action != reset && g_now < due))
    {
        g_cc_note = "Unavailable during a transition or save.";
        return;
    }
    auto &s = worn[current];
    auto it = std::find_if(edits.begin(), edits.end(), [&](auto &e) { return e.matches(s); });
    bool undo = action == reset;
    if (undo && it == edits.end())
        return;
    if (!undo && action != apply)
        return;
    if (!undo && !g_pe.on && choices.size() >= 64 && std::none_of(choices.begin(), choices.end(), [&](const auto &c) {
            return c.who == g_cc_who && sameDesign(c.source, s);
        }))
    {
        g_cc_note = "Session colour limit reached.";
        return;
    }
    if (!uniqueMatch(worn, s))
    {
        g_cc_note = "Matching pieces cannot be separated.";
        return;
    }
    auto rgb = uint32_t(material_rgb::garment.rgb);
    Copy copy;
    if (!undo && !copy.prepare(s, rgb, safe_read))
    {
        g_cc_note = "The material changed. Reselect the piece.";
        return;
    }
    Snapshot before;
    if (!sample(actor(), s.g.slot, before) || before != s)
    {
        g_cc_note = "Outfit changed. Wait for it to settle.";
        return;
    }
    due = g_now + .10;
    if (!invoke(s.g, undo ? s.g.preset : uintptr_t(copy.preset.data())))
    {
        fault = true;
        logf("Garment RGB request failed, disabled");
        g_cc_note = "Preview disabled for this session.";
        return;
    }
    Snapshot after;
    if (!sample(actor(), s.g.slot, after) || after.g != s.g || after.params != s.params)
    {
        fault = true;
        logf("Garment RGB postcondition failed");
        g_cc_note = "Material changed during preview.";
        return;
    }

    if (undo)
    {
        if (after.offset == s.offset && s.offset != it->base.offset)
        {
            g_cc_note = "Reset not confirmed.";
            return;
        }
        edits.erase(it);
        g_cc_note = "Original preset requested.";
    }
    else
    {
        if (after.offset == s.offset)
        {
            g_cc_note = "The renderer kept the same colour.";
            return;
        }
        if (it != edits.end())
        {
            it->offset = after.offset;
            it->rgb = rgb;
        }
        else
            edits.push_back({s, after.offset, rgb});
        g_cc_note =
            g_pe.on ? "Preview only. Closing discards this colour." : "Colour applied. Close F5 to wear it this session.";
    }
    if (!g_pe.on)
    {
        logf("Garment RGB %s for %08x item %08x at %08x", undo ? "reset" : "apply", g_cc_who, s.g.item, s.g.place);
        remember(after, rgb, undo);
    }
    s.offset = after.offset;
    if (undo) {
        ++session;
        prime();
    }
    ++revision;
}
void rows(CcView &v)
{
    if (!actor() || (!open && (fault || worn.empty() || worn.front().g.actor != actor())))
        return;
    const bool clothes = material_rgb::clothes();
    const bool expanded = material_rgb::garmentActive();
    const bool accessories = clothes && cc_wd_index(g_cc.page) == 4;
    if (!expanded && !g_pe.on) return;
    const char *labelText = !expanded ? "Preview garment colour" :
                            accessories ? "Back to accessories" : clothes ? "Back to clothes" : "Back";
    cc_row(v, 0, labelText, toggle, 0, g_pe.on ? "Preview only" : expanded ? "This session" : "Dye worn pieces");
    if (!expanded)
        return;
    if (fault || !profile())
    {
        cc_row(v, 4, "Garment RGB unavailable on this build.");
        return;
    }
    if (worn.empty())
    {
        cc_row(v, 4, "No editable colour layers on this copy.");
        return;
    }
    auto &s = worn[current];
    auto t = std::find_if(s.params.begin(), s.params.end(), usable);
    if (t == s.params.end())
        return;
    char label[80];
    snprintf(label, sizeof label, "Piece %u   /   original #%06X", s.g.slot + 1, unpack(t->value));
    const auto *piece = wd_find(s.g.item);
    const auto *extra = piece ? nullptr : wd_extra(s.g.item);
    const std::string name = piece ? wd_label(*piece) : extra ? extra->label : label;
    if (clothes)
        cc_row(v, 2, cc_upper(name));
    const std::string position = std::to_string(current + 1) + " / " + std::to_string(worn.size());
    if (g_pe.on) {
        cc_row(v, 0, "Next garment", next, revision, clothes ? position : name);
        cc_row(v, 0, "Previous garment", prev, revision);
    }
    material_rgb::garment.draw(v, clothes ? "Colour" : "Garment dye", material_rgb::garmentTrack);
    if (g_pe.on)
        cc_row(v, 0, "Preview colour", apply, revision, "Copy only");
    else
        cc_row(v, 0, "Done", toggle, 0, "Live colour");
    for (auto &e : edits)
        if (e.matches(s))
        {
            cc_row(v, 0, "Restore original colour", reset, revision);
            break;
        }
}

// Keep the regular catalogue, colour variants and search intact while collapsed.
// An expanded panel owns the wheel and never renders try-on cards underneath.
bool clothesPanel(CcView &v)
{
    if (!material_rgb::clothes() || !actor())
        return false;
    const bool expanded = material_rgb::garmentActive();
    if (!expanded && (!g_pe.on || !g_cc.search.empty() || g_clothcolour.kind >= 0))
        return false;
    rows(v);
    if (expanded)
    {
        g_wd_strip_kinds.clear();
        v.keys = g_pe.on ? "Adjust colour and choose Preview colour" : "Live colour   Drag the wheel or RGB sliders   Done returns to the wardrobe";
    }
    return expanded;
}
} // namespace clothing_rgb
