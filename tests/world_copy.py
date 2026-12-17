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
#include "core/snapshot.hpp"
using SavedSnapshot=modmee::Snapshot<Item>;
using SnapshotKind=SavedSnapshot::Kind;
namespace vise {
struct NativeHandle { uint64_t lo=0,hi=0; bool valid() const {return lo!=0;} };
struct NativeCall {bool return_bool();};
}
using H=vise::NativeHandle;
using namespace story_body;
double g_now;
uint32_t g_load_over_gen=1, g_ol_file_generation=0;
struct { bool custom_looks=true, enabled=true, body_meshes=true, stand=false; uint64_t src_model=123; std::set<uint32_t> remove; } g_cfg;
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
bool saving;
bool story_saving(){return saving;}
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
bool wrong,alive=true;
uintptr_t mine=1;
uint32_t gt_who_of(uintptr_t p){return p==mine ? g_who_played : wrong ? 0 : other;}
bool gt_ped_live(uintptr_t){return alive;}
uintptr_t real_player_ptr(){return mine;}
std::vector<std::pair<std::string,std::string>> g_people={{"synthetic_unknown",""}};
std::vector<uint64_t> cc_people_hashes(){return {123};}
''' + section(plugin, '#include "people_adult.inc"', 'bool complete_look_legs(') + section(
    creator, 'const PTag* cc_tag(', 'std::string cc_person_tags('
) + section(ui, 'int wd_sex_of_model(', '// The body main character') + section(
    plugin, 'int insert_items(', '// The built-in person'
) + section(plugin, 'bool converged(', '// Frame size.') + section(
    plugin, 'struct WorldDress {', 'using PendingOutfit='
) + section(creator, 'struct WorldSelf {', 'bool companion_tick(') + section(
    gate, 'bool gt_preview_piece(const Item& i)\n{', 'bool gt_copy_activity('
) + section(gate, 'std::vector<Item> companion_clothes(', '// Keep the selected face/body.') + r'''
CompanionChoice g_companion;
uint32_t g_companion_revision=0,g_character_revision[2]{};
uint64_t g_companion_serial=0;
struct Mirror { uint64_t serial=1; int document=0; std::vector<float> values; } mirror;
const Mirror& cc_mirror(uint32_t who){assert(who==PERSCHAR_LUCIA || who==PERSCHAR_JASON);return mirror;}
struct {int body=0;struct {std::vector<int> kinds;}picks; void read(int document){assert(!document);}} g_companion_style;
std::map<int,int> g_companion_actors;
''' + section(gate, 'bool companion_tick(', '    const int resident = choice.native') + r'''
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
bool accept=true;
bool internal_request(uint32_t){++requests;return accept;}
bool invalidId;
std::pair<uint64_t,uint64_t> coll_request_id(uint32_t){return {invalidId?0u:2u,0};}
bool request_loaded(std::pair<uint64_t,uint64_t>){return ready;}
List capture(H){return worn;}
int alpha=255;
int cc_q(uint64_t q,H){return q==0x805BFB3500369134ULL;}
int story_alpha(H){return alpha;}
bool apply_request(H h,std::pair<uint64_t,uint64_t>){assert(live && h.lo==2);worn=built;++applies;return true;}
#include "stream_backend_1021.inc"
std::unordered_map<uintptr_t,double> g_editor_peds;
std::set<uintptr_t> g_wself_peds;
uintptr_t doll=0,g_doll_leaving=0,g_tw_ptr=0;
float stand=0;
H me{1,1},dany{};
const uint64_t story=0x6B13B6B43F959856ull;
std::vector<uint64_t> models{story};
H actor{2,1};
bool ambiguous,missing,lateTwin;
std::vector<std::pair<uintptr_t,H>> peds_of_model(uint64_t,H){
    if(missing)return {};
    if(ambiguous || lateTwin)return {{2,actor},{3,{3,1}}};
    return {{2,actor}};
}
struct {
    auto find(uint64_t m,H skip) const {
        auto result=peds_of_model(m,skip);
        if(lateTwin)result.resize(1); // duplicate not yet in the last completed scan
        return result;
    }
} g_lead_scan;
bool cut,editing;
bool g_gt_test,g_game_cut,g_hl_transition,g_story_editor_hide,unsafe,npc,fade,unreadable;
uint32_t g_story_manual,g_cc_who=PERSCHAR_JASON;
int g_gt_pend=-1;
List appearance;
bool vise::NativeCall::return_bool(){return cut;}
bool call(uint64_t,vise::NativeCall&){return !unreadable;}
bool pg_listed(uintptr_t){return npc;}
bool bs_is_body(H){return false;}
bool bs_same(H a,H b){return a.lo==b.lo && a.hi==b.hi;}
bool exists(H h){return h.valid();}
H entity_guid(uintptr_t){return actor;}
H real_player_ped(){return me;}
uint64_t sk_model_of(uintptr_t){return story;}
bool wd_at_work(){return false;}
const char* gt_why_not(uint32_t,bool){return g_load_screen||saving||g_cc.open||g_subj.on?"blocked":"";}
const char* bs_unsafe(H,bool){return unsafe||fade||cut?"busy":"";}
List story_appearance(H){return appearance;}
struct Copy {uintptr_t ptr; H h;};
std::vector<Copy> g_cc_orphans,g_cc_made;
''' + section(creator,'extern bool g_gt_on, g_gt_test, g_game_cut, g_story_editor_hide;', 'void wself_tick()') + section(
    creator,'bool wself_standin(uintptr_t p, vise::NativeHandle h)\n{','double g_cc_made_sweep_at'
) + r'''
WorldSelf& w=g_wself[0];
void tick(){
    g_now+=.25;
''' + section(world, '    struct Seen {', '    if (seen.size() > 64)') + section(
    world, '    const bool stock =', '            if (sn.dress.native) continue;'
) + r'''
        }
''' + section(world,'    // A missing or excluded actor','// (game4 12-11)') + r'''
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
        appearance.clear();g_src_active=g_cfg.src_model=123;
        lateTwin=missing=invalidId=false;g_cc_made.clear();g_cc_orphans.clear();
        saving=unsafe=fade=wrong=npc=ambiguous=unreadable=g_load_screen=g_cc.open=g_pe.on=false;
        mine=1;alpha=255;accept=alive=true;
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
    const int previous=failures;
    total=failures=0;

    // W3: exact source and equipped input from the transition replay. The
    // old replay had no appearance read. Supply it independently below.
    const List selected={{0x00363B81,base},{0x011D3ED8,base},{0x0182B7AA,base},
        {0x9a20772d,base},{0x343c3d48,base},{0x9d40f390,base},{0x18cd978d,base},
        {0xdc09f658,base},{0xc3705dc9,base}};
    auto remnant=ownL;
    std::erase_if(remnant,[](Item i){return essential(place(i.h)) && place(i.h)!=lower;});
    assert(remnant.size()==22 && !stripped(other,remnant));
    auto missionRow=remnant;
    missionRow.push_back(mission);
    auto complete=[](List row){
        row.insert(row.end(),{{0x9b098d4e,base},{0x144e6ee3,base},{0x492eee75,base}});
        return row;
    };
    auto ticks=[](int n){while(n--)tick();};
    auto scene=[&](List row){
        start();
        worn=w.items=g_src_items=selected;
        assert(wself_selected(other,w.items));
        ticks(4);
        cut=true;tick();
        ++g_other_dresses.seq;worn=row;appearance=remnant;
        ticks(79);
        assert(!requests && !applies && !live);
        cut=false;
    };
    scene(remnant);
    ticks(6);assert(!requests && !applies);
    tick();assert(requests==1 && live && !applies);
    ticks(70);
    check("W3 native anchors only",complete(remnant),1,requests==1 && w.items==selected &&
        g_cfg.enabled && g_src_items==selected && own(other,inspect(worn)));
    scene(missionRow);ticks(20);
    check("preserve exact mission variant and order",complete(missionRow),1);
    cut=true;tick();++g_other_dresses.seq;worn=lost(ownL);tick();cut=false;ticks(40);
    check("second strip still capped per load",lost(ownL),1,requests==1);
    scene(remnant);ticks(5);worn=ownL;ticks(40);
    check("streaming recovers",ownL,0,requests==0);
    scene(ownL);ticks(40);check("intact native",ownL,0,requests==0);
    scene(remnant);appearance=ownL;ticks(40);
    check("appearance supplies missing anchors",remnant,0,requests==0);
    scene(remnant);appearance.clear();ticks(40);
    check("appearance unreadable",remnant,0,requests==0);
    scene(remnant);g_src_items.clear();ticks(40);
    check("no trustworthy source",remnant,0,requests==0);
    scene(remnant);worn.push_back({0xdeadbeef,base});auto unknown=worn;ticks(40);
    check("unclassified private item",unknown,0,requests==0);
    scene(remnant);worn.insert(worn.begin(),{0x25789079,base});auto mixed=worn;ticks(40);
    check("hidden foreign legs",mixed,0,requests==0);
    scene(remnant);rejected={0x492eee75};ticks(10);rejected.clear();ticks(60);
    check("stock upper refused, no retry",remnant,0,requests==0);
    scene(remnant);accept=false;ticks(10);accept=true;ticks(60);
    check("internal request rejected",remnant,0,requests==1);
    scene(remnant);ready=false;ticks(80);ready=true;tick();
    check("never loaded",remnant,0,requests==1);
    scene(remnant);invalidId=true;ticks(50);
    check("no request id",remnant,0,requests==1);
    start();worn=w.items=g_src_items=selected;tick();cut=true;worn=appearance=remnant;
    ticks(12);cut=false;ticks(40);
    check("no witnessed game dress",remnant,0,requests==0);
    start();g_cfg.enabled=false;worn=w.items=ownL;tick();cut=true;tick();
    worn=appearance=remnant;++g_other_dresses.seq;ticks(10);cut=false;ticks(25);
    check("verified stock mirror",complete(remnant),1,requests==1 && !g_cfg.enabled);
    auto cancel=[&](const char* name,auto interrupt){
        scene(missionRow);ticks(7);
        assert(live && requests==1 && !applies);
        interrupt();
        const auto expected=worn;
        ticks(15);
        check(name,expected,0,requests==1);
    };
    cancel("new cut",[]{cut=true;});
    cancel("game event",[]{++g_other_dresses.seq;});
    cancel("actor reused",[]{++actor.hi;});
    cancel("actor disappeared",[]{missing=true;});
    cancel("editor orphan",[]{g_cc_orphans.push_back({0,actor});});
    cancel("former stand-in",[]{g_cc_made.push_back({2,{}});});
    cancel("load changed",[]{++g_load_over_gen;});
    cancel("player changed",[]{mine=4;});
    cancel("NPC ownership",[]{npc=true;});
    cancel("invalid actor",[]{alive=false;});
    cancel("wrong model",[]{wrong=true;});
    cancel("actor ambiguous",[]{ambiguous=true;});
    cancel("duplicate appeared after discovery",[]{lateTwin=true;});
    cancel("switch",[]{unsafe=true;});
    cancel("cut status unknown",[]{unreadable=true;});
    cancel("fade",[]{fade=true;});
    cancel("loading screen",[]{g_load_screen=true;});
    cancel("save",[]{saving=true;});
    cancel("editor",[]{g_cc.open=true;});
    cancel("hidden",[]{alpha=0;});
    cancel("withdrawn choice",[]{g_cfg.enabled=false;});
    cancel("different source model",[]{g_src_active=g_cfg.src_model=124;});
    cancel("same model, revised source",[]{g_src_items.pop_back();});
    cancel("new equipped variant",[]{++worn.back().v;});
    cancel("new appearance",[&]{appearance=ownL;});
    cancel("prepared head missing",[]{built.erase(built.end()-2);});
    cancel("prepared variant changed",[]{++built.at(22).v;});
    cancel("prepared order changed",[]{std::swap(built[0],built[1]);});
    printf("%d/%d post-cut cases passed\n",total-failures,total);
    failures+=previous;

    // W1: no face, head, torso or legs. A saved look with different clothes
    // cannot replace this mission outfit. Check writes even if a later game
    // update would hide one. A cancelled request must release its collection.
    const int prior=failures;
    total=failures=0;
    const auto bare=lost(ownL);
    auto outfit=bare;
    outfit.insert(outfit.begin()+4,mission);
    outfit.push_back({0x7998a2d4,23});
    assert(bare.size()==21 && stripped(other,outfit) && !gt_same_clothes(outfit,selected));
    auto beginMission=[&](List app){
        scene(outfit);
        appearance=app;
        ready=false;
    };
    auto unchanged=[&](const char* name){
        ready=true;
        ticks(76);
        check(name,outfit,0,requests<=1 && w.items==selected && g_src_items==selected);
    };
    beginMission({});unchanged("missing appearance");
    beginMission(ownL);unchanged("appearance already complete");
    beginMission(bare);appearance.pop_back();unchanged("incomplete corroboration");
    beginMission(bare);++appearance.front().v;unchanged("contradictory stock variant");
    beginMission(outfit);appearance.push_back(mission);unchanged("extra mission garment in appearance");

    // At 250 ms per tick the seventh sample ends the 1.5 s stability
    // window. Change one input on the next poll and restore it by load
    // completion. Equal endpoints alone cannot establish continuity.
    auto interruptMission=[&](const char* name,auto change,auto restore){
        beginMission(bare);
        ticks(7);
        change();tick();restore();
        unchanged(name);
    };
    interruptMission("complete appearance while loading",[&]{appearance=ownL;},[&]{appearance=bare;});
    interruptMission("lost appearance while loading",[]{appearance.clear();},[&]{appearance=bare;});
    interruptMission("mission variant changed while loading",[]{++worn.back().v;},[]{--worn.back().v;});
    interruptMission("another cut while loading",[]{cut=true;},[]{cut=false;});
    interruptMission("NPC took ownership while loading",[]{npc=true;},[]{npc=false;});
    printf("%d/%d mission outfit guards passed\n",total-failures,total);
    failures+=prior;

    const int earlier=failures;
    total=failures=0;
    auto filled=outfit;
    filled.insert(filled.end(),{{0x9b098d4e,base},{0x144e6ee3,base},{0x07d27af3,base},{0x492eee75,base}});
    for (const auto& app:{bare,outfit}) {
        beginMission(app);
        ticks(6);assert(!live && !requests && !applies);
        ticks(2);assert(live && requests==1 && !applies && built==filled);
        ready=true;tick();
        check(app==bare ? "native evidence only" : "native and mission evidence",filled,1,
            requests==1 && own(other,inspect(worn)) && g_cfg.enabled && w.items==selected && g_src_items==selected);
        cut=true;tick();++g_other_dresses.seq;worn=outfit;ticks(6);cut=false;ticks(32);
        check("no second completion on this handle",outfit,1,requests==1);
    }
    beginMission(outfit);appearance.back()=mission;
    unchanged("same length, duplicate of first mission layer");
    beginMission(outfit);ticks(7);
    ++appearance.back().v;tick();assert(!live);--appearance.back().v;
    unchanged("temporary appearance variant change");
    beginMission(bare);ticks(7);std::swap(built[4],built[5]);
    unchanged("loaded collection reordered a mission layer");
    beginMission(bare);ticks(7);++built.back().v;
    unchanged("loaded stock anatomy variant changed");
    printf("%d/%d mission completion cases passed\n",total-failures,total);
    failures+=earlier;

    // Feed the diagnostic a synthetic companion read. The equipped body
    // stays complete even when the incoming row is missing three parts.
    start();w.items=worn=ownL;ambiguous=true;tick();
    auto actorTag=[](const std::string& line){
        const auto at=line.find("actor=");
        assert(at!=std::string::npos && line.find("handle ")==std::string::npos);
        return line.substr(at,line.find(' ',at)-at);
    };
    assert(logs.size()==2 && actorTag(logs[0])!=actorTag(logs[1]));
    const auto first=actorTag(logs[0]);
    ambiguous=false;cut=true;
    auto send=[&](const List& row){
        logs.clear();
        g_world_incoming.record(++g_other_dresses.seq,other,g_load_over_gen,row.data(),uint32_t(row.size()));
        tick();
    };
    auto expect=[&](const char* parts){
        assert(logs.at(0).find(std::string("incoming_FHUL=")+parts+" ")!=std::string::npos);
        assert(!requests && !applies && !live && worn==ownL);
    };
    send(partial);expect("0001");
    assert(logs.size()==2 && actorTag(logs[0])==first && actorTag(logs[1])==first);
    assert(logs[1].find("role=mirror")!=std::string::npos && logs[1].find("cut=1")!=std::string::npos);
    ticks(80);assert(logs.size()==3 && logs.back().find("readback")!=std::string::npos);
    send(ownL);expect("1111");
    send(bare);expect("0000");
    send({{0xffffffff,1},{0x07d27af3,base}});expect("???1");
    logs.clear();++actor.hi;tick();expect("unknown");
    const auto second=actorTag(logs[0]);
    assert(second!=first);
    logs.clear();++g_load_over_gen;cut=false;tick();expect("unknown");
    assert(actorTag(logs[0])!=second && logs[0].find("cut=0 new=1")!=std::string::npos);
    send(ownL);expect("1111");
    logs.clear();++g_other_dresses.seq;tick();expect("unknown");
    puts("PASS handoff identity, incoming parts, sample limit and stale events");
    return failures!=0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "world"
    subprocess.run(["clang++", "-std=c++20", "-O1", "-fsanitize=address,undefined",
                    "-I", str(src), "-x", "c++", "-", "-o", str(exe)],
                   cwd=tmp, input=code, text=True, check=True)
    subprocess.run([exe], cwd=tmp, check=True)
