"""Replay shop dispatch and pending companion deliveries with simulated game services."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

root = Path(__file__).resolve().parents[1]
src = root / 'source/src'
# Reuse the real catalogue, layer and save format with garment's native doubles.
fixture = (root / 'tests/garment.py').read_text()
exec(fixture[:fixture.index('# Exercise the production transaction')])
code += r"""
using Row=std::vector<Item>;
constexpr uint32_t PERSCHAR_LUCIA=11, GT_MAX=255;
uint32_t wd_slot(uint32_t){return 0;}
const wd::Piece* wd_piece_of_item(uint32_t h){return wd_find(h);}
const Item head{1,7},donor{2,7},clothes{3,8},cut{0x1d013211,WD_BASE},
    haircut{0x1db87671,WD_BASE},saved{0x6324c736,WD_BASE},a{0x014e455e,WD_BASE},b{0x0274b368,WD_BASE};
namespace story_body {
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
    step({donor,clothes}); assert(actorState.pending && !writes);
    ready=true;step({donor,clothes});assert(writes==1 && wd_exact_same(worn,{donor,clothes,saved,a}));
    step(worn);assert(!actorState.pending && writes==1);
    // The native haircut and tattoo change with no change of garment.
    actorState={};g_companion_style={};ready=false;
    step({head,clothes,cut,b});assert(actorState.pending);
    ready=true;step(shop);assert(actorState.pending && writes==1);
    step(shop);assert(writes==2 && wd_exact_same(worn,{donor,clothes,haircut,a}));
    // The mod must yield to another actor's complete outfit on delivery.
    actorState={};ready=false;step(shop);
    ready=true;step({donor,clothes,cut,b});assert(!actorState.pending && writes==2);
    puts("PASS shop dispatch and cancellation, 10 owner and activity guards, missing cosmetics, stale companion requests and settled outfits");
}
"""
with TemporaryDirectory() as directory:
    exe = Path(directory)/'lucia'
    subprocess.run(['clang++','-std=c++20','-O0','-fsanitize=address,undefined','-I',src,
                    '-x','c++','-','-o',exe],cwd=directory,input=code,text=True,check=True)
    subprocess.run([exe],cwd=directory,check=True)
