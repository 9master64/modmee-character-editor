// On reload, game_layers deliberately leaves the game's clothes alone until a
// player edit. Repair an old Modmee choice only if the character still wears
// that exact shirt. Never merge a saved outfit into an unrelated game outfit.
namespace garment {
struct Repair {
    uint32_t who=0,load=0,revision=0;
    uintptr_t actor=0;
    uint64_t epoch=0,dresses=0;
    uint32_t collection=0xffffffffu;
    std::pair<uint64_t,uint64_t> request{};
    std::vector<Item> initial,wanted;
    double next=0;
    bool asking=false,checking=false,settled=false;
} state;
bool pending()
{
    return state.asking && g_wd_keep.st==1 && g_wd_keep.coll==state.collection && g_wd_keep.req==state.request;
}

bool sameActor(const Repair& r)
{
    return r.who==g_who_played && r.actor==real_player_ptr() && r.load==g_load_over_gen &&
           r.revision==g_wd_gen && r.epoch==g_outfit_epoch.load() && r.dresses==g_story_dresses.load();
}

void tick(bool preserve)
{
    auto& r=state;
    const uint32_t who=g_who_played;
    auto cancel=[&] {
        if(pending())g_wd_keep.drop();
        r={};
    };
    if(!preserve || g_cc.open || g_subj.on || g_pe.on || g_bs_on || !who || g_cc_who!=who ||
       g_load_now || g_load_screen || g_hl_transition || g_game_cut || g_cc_release.pending ||
       !g_pool_ok || !g_req_ok || !g_wear.has(1) || g_wear.kinds.at(1).size()!=1){
        cancel();return;
    }
    const Item selected=g_wear.kinds.at(1).front();
    if(!wd_needs_state({selected.h,WD_BASE})){cancel();return;}
    if(r.actor && !sameActor(r)){cancel();return;}
    if(r.settled || g_now<r.next)return;
    if(g_now<3 || !who_fresh() || !real_player_ptr() || !real_player_ped().valid() ||
       ol_busy() || story_saving() || ch_hold() || coll_valid(g_pending) ||
       (who==PERSCHAR_LUCIA && g_cfg.enabled && g_stage!=Stage::Ready)){
        cancel();return;
    }
    const auto me=real_player_ped();
    auto current=capture(me);
    if(r.checking){
        const bool exact=orig_sorted(current)==orig_sorted(r.wanted);
        logf("garment: readback %08x exact items and states %d count %zu",selected.h,int(exact),current.size());
        r.checking=false;
        r.settled=true;
        return;
    }
    if(r.asking){
        // Recheck actor, live outfit and the complete prepared collection before applying.
        if(!pending() || g_now-g_wd_keep.at>3 || orig_sorted(current)!=orig_sorted(r.initial) ||
           orig_sorted(coll_items(g_wd_keep.coll))!=orig_sorted(r.wanted) || !sameActor(r)){
            logf("garment: changed or incomplete collection, skipped");
            if(pending())g_wd_keep.drop();
            r.asking=false; r.next=g_now+2; return;
        }
        const int rc=g_wd_keep.poll(me);
        if(rc){
            r.asking=false; r.checking=rc>0;
            // Applying the collection increments the story dress counter too.
            // Only the read-only receipt follows that callback.
            if(rc>0)r.dresses=g_story_dresses.load();
            r.next=g_now+.6;
            logf("garment: applied state change %d for %08x",rc,selected.h);
        }
        return;
    }
    r.next=g_now+2;
    if(g_wd_keep.st==1 || current.empty())return;
    auto want=current;
    if(!wd_repair_present(want,selected)){
        r.initial.clear();
        for(const auto& item:current)if(item.h==selected.h && !wd_needs_state(item)){
            r.actor=real_player_ptr(); r.who=who; r.load=g_load_over_gen; r.revision=g_wd_gen;
            r.epoch=g_outfit_epoch.load(); r.dresses=g_story_dresses.load(); r.settled=true;
            logf("garment: already wearing %08x:%08x among %zu pieces, no change",item.h,item.v,current.size());
            break;
        }
        return;
    }
    if(!r.initial.empty() && orig_sorted(current)==orig_sorted(r.initial))return;
    r.actor=real_player_ptr();r.who=who;r.load=g_load_over_gen;r.revision=g_wd_gen;
    r.epoch=g_outfit_epoch.load();r.dresses=g_story_dresses.load();
    r.initial=std::move(current);r.wanted=std::move(want);
    std::string why;
    r.asking=g_wd_keep.ask(r.wanted,&why);
    if(r.asking){r.next=0; r.collection=g_wd_keep.coll; r.request=g_wd_keep.req;}
    logf("garment: same shirt %08x, resolve unsupported base for %zu pieces, queued=%d %s",selected.h,r.wanted.size(),int(r.asking),why.c_str());
}
} // namespace garment
