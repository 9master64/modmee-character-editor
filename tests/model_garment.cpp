// Exercise the real clothing mirror without giving the fake host player writes.
#include <cassert>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>
namespace vise {struct NativeHandle {uintptr_t id=0;bool valid()const{return id!=0;}};}
using H=vise::NativeHandle;
constexpr uint32_t PERSCHAR_JASON=8,CC_DOLL_JASON=10,CC_DOLL_MODEL=11;
struct Item {uint32_t h=0;bool operator==(const Item&)const=default;};
struct SpawnTask {double started=0;bool active=false;uint32_t prog=1,key=2;};
struct Orphan {H copy;uint32_t owner;double t;uint32_t key;int n;bool on;};
struct Pos{float x=1,y=2,z=3;};
struct WdPut {
    double at=0;
    int st=0,coll=0,req=0;
    bool ask(std::vector<Item> pieces,void*){assert(pieces.size()==1 && pieces.front().h==22);st=1;return true;}
    int poll(H h){assert(h.id==3);return 1;}
    void drop(){st=0;}
};
bool front=true,maker=true,shown=false,poseOK=true,wrong=false,linked=false;
unsigned spawns=0,deletes=0;
namespace imported {
bool allowed(){return true;}
bool gameFront(){return front;}
namespace visual {
struct View {H copy,player;uintptr_t model=0,source=0;uint32_t lead=0,load=0,owner=0,ownerKey=0;bool linked=false;};
bool live(){return false;}
bool moveCopy(const View& v){assert(v.copy.id==3);return true;}
bool linkCopy(const View& v){assert(v.model==3);return linked=true;}
bool attached(const View&){return linked;}
void detach(const View&){linked=false;}
}
}
namespace bsn {enum {IS_ENTITY_DEAD,IS_ENTITY_VISIBLE};}
namespace nat {enum {FREEZE_ENTITY_POSITION,SET_ENTITY_INVINCIBLE,SET_ENTITY_COMPLETELY_DISABLE_COL};}
enum class BodySwap { Off };
struct {BodySwap st=BodySwap::Off;} g_bs;
struct {bool busy(){return false;}} importSwitch;
bool g_load_screen=false,g_load_black=false,g_stack_clothes=true,g_wear_cross=false,g_bs_on=false,g_game_cut=false,g_npc_browse=false;
bool g_bs_sq=false,g_bs_sv=false,g_last_prog=true;
double g_now=1,g_wd_copy_next=1;
uint32_t g_load_over_gen=1,g_cc_who=8,g_who_played=8;
std::string g_cc_note;
struct {bool on=true,cross=false,tick=true;uintptr_t ptr=2;H h{2};} g_subj;
struct {bool on=false;} g_pe;
struct {bool open=true,cmp=false;} g_cc;
struct {uintptr_t ptr=2;} g_doll;
bool g_wear=true;
struct WdOuter {static constexpr int limit=4;struct Pair{Item base{21},extra{22};int outer=1,depth=1;uintptr_t shown=0;} rows[limit];int count=1;double until=0;uint32_t who=8,load=1;bool failed=false;uintptr_t shown=0;bool selected(bool x){return x;}} g_wd_outer;
std::unordered_map<uintptr_t,double> g_editor_peds{{2,0}};
std::vector<SpawnTask> g_bs_tasks;
std::vector<Orphan> g_bs_orphans;
bool exists(H h){return h.valid();}
bool bs_same(H a,H b){return a.id==b.id;}
uintptr_t real_player_ptr(){return 1;}
H real_player_ped(){return {1};}
uintptr_t ped_ptr_by_handle(H h){return h.id;}
H entity_guid(uintptr_t p){return {p};}
uint64_t entity_model(H){return 10;}
bool in_load(){return false;}
bool story_model(uint32_t,uintptr_t p){return p==1;}
bool stream_current(int,int){return true;}
bool bs_in_maker(uint32_t,uint32_t){return maker;}
bool wd_bare_for(uint32_t){return false;}
bool prog_frequent(){return true;}
int cur_script_key(void*){return 2;}
int bs_q(int n,H){return n==bsn::IS_ENTITY_VISIBLE?shown:0;}
bool model_loaded(uint64_t){return true;}
void request_model(uint64_t){}
Pos coords_of(H){return {};}
std::string spawn_ped(uint64_t,Pos,float,SpawnTask& t){spawns++;t.active=true;return {};}
void bs_maker_note(uint32_t,uint32_t){}
int spawn_poll(SpawnTask& t,H& h,double){h.id=3;t.active=false;return 1;}
void ent_call(int,H h,int,int=0){assert(h.id==3);}
void bs_vis(H h,bool on){assert(h.id==3);shown=on;}
void bs_col(H h,bool){assert(h.id==3);}
bool delete_ped_checked(H h){assert(h.id==3);deletes++;return true;}
void st_hook_attach(){}
void logf(const char*,...){}
std::vector<Item> capture(H h){
    if(h.id==3)return wrong?std::vector<Item>{{22},{99}}:std::vector<Item>{{22}};
    return {{21},{45}};
}
bool contains(const std::vector<Item>& v,unsigned id){for(auto i:v)if(i.h==id)return true;return false;}
bool wd_state_change(Item,Item){return false;}
namespace model_pose {
struct Channel {std::atomic_uint count=0;
void stop(){}
bool sample(uintptr_t p,uintptr_t dest,int kind,int depth){bool wardrobe=kind==1&&depth==1;
    assert(wardrobe && p==(g_cc.open?2:1) && dest==3);
    if(poseOK)++count;
    return poseOK;
}
} clothes[4];
}
#include "garment_visual.inc"
int main(){
    auto step=[](int times){while(times--){g_now+=.11;garment_visual::clock.advance();garment_visual::tick();}};
    g_wear=false;step(1000);assert(!spawns);
    g_wear=true;step(10);assert(shown && linked && spawns==1 && g_wd_outer.rows[0].shown==2);
    g_cc.open=g_subj.on=false;step(12);assert(shown && spawns==2 && deletes==1 && g_wd_outer.rows[0].shown==1);
    for(int mode=0;mode<5;++mode){
        maker=false;
        if(mode==0)front=false;
        if(mode==1)g_bs_sv=true;
        if(mode==2)g_bs_sq=true;
        if(mode==3)g_now+=90;
        if(mode==4)poseOK=false;
        step(mode>=3?1:150);
        front=true;g_bs_sv=g_bs_sq=false;
        step(1);maker=poseOK=true;step(5);
        assert(shown && linked && !g_wd_outer.failed && spawns==2 && deletes==1);
    }
    puts("PASS focus return, save, queued save, 90s tick gap, transient pose, no new copy");
    g_wear=false;step(2);assert(!shown && !linked && deletes==2);
    wrong=true;g_wear=true;step(55);assert(!shown && g_wd_outer.failed && deletes==3);
    wrong=false;poseOK=false;g_wd_outer.failed=false;step(55);assert(!shown && g_wd_outer.failed && deletes==4);
    poseOK=true;g_wd_outer.failed=false;step(10);assert(shown);
    front=false;step(50);wrong=true;front=true;step(2);
    assert(!shown && !linked && g_wd_outer.failed && deletes==spawns);
    wrong=false;g_wd_outer.failed=false;step(1);
    g_wd_outer.until=g_now+4;
    front=false;step(200);front=true;step(9);
    assert(shown && linked && g_wd_outer.until>g_now);
    g_game_cut=true;step(10);assert(!shown && !linked && spawns==deletes);
    puts("PASS no idle spawns, one garment, preview to player handoff, removal, wrong outfit, missing pose and cutscene cleanup");
}
