// Script thread only. Body presets never ask either whole-look machine for a
// person, spawn a donor, or edit an NPC. A pick is tried on the F5 copy first.
namespace body_preset {
Choice saved, preview;
bool browsing = false, confirmed = false;
Checked kept; // the last committed overlay, independent of a temporary preview
Checked played; // the last verified pair on the actual player, possibly older than kept
struct Visit {
    uint32_t who = 0, load = 0;
    uintptr_t actor = 0;
    double since = 0;
    Choice base;
    bool same() const {
        return who && who == g_cc_who && load == g_load_over_gen && actor == real_player_ptr() &&
               g_subj.on && g_subj.real_who == who && g_subj.who == who && since == g_subj.since;
    }
} visit;
// A rejected copy-to-player transfer restores the last confirmed choice.
// Never roll back a new player's file or clobber a later slot selection.
struct Transfer {
    uintptr_t player = 0;
    uint32_t load = 0;
    Choice wanted;
    bool current_player() const {
        return player && player == real_player_ptr() && load == g_load_over_gen &&
               wanted == saved && !g_subj.on && g_cc_who == g_who_played;
    }
} transfer;
double next = 0;
struct Job {
    WdPut put;
    Choice target;
    Checked checked, previous;
    Items before, want;
    uintptr_t actor = 0;
    vise::NativeHandle ped{};
    uint32_t load = 0, wardrobe = 0;
    double since = 0, visit = 0;
    bool reading = false, restoring = false;
} job;

void stop()
{
    job.put.drop();
    job = {};
    next = 0;
}
void cancel()
{
    stop();
    confirmed = false;
    preview = {};
}
void select(Choice choice)
{
    cancel();
    transfer = {};
    saved = choice;
}
void leave()
{
    browsing = false;
    cancel();
}
void forget()
{
    leave();
    active = kept = played = {};
    visit = {};
    transfer = {};
    saved = {};
}
void write(FILE* f)
{
    if (saved.body && saved.who == g_cc_who)
        fprintf(f,"bodypreset %08x %016llx %016llx %016llx\n",saved.who,
                (unsigned long long)saved.look,(unsigned long long)saved.head,(unsigned long long)saved.body);
}
Choice parse(const char* line)
{
    unsigned who = 0;
    unsigned long long l = 0, h = 0, b = 0;
    char extra;
    if (sscanf(line,"bodypreset %8x %16llx %16llx %16llx %c",&who,&l,&h,&b,&extra) != 4 ||
        (who != PERSCHAR_LUCIA && who != PERSCHAR_JASON) || !b || (h && (!l || who != PERSCHAR_LUCIA))) return {};
    return {who,l,h,b};
}
int index_of(uint64_t model)
{
    if (!model || model == original) return -1;
    const auto& hashes = cc_people_hashes();
    auto i = std::find(hashes.begin(),hashes.end(),model);
    return i == hashes.end() ? -1 : static_cast<int>(i-hashes.begin());
}
std::string name(uint64_t model)
{
    const int k = index_of(model);
    if (k >= 0) return g_people[k].second;
    if (model && model != original) return "Unavailable";
    return g_cc_who == PERSCHAR_JASON ? "Jason" : "Lucia";
}
Choice current(uint64_t body)
{
    const bool j = g_cc_who == PERSCHAR_JASON;
    const uint64_t l = j ? (ol_on() && g_ol.who == g_cc_who ? g_ol.model : 0) :
                           (g_cfg.enabled ? g_cfg.src_model : 0);
    return {g_cc_who,l,!j && l && head_on() ? g_cfg.head_model : 0,body};
}
bool eligible(uint64_t m, int sex)
{
    return m && !model_child(m) && !not_offered(m) && wd_sex_of_model(m) == sex;
}
bool read(uint64_t m, int sex, PersonRead& r)
{
    return eligible(m,sex) && person_load(m,r) && std::isfinite(r.stature) && r.items.size() <= 255;
}
bool donor(uint64_t m, int sex, PersonRead& r)
{
    if (!read(m,sex,r)) return false;
    complete_look_legs(m,r.items);
    const auto s = story_body::inspect(r.items);
    return complete(r.items) && !story_body::foreign_anatomy(PERSCHAR_LUCIA,r.items) &&
           !story_body::foreign_anatomy(PERSCHAR_JASON,r.items) &&
           in(zt::BODY_UPPER,s.u.h) && in(zt::BODY_LOWER,s.l.h);
}
// Re-read each source at the point of use. Never trust a UI row or slot to
// certify eligibility. The current head must match the actual selected head.
bool check(Choice id, Checked& out)
{
    out = {};
    if ((id.who != PERSCHAR_LUCIA && id.who != PERSCHAR_JASON) || id != current(id.body) ||
        !g_cfg.body_meshes) return false;
    const bool j = id.who == PERSCHAR_JASON;
    const int sex = j ? 2 : 1;
    Items native;
    auto fill = [&](const auto& parts) {
        for (const auto& p : parts) native.push_back({p.h,p.variant});
    };
    if (j) fill(story_body::jason); else fill(story_body::lucia);
    const Items& source = !id.look ? native : j ? g_ol.items : g_src_items;
    if (!complete(source) || story_body::foreign_anatomy(id.who,source)) return false;
    out.base = story_body::inspect(source);
    if (id.look) {
        PersonRead a;
        if (!read(id.look,sex,a)) return false;
        complete_look_legs(id.look,a.items);
        const auto s = story_body::inspect(a.items);
        if (!(s.u == out.base.u && s.l == out.base.l)) return false;
        if (id.head && !read(id.head,sex,a)) return false;
        if (!(story_body::inspect(a.items).h == out.base.h)) return false;
    }
    out.id = id;
    if (!id.body) { out.pair = out.base; return true; }
    if (id.body == original) {
        out.pair = story_body::inspect(native);
        out.controls = j ? g_jason_dofs : g_lucia_dofs;
    } else {
        PersonRead b;
        if (!donor(id.body,sex,b)) return false;
        out.pair = story_body::inspect(b.items);
        out.controls = std::move(b.dofs);
    }
    // Never take a donor's head, neck, expression, age, or unidentified
    // control. Existing explicit slider edits stay above the new base.
    std::erase_if(out.controls,[](const auto& p) {
        return !std::isfinite(p.second) || p.second < CC_MIN_CTL || p.second > CC_MAX_CTL ||
            std::none_of(std::begin(CC_NAMES),std::end(CC_NAMES),[&](const CcName& n){
                return p.first == n.id && strcmp(n.group,"Neck and head");
            });
    });
    return true;
}
// Validate a local slot before loading even its sliders or asking for its
// look. Older files lack the optional line and use their original path.
bool slot_ok(const std::filesystem::path& file)
{
    FILE* f = _wfopen(file.c_str(),L"rb");
    if (!f) return false;
    int count = 0;
    Choice id;
    std::string look, head;
    char line[2400];
    while (fgets(line,sizeof line,f)) {
        if (!strncmp(line,"bodypreset ",11)) { id = parse(line); ++count; }
        else if (!strncmp(line,"look ",5)) look = trim(line+5);
        else if (!strncmp(line,"headfrom ",9)) head = trim(line+9);
    }
    fclose(f);
    if (!count) return true;
    if (count != 1 || id.who != g_cc_who || !g_cfg.body_meshes) return false;
    const int sex = id.who == PERSCHAR_JASON ? 2 : 1;
    PersonRead record;
    auto source = [&](uint64_t m, const std::string& key, bool base) {
        if (!m) return key.empty();
        const int k = index_of(m);
        if (k < 0 || key != g_people[k].first || !read(m,sex,record)) return false;
        if (base) complete_look_legs(m,record.items);
        return story_body::inspect(record.items).h.h && (!base || complete(record.items));
    };
    return source(id.look,look,true) && source(id.head,head,false) &&
           (id.body == original ? id.look != 0 : donor(id.body,sex,record));
}
float control(uint32_t who, uint32_t id, float value)
{
    if (g_cfg.body_meshes && active.id.body && active.id.who == who && !g_bs_on && !g_pe.on && !g_subj.cross &&
        active.id == current(active.id.body))
        for (const auto& p : active.controls) if (p.first == id) return p.second;
    return value;
}
const Shape* shape(const Shape* base, uint32_t who)
{
    if (!g_cfg.body_meshes || !active.id.body || active.id.who != who || active.id != current(active.id.body) ||
        g_bs_on || g_pe.on || g_subj.cross || base->empty()) return base;
    static Shape values;
    values = *base;
    for (auto& [id,value] : values)
        for (const auto& p : active.controls)
            if (p.first == id) { value = p.second; break; }
    return &values;
}
int skin_of(int k)
{
    const auto t = k < 0 ? nullptr : cc_tag(g_people[k].first);
    return t ? t->skin : 0;
}
int skin(uint64_t m) { return skin_of(index_of(m)); }
// Rank by unadjusted texture medians. Opposing channel errors must not
// cancel. This is a picker hint only, never a tint or geometry request.
constexpr int noEstimate = 256;
int distance(const UnColour* reference, const story_body::Seen& body)
{
    const auto* top = sk_sample(body.u,1);
    if (!reference || !top || !sk_sample(body.l,0)) return noEstimate;
    return (3*std::abs(top->r-reference->r) + 6*std::abs(top->g-reference->g) +
            std::abs(top->b-reference->b))/10;
}
const char* tone(int gap)
{
    if (gap == noEstimate) return "No estimate - check neck";
    return gap <= 8 ? "Close colour estimate" : "Colour differs - check neck";
}
bool ready()
{
    const uint32_t w = g_cc_who;
    if (w != g_who_played || (w != PERSCHAR_LUCIA && w != PERSCHAR_JASON) ||
        cc_people_edit() || g_bs_on || g_cc.cmp || in_load() || g_game_cut || g_story_manual || orig_due_for(w) ||
        story_saving() || bs_native_switching() || shower_active(w) ||
        un_manual_on() || activity_holds_target(w) || full_pending(w) || g_lc.on || g_sup.on ||
        coll_valid(g_pending) || g_gt_pend >= 0 || g_wd_copy.st || g_wd_keep.st || g_story_fix.put.st ||
        g_bc_want.load() != -1 || !g_wd_slots_done || !who_fresh()) return false;
    if (g_subj.on) {
        if (!g_cc.open || !g_subj.tick || g_subj.who != w || g_subj.real_who != w || g_subj.cross ||
            g_doll.mir || g_doll.veiled || (current(0).look && !g_subj.look_in) || played_character() != w) return false;
    } else if (g_cc.open || !story_model(w,real_player_ptr())) return false;
    return w == PERSCHAR_JASON ? g_ol.loaded && g_ol.who == w && !ol_busy() && !g_ol_back_real && (!ol_on() || (!g_ol_kick && !g_ol_kick_real)) :
        !g_cfg.enabled || (g_stage == Stage::Ready && g_src_active == g_cfg.src_model && g_head_active == g_cfg.head_model);
}

void compose(uint32_t who, Items& items)
{
    if (g_cfg.body_meshes && active.id.body && who == g_cc_who && !g_bs_on && !g_pe.on && !g_subj.cross &&
        active.id == current(active.id.body)) active.compose(who,items);
}
void changed()
{
    g_cc_retry_all = true;
    g_fs_dirty = true;
    ++g_wd_gen;
    g_wd_exact = {};
    if (g_cc_who == PERSCHAR_JASON) g_ol.settled.clear();
}
void fail(const char* reason)
{
    g_cc_note = job.restoring ? "Body preset: rollback unverified. Check your outfit." :
                 std::string("Body preset: ") + reason;
    logf("%s",g_cc_note.c_str());
    const bool was_preview = preview.body != 0;
    if (!was_preview && transfer.current_player()) {
        saved = played.id;
        kept = active = played;
        transfer = {};
        cc_touch();
    }
    cancel();
    if (!was_preview) next = g_now + 10;
}
bool same_actor()
{
    return job.load == g_load_over_gen && job.actor == player_ptr() &&
           job.visit == (g_subj.on ? g_subj.since : 0) && bs_same(job.ped,player_ped());
}
// The close list may still contain a cancelled or superseded preview.
// Never put it on the player, even when closing before rollback streams.
Items closing(Items items, bool unchanged)
{
    // The copy may omit tattoos, makeup or accessories. With no separate
    // outfit/identity edits the only authoritative input is the live outfit.
    // An empty close list skips the exact-copy write. tick() substitutes the
    // two meshes on the played actor after the copy leaves, or does nothing.
    if (unchanged && visit.same() && visit.base == current(0) && !g_wd_changed_in_subj &&
        g_game_open_set == g_wear.kinds && !full_look_edited()) return {};
    if (active.worn(g_cc_who,items)) replace(items,active.base);
    if (kept.id == saved) kept.compose(g_cc_who,items);
    return items;
}
bool resident(uint64_t m) { return !m || m == original || hold_outfit(m) == 2; }

// An accepted request can still lose a layer on readback. Recover once
// if the same actor has a strict subset of our exact request and the head
// and both meshes are intact. Never undo a newly added or changed item.
bool shortened(const Items& actual)
{
    if (actual.size() >= job.want.size() || !complete(actual)) return false;
    const auto a = story_body::inspect(actual), b = story_body::inspect(job.want);
    if (!(a.h == b.h && a.f == b.f && a.u == b.u && a.l == b.l)) return false;
    auto rest = job.want;
    for (const auto& item : actual) {
        const auto i = std::find(rest.begin(),rest.end(),item);
        if (i == rest.end()) return false;
        rest.erase(i);
    }
    return true;
}

void tick()
{
    if (browsing && (!g_cc.open || g_cc.page != P_PEOPLE || cc_people_edit())) leave();
    if (preview.body && (!visit.same() || !g_subj.on || g_subj.real_who != g_cc_who || g_subj.who != g_cc_who ||
                         preview != current(preview.body))) cancel();
    if (browsing && !visit.same() && g_subj.on && g_subj.real_who == g_cc_who)
        visit = {g_cc_who,g_load_over_gen,real_player_ptr(),g_subj.since,current(0)};
    if (!g_subj.on) {
        if (visit.who) {
            active = played;
            visit = {};
            next = 0;
            if (job.actor) stop(); // the previous request belonged to the copy
        }
        if (!job.reading && active.id != played.id) active = played;
    }
    if (!job.actor && !saved.body && !preview.body && !active.id.body && !kept.id.body) return;
    if (job.actor && (!same_actor() || job.wardrobe != g_wd_gen || g_now-job.since > 10)) {
        fail("Preview interrupted or timed out. Previous choice kept.");
        return;
    }
    if (active.id.body) resident(active.id.body);
    if (kept.id.body && active.id != kept.id) resident(kept.id.body);
    if (!ready()) {
        if (job.actor) stop();
        return;
    }
    const auto target = preview.body ? preview : saved.body ? saved : current(0);
    if (target != current(target.body)) {
        // A slot's original look may still be loading. Do not transfer its
        // body to a different head or infer a replacement from the list.
        if (job.actor) stop();
        if (active.id != current(active.id.body)) active = kept = played = {};
        return;
    }
    if (active.id.body && active.id != current(active.id.body)) {
        active = kept = played = {};
        if (!target.body) return;
    }
    if (!job.actor && g_now < next) return;
    if (!job.actor) {
        next = g_now + 0.55;
        job.ped = player_ped();
        job.actor = player_ptr();
        if (!job.actor || !job.ped.valid() || !exists(job.ped)) { stop(); return; }
        job.load = g_load_over_gen;
        job.visit = g_subj.on ? g_subj.since : 0;
        job.wardrobe = g_wd_gen;
        job.target = target;
        job.since = g_now;
        job.before = capture(job.ped);
        if (active.id == target && active.worn(target.who,job.before)) {
            // Reopened on the saved pair. The colour reader also requires the
            // owner's exact receipt, generation, layers and a fresh capture.
            if (g_subj.on && target.who == PERSCHAR_JASON && !target.look) {
                active.receipt.colourCopy = job.actor;
                active.receipt.colourVisit = job.visit;
            }
            if (preview.body) confirmed = true;
            else {
                kept = active;
                if (!g_subj.on) { played = active; transfer = {}; }
            }
            stop();
            next = g_now + 0.55;
            return;
        }
        if (!check(target,job.checked)) {
            fail("Unavailable or incompatible adult record. No substitute applied.");
            return;
        }
        const auto& base = job.checked.base;
        auto plain = job.before;
        if (active.worn(target.who,plain)) replace(plain,active.base);
        // Reload while the saved pair is still equipped, before active is known.
        else if (job.checked.worn(target.who,plain)) replace(plain,base);
        const auto s = story_body::inspect(plain);
        if (!complete(plain) || !(s.h == base.h && s.u == base.u && s.l == base.l) ||
            !story_ok(target.who,plain) || story_body::foreign_anatomy(target.who,plain)) {
            stop();
            next = g_now + 0.5;
            if (preview.body) fail("Waiting for a complete head and body. Pick again when ready.");
            return;
        }
        job.want = plain;
        replace(job.want,job.checked.pair);
    }
    if (job.target != target || !same_actor()) { stop(); return; }
    const auto request = job.restoring ? job.checked.id : target;
    if (!resident(request.body)) return;
    if (job.put.st && request_loaded(job.put.req)) {
        Checked fresh;
        if ((!job.restoring || request.body) && (!check(request,fresh) || !(fresh.pair.u == job.checked.pair.u && fresh.pair.l == job.checked.pair.l &&
                                      fresh.base.h == job.checked.base.h))) {
            fail("Record changed while loading. Previous choice kept.");
            return;
        }
    }
    if (job.reading || job.before == job.want) {
        const auto actual = capture(job.ped);
        if (orig_sorted(actual) != orig_sorted(job.want)) {
            if (job.reading && !job.restoring && g_now-job.since >= 1.0 && shortened(actual)) {
                job.restoring = true;
                job.reading = false;
                job.checked = job.previous;
                job.want = std::move(job.before);
                job.before = actual;
                job.since = g_now;
            }
            return;
        }
        if (job.restoring) {
            job.restoring = false;
            changed();
            fail("Incomplete outfit. Previous outfit restored.");
            return;
        }
        active = target.body ? job.checked : Checked{};
        changed();
        if (target.body)
            active.receipt = {actual,real_player_ptr(),g_load_over_gen,g_wd_gen,g_cc_marks,g_subj.on,
                              g_subj.on ? job.actor : 0,job.visit};
        if (preview.body) {
            confirmed = true;
            g_cc_note = "Preview ready. Apply to keep it or Cancel to go back.";
        } else {
            kept = active;
            if (!g_subj.on) { played = active; transfer = {}; }
        }
        stop();
        next = g_now + 0.55;
        return;
    }
    if (!job.put.st) {
        std::string refused;
        if (!job.put.ask(job.want,&refused)) fail("The game refused the outfit. Previous choice kept.");
        return;
    }
    if (!request_loaded(job.put.req) || tw_wait(job.ped)) return;
    // A late completion cannot undo a haircut, outfit change, or a newer
    // selection. Compare every variant before allowing the native call.
    if (capture(job.ped) != job.before || orig_sorted(coll_items(job.put.coll)) != orig_sorted(job.want)) {
        fail("Outfit changed or incomplete. Previous choice kept.");
        return;
    }
    const auto previous = active;
    active = job.checked; // authorize only this validated pair at the story gate
    const int applied = job.put.poll(job.ped,&job.want);
    if (applied != 1) {
        active = previous;
        if (applied < 0) fail("Could not apply this body. Previous choice kept.");
        return;
    }
    job.previous = previous.worn(target.who,job.before) ? previous : Checked{};
    job.since = g_now;
    job.reading = true;
}

std::vector<int> catalog, gaps;
Choice guideFor;
const UnColour* reference = nullptr;
size_t scanned = 0;
void open()
{
    cc_head_pick_end();
    su_prev_back("body presets");
    leave();
    g_cc.page = P_PEOPLE;
    g_cc.sel = g_cc.top = 0;
    g_cc.search.clear();
    catalog.clear();
    gaps.clear();
    reference = nullptr;
    guideFor = {};
    scanned = 0;
    browsing = true;
    if (g_subj.on && g_subj.real_who == g_cc_who)
        visit = {g_cc_who,g_load_over_gen,real_player_ptr(),g_subj.since,current(0)};
}
void rows(CcView& v)
{
    v.preset_who = g_cc_who;
    v.keys = "Type to search   Enter to preview   Apply to keep   Ctrl+Z undo   Esc or F5 close (discard preview)";
    const Choice id = current(0);
    const uint64_t head = id.head ? id.head : id.look;
    const int hue = skin(head);
    const int sex = id.who == PERSCHAR_JASON ? 2 : 1;
    cc_row(v,2,"Body presets");
    cc_row(v,4,"Head: " + name(head) + "    Body: " + name(saved.body ? saved.body : id.look));
    cc_row(v,4,"Keeps your head, hair, makeup, edits and outfit.");
    cc_row(v,4,UN_SKIN.empty() ? "No local measurements. Check neck and adjust skin manually." :
               id.look ? "Colour estimates use the selected head. Check neck fit in preview." :
                          "Colour estimates use the stock torso. Check neck fit in preview.");
    if (preview.body) {
        const int estimate = confirmed && active.id == preview && id == guideFor ?
                             distance(reference,active.pair) : noEstimate;
        cc_row(v,4,"Preview: " + name(preview.body) + "   " + tone(estimate));
        cc_row(v,0,confirmed ? "Apply body" : "Loading preview...",A_BP_APPLY,index_of(preview.body),name(preview.body));
        cc_row(v,0,"Cancel preview",A_BP_CANCEL);
    }
    cc_row(v,0,"Whole look",A_BP_WHOLE,0,"Choose a head and body together");
    if (!g_cfg.body_meshes || g_bs_on || g_subj.cross || (g_subj.on && g_subj.real_who != id.who)) {
        cc_row(v,4,"Use the played character on their own rig with body meshes enabled.");
        return;
    }
    if (saved.body || id.look) cc_row(v,0,"Restore original body",A_BP_PICK,-1,name(0));
    if (id.look && saved.body) cc_row(v,0,"Return to this look's body",A_BP_BASE,0,name(id.look));
    cc_row(v,3,g_cc.search,A_SEARCH,0,"Search adult bodies by name or skin tag");
    const auto& hashes = cc_people_hashes();
    if (!g_wd_slots_done) { cc_row(v,4,"Waiting for the clothing catalog."); return; }
    if (guideFor != id || gaps.size() != hashes.size()) {
        guideFor = id;
        scanned = 0;
        catalog.clear();
        gaps.assign(hashes.size(),noEstimate);
        Checked held;
        reference = nullptr;
        if (check(id,held)) {
            if (id.look) reference = sk_sample(held.base.h,2);
            else if (story_body::own(id.who,held.base)) reference = sk_sample(held.base.u,1);
        }
    }
    if (scanned < hashes.size()) {
        const size_t end = std::min(scanned+8,hashes.size());
        for (; scanned < end; ++scanned) {
            PersonRead r;
            if (!donor(hashes[scanned],sex,r)) continue;
            catalog.push_back(static_cast<int>(scanned));
            gaps[scanned] = distance(reference,story_body::inspect(r.items));
        }
        if (scanned != hashes.size()) { cc_row(v,4,"Checking compatible adults..."); return; }
        if (hue) std::stable_partition(catalog.begin(),catalog.end(),[&](int k){return skin_of(k) == hue;});
        std::stable_sort(catalog.begin(),catalog.end(),[](int a,int b){return gaps[a] < gaps[b];});
    }
    const auto search = cc_lower(g_cc.search);
    int count = 0;
    for (int k : catalog) {
        if (size_t(k) >= hashes.size()) continue;
        const auto& p = g_people[k];
        if (!search.empty() && cc_lower(p.first + " " + p.second + " " + cc_person_tags(k)).find(search) == std::string::npos) continue;
        cc_row(v,6,p.second,A_BP_PICK,k,tone(gaps[k]),saved.body == hashes[k]);
        ++count;
    }
    if (!count) cc_row(v,4,catalog.empty() ? "No compatible records. Use Read everyone once in Saved characters." : "No matching bodies.");
}
void commit(Choice id)
{
    g_cc_undo_key = 0; // individual body changes never merge as a slider drag
    cc_mark(-31);
    select(id);
    transfer = {real_player_ptr(),g_load_over_gen,id};
    cc_touch();
    g_cc_note = "Body selected. Ctrl+Z to undo.";
}
void press(int act, int k)
{
    if (cc_people_edit() || (g_cc_who != PERSCHAR_LUCIA && g_cc_who != PERSCHAR_JASON)) return;
    if (act == A_BP_OPEN) { open(); return; }
    if (!browsing || g_cc.page != P_PEOPLE) return;
    g_cc.sel = g_cc.top = 0;
    if (act == A_BP_WHOLE) { leave(); g_cc.search.clear(); return; }
    if (act == A_BP_CANCEL) { cancel(); g_cc_note = "Preview cancelled."; return; }
    if (!g_subj.on || !visit.same() || !ready()) {
        g_cc_note = "Wait for the played character's F5 copy and current outfit to finish loading.";
        return;
    }
    if (act == A_BP_BASE && saved.body && current(0).look) { commit({}); return; }
    if (act == A_BP_APPLY) {
        Checked fresh;
        if (!confirmed || !preview.body || k != index_of(preview.body)) return;
        if (active.id != preview || !check(preview,fresh) ||
            !(fresh.pair.u == active.pair.u && fresh.pair.l == active.pair.l && fresh.base.h == active.base.h) ||
            !active.worn(g_cc_who,capture(player_ped()))) {
            fail("Preview changed. Pick the body again.");
            return;
        }
        const bool native = preview.body == original && !preview.look;
        kept = native ? Checked{} : active;
        commit(native ? Choice{} : preview);
        if (native) active = {};
        return;
    }
    if (act != A_BP_PICK || k < -1) return;
    if (k >= 0 && (size_t(k) >= cc_people_hashes().size() || std::find(catalog.begin(),catalog.end(),k) == catalog.end())) return;
    cancel();
    preview = current(k < 0 ? original : cc_people_hashes()[k]);
    g_cc_note = "Loading " + name(preview.body) + ". Your saved body is unchanged.";
}
} // namespace body_preset
