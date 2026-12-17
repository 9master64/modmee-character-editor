// Native calls in the F5 motion preview must always target the editor copy.
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <string>
#include <unordered_set>
namespace vise {
using NativeHandle=uintptr_t;
struct NativeCall {
    uintptr_t handle=0;
    float speed=0;
    void push_handle(uintptr_t h){handle=h;}
    void push_f32(float x){speed=x;}
    float return_f32(){return speed;}
};
}
struct CcView{};
struct {bool open=true,cmp=false;int page=1;} g_cc;
struct {bool walk_style=true,walk_motion=true;} g_cfg;
struct {uintptr_t ptr=2,h=2;int mir=0;} g_doll;
struct {uintptr_t ptr=2;bool cross=false,tick=true;} g_subj;
std::unordered_set<uintptr_t> g_editor_peds{2};
std::string g_cc_note,g_walk_pick="style";
double g_now=1;
uint32_t g_load_over_gen=1, arch=47, style=91;
uintptr_t player=1;
bool g_npc_browse=false,g_game_cut=false,loading=false;
float ratio=0;
bool same_h(uintptr_t a,uintptr_t b){return a==b;}
bool in_load(){return loading;}
bool exists(uintptr_t h){return h!=0;}
uintptr_t real_player_ptr(){return player;}
uintptr_t real_player_ped(){return player;}
uintptr_t entity_guid(uintptr_t h){return h;}
uintptr_t ped_ptr_by_handle(uintptr_t h){return h;}
uintptr_t cc_pose_target(){return g_doll.ptr;}
void logf(const char*,...){}
void cc_row(CcView&,int,const char*,int,int,int){}
int cc_flags(int,int){return 0;}
bool rd(uintptr_t addr,uint32_t& x){assert(addr==17);x=arch;return true;}
namespace editor_pose {std::atomic_uint active; void stop(){active=0;}}
namespace walk {
struct Pick {int kind=1;uint32_t loco=23,model=1,style=78;};
constexpr uint32_t UNREAD=~0u,LOCO_WANT=1,LOCO_REPICK=2;
bool here(){return true;}
Pick pick(){return {};}
uint32_t field_of(uintptr_t h){assert(h==2);return style;}
void set_style(uintptr_t h,uint32_t x){assert(h==2 && player!=2);style=x;}
void clear_style(uintptr_t h){set_style(h,0);}
bool in_table(uint32_t){return true;}
uintptr_t loco_part(uintptr_t h){assert(h==2);return 16;}
bool loco_by_hash(uint32_t x){return x==23;}
uint32_t loco_of_model(uint32_t){return 23;}
bool put_guarded(uintptr_t a,uint32_t x,int n){assert(a==17 && n==4 && player!=2);arch=x;return true;}
}
bool call(uint64_t,vise::NativeCall&);
#include "animation_preview.inc"
bool call(uint64_t hash,vise::NativeCall& n){
    assert(n.handle==2 && player!=2);
    if(hash==motion_preview::blend)ratio=n.speed;
    else if(hash==motion_preview::clearBlend)ratio=0;
    else {assert(hash==motion_preview::readBlend);n.speed=ratio;}
    return true;
}
int main(){
    using namespace motion_preview;
    for(int i=0;i<120;i++){
        g_cc.open=true;g_cc.cmp=false;g_game_cut=false;editor_pose::active=1;
        int m=1+i%2;start(m);tick();
        assert(!editor_pose::active && ratio==m && arch==23 && style==78);
        g_now+=.4;tick();assert(live.checked);
        switch(i%6){
        case 0:start(0);break;
        case 1:g_cc.page++;break;
        case 2:g_game_cut=true;break;
        case 3:g_cc.open=false;break;
        case 4:g_cc.cmp=true;break;
        case 5:g_now+=6.;break;
        }
        tick();assert(!live.mode && !ratio && arch==47 && style==91);
    }
    player=2;start(2);assert(!live.mode);
    player=1;start(1);arch=111;style=222;stop();
    assert(arch==111 && style==222);
    g_editor_peds.clear();start(1);assert(!live.mode);
    puts("PASS walk and run, 120 starts and exits, player and ownership guards, external changes preserved");
}
