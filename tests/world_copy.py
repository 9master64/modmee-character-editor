"""Native-free regression for the editor mirror of the unplayed protagonist.

Use the actual dispatch up to companion handoff and the actual fallback through
apply. The game supplies synthetic candidates, slots, insert results, loaded
collections and equipped reads. No rendering or save I/O is simulated.
"""
from pathlib import Path
import subprocess
import tempfile

src = Path(__file__).resolve().parents[1] / "source/src"
plugin = (src / "plugin.cpp").read_text()
creator = (src / "creator.inc").read_text()
gate = (src / "dressgate.inc").read_text()
ui = (src / "wear_ui.inc").read_text()


def section(text, begin, end):
    start = text.index(begin)
    return text[start:text.index(end, start)]


fixture = (src.parents[1] / "tests/story_visibility.cpp").read_text()
world = creator[creator.index("void wself_tick()"):]
code = fixture[:fixture.index("namespace vise {")] + r'''
#include <cmath>
#include <cstdarg>
#include <unordered_map>
#include <unordered_set>
#include "people_tags.inc"
namespace vise { struct NativeHandle { uint64_t lo=0,hi=0; bool valid() const {return lo!=0;} }; }
using H=vise::NativeHandle;
using namespace story_body;
double g_now;
uint32_t g_load_over_gen=1, g_ol_file_generation=0;
struct { bool enabled=true, body_meshes=true, stand=false; uint64_t src_model=123; std::set<uint32_t> remove; } g_cfg;
struct { uint32_t who=0; } g_ol;
struct { bool on=false, open=false; uintptr_t ptr=0; } g_cc,g_pe,g_subj;
enum class Stage { Ready };
auto g_stage=Stage::Ready;
uint64_t g_src_active=123;
List g_src_items, worn, built;
std::set<uint32_t> g_nostick,g_stuck,rejected;
std::vector<int> g_wd_kind_slots{1};
uint32_t g_who_played=PERSCHAR_JASON;
bool fresh=true,ready=true,g_gt_on=true,g_load_screen=false,g_bs_on=false;
bool who_fresh(){return fresh;}
bool story_saving(){return false;}
bool src_default(){return false;}
bool src_clothes(){return false;}
bool full_pending(uint32_t){return false;}
bool is_old(uint32_t){return false;}
bool ol_clothing(uint32_t h){return is_wearable(h);}
int wd_kind_of(uint32_t){return -1;}
bool wd_main_set_piece(uint32_t,uint32_t){return false;}
bool wd_main_set_kind(uint32_t,uint32_t){return false;}
bool story_ok(uint32_t,const List&){return false;}
bool ol_on(){return false;}
std::string ol_file(uint32_t){return {};}
FILE* _wfopen(const char*,const wchar_t*){return nullptr;}
void complete_look_legs(uint64_t,List&){}
bool coll_insert(uint32_t,uint32_t h,uint32_t v){
    if(rejected.count(h)) return false;
    built.push_back({h,v}); return true;
}
uint32_t other=PERSCHAR_LUCIA;
uint32_t gt_who_of(uintptr_t){return other;}
bool gt_ped_live(uintptr_t){return true;}
uintptr_t real_player_ptr(){return 1;}
std::vector<std::pair<std::string,std::string>> g_people={{"synthetic_unknown",""}};
std::vector<uint64_t> cc_people_hashes(){return {123};}
''' + section(plugin, '#include "people_adult.inc"', 'bool complete_look_legs(') + section(
    creator, 'const PTag* cc_tag(', 'std::string cc_person_tags('
) + section(ui, 'int wd_sex_of_model(', '// The body main character') + section(
    plugin, 'int insert_items(', '// The built-in person'
) + section(plugin, 'bool converged(', '// Frame size.') + section(
    plugin, 'struct WorldDress {', 'struct CopyState {'
) + section(creator, 'struct WorldSelf {', 'bool companion_tick(') + section(
    gate, 'bool gt_preview_piece(const Item& i)\n{', 'bool gt_copy_activity('
) + section(gate, 'std::vector<Item> companion_clothes(', '// Keep the selected face/body.') + r'''
CompanionChoice g_companion;
std::map<int,int> g_companion_actors;
''' + section(gate, 'bool companion_tick(', '    const int resident = hold_outfit(') + r'''
    return true; // the dedicated companion path owns this actor
}
struct CtlHold{};
struct WorldHeight{};
void hl_drop(uintptr_t){}
void wself_height(WorldHeight&,uint32_t,uintptr_t,H,float){}
bool safe_read(uintptr_t,void*,size_t){return false;}
int requests,applies,live;
std::vector<std::string> logs;
void logf(const char *fmt,...){
    char buf[512]; va_list args; va_start(args,fmt);
    vsnprintf(buf,sizeof buf,fmt,args); va_end(args); logs.emplace_back(buf);
}
struct {uint64_t seq=0;uint64_t last(uintptr_t){return seq;}} g_other_dresses;
bool coll_valid(uint32_t c){return c==7;}
uint32_t coll_new(){assert(!live);++live;built.clear();return 7;}
void coll_release(uint32_t c){assert(coll_valid(c)&&live==1);--live;}
List coll_items(uint32_t c){assert(coll_valid(c)&&live);return built;}
bool internal_request(uint32_t){++requests;return true;}
std::pair<uint64_t,uint64_t> coll_request_id(uint32_t){return {2,3};}
bool request_loaded(std::pair<uint64_t,uint64_t>){return ready;}
List capture(H){return worn;}
int cc_q(uint64_t,H){return 1;}
int story_alpha(H){return 255;}
bool apply_request(H h,std::pair<uint64_t,uint64_t>){assert(live && h.lo==2);worn=built;++applies;return true;}
std::unordered_map<uintptr_t,double> g_editor_peds;
std::set<uintptr_t> g_wself_peds;
uintptr_t doll=0,mine=1,g_doll_leaving=0,g_tw_ptr=0;
float stand=0;
H me{1,1},dany{};
std::vector<uint64_t> models{42};
H actor{2,1};
std::vector<std::pair<uintptr_t,H>> peds_of_model(uint64_t,H){return {{2,actor}};}
bool cut,editing;
WorldSelf& w=g_wself[0];
void tick(){
    g_now+=.25;
''' + section(world, '    struct Seen {', '    if (seen.size() > 64)') + section(
    world, '    const bool stock =', '            if (sn.dress.native) continue;'
) + r'''
        }
}
List stock_body(uint32_t who){
    List a;
    if(who==PERSCHAR_LUCIA) for(auto x:lucia)a.push_back({x.h,x.variant});
    else for(auto x:jason)a.push_back({x.h,x.variant});
    return a;
}
List lost(List row){
    std::erase_if(row,[](Item i){return essential(place(i.h));});
    return row;
}
int main(){
    int failures=0,total=0;
    const Item mission{0x41bc0fed,17};
    const List look={{0x00363B81,base},{0x011D3ED8,base},{0x0182B7AA,base}};
    auto start=[&](uint32_t who=PERSCHAR_LUCIA){
        assert(!live); ++g_load_over_gen;
        other=who;g_who_played=who==PERSCHAR_LUCIA?PERSCHAR_JASON:PERSCHAR_LUCIA;
        requests=applies=0;g_other_dresses.seq=0;g_src_items=look;
        g_cfg.enabled=true;cut=editing=false;ready=fresh=true;
        g_editor_peds.clear();rejected.clear();logs.clear();
        w.items=look;w.ctl={{1,1}};w.gen=1;worn=stock_body(who);
        g_people[0].first="synthetic_unknown";
    };
    auto check=[&](const char* name,const List& want,int writes=0,bool evidence=true){
        const bool ok=worn==want && applies==writes && !live && evidence;
        ++total; failures+=!ok;
        printf("%s %s (requests=%d applies=%d worn=%zu)\n",ok?"PASS":"FAIL",name,requests,applies,worn.size());
    };
    const auto ownL=stock_body(PERSCHAR_LUCIA);
    const auto partial=[&]{auto a=lost(ownL);a.push_back({0x07d27af3,base});return a;}();
    start();tick();tick();tick();check("complete selected mirror",look,1);
    start();tick();tick();worn=partial;
    for(int i=0;i<24;++i)tick();
    auto reported=std::count_if(logs.begin(),logs.end(),[](const auto& l){
        return l.find("readback visible=1 alpha=255")!=std::string::npos &&
               l.find("head=00000000 upper=00000000 lower=07d27af3")!=std::string::npos;
    });
    check("one delayed sample, no forced retry",partial,1,reported==1);
    start();worn=look;tick();tick();check("intact selected copy left alone",look);
    start();rejected={look[0].h};tick();tick();check("source refusal",ownL,0,requests==0);
    for(auto who:{PERSCHAR_LUCIA,PERSCHAR_JASON}){
        start(who);
        w.items=stock_body(who); worn=look;
        auto body=inspect(w.items);rejected={body.h.h,body.u.h};
        tick();tick();check(who==PERSCHAR_LUCIA?"Lucia non-source head/upper refused":"Jason non-source head/upper refused",look,0,requests==0);
    }
    start();w.items.push_back(mission);rejected={mission.h};tick();tick();check("non-source garment refused",ownL,0,requests==0);
    start();w.items.push_back(mission);tick();built.pop_back();tick();check("garment lost during load",ownL);
    start();w.items.push_back(mission);tick();built.back().v++;tick();check("garment variant changed during load",ownL);
    start();tick();built.erase(built.begin(),built.begin()+2);tick();check("selected head and upper lost during load",ownL);
    start();tick();built.front().v++;tick();check("changed variant",ownL);
    start();tick();built[0]=built[1];tick();check("same count, duplicate torso",ownL);
    start();w.items.insert(w.items.begin(),{0x0040dc7e,base});tick();
    std::reverse(built.begin(),built.end());tick();check("reorder changes effective head",ownL);
    start();tick();built.clear();tick();check("unreadable collection",ownL);
    start();tick();std::reverse(built.begin(),built.end());tick();check("reordered complete collection",List(look.rbegin(),look.rend()),1);
    start();tick();g_cfg.enabled=false;tick();check("selection withdrawn",ownL);
    start();tick();fresh=false;tick();check("player switch",ownL);
    start();tick();worn.push_back(mission);auto intact=worn;tick();check("changed baseline",intact);
    start();tick();cut=true;worn=intact;tick();cut=false;tick();tick();check("cut cancels pending, keeps intact clothing",intact);
    start();tick();++g_load_over_gen;++g_other_dresses.seq;worn=intact;tick();tick();tick();check("checkpoint cancels pending",intact);
    start();tick();++actor.hi;++g_other_dresses.seq;worn=intact;tick();tick();tick();check("reused actor address",intact);
    start();cut=true;worn=partial;tick();cut=false;tick();tick();check("partial game body does not authorize a redress",partial);
    start();worn=lost(ownL);worn.push_back(mission);auto scripted=worn;++g_other_dresses.seq;
    tick();tick();tick();check("repair cannot drop a mission garment",scripted);
    start();worn=scripted;w.items.push_back({mission.h,18});++g_other_dresses.seq;
    tick();tick();tick();check("repair cannot change a mission variant",scripted);
    start();worn=scripted;w.items.push_back(mission);++g_other_dresses.seq;
    tick();tick();tick();check("existing compatible full-strip repair",w.items,1);
    start();g_editor_peds[2]=0;tick();tick();check("editor isolation",ownL);
    start();g_people[0].first="a_f_y_example";tick();tick();check("dedicated companion bypasses mirror",ownL);
    start();ready=false;tick();g_now+=16;tick();check("timeout releases pending",ownL);
    printf("%d/%d mirror cases passed\n",total-failures,total);
    return failures!=0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "world"
    subprocess.run(["clang++", "-std=c++20", "-O1", "-fsanitize=address,undefined",
                    "-I", str(src), "-x", "c++", "-", "-o", str(exe)],
                   cwd=tmp, input=code, text=True, check=True)
    subprocess.run([exe], cwd=tmp, check=True)
