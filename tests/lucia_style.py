"""Replay shop dispatch and pending companion deliveries with simulated game services."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

root = Path(__file__).resolve().parents[1]
src = root / 'source/src'
# Reuse the real catalogue, layer and save format with garment's native doubles.
fixture = (root / 'tests/garment.py').read_text()
exec(fixture[:fixture.index('# Exercise the production transaction')])
code=code.replace('const int k=wd_kind_of(h);', 'if(h==0x014e455e || h==0x0274b368)return {222}; const int k=wd_kind_of(h);',1)
code += r"""
using Row=std::vector<Item>;
constexpr uint32_t PERSCHAR_LUCIA=11, GT_MAX=255;
uint32_t wd_slot(uint32_t){return 0;}
const wd::Piece* wd_piece_of_item(uint32_t h){return wd_find(h);}
const Item head{1,7},donor{2,7},clothes{3,8},cut{0x1d013211,WD_BASE},
    haircut{0x1db87671,WD_BASE},saved{0x6324c736,WD_BASE},a{0x014e455e,WD_BASE},b{0x0274b368,WD_BASE};
namespace story_body {
constexpr uint32_t face=10,head_slot=11,upper=12,lower=13,hair=14,colour=15,shape_slot=16;
struct Seen {
    bool native;
    bool mixed(uint32_t) const{return false;}
};
bool essential(uint32_t h){return h==head.h || h==donor.h;}
uint32_t place(uint32_t h){return h;}
Seen inspect(const Row& row){return {contains(row,head.h)};}
bool own(uint32_t,Seen s){return s.native;}
bool stripped(uint32_t,const Row&){return false;}
}
#include "lucia_style.inc"
#include "core/delivery.hpp"
#include "core/appearance.hpp"
#include "appearance_slots.hpp"
#include "outfit_parts.hpp"
namespace story_body {
""" + section('story_body.inc','struct LookProof {','bool keep_shape(').replace('case head:', 'case head_slot:') + r"""
}
lucia_style::Profile g_companion_style;
lucia_style::Baseline g_lucia_shop;
uint32_t g_who_played=11,g_cc_who=11,g_load_over_gen=1;
bool g_game_cut,g_load_now,g_bs_on,g_wear_cross,g_gt_test,g_story_editor_hide,g_story_manual,loading;
struct {bool on=false,open=false;} g_cc,g_subj,g_pe;
struct {bool custom_looks=true;} g_cfg;
WearSet g_wear;
uintptr_t player=50;
uintptr_t real_player_ptr(){return player;}
uint32_t gt_who_of(uintptr_t){return 11;}
int wd_main_sex(uint32_t){return 1;}
bool full_pending(uint32_t){return loading;}
bool shower_active(uint32_t){return false;}
bool story_ok(uint32_t,const Row& row){return contains(row,donor.h);}
Row story_restore(uint32_t,Row,Row){return {};}
Row baseOut{donor,clothes,saved};
Row gt_compose(uint32_t,const Row&){return baseOut;}
""" + section('dressgate.inc','std::vector<Item> gt_want(', 'std::string gt_diff(') + r"""
struct ShowerOutfit {
""" + section('dressgate.inc','    template<class List, class Clothing>\n    static List combine(', '    uint32_t who = 0, load = 0;') + r"""
};
bool gt_preview_piece(Item i){return i==clothes;}
Row companion_clothes(const Row& r){return contains(r,clothes.h)?Row{clothes}:Row{};}
struct CopyAppearance {static bool keeps(Row,Row){return true;}};
struct {Row bad; Row garments(Row){return {};} Row restore(Row,Row){return {};} bool from_switch=false;} entry;
struct {Row source{donor};bool valid(const Row& row){return contains(row,donor.h);} uint64_t model=4;} choice;
namespace vise {struct NativeHandle {unsigned lo,hi;};}
bool companion_available(uint32_t,int){return true;}
""" + section('dressgate.inc','struct RefusedPiece {','bool companion_available(') + section(
    'dressgate.inc','struct CompanionActor {','std::unordered_map<uintptr_t,CompanionActor>') + section(
    'wear_ui.inc','bool wd_exact_same(', 'bool wd_exact_live(') + r"""
struct Output{Row want;char look[12]{};};
std::vector<Output> g_gt_outs;
int gt_out_find(Row){return -1;}
int gt_out_make(Row want,std::string*,uint32_t*){g_gt_outs.push_back({want});return int(g_gt_outs.size()-1);}
void gt_say(const char*,...){}
bool ready;
int gt_fits_raw(const char*,int,uint64_t*){return ready;}
struct {int last(int){return 0;}} g_other_dresses;
CompanionActor actorState{};
int writes;
Row worn;
bool apply_request(int,std::pair<uint64_t,uint64_t>){worn=g_gt_outs.at(actorState.index).want;++writes;return true;}
bool step(Row now){
    auto& a=actorState;
    constexpr int p=2,h=2,seq=0,actor=1,who=PERSCHAR_LUCIA,resident=2;
    const bool repair=false,cut=false;
    auto& identity=choice.source;
""" + section('dressgate.inc','    auto clothes=repair ? entry.garments(now)', 'void companion_answer(') + r"""
int main(){
    const Row opening{head,clothes,cut},shop{head,clothes,haircut,a};
    auto show=[](const Row& r){return gt_want(PERSCHAR_LUCIA,r);};
    g_lucia_shop.observe(player,g_load_over_gen,opening);
    assert(wd_exact_same(show(shop),{donor,clothes,haircut,a}) && show(opening)==baseOut);
    for (auto p:{&g_game_cut,&g_load_now,&g_subj.on,&g_cc.open,&g_pe.on,&g_bs_on,&g_wear_cross,&loading}){
        *p=true;assert(show(shop)==baseOut);*p=false;
    }
    ++player;assert(show(shop)==baseOut);--player;
    ++g_load_over_gen;assert(show(shop)==baseOut);
    // Already the selected body, but missing the saved salon choices.
    g_companion_style.picks.kinds[31]={saved};
    g_companion_style.picks.kinds[38]={a};
    step({donor,clothes}); assert(actorState.pending() && !writes);
    ready=true;step({donor,clothes});assert(writes==1 && wd_exact_same(worn,{donor,clothes,saved,a}));
    assert(actorState.verifying() && !actorState.confirmed());
    actorState.observe(0,{donor,clothes},true,true);
    assert(actorState.verifying());
    actorState.observe(0,{donor,clothes,saved},true,true);
    assert(actorState.verifying());
    actorState.observe(0,{donor,clothes,a},true,true);
    assert(actorState.verifying());
    actorState.observe(0,{donor,clothes,saved,{a.h,99}},true,true);
    assert(actorState.verifying());
    actorState.observe(0,worn,true,true);
    assert(actorState.confirmed() && writes==1);
    actorState.accepted(3);actorState.observe(4,worn,true,true);
    assert(actorState.index<0 && !actorState.confirmed());
    // The native haircut and tattoo change with no change of garment.
    actorState={};g_companion_style={};ready=false;
    step({head,clothes,cut,b});assert(actorState.pending());
    ready=true;step(shop);assert(actorState.pending() && writes==1);
    step(shop);assert(writes==2 && wd_exact_same(worn,{donor,clothes,haircut,a}));
    // The mod must yield to another actor's complete outfit on delivery.
    actorState={};ready=false;step(shop);
    ready=true;step({donor,clothes,cut,b});assert(!actorState.pending() && writes==2);
    actorState={};step(shop);g_gt_outs.at(actorState.index).want.back().v++;
    step(shop);assert(!actorState.pending() && writes==2 && actorState.index<0);
    actorState={};step(shop);step(shop);g_now+=3.1;
    actorState.observe(0,{donor,clothes},true,true);
    assert(!actorState.confirmed() && !actorState.verifying() && actorState.index<0 && writes==3);
    // Decoration overlays may occupy the same projection region.
    assert(wd_places(a.h)==wd_places(b.h));
    assert(wd_exact_same(g_companion_style.companion({donor},{cut,a,b}),{donor,cut,a,b}));
    assert(wd_exact_same(g_companion_style.companion({donor,a},{b,a,b}),{donor,a,b}));
    assert(wd_exact_same(g_companion_style.companion({donor,a},{{a.h,99}}),{donor,{a.h,99}}));
    g_companion_style.picks.kinds[38]={b};
    g_companion_style.picks.tattoo_off={a};
    assert(!g_companion_style.removals_hold({a,b}) && g_companion_style.removals_hold({b}));
    assert(wd_exact_same(g_companion_style.companion({donor,a},{a,b}),{donor,b}));
    assert(wd_kind_of(0xa5cb7a04)==38 && wd_kind_of(0xeae86823)==38);
    WearSet old;
    assert(wd_read_line("wear 38 014e455e",old));
    assert(wd_read_line("wear 42 a5cb7a04:abcd eae86823",old));
    const auto savedStack=old.kinds.at(38);
    assert(savedStack.size()==3 && !old.has(42) && savedStack[1].v==0xabcd);
    assert(wd_read_line("wear 38 0274b368:",old) && old.kinds.at(38)==savedStack);
    FILE* profile=tmpfile();assert(profile);wd_write(profile,old);rewind(profile);
    g_companion_style.read(profile);fclose(profile);
    assert(g_companion_style.picks.kinds==old.kinds);
    FILE* partial=tmpfile();assert(partial);
    fputs("# Modmee profile 2\nsize 1.0\nwear 31 1db87671\n",partial);
    rewind(partial);g_companion_style.read(partial);fclose(partial);
    assert(g_companion_style.picks.kinds.empty());
    const Item tint{0x1f0805bf,WD_BASE},root{0x7f111111,WD_BASE},tips{0x7f222222,WD_BASE};
    g_wd_kits.resize(std::size(wd::PIECES));
    const auto idx=wd_find(cut.h)-wd::PIECES;
    g_wd_kits.at(idx).items={root.h,tips.h,tint.h};
    assert(!outfit_parts::complete({cut},{root,tint},false));
    assert(!outfit_parts::complete({cut},{root,tips},false));
    assert(outfit_parts::complete({cut},{root,tint,tips},false));
    assert(!outfit_parts::complete({cut,tint},{root,tips},false));
    assert(!outfit_parts::complete({cut,tint},{root,tips,{tint.h,99}},false));
    assert(outfit_parts::complete({cut,tint},{tips,tint,root},false));
    g_wd_kits.at(idx).items={cut.h,tips.h};
    assert(!outfit_parts::complete({cut},{cut},false));
    assert(outfit_parts::complete({cut},{cut,tips},false));
    assert(!outfit_parts::complete({cut,a,b},{cut,tips,a},true));
    assert(!outfit_parts::complete({cut,a,b},{cut,tips,a,{b.h,b.v+1}},true));
    assert(outfit_parts::complete({cut,a,b},{b,cut,a,tips},true));
    puts("PASS composite NPC kits with two tattoo variants in a single region");
    puts("PASS accepted vs displayed, timeout, stale cache, shared tattoo regions, legacy saves, haircut kit completeness");
    puts("PASS shop dispatch and cancellation, 10 owner and activity guards, missing cosmetics, stale companion requests and settled outfits");
}
"""
with TemporaryDirectory() as directory:
    exe = Path(directory)/'lucia'
    subprocess.run(['clang++','-std=c++20','-O0','-fsanitize=address,undefined','-I',src,
                    '-x','c++','-','-o',exe],cwd=directory,input=code,text=True,check=True)
    subprocess.run([exe],cwd=directory,check=True)
