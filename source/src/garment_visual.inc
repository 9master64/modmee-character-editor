// Each independently fitted garment has one verified, clothing-only copy.
namespace garment_visual {
using H=vise::NativeHandle;
namespace av=imported::visual;
enum Phase { Idle, Spawning, Dress, Confirm, Following };
struct Layer {
    Phase phase=Idle;
    SpawnTask spawn{};
    av::View view{};
    WdPut request{};
    Item item{},base{};
    uint64_t model=0;
    double until=0,audit=0,seen=0;
    unsigned poses=0;
    bool posing=false;
    int depth=0;
} layers[WdOuter::limit];
bool active(){
    for(auto& a:layers)if(a.phase!=Idle)return true;
    return false;
}

bool ours(const Layer& layer) {
    const auto& v=layer.view;
    return v.copy.valid() && v.model && v.model!=v.source && v.model!=real_player_ptr() &&
           v.model!=g_subj.ptr && !bs_same(v.copy,real_player_ped()) && !bs_same(v.copy,v.player) &&
           exists(v.copy) && ped_ptr_by_handle(v.copy)==v.model && bs_same(entity_guid(v.model),v.copy) &&
           entity_model(v.copy)==layer.model && g_editor_peds.count(v.model);
}
void releaseOne(int i,const char* why) {
    auto& a=layers[i];
    if(a.phase==Idle)return;
    const auto v=a.view;
    g_wd_outer.rows[i].shown=0;
    if(a.posing)model_pose::clothes[i].stop();
    if(a.spawn.active && g_bs_tasks.size()<8)g_bs_tasks.push_back(a.spawn);
    if(!g_load_black&&!g_load_screen && v.load==g_load_over_gen){
        if(a.request.st && stream_current(a.request.coll,a.request.req))a.request.drop();
        if(ours(a)){
            bs_vis(v.copy,false);
            H child=v.copy;
            bool gone=false;
            if(bs_in_maker(v.owner,v.ownerKey)){
                if(v.linked)av::detach(v);
                gone=delete_ped_checked(child);
            }
            if(!gone && g_bs_orphans.size()<32)
                g_bs_orphans.push_back({v.copy,v.owner,g_now,v.ownerKey,0,false});
        }
    }
    if(v.model)g_editor_peds.erase(v.model);
    logf("fabric: released %08x (%s)",a.item.h,why);
    a={};
}
void release(const char* why){
    for(int i=0;i<WdOuter::limit;i++)releaseOne(i,why);
}
void fail(int i,const char* why) {
    g_wd_outer.failed=true;
    g_wd_outer.rows[i].shown=0;
    g_cc_note="The game could not draw the extra garment. The original stays on.";
    logf("fabric: unavailable item=%08x (%s)",g_wd_outer.rows[i].extra.h,why);
    release(why);
}
bool intact(const av::View& v) {
    if(!v.source || !v.player.valid() || !exists(v.player) || ped_ptr_by_handle(v.player)!=v.source ||
       !bs_same(entity_guid(v.source),v.player))return false;
    if(g_cc.open)
        return g_subj.on && !g_pe.on && !g_subj.cross && g_subj.ptr==v.source &&
               g_doll.ptr==v.source && g_editor_peds.count(v.source) && bs_same(v.player,g_subj.h);
    return !g_subj.on && v.source==real_player_ptr() && bs_same(v.player,real_player_ped()) &&
           story_model(g_who_played,v.source);
}
bool onlyPiece(const Layer& layer){
    const auto worn=capture(layer.view.copy);
    return worn.size()==1 && worn.front().h==layer.item.h && !wd_state_change(worn.front(),layer.item);
}
// Account for focus and save stalls BEFORE the editor decides whether a
// pending pick timed out. A long gap may contain no script ticks at all.
struct ActiveClock {
    double last=0;
    bool paused=false;
    void advance(){
        const double gap=last && g_now>last ? g_now-last : 0.;
        last=g_now;
        if(!g_wd_outer.count){paused=false;return;}
        const bool hold=g_bs_sq || g_bs_sv || !imported::gameFront();
        if(hold || paused || gap>.50){

            if(g_wd_outer.until>=g_now-gap)g_wd_outer.until+=gap;
            for(auto& a:layers)if(a.phase!=Idle){
                a.seen+=gap;a.until+=gap;
                if(a.spawn.active)a.spawn.started+=gap;
                if(a.request.st)a.request.at+=gap;
                a.audit=0;
                if(!hold)logf("fabric: rechecking %08x after interruption",a.item.h);
            }
        }
        paused=hold;
    }
} clock;
void tickOne(int i,bool& started){
    auto& a=layers[i];
    auto& x=g_wd_outer.rows[i];
    auto& pose=model_pose::clothes[i];
    if(i>=g_wd_outer.count){releaseOne(i,"layer removed");return;}
    auto& v=a.view;
    if(a.phase!=Idle && (a.item!=x.extra || a.base!=x.base || a.depth!=x.depth ||
       v.source!=(g_cc.open?g_subj.ptr:real_player_ptr()))){
        releaseOne(i,"preview or player handoff");
        return;
    }
    if(clock.paused)return;
    // Animation callbacks already mirror the pose. Between audits, do no
    // native calls or skeleton reads. Never infer ownership from a timer.
    if(a.phase==Following){
        x.shown=v.source;
        if(g_now<a.audit)return;
    }
    if(a.phase!=Idle && !intact(v)){releaseOne(i,"source changed");return;}
    if(a.phase==Idle){
        if(started || g_now<a.audit || (g_cc.open && !g_subj.tick) || !prog_frequent() ||
           !g_last_prog || !cur_script_key(nullptr) || g_bs_tasks.size()>=6 || g_bs_orphans.size()>=30)return;
        a.audit=g_now+.1;
        v.source=g_cc.open?g_subj.ptr:real_player_ptr();
        v.player=g_cc.open?g_subj.h:real_player_ped();
        v.lead=g_cc_who;v.load=g_load_over_gen;
        if(!intact(v) || !imported::allowed() || bs_q(bsn::IS_ENTITY_DEAD,v.player)!=0)return;
        const auto worn=capture(v.player);
        if(!contains(worn,x.base.h) || contains(worn,x.extra.h))return;
        a.model=v.lead==PERSCHAR_JASON?CC_DOLL_JASON:CC_DOLL_MODEL;
        if(!model_loaded(a.model)){request_model(a.model);return;}
        auto pos=coords_of(v.player);
        if(!std::isfinite(pos.x+pos.y+pos.z)||(!pos.x&&!pos.y))return;
        pos.z-=2.f;
        const auto why=spawn_ped(a.model,pos,0.f,a.spawn);
        if(!why.empty()){a.audit=g_now+.35;return;}
        started=true;a.depth=x.depth;a.item=x.extra;a.base=x.base;a.until=g_now+4.;a.seen=g_now;
        a.phase=Spawning;v.owner=a.spawn.prog;v.ownerKey=a.spawn.key;
        bs_maker_note(v.owner,v.ownerKey);
        logf("fabric: waiting for clothing copy item=%08x target=%s",a.item.h,g_cc.open?"preview":"player");
        return;
    }
    if(g_now>a.until && a.phase!=Following){fail(i,"load timeout");return;}
    if(!bs_in_maker(v.owner,v.ownerKey)){
        if(g_now-a.seen>3.)fail(i,"owner absent during active gameplay");
        return;
    }
    a.seen=g_now;
    if(a.phase==Spawning){
        H h{};
        const int r=spawn_poll(a.spawn,h,10.);
        if(!r)return;
        if(r<0 || !h.valid() || !exists(h) || bs_same(h,real_player_ped()) || bs_same(h,v.player) ||
           entity_model(h)!=a.model){fail(i,"unverified copy");return;}
        const auto dest=ped_ptr_by_handle(h);
        if(!dest || dest==v.source || dest==real_player_ptr() || dest==g_subj.ptr || g_editor_peds.count(dest) ||
           !bs_same(entity_guid(dest),h)){fail(i,"copy identity");return;}
        v.copy=h;v.model=dest;g_editor_peds[dest]=0;
        bs_vis(h,false);
        ent_call(nat::FREEZE_ENTITY_POSITION,h,1);
        ent_call(nat::SET_ENTITY_INVINCIBLE,h,1);
        ent_call(nat::SET_ENTITY_COMPLETELY_DISABLE_COL,h,0,1);
        bs_col(h,false);
        if(!a.request.ask({a.item},nullptr)){fail(i,"item request refused");return;}
        a.phase=Dress;
        return;
    }
    if(!ours(a)){fail(i,"copy changed");return;}
    if(a.phase==Dress){
        int result=a.request.poll(v.copy);
        if(!result)return;
        if(result<0){fail(i,"dress rejected");return;}
        a.phase=Confirm;a.audit=g_now+.08;
        return;
    }
    if(g_now>=a.audit){
        a.audit=g_now+.20;
        if(!onlyPiece(a)){
            if(a.phase==Following)fail(i,"unexpected copy wardrobe");
            return;
        }
        const auto worn=capture(v.player);
        if(!contains(worn,x.base.h)||contains(worn,x.extra.h)||
           bs_q(bsn::IS_ENTITY_DEAD,v.player)!=0){
            releaseOne(i,"owner outfit changed");return;
        }
        if(!imported::allowed()){a.until=g_now+1.;return;}
        if(!a.posing){
            if(!av::moveCopy(v)||!av::linkCopy(v)){fail(i,"attachment refused");return;}
            v.linked=true;
            st_hook_attach();
            a.poses=pose.count.load();
            a.posing=true;
        }
        if(!av::attached(v)){fail(i,"attachment lost");return;}
    }
    if(!a.posing)return;
    if(!pose.sample(v.source,v.model,x.outer,x.depth)){
        if(a.phase==Following && g_now>=a.until)fail(i,"pose unavailable");
        return;
    }
    const auto now=pose.count.load();
    if(now!=a.poses){
        a.poses=now;a.until=g_now+1.;
        if(a.phase==Confirm && onlyPiece(a) && av::attached(v)){
            bs_vis(v.copy,true);
            if(bs_q(bsn::IS_ENTITY_VISIBLE,v.copy)!=1){fail(i,"copy stayed hidden");return;}
            a.phase=Following;x.shown=v.source;
            if(g_cc.open){g_wd_copy_next=0;g_cc_note="Layer attached. Checking outfit.";}
            logf("fabric: attached %08x over %08x target=%s, one garment, live pose",a.item.h,a.base.h,g_cc.open?"preview":"player");
        }
    }else if(a.phase==Following && g_now>=a.until)fail(i,"pose interrupted");
}
void tick(){
    auto& x=g_wd_outer;
    const bool selected=g_stack_clothes && x.who==g_cc_who && x.who==g_who_played &&
                        x.load==g_load_over_gen && !x.failed && x.selected(g_wear);
    if(!selected || g_pe.on || g_wear_cross || in_load() || g_bs_on || g_game_cut ||
       g_bs.st!=BodySwap::Off || g_cc.cmp || importSwitch.busy() || av::live() ||
       g_subj.on!=g_cc.open || g_npc_browse || wd_bare_for(g_cc_who)){
        release("owner, mode or selection changed");
        if(x.load!=g_load_over_gen || x.who!=g_cc_who)x={};
        return;
    }
    bool started=false;
    for(int i=0;i<WdOuter::limit && !x.failed;i++)tickOne(i,started);
}
}
