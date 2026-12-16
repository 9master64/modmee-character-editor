// Temporary playback on the existing, frozen editor model. No calls on the player.
namespace motion_preview {
constexpr int action=7705;
constexpr uint64_t blend=0x8E96ED3AE167D537ULL, readBlend=0x357AEC127AE82B59ULL, clearBlend=0xE0B32438927A18FFULL;
struct Preview {
    uintptr_t actor=0,part=0;
    vise::NativeHandle copy{};
    uint32_t generation=0,base=0,animation=0,style=0,priorStyle=0;
    int mode=0,page=0;
    double end=0,audit=0;
    std::string choice;
    bool checked=false;
} live;
bool owned(){
    return live.actor && live.generation==g_load_over_gen && !in_load() &&
           live.actor==g_doll.ptr && live.actor==g_subj.ptr && g_editor_peds.count(live.actor) &&
           live.actor!=real_player_ptr() && !same_h(live.copy,real_player_ped()) &&
           same_h(live.copy,g_doll.h) && same_h(live.copy,entity_guid(live.actor)) &&
           exists(live.copy) && ped_ptr_by_handle(live.copy)==live.actor;
}
void stop(){
    if(!live.mode)return;
    if(owned()){
        vise::NativeCall n{};
        n.push_handle(live.copy);
        if(!call(clearBlend,n)){
            vise::NativeCall reset{};
            reset.push_handle(live.copy);reset.push_f32(0.f);call(blend,reset);
        }
        if(live.style && walk::field_of(live.actor)==live.style){
            if(live.priorStyle)walk::set_style(live.copy,live.priorStyle);
            else walk::clear_style(live.copy);
        }
        uint32_t value=0;
        if(live.animation && live.part==walk::loco_part(live.actor) &&
           rd(live.part+walk::LOCO_WANT,value) && value==live.animation){
            if(live.base)walk::put_guarded(live.part+walk::LOCO_WANT,live.base,4);
            else walk::put_guarded(live.part+walk::LOCO_REPICK,1,1);
        }
    }
    live={};
}
void rows(CcView& v){
    if(!walk::here() || g_npc_browse)return;
    cc_row(v,7,"Preview motion\x1f" "Stop|Walk|Run",action,0,cc_flags(3,live.mode));
}
void start(int chip){
    const int mode=chip<0?(live.mode+1)%3:chip;
    stop();
    if(mode<1||mode>2)return;
    auto p=cc_pose_target();
    if(!p || !walk::here() || g_cc.cmp || g_subj.cross || in_load() || g_npc_browse ||
       !g_editor_peds.count(p) || g_doll.mir || g_game_cut){
        g_cc_note="Wait for the F5 preview model.";return;
    }
    live.actor=p;live.generation=g_load_over_gen;live.copy=g_doll.h;
    if(!owned()){live={};g_cc_note="Preview model unavailable.";return;}
    editor_pose::stop();
    live.mode=mode;live.page=g_cc.page;live.choice=g_walk_pick;
    auto k=g_cfg.walk_style?walk::pick():walk::Pick{};
    if(g_cfg.walk_motion && k.kind==1 && !k.loco && k.model)k.loco=walk::loco_of_model(k.model);
    if(g_cfg.walk_motion && k.loco && walk::loco_by_hash(k.loco)){
        live.part=walk::loco_part(p);
        if(!live.part || !rd(live.part+walk::LOCO_WANT,live.base) || live.base==walk::UNREAD ||
           (live.base!=k.loco && !walk::put_guarded(live.part+walk::LOCO_WANT,k.loco,4))){
            live={};g_cc_note="That walk is unavailable on the preview.";return;
        }
        if(live.base!=k.loco)live.animation=k.loco;
    }
    live.priorStyle=walk::field_of(p);
    if(k.style && live.priorStyle!=walk::UNREAD && live.priorStyle!=k.style && walk::in_table(k.style)){
        live.style=k.style;walk::set_style(live.copy,k.style);
    }
    live.end=g_now+6.;live.audit=g_now+.35;
    g_cc_note="Six-second preview. Stop returns to idle.";
    logf("motion preview: %s on editor copy, style=%08x loco=%08x",mode==1?"walk":"run",live.style,k.loco);
}
void tick(){
    if(!live.mode)return;
    if(!g_cc.open || live.page!=g_cc.page || live.actor!=cc_pose_target() || g_now>=live.end ||
       !owned() || g_game_cut || g_cc.cmp || g_subj.cross || g_doll.mir || editor_pose::active.load()){
        stop();return;
    }
    if(!g_subj.tick)return;
    if(live.choice!=g_walk_pick){start(live.mode);return;}
    const float speed=live.mode==1?1.f:2.f;
    vise::NativeCall n{};
    n.push_handle(live.copy);n.push_f32(speed);
    if(!call(blend,n)){stop();g_cc_note="Movement preview unavailable.";return;}
    if(!live.checked && g_now>=live.audit){
        vise::NativeCall q{};q.push_handle(live.copy);
        const float applied=call(readBlend,q)?q.return_f32():-1.f;
        live.checked=true;
        logf("motion preview: requested %.1f, game reported %.2f",speed,applied);
        if(!(applied>.05f)){stop();g_cc_note="The preview model stayed still.";}
    }
}
} // namespace motion_preview
