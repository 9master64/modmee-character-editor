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
int wd_kind_of(uint32_t h){const auto*p=wd_find(h);return p?p->cat:-1;}
std::vector<uint32_t> wd_places(uint32_t h){return {h};}
bool wd_share_place(const std::vector<uint32_t>&,const std::vector<uint32_t>&){return false;}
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
    puts("PASS 12 cancellation paths, one same-shirt apply and no repeat");
}
"""
with TemporaryDirectory() as d:
    exe=Path(d)/'garment'
    subprocess.run(['clang++','-std=c++20','-O2','-I',str(src),'-x','c++','-','-o',str(exe)],input=code.encode(),check=True)
    subprocess.run([str(exe)],check=True)
