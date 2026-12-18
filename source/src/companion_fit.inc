// Script thread resolves the two real actors. The pose callback only checks
// the published pool identity and slot map. It never calls a game native.
bool cf_current(const CfIdentity& k)
{
    uintptr_t pool=0;
    RawPool raw{};
    uint32_t state=0;
    return LeadScan::readPool(pool,raw) && pool==k.pool && raw.storage==k.storage &&
        raw.slots==k.slots && raw.stride==k.stride && k.index<raw.capacity &&
        rd(raw.slots+sizeof(state)*k.index,state) && state==k.state &&
        (state & raw.mask)==raw.mask && LeadScan::modelAt(k.actor)==k.model;
}
CfIdentity cf_key(uintptr_t p,vise::NativeHandle h,uint32_t who)
{
    CfIdentity k;
    RawPool raw{};
    if(!p || !h.valid() || !LeadScan::readPool(k.pool,raw) || p<raw.storage ||
        (p-raw.storage)%raw.stride || (p-raw.storage)/raw.stride>=raw.capacity) return {};
    k.actor=p;
    k.owner=who==PERSCHAR_JASON;
    k.load=g_load_over_gen;
    k.lo=h.lo;
    k.hi=h.hi;
    k.index=uint32_t((p-raw.storage)/raw.stride);
    k.storage=raw.storage;
    k.slots=raw.slots;
    k.stride=raw.stride;
    k.model=LeadScan::modelAt(p);
    k.current=cf_current;
    if(!rd(k.slots+sizeof(k.state)*k.index,k.state) || !cf_current(k) ||
       !story_model(who,p) || !bs_same(entity_guid(p),h) || !exists(h)) return {};
    return k;
}
CfIdentity cf_companion(uint32_t who,uintptr_t mine,vise::NativeHandle me)
{
    if(!g_lead_scan.ready || !g_cfg.shape || !g_gt_on || g_gt_test || g_gt_pend>=0 ||
       g_story_manual || g_story_editor_hide || shower_active(who) || wd_at_work()) return {};
    const auto model=who==PERSCHAR_JASON ? CC_DOLL_JASON : LeadScan::lucia;
    const auto actors=g_lead_scan.find(model,me);
    if(actors.size()!=1) return {};
    const auto [p,h]=actors.front();
    if(!p || p==mine || bs_same(me,h) || p==cc_doll_ptr() || p==g_doll_leaving ||
       p==g_tw_ptr || g_editor_peds.count(p) || wself_standin(p,h) || pg_listed(p) ||
       bs_is_body(h) || gt_who_of(p)!=who || !gt_ped_live(p)) return {};
    // A newly spawned duplicate may not yet be in the completed lead scan.
    // Count stock and alternate models together. Never guess between them.
    unsigned matches=0;
    bool found=false;
    visit_ped_pool([&](const RawPool&,size_t,uint32_t,uintptr_t actor,uint64_t m){
        if(m==model || (who==PERSCHAR_LUCIA && g_lucia_model && m==g_lucia_model)) {
            ++matches;
            if(actor==p && m==model) found=true;
        }
    });
    if(matches!=1 || !found) return {};
    return cf_key(p,h,who);
}
void cf_world_tick()
{
    if(g_bs_on || g_load_now || g_load_screen || g_hl_transition || g_game_cut ||
       g_pe.on || g_subj.cross || g_wear_cross || story_saving() || bs_game_switching()) {
        cf_pause();
        g_finish_allowed=false;
        g_cf_dirty=true;
        return;
    }
    if(g_subj.on || g_cc.open) {
        g_cf_tracks[1].enabled.store(false);
        g_cf_tracks[2].enabled.store(false);
        if(!g_subj.on || !g_subj.tick || !g_cc.open || !g_subj.ptr || g_subj.ptr!=cc_doll_ptr() ||
           g_subj.ptr==real_player_ptr()) {cf_pause();return;}
        if(!g_cf_tracks[0].enabled.load())g_cf_dirty=true;
        cf_tick();
        return;
    }
    if(!g_finish_allowed || !who_fresh() || player_ptr()!=real_player_ptr()) {
        cf_pause();g_finish_allowed=false;return;
    }
    const auto who=g_who_played==PERSCHAR_JASON ? PERSCHAR_LUCIA : PERSCHAR_JASON;
    const auto& mirror=cc_mirror(who);
    const bool needOther=mirror.proportions.scaled() || g_cf_tracks[1+(who==PERSCHAR_JASON)].live.load();
    if(!needOther && !cf_need() && !g_cf_tracks[1+(g_who_played==PERSCHAR_JASON)].live.load()) {
        cf_pause();
        return;
    }
    const auto me=real_player_ped();
    const auto mine=real_player_ptr();
    const auto player=cf_key(mine,me,g_who_played);
    if(!player.actor) { cf_pause();return; }
    CfIdentity other{};
    if(needOther && !mirror.retry && mirror.validFinish) other=cf_companion(who,mine,me);
    cf_frame(player,other,mirror.proportions,story_saving() || mine!=real_player_ptr() || !who_fresh());
}
