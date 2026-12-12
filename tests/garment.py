"""Replay Vodka's tied-shirt failure through selection, legacy sets and the keeper."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

src=Path(__file__).resolve().parents[1]/'source/src'
def section(file,start,stop):
    text=(src/file).read_text()
    index=text.index(start)
    return text[index:text.index(stop,index)]+'\n'

code=r"""
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
""" + section('plugin.cpp','struct Item {','bool g_pool_ok') + section(
    'wear.inc','#include "wardrobe.inc"','struct WdKit {') + section(
    'wear.inc','struct WdExtra {','// The game takes a put-on') + section(
    'wear.inc','constexpr int WD_XARG','// fits the body:') + r"""
namespace zt { constexpr uint32_t CHILD_ITEMS[]={0xffffffffu}; }
double g_now=0;
void logf(const char*,...){}
struct WdOff{bool said=false,owner_in=false;double until=0;};
std::map<uint32_t,WdOff> g_wd_extra_off;
bool wd_extra_usable(uint32_t){return true;}
bool wd_look_piece(uint32_t){return false;}
int wd_kind_of(uint32_t h){
    if(h==0xafd953d3)return 22;
    if(h==0xfe65abc4)return 24;
    const auto*p=wd_find(h);return p?p->cat:-1;
}
std::vector<uint32_t> wd_places(uint32_t h){
    // The saved watch and this second watch use distinct places in the game.
    if(h==0x0aad7ffb)return {0x192e2c0b};
    const int k=wd_kind_of(h);
    if(k==23)return {0x7fe84e9e};
    return {k>=22 && k<=25 ? unsigned(k):h};
}
bool wd_share_place(const std::vector<uint32_t>& a,const std::vector<uint32_t>& b){
    for(auto h:a)if(std::find(b.begin(),b.end(),h)!=b.end())return true;
    return false;
}
bool wd_fits_sex(uint8_t x,int s){return !x||!s||x+s==3;}
bool wd_fits(const wd::Piece&p,int sex){return wd_fits_sex(p.sex,sex);}
bool wd_usable(const wd::Piece&){return true;}
bool wd_in_kind(int k,uint32_t h){return wd_kind_of(h)==k;}
bool contains(const std::vector<Item>& v,uint32_t h){
    return std::any_of(v.begin(),v.end(),[h](auto x){return x.h==h;});
}
""" + section('wear.inc','struct WearSet {','// what a body wears') + section(
    'wear.inc','void wd_write(FILE*','WearSet g_wear;') + r"""
int wardrobe_test(){
    constexpr uint32_t first=0x4d27f6a9u,second=0x823a5278u;
    unsigned count=0;
    for(const auto& p:wd::PIECES){
        const uint32_t h=p.h;
        const Item picked=wd_arg_item(int(&p-wd::PIECES));
        const bool shirt=p.cat==1 && !strcmp(wd::STR[p.name],"Worn Casual Shirt");
        assert(picked.h==h && picked.v==(shirt?first:WD_BASE));
        if(!shirt)continue;
        ++count;
        char line[96];
        snprintf(line,sizeof line,"wear 1 %08x:44e21c90",h);
        WearSet saved;
        assert(wd_read_line(line,saved));
        std::vector<Item> before={{0x6675a3a8,WD_BASE},{h,WD_BASE},{0x29f12aa7,WD_BASE}};
        auto good=before;good[1].v=first;
        auto other=before;other[1].v=second;
        auto live=before;
        assert(!wd_repair_present(live,{0x12345678,WD_BASE}) && live==before);
        assert(wd_repair_present(live,{h,WD_BASE}) && live==good);
        assert(!wd_repair_present(live,{h,WD_BASE}) && live==good);
        live=before;
        assert(wd_repair_present(live,{h,second}) && live==other);
        live=before;live.push_back(before[1]);
        assert(!wd_repair_present(live,{h,WD_BASE}) && live[1]==before[1]);
        assert(wd_merge(before,saved,false)==good);
        assert(!wd_same(before,good) && !wd_same(good,before));
        assert(wd_same(other,good) && wd_merge(other,saved,false)==other);
        assert(wd_merge(before,{},false)==before);
        assert(wd_merge(good,saved,false)==good);
        assert(wd_merge({},saved,false).at(0)==picked);
        saved.kinds[1][0].v=second;
        assert(wd_merge(before,saved,false)==other);
        saved.kinds[1][0].v=0;
        assert(wd_merge(before,saved,false)==good);
        assert(wd_merge({},saved,true).empty());
    }
    assert(count==6);
    printf("PASS six shirt colours, native states, keeper convergence, untouched outfits and %zu catalogue pieces\n",std::size(wd::PIECES));
    return 0;
}
"""
# Exercise the production transaction against a cancellable fake wardrobe.
code+=r"""
#include <atomic>
uint32_t g_who_played=11,g_cc_who=11,g_load_over_gen=0,g_wd_gen=1;
std::atomic<uint32_t> g_outfit_epoch{0},g_story_dresses{0};
uintptr_t actor=123;
uintptr_t real_player_ptr(){return actor;}
struct Handle {bool valid(){return true;}};
Handle real_player_ped(){return {};}
WearSet g_wear;
struct {bool enabled=true;}g_cfg;
struct {bool open=false;}g_cc;
struct {bool on=false;}g_pe,g_subj;
struct {bool pending=false;}g_cc_release;
bool g_load_now=false,g_load_screen=false,g_hl_transition=false,g_game_cut=false,g_bs_on=false;
bool g_pool_ok=true,g_req_ok=true;
bool who_fresh(){return true;}
bool ol_busy(){return false;}
bool story_saving(){return false;}
bool ch_hold(){return false;}
bool coll_valid(uint32_t){return false;}
enum class Stage{Ready};
Stage g_stage=Stage::Ready;
uint32_t g_pending=0,PERSCHAR_LUCIA=11;
using Outfit=std::vector<Item>;
Outfit worn,queue;
Outfit capture(Handle){return worn;}
Outfit coll_items(uint32_t){return queue;}
unsigned applies=0;
void logf(const char*,...);
struct Put {
    int st=0; double at=0;uint32_t coll=0;
    std::pair<uint64_t,uint64_t> req{};
    void drop(){st=0;}
    bool ask(const Outfit& w,std::string*){st=1;at=g_now;queue=w;++coll;return true;}
    int poll(Handle){assert(st==1);worn=queue;++applies;++g_story_dresses;drop();return 1;}
}g_wd_keep;
""" + section('orig.inc','std::vector<Item> orig_sorted(','std::string orig_list(')+r"""
int g_gt_pend=-1,g_story_manual=0,sex=1;
bool orig_due_for(uint32_t){return false;}
const char* bs_unsafe(Handle,bool){return "";}
bool bs_game_switching(){return false;}
bool story_ok(uint32_t,const Outfit&){return true;}
int wd_hold_set(const WearSet&){return 2;}
int wd_main_sex(uint32_t){return sex;}
struct Dress{double at=0;};
std::map<uint32_t,Dress> g_gt_game;
#include "garment.inc"
int main(){
    wardrobe_test();
    const Item shirt{0x250779e3,WD_BASE};
    g_wear.kinds[1]={shirt};
    const Outfit base={{33,7},shirt,{11,9}};
    for(int i=0;i<12;++i){
        worn=base;g_now+=5;garment::tick(true);assert(garment::pending());
        switch(i){
        case 0:++actor;break;
        case 1:++g_outfit_epoch;break;
        case 2:++g_story_dresses;break;
        case 3:++g_load_over_gen;break;
        case 4:++g_wd_gen;break;
        case 5:worn[0].v++;break;
        case 6:queue.pop_back();break;
        case 7:g_game_cut=true;break;
        case 8:g_subj.on=true;break;
        case 9:g_cc.open=true;break;
        case 10:g_now+=4;break;
        case 11:g_wd_keep.req.first++;break;
        }
        garment::tick(true);
        assert(!garment::pending() && applies==0);
        if(i==11)assert(g_wd_keep.st==1);
        else assert(g_wd_keep.st==0);
        g_wd_keep.drop();g_game_cut=g_cc.open=g_subj.on=false;garment::tick(false);
    }
    worn=base;g_now+=5;garment::tick(true);assert(garment::pending());
    garment::tick(true);assert(applies==1 && worn[1].v==0x4d27f6a9);
    for(int i=0;i<10;i++){g_now+=5;garment::tick(true);}
    assert(applies==1 && !garment::pending() && garment::state.settled);
    int cases=0;
    for(sex=1;sex<=2;++sex)for(int k=22;k<=25;k++){
        std::vector<Item> picks;
        for(const auto& p:wd::PIECES)if(p.cat==k&&wd_fits(p,sex))picks.push_back({p.h,WD_BASE});
        if(picks.size()<2)continue;
        const Item pick=picks[0],old=picks[1];
        for(int mode=0;mode<14;++mode){
            garment::tick(false);g_wear={};worn={{33,7},{11,9}};
            char line[90];snprintf(line,sizeof line,"wear %d %08x:%08x",k,pick.h,pick.v);
            assert(wd_read_line(line,g_wear));
            if(mode==1)worn.push_back(old);
            if(mode==2)g_wear.was[k]={pick};
            if(mode==3){g_wear.was[k]={old};worn.push_back(old);}
            if(mode==4)worn.push_back(pick);
            if(mode==5)g_wear.kinds[k].clear();
            if(mode==6)g_game_cut=true;
            if(mode>=10){
                g_wear.kinds[k].clear();g_wear.was[k]={old};worn.push_back(old);
                if(mode==11)worn.back().v++;
                if(mode==12)g_wear.kinds.erase(k);
                if(mode==13)worn.back()=pick;
            }
            g_now+=10;const auto start=applies;
            garment::tick(true);
            if(mode==7)++g_story_dresses;
            if(mode==8)++g_load_over_gen;
            if(mode==9)queue.pop_back();
            garment::tick(true);
            assert(applies==start+(mode==0||mode==3||mode==10));
            if(mode==0||mode==3)assert(worn==Outfit({{33,7},{11,9},pick}));
            if(mode==10)assert(worn==Outfit({{33,7},{11,9}}));
            g_game_cut=false; ++cases;
        }
    }
    assert(cases>=40);printf("PASS %d jewellery retention and cancellation cases\n",cases);
    // Replay a saved watch + two explicit removals from the same character file.
    // Keep unrelated watch slots and changes made after the save.
    for(int mode=0;mode<8;++mode){
        garment::tick(false); g_wear={}; sex=2;
        for(auto line:{"wear 22","wear 23 bd36eecf:44e21c90","wear 24","wear 25",
                       "wearwas 22 afd953d3:06ab1945","wearwas 23","wearwas 24 fe65abc4:44e21c90",
                       "wearbase 22 afd953d3:06ab1945 6b0c3d1a:44e21c90",
                       "wearbase 24 fe65abc4:44e21c90 95955ccb:44e21c90"})
            assert(wd_read_line(line,g_wear));
        const Item chain{0xafd953d3,0x06ab1945},bracelet{0xfe65abc4,WD_BASE};
        const Item otherWatch{0x0aad7ffb,WD_BASE},pick{0xbd36eecf,WD_BASE};
        worn={{33,7},chain,bracelet,otherWatch};
        if(mode&1)worn[1].v++;
        if(mode&2)worn[2]={0x95955ccb,WD_BASE};
        if(mode&4)worn.push_back({0x79eeebd3,WD_BASE});
        auto expected=worn;
        std::erase(expected,chain); std::erase(expected,bracelet);
        if(!(mode&4))expected.push_back(pick);
        auto before=applies;
        for(int j=0;j<8;j++){g_now+=1;garment::tick(true);}
        assert(worn==expected && applies==before+(mode!=7));
    }
    puts("PASS 8 saved jewellery combinations with independent watch slots");
    puts("PASS 12 cancellation paths, one same-shirt apply and no repeat");
}
"""
with TemporaryDirectory() as d:
    exe=Path(d)/'garment'
    subprocess.run(['clang++','-std=c++20','-O2','-I',str(src),'-x','c++','-','-o',str(exe)],input=code.encode(),check=True)
    subprocess.run([str(exe)],check=True)
