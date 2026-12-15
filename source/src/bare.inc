// bare.inc - Select anatomy layers in the skin tone of the current body.
//  - Women: the game's bare upper layer (nipples) and lower layer, picked by the plain body part she wears (same skin
//    texture, zb::BARE_MATCH), else the layer whose measured skin colour (female_colours.inc) is nearest to hers
//    (BN_SKIN: her plain part, else her other body part, else her head), and Lucia's pubic hair with the lower layer.
//  - Men: the male lower layer whose measured colour (BN_DONORS) is nearest to his body (BN_SKIN), else Jason's base.
// Two uses: (1) Modmee's keepers (want_from_plain for Lucia's look, ol_want for a whole look) keep these layers when
// Scenes or Naked put them on (12-13 log: "dress gate ... changes: -768f20fb -1058a252" one second after Scenes
// undressed the player, and "-7d49e472" on Jason); a man's lower layer is kept only in the tone that fits his body.
// (2) Private builds: Naked puts them on. A layer exists for the game only while a model whose wardrobe holds it is in
// memory, so those models are asked for (bn_hold) the first time Naked needs them and let go at unload.
// Credit for the layer tables and the way they are put on: KLVS and Z-ROX (GPL-3.0). The colours are our own scan.
#include "zrox_bare.hpp"
#include "male_colours.inc"
#include "female_colours.inc"

bool bn_sorted(const uint32_t* p, size_t n, uint32_t h) { return std::binary_search(p, p + n, h); }
bool bn_female_layer(uint32_t h, int zone = -1)
{
    for (const auto& l : BN_FLAYER)
        if (l.item == h && (zone < 0 || l.zone == zone))
            return true;
    return false;
}
bool bn_pubic(uint32_t h) { return bn_sorted(zt::PUBIC, std::size(zt::PUBIC), h); }
bool bn_male_layer(uint32_t h)
{
    for (const auto& d : BN_DONORS)
        if (d.item == h)
            return true;
    return false;
}
// The measured skin colour for a zone (0 lower, 1 upper): that zone's plain part, else the other body part, else the
// head. Exact item and state first, then the item in any state; an item whose rows disagree is skipped.
const BnColour* bn_tone(const std::vector<Item>& items, int zone, int& from)
{
    const BnColour* z[3]{};
    bool amb[3]{};
    for (int pass = 0; pass < 2; ++pass) {
        for (const auto& it : items) {
            auto p = std::lower_bound(std::begin(BN_SKIN), std::end(BN_SKIN), it.h,
                                      [](const BnColour& row, uint32_t h) { return row.item < h; });
            for (; p != std::end(BN_SKIN) && p->item == it.h; ++p) {
                if ((pass == 0 && p->variant != it.v) || p->priority < 0 || p->priority > 2)
                    continue;
                const auto* prev = z[p->priority];
                if (prev && (prev->r != p->r || prev->g != p->g || prev->b != p->b))
                    amb[p->priority] = true;
                z[p->priority] = p;
            }
        }
        const int order[3] = {zone, 1 - zone, 2};
        for (int k : order)
            if (z[k] && !amb[k]) {
                from = k;
                return z[k];
            }
    }
    from = -1;
    return nullptr;
}
int bn_d2(int r, int g, int b, int r2, int g2, int b2) { return (r - r2) * (r - r2) + (g - g2) * (g - g2) + (b - b2) * (b - b2); }
// The male lower layer for a man wearing `items`: the measured donors nearest to his tone (ties: all of them, table
// order), else Jason's base. Never empty.
std::vector<Item> bn_male_fits(const std::vector<Item>& items, const BnColour** tone = nullptr)
{
    int from = -1;
    const BnColour* t = bn_tone(items, 0, from);
    if (tone)
        *tone = t;
    std::vector<Item> v;
    if (!t) {
        v.push_back({0x7D49E472u, 0x339EBDBAu});
        return v;
    }
    int best = 1 << 30;
    for (const auto& d : BN_DONORS)
        best = std::min(best, bn_d2(t->r, t->g, t->b, d.r, d.g, d.b));
    for (const auto& d : BN_DONORS)
        if (bn_d2(t->r, t->g, t->b, d.r, d.g, d.b) == best)
            v.push_back({d.item, d.variant});
    return v;
}
// ---- the lower layer's content tag ----------------------------------------------------------------------------------
// The game takes a women's lower layer into an outfit only while its content tag is on (Scenes: on while the outfit is
// built and asked for). Every outfit Modmee builds goes through insert_items: a list with such a layer switches the tag
// on there (bn_insert_guard), and the next tick switches it off again (bn_tick) - after the request of that tick.
const Site S_BN_TAG_ENABLE{0x02776A40, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0x05, 0x8e, 0x2a, 0x13, 0x05}};
const Site S_BN_TAG_DISABLE{0x027745D0, {0x56, 0x48, 0x83, 0xec, 0x20, 0x8b, 0x35, 0x01, 0x4f, 0x13, 0x05}};
constexpr uint32_t RVA_BN_TAG_SET = 0x078A94D8, RVA_BN_ARCHETYPE_MAP = 0x076D5CD0;
int bn_tag_on(uint64_t tag)  // 1 on, 0 off, -1 cannot tell
{
    if (!site_ok(S_BN_TAG_ENABLE) || !site_ok(S_BN_TAG_DISABLE))
        return -1;
    const uintptr_t s = g_base + RVA_BN_TAG_SET;
    uint32_t n = 0;
    uintptr_t data = 0;
    if (!rd(s + 4, n) || n > 4096)
        return -1;
    if (n == 0)
        return 0;
    if (!rd(s + 8, data) || data < 0x10000)
        return -1;
    for (uint32_t i = 0; i < n; ++i) {
        uint64_t t = 0;
        if (!rd(data + size_t(i) * 8, t))
            return -1;
        if (t == tag)
            return 1;
    }
    return 0;
}
void bn_tag_set(uint64_t tag, bool on)
{
    auto f = reinterpret_cast<void (*)(uint64_t)>(g_base + (on ? S_BN_TAG_ENABLE.rva : S_BN_TAG_DISABLE.rva));
    f(tag);
}
bool g_bn_tag_pending = false;
// Naked's lower layer stays. The game's outfit capture
// leaves a tagged piece out while its tag is off, so the keeper that builds her look anew from what she wears
// (bn_keep_into) lost the lower layer a tenth of a second after Naked put it on (12-13 log: "her body layers stay with
// the look: +768f20fb +1058a252", the lower layer 2dd24e78 not among them). While Naked is on with a lower layer, the
// tag stays on: every capture sees the layer and the keeper keeps it. Off again when Naked ends, only if it was
// switched on here (Scenes holds the same tag for its scenes and looks after its own).
bool un_manual_on();          // naked.inc
bool g_bn_low_on = false;     // a women's lower layer or a man's tagged piece went on (Naked, a copy, the anatomy choice)
bool g_bn_tag_held = false;   // the tag was switched on here for that
bool bn_lower_in(const std::vector<Item>& items)
{
    return std::any_of(items.begin(), items.end(), [](const Item& i) { return bn_female_layer(i.h, 0); });
}
// Pieces the game takes (and reads back) only while the lower layers' content tag is on: the women's lower layers and
// (12-15, Scenes' finding of 12-13 "refused with the tag off", seen again live 12-15: 557eea34, 1d30f999, f0b420a0,
// 0e675c06 all refused at insert with the tag off) the man's piece in the four measured tones. Jason's own base
// (7d49e472) is not tagged: it went on with the tag off.
bool bn_tagged(uint32_t h) { return bn_female_layer(h, 0) || (bn_male_layer(h) && h != 0x7D49E472u); }
bool bn_tagged_in(const std::vector<Item>& items)
{
    return std::any_of(items.begin(), items.end(), [](const Item& i) { return bn_tagged(i.h); });
}
void bn_insert_guard(const std::vector<Item>& items)
{
    if (g_bn_tag_pending || !bn_tagged_in(items))
        return;
    if (bn_tag_on(zb::BARE_LOWER_TAG) == 0) {
        bn_tag_set(zb::BARE_LOWER_TAG, true);
        g_bn_tag_pending = true;
    }
}
bool bn_copy_hold();  // below: a person's look (a copy) has a women's lower layer on the played one
void bn_tick()
{
    const bool naked = un_manual_on();
    if (g_bn_low_on && (naked || bn_copy_hold())) {  // Naked or a copy with a lower layer: the tag stays
        const char* why = naked ? "Naked is on" : "a copy wears it";
        if (bn_tag_on(zb::BARE_LOWER_TAG) == 0) {
            bn_tag_set(zb::BARE_LOWER_TAG, true);
            if (!g_bn_tag_held && !g_bn_tag_pending)
                logf("bare: the lower layer's tag is held on while %s", why);
            g_bn_tag_held = true;
        } else if (g_bn_tag_pending) {
            g_bn_tag_held = true;  // switched on by this tick's outfit: it stays, and is ours to switch off
            logf("bare: the lower layer's tag is held on while %s", why);
        }
        g_bn_tag_pending = false;
        return;
    }
    g_bn_low_on = false;
    if (g_bn_tag_held || g_bn_tag_pending) {
        if (g_bn_tag_held)
            logf("bare: the lower layer's tag is off again (Naked ended, no copy wears it)");
        g_bn_tag_held = g_bn_tag_pending = false;
        if (bn_tag_on(zb::BARE_LOWER_TAG) == 1)
            bn_tag_set(zb::BARE_LOWER_TAG, false);
    }
}
// Unload: nothing of ours stays switched on behind this copy.
void bn_tag_shutdown()
{
    g_bn_low_on = false;
    bn_tick();
}
// Would the game take this piece into an outfit now (its model in memory)? A scratch outfit, let go at once. A keeper
// keeps a layer only then: a refused piece would hold back the whole look.
// 1 the game takes the piece, 0 it refuses it, -1 it cannot be asked now (no outfit list free - 12-15 test12 log: at an F5
// close every man's tone came back "did not take" at once, with no content tag to switch on, 4 min after one was taken;
// GUESS T-BN1: the close re-dress holds the game's outfit lists). -1 is no answer: nothing is cached as refused.
int bn_ask(const Item& i)
{
    if (bn_tagged(i.h))
        bn_insert_guard({i});
    const uint32_t c = coll_new();
    if (!coll_valid(c))
        return -1;
    const bool ok = coll_insert(c, i.h, i.v);
    coll_release(c);
    return ok ? 1 : 0;
}
bool bn_insertable(const Item& i) { return bn_ask(i) == 1; }
// Keepers: does a layer that is on now stay in the outfit built for `body` (the pieces that go on)?
// Women's layers and the pubic hair: yes (only Scenes or Naked put them on; the clothes cover them otherwise).
// A man's lower layer: only in a tone that fits the body (a look change must not leave Jason's tone on another man).
bool bn_keep(uint32_t h, const std::vector<Item>& body)
{
    if (bn_female_layer(h) || bn_pubic(h))
        return true;
    if (!bn_male_layer(h))
        return false;
    for (const auto& f : bn_male_fits(body))
        if (f.h == h)
            return true;
    return false;
}
// Adds to `w` the layers that are on now (`cur`) and stay (bn_keep). Returns how many; `said` names them for the log.
int bn_keep_into(std::vector<Item>& w, const std::vector<Item>& cur, std::string* said)
{
    int n = 0;
    for (const auto& i : cur) {
        if (!(bn_female_layer(i.h) || bn_pubic(i.h) || bn_male_layer(i.h)) || std::any_of(w.begin(), w.end(), [&](const Item& x) { return x.h == i.h; }))
            continue;
        const bool tone = bn_keep(i.h, w);
        if (!tone || !bn_insertable(i)) {
            if (said) {
                char b[48];
                snprintf(b, sizeof b, "-%08x(%s) ", i.h, tone ? "not in memory" : "tone");
                *said += b;
            }
            continue;
        }
        w.push_back(i);
        ++n;
        if (said) {
            char b[24];
            snprintf(b, sizeof b, "+%08x ", i.h);
            *said += b;
        }
    }
    return n;
}

// (private build: this part is in every build of this tree; the public tree has no bare.inc)
constexpr uint64_t BN_STORY_LUCIA = 0x6B13B6B43F959856ull, BN_STORY_JASON = 0xFBF1DAE41545B75Dull;
constexpr uint32_t BN_MALE_OWNER = 0x33335AD2u, BN_HAIR = 0x1058A252u, BN_HAIR_OWNER = 0x4C554349u, BN_JASON_OWNER = 0x4A41534Fu;
struct BnOwner {
    uint32_t name = 0;
    uint64_t hash = 0;
    uint32_t id = INVALID_MODEL_ID;
    IdOut outfit{};
    uint16_t word = 0;
};
std::vector<BnOwner> g_bn_owners;
int g_bn_state = 0;  // 0 not asked yet, 1 asked, -1 not on this build
int g_bn_on = 1;     // Naked puts the layers on (command `bare on|off` in the lab channel is Scenes'; here: modmee.ini bare=0)
// ---- Naked puts the layers on (private build) ------------------------------------------------------------------------
bool bn_owner_loaded(const BnOwner& o) { return o.word && model_outfit_loaded(o.id, o.outfit); }
bool bn_story_owner(uint64_t hash, uint32_t name)
{
    const uint32_t id = model_id_of(hash);
    if (id == INVALID_MODEL_ID)
        return false;
    BnOwner o;
    o.name = name;
    o.hash = hash;
    o.id = id;
    for (const auto& outfit : model_outfits(hash))
        if (model_outfit_id(id, outfit.first, o.outfit))
            break;
    if (!o.outfit.v[0])
        return false;
    g_bn_owners.push_back(o);
    return true;
}
// The models whose wardrobes hold the layers (by the 32-bit name their outfit ids carry), Lucia (the pubic hair) and
// Jason (his base layer): each asked to stay in memory with one of its outfits. Once per load; let go in bn_release.
void bn_hold()
{
    if (g_bn_state)
        return;
    g_bn_state = -1;
    if (!g_wear_ok || !site_ok(S_ARCHETYPE_FROM_HASH) || !site_ok(S_MODEL_REQUEST_RELEASE)) {
        logf("bare: the model functions are not this build's - Naked puts no body layers on");
        return;
    }
    std::vector<uint32_t> names;
    for (const auto& p : zb::BARE_OWNERS)
        if (std::find(names.begin(), names.end(), p.b) == names.end())
            names.push_back(p.b);
    const uintptr_t map = g_base + RVA_BN_ARCHETYPE_MAP;
    uint32_t buckets = 0;
    if (!rd(map + 4, buckets) || buckets == 0 || buckets > (1u << 20)) {
        logf("bare: the game's model list is not readable - Naked puts no body layers on");
        return;
    }
    auto lookup = reinterpret_cast<uintptr_t (*)(uint64_t, uint32_t*, uint8_t)>(g_base + S_ARCHETYPE_FROM_HASH.rva);
    for (uint32_t b = 0; b < buckets && g_bn_owners.size() < names.size(); ++b) {
        const uintptr_t bucket = map + 8 + 0x58 * size_t(b);
        uint32_t n = 0;
        uintptr_t keys = 0;
        if (!rd(bucket + 4, n) || n == 0 || n > (1u << 16) || !rd(bucket + 8, keys) || keys < 0x10000)
            continue;
        for (uint32_t k = 0; k < n && g_bn_owners.size() < names.size(); ++k) {
            uint64_t hash = 0;
            if (!rd(keys + 8 * size_t(k), hash) || !hash)
                continue;
            uint32_t id = INVALID_MODEL_ID;
            const uintptr_t arch = lookup(hash, &id, 0);
            if (!arch || (id & INVALID_MODEL_ID) == INVALID_MODEL_ID)
                continue;
            uint8_t kind = 0;
            if (!rd(arch + 153, kind) || (kind & 7) != 6)
                continue;
            const auto outfits = model_outfits(hash);
            if (outfits.empty())
                continue;
            uint32_t want = outfits.front().first;
            for (const auto& o : outfits)
                if (o.second) {
                    want = o.first;
                    break;
                }
            IdOut oid{};
            if (!model_outfit_id(id, want, oid))
                continue;
            const uint32_t name = oid.v[1];
            if (std::find(names.begin(), names.end(), name) == names.end() ||
                std::any_of(g_bn_owners.begin(), g_bn_owners.end(), [&](const BnOwner& o) { return o.name == name; }))
                continue;
            BnOwner o;
            o.name = name;
            o.hash = hash;
            o.id = id;
            o.outfit = oid;
            g_bn_owners.push_back(o);
        }
    }
    const size_t layers = g_bn_owners.size();
    // The man's
    // piece's owner was held with ONE of its outfits, and the game took no tone but Jason's: 12-13 a scene's 175/136/124
    // body was refused 0e675c06 (13.2 away) and got 165/125/112; 12-15 a 94/65/55 body (her own layers matched at
    // 94/65/55) was refused 557eea34 and 1d30f999 and got Jason's 7d49e472. GUESS: the four tones sit in different
    // outfits of that model (f0b420a0, the one in Jason's tone, in the held one), and a piece exists for the game only
    // while an outfit holding it is in memory. So that model is held with every outfit it has (at most 15 more).
    // Proof: "anatomy: ... male tone ... " lines with no "the game did not take" for the nearest tone.
    for (size_t i = 0, n0 = g_bn_owners.size(); i < n0; ++i) {
        if (g_bn_owners[i].name != BN_MALE_OWNER)
            continue;
        const BnOwner base = g_bn_owners[i];
        std::string said;
        int more = 0;
        for (const auto& of : model_outfits(base.hash)) {
            if (more >= 15)
                break;
            IdOut oid{};
            if (!model_outfit_id(base.id, of.first, oid))
                continue;
            if (oid.v[0] == base.outfit.v[0] && oid.v[1] == base.outfit.v[1] && oid.v[2] == base.outfit.v[2])
                continue;
            BnOwner o = base;
            o.outfit = oid;
            o.word = 0;
            g_bn_owners.push_back(o);
            ++more;
            char b[24];
            snprintf(b, sizeof b, "%08x ", oid.v[1]);
            said += b;
        }
        logf("bare: the man's piece's owner %016llx is held with %d more of its outfits (their names: %s)", (unsigned long long)base.hash, more,
             said.empty() ? "none" : said.c_str());
        break;
    }
    bn_story_owner(BN_STORY_LUCIA, BN_HAIR_OWNER) || (g_lucia_model && bn_story_owner(g_lucia_model, BN_HAIR_OWNER));
    bn_story_owner(BN_STORY_JASON, BN_JASON_OWNER);
    int asked = 0;
    for (auto& o : g_bn_owners) {
        o.word = request_model_wearing(o.id, o.outfit);
        if ((o.word & MODEL_REQUEST_INDEX_MASK) == 0)
            o.word = 0;
        asked += o.word != 0;
    }
    g_bn_state = g_bn_owners.empty() ? -1 : 1;
    logf("bare: owners of the body layers found %zu of %zu, with Lucia's and Jason's %zu asked to stay in memory (%d requests)", layers, names.size(),
         g_bn_owners.size(), asked);
}
void bn_release()
{
    if (!g_base || !site_ok(S_MODEL_REQUEST_RELEASE))
        return;
    auto f = reinterpret_cast<void (*)(uint16_t*)>(g_base + S_MODEL_REQUEST_RELEASE.rva);
    int n = 0;
    for (auto& o : g_bn_owners)
        if (o.word) {
            f(&o.word);
            o.word = 0;
            ++n;
        }
    if (n)
        logf("bare: let go of %d held models", n);
    g_bn_owners.clear();
    g_bn_state = 0;
}
bool bn_layer_ready(uint32_t layer)
{
    for (const auto& p : zb::BARE_OWNERS)
        if (p.a == layer)
            for (const auto& o : g_bn_owners)
                if (o.name == p.b && bn_owner_loaded(o))
                    return true;
    return false;
}
bool bn_all_loaded()
{
    for (const auto& o : g_bn_owners)
        if (o.word && !bn_owner_loaded(o))
            return false;
    return g_bn_state == 1;
}
uint32_t bn_nearest(int zone, int r, int g, int b, int& d2)
{
    std::vector<std::pair<int, uint32_t>> c;
    for (const auto& l : BN_FLAYER)
        if (l.zone == zone)
            c.push_back({bn_d2(l.r, l.g, l.b, r, g, b), l.item});
    std::stable_sort(c.begin(), c.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
    for (const auto& [d, l] : c)
        if (bn_layer_ready(l)) {
            d2 = d;
            return l;
        }
    return 0;
}
// The same pick as Scenes' un_bare_pick (zone 1 upper, 0 lower). 0: none, `why` says why.
uint32_t bn_pick(const std::vector<Item>& items, int zone, std::string& why)
{
    const uint32_t* plain = zone ? zt::BODY_UPPER : zt::BODY_LOWER;
    const size_t n = zone ? std::size(zt::BODY_UPPER) : std::size(zt::BODY_LOWER);
    for (const auto& it : items)
        if (bn_female_layer(it.h, zone)) {
            why = "worn already";
            return 0;
        }
    bool part = false;
    uint32_t first = 0;
    for (const auto& it : items) {
        if (!bn_sorted(plain, n, it.h))
            continue;
        part = true;
        first = first ? first : it.h;
        for (const auto& p : zb::BARE_MATCH)
            if (p.a == it.h && bn_layer_ready(p.b)) {
                why = "same skin texture";
                return p.b;
            }
    }
    if (!part) {
        why = "no plain body part the tables know (her own body)";
        return 0;
    }
    char b[160];
    int from = -1, d2 = 0;
    if (const auto* t = bn_tone(items, zone, from)) {
        if (const uint32_t l = bn_nearest(zone, t->r, t->g, t->b, d2)) {
            snprintf(b, sizeof b, "nearest measured tone: her %s %08x RGB %d/%d/%d, distance %.1f", from == 2 ? "head" : from == 1 ? "upper body" : "lower body",
                     t->item, t->r, t->g, t->b, std::sqrt(double(d2)));
            why = b;
            return l;
        }
        why = "no layer model in memory yet";
        return 0;
    }
    for (const auto& p : zb::BARE_NEAREST)
        if (p.a == first && bn_layer_ready(p.b)) {
            snprintf(b, sizeof b, "Z-ROX nearest tone (%u), nothing of hers measured", unsigned(p.d));
            why = b;
            return p.b;
        }
    if (const uint32_t l = bn_nearest(zone, 160, 122, 100, d2)) {
        why = "middle tone GUESS, nothing of hers measured";
        return l;
    }
    why = "no layer model in memory yet";
    return 0;
}
// Adds the body's layers to the outfit `c` built from `items` (what stays on). sex 1 a woman's body, 2 a man's.
// Returns whether the lower layer's content tag was switched on (the caller switches it off after the request).
bool bn_add(uint32_t c, const std::vector<Item>& items, int sex)
{
    if (!g_bn_on || !sex)
        return false;
    bn_hold();
    if (g_bn_state != 1)
        return false;
    if (sex == 2) {
        for (const auto& i : items)
            if (bn_male_layer(i.h)) {  // his own look: the layer the game gave him is his
                logf("bare: Naked - his own lower layer %08x stays", i.h);
                return false;
            }
        const BnColour* t = nullptr;
        for (const auto& f : bn_male_fits(items, &t))
            if (coll_insert(c, f.h, f.v)) {
                if (t)
                    logf("bare: Naked - his lower layer %08x added (source %08x RGB %d/%d/%d)", f.h, t->item, t->r, t->g, t->b);
                else
                    logf("bare: Naked - his lower layer %08x added (Jason base, nothing of his measured, tone GUESS)", f.h);
                return false;
            }
        logf("bare: Naked - his lower layer REFUSED by the game (its model not in memory yet?)");
        return false;
    }
    std::string wu, wl;
    uint32_t up = bn_pick(items, 1, wu), low = bn_pick(items, 0, wl);
    bool tagged = false;
    if (low) {
        const int on = bn_tag_on(zb::BARE_LOWER_TAG);
        if (on < 0)
            low = 0, wl = "the content tag functions are not this build's";
        else if (on == 0)
            bn_tag_set(zb::BARE_LOWER_TAG, true), tagged = true;
    }
    const bool ok_u = up && coll_insert(c, up, zb::PLAIN_VARIANT);
    const bool ok_l = low && coll_insert(c, low, zb::PLAIN_VARIANT);
    bool hair = false;
    if (ok_l && !std::any_of(items.begin(), items.end(), [](const Item& i) { return bn_pubic(i.h); }))
        hair = coll_insert(c, BN_HAIR, zb::PLAIN_VARIANT);
    logf("bare: Naked - upper layer %08x %s (%s); lower layer %08x %s (%s); pubic hair %s", up, up ? (ok_u ? "added" : "REFUSED") : "none", wu.c_str(), low,
         low ? (ok_l ? "added" : "REFUSED") : "none", wl.c_str(), hair ? "added" : ok_l ? "worn already or REFUSED" : "not tried");
    if (ok_l) {  // the tag stays on while Naked is on (bn_tick), so the keepers see the layer
        g_bn_low_on = true;
        if (tagged && !g_bn_tag_held)
            logf("bare: the lower layer's tag is held on while Naked is on");
        g_bn_tag_held = g_bn_tag_held || tagged;
        return false;
    }
    return tagged;
}
// The whole look's Naked (other_look.inc ol_want): the body's layers added to `w` only where the game takes them now.
void bn_ready_into(std::vector<Item>& w, int sex)
{
    if (!g_bn_on || !sex)
        return;
    bn_hold();
    if (g_bn_state != 1)
        return;
    std::string said;
    auto put = [&](const Item& i) {
        if (std::any_of(w.begin(), w.end(), [&](const Item& x) { return x.h == i.h; }) || !bn_insertable(i))
            return false;
        w.push_back(i);
        char b[24];
        snprintf(b, sizeof b, "+%08x ", i.h);
        said += b;
        return true;
    };
    if (sex == 2) {
        if (!std::any_of(w.begin(), w.end(), [&](const Item& i) { return bn_male_layer(i.h); }))
            for (const auto& f : bn_male_fits(w))
                if (put(f))
                    break;
    } else {
        std::string wu, wl;
        const uint32_t up = bn_pick(w, 1, wu), low = bn_pick(w, 0, wl);
        if (up)
            put({up, zb::PLAIN_VARIANT});
        if (low && put({low, zb::PLAIN_VARIANT})) {
            g_bn_low_on = true;  // the tag stays on from the next tick (bn_tick)
            if (!std::any_of(w.begin(), w.end(), [](const Item& i) { return bn_pubic(i.h); }))
                put({BN_HAIR, zb::PLAIN_VARIANT});
        }
    }
    static std::string said_last;
    if (said != said_last) {
        said_last = said;
        logf("bare: Naked with a whole look (%s): %s", sex == 2 ? "a man" : "a woman", said.empty() ? "no layer taken now" : said.c_str());
    }
}
