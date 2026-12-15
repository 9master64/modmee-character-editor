// One live edit at a time. Card events and the full controls use the same
// checked copy-and-apply path. No renderer work runs on the window thread.
namespace clothing_rgb {
struct LiveEdit {
    uint32_t generation = 0, owner = 0, item = 0;
    size_t index = 0;
    int rgb = 0, page = 0;
    bool card = false;
} pending;
int lastValue = -1;
double nextWrite = 0;
int visibleColour(const Snapshot& s)
{
    for (const auto& edit : edits)
        if (edit.matches(s)) return static_cast<int>(edit.rgb);
    const auto it = std::find_if(s.params.begin(), s.params.end(), usable);
    return it == s.params.end() ? -1 : static_cast<int>(unpack(it->value));
}
void prime()
{
    pending = {};
    if (current >= worn.size()) return;
    const auto& s = worn[current];
    auto it = std::find_if(s.params.begin(), s.params.end(), usable);
    if (it == s.params.end()) return;
    auto& c = material_rgb::garment;
    c.base = static_cast<int>(unpack(it->value));
    c.reset();
    c.read(visibleColour(s));
    lastValue = c.rgb;
}
size_t locate(uint32_t item)
{
    size_t found = worn.size();
    for (size_t i=0; i<worn.size(); ++i) {
        if (worn[i].g.item != item) continue;
        if (found != worn.size()) return worn.size();
        found = i;
    }
    return found;
}
bool cardReady()
{
    return g_cc.open && material_rgb::clothes() && !open && !g_pe.on && !g_cc.cmp &&
        !fault && !worn.empty() && g_clothcolour.kind < 0 && !busy() && worn.front().g.actor == actor();
}
void decorate(CcView& v)
{
    if (!cardReady()) return;
    v.dye_session = session;
    for (auto& r : v.rows) {
        if (!r.garment_pick || !r.key || !r.on) continue;
        const auto i = locate(r.key);
        if (i == worn.size()) continue;
        r.dye_rgb = visibleColour(worn[i]);
        if (r.dye_rgb < 0) continue;
        material_rgb::Colour c;
        c.read(r.dye_rgb);
        r.dye_h = c.h;
        r.dye_s = c.s;
        r.dye_v = c.v;
    }
}
void processLive(bool finish = false);
void cardColour(const CcRow& r, bool expand, int hsv)
{
    if (!r.garment_pick || !r.on || r.dye_rgb < 0 || !cardReady()) return;
    const auto i = locate(r.key);
    if (i == worn.size()) return;
    if (expand) {
        processLive(true);
        press(toggle, revision);
        if (!material_rgb::garmentActive()) return;
        current = i;
        prime();
        g_cc.sel = 4;  // Back, name, next, previous, then the wheel
        return;
    }
    const int h = (hsv >> 14) & 1023, s = (hsv >> 7) & 127, v = hsv & 127;
    if (h >= 360 || s > 100 || v > 100) return;
    const auto c = su_hsv(float(h), float(s)/100, float(v)/100);
    const int rgb = int(std::lround(c.r*255))*65536 + int(std::lround(c.g*255))*256 + int(std::lround(c.b*255));
    pending = {session,g_cc_who,r.key,i,rgb,g_cc.page,true};
}
void processLive(bool finish)
{
    if (!g_cc.open || g_cc.cmp || g_pe.on || fault || g_load_now || g_load_screen) {
        pending = {};
        return;
    }
    if (material_rgb::garmentActive() && current < worn.size() && material_rgb::garment.rgb != lastValue) {
        lastValue = material_rgb::garment.rgb;
        pending = {session,g_cc_who,worn[current].g.item,current,lastValue,g_cc.page,false};
    }
    if (!pending.generation) return;
    const auto edit = pending;
    if (edit.generation != session || edit.page != g_cc.page || edit.owner != g_cc_who ||
        edit.index >= worn.size() || worn[edit.index].g.item != edit.item ||
        worn[edit.index].g.actor != actor() || (edit.card ? !cardReady() : !material_rgb::garmentActive() || current != edit.index)) {
        pending = {};
        return;
    }
    if (busy() || (!finish && g_now < nextWrite)) return;
    pending = {};
    if (visibleColour(worn[edit.index]) == edit.rgb) return;
    const auto old = current;
    const int oldRGB = material_rgb::garment.rgb;
    current = edit.index;
    material_rgb::garment.rgb = edit.rgb;
    press(apply, revision, true);
    current = old;
    material_rgb::garment.rgb = oldRGB;
    nextWrite = g_now + 0.10;
}
} // namespace clothing_rgb
