// A detached crown on the women's rig, even without a hat. The two mullets
// share a cut family with different meshes. Use the verified matching mesh in the
// effective outfit only. Never modify the saved selection, its colour, the
// other body's set, or an NPC outfit. Other cuts remain explicit choices.
namespace hairwear {
constexpr uint32_t undercut = 0x30d31103u, choppy = 0x5063c02au;
static_assert(hairfit::style(undercut).body == 2 && hairfit::style(choppy).body == 1 &&
              hairfit::style(undercut).family == hairfit::style(choppy).family && hairfit::style(choppy).hat);

bool use_fit[2] = {true, true};  // per protagonist, for this session
bool& enabled(uint32_t who) { return use_fit[who == PERSCHAR_JASON]; }

bool available(uint32_t who, const WearSet& w)
{
    if (who != g_cc_who || (who != PERSCHAR_LUCIA && who != PERSCHAR_JASON) || g_pe.on ||
        g_wear_cross != (who == PERSCHAR_JASON)) return false;
    const auto it = w.kinds.find(31);
    if (it == w.kinds.end() || it->second.size() != 1 || !(it->second.front() == Item{undercut, WD_BASE})) return false;
    const auto* p = wd_find(choppy);
    return p && p->cat == 31 && wd_usable(*p) && wd_main_sex(who) == 1;
}

bool active(uint32_t who, const WearSet& w) { return enabled(who) && available(who, w); }

const WearSet& visible(uint32_t who, const WearSet& saved, WearSet& scratch)
{
    if (!active(who, saved)) return saved;
    if (&saved != &scratch) scratch = saved;
    scratch.kinds.at(31).front().h = choppy;
    return scratch;
}

// Only switch the exact selected cut, leaving every other equipped piece in place.
bool switch_fit(std::vector<Item>& live, bool fitted)
{
    auto it = std::find(live.begin(), live.end(), Item{fitted ? undercut : choppy, WD_BASE});
    if (it == live.end() ||
        std::count_if(live.begin(), live.end(), [](Item i) { return wd_kind_of(i.h) == 31; }) != 1)
        return false;
    it->h = fitted ? choppy : undercut;
    return true;
}

// A load can keep the native outfit instead of going through the editor's merge.
bool repair(std::vector<Item>& live) { return switch_fit(live, true); }
} // namespace hairwear
