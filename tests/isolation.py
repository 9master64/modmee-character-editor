"""Exercise NPC confirmation, world skin targeting and Windows I/O failures offline."""
from pathlib import Path
import subprocess
import tempfile

src = Path(__file__).resolve().parents[1] / 'source/src'
creator = (src / 'creator.inc').read_text()


def extract(first, end, source=creator):
    start = source.index(first)
    return source[start:source.index(end, start)]


skin = (src / 'skin.inc').read_text()
skin_code = ''.join(extract(start, end, skin) for start, end in [
    ('int sk_pair(', 'constexpr size_t SK_BLOCK_BYTES'),
    ('struct SkWant {', 'uint64_t sk_model_of('),
    ('bool sk_story_model(', 'void sk_chars_tick()'),
    ('void sk_wants(', '// the wanted tones'),
    ('enum SkRes {', '\n'),
])


code = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
struct Item { uint32_t h; };
struct WearSet {
    std::map<int,std::vector<Item>> kinds;
    bool has(int k) const { return kinds.count(k); }
    bool empty() const { return kinds.empty(); }
};
struct CtlFight {};
struct IdOut {};
''' + extract('struct PeSession {', 'extern bool g_npc_browse') + extract('struct CcNpc {', '// The pieces that make the body') + extract('struct NpcEdit {', 'bool g_npc_loaded') + r'''
struct NpcRestore {
    uint64_t model, only;
    uint32_t kit;
    double until;
    std::vector<Item> own, old;
};
std::vector<NpcRestore> g_npc_restore;
int drops=0;
void npc_restore_drop(uint64_t){ ++drops; }
bool contains(const std::vector<Item>& v, uint32_t h){
    return std::any_of(v.begin(),v.end(),[&](Item i){return i.h==h;});
}
bool wd_item_in(const std::vector<Item>& v, uint32_t h){ return contains(v,h); }
void wd_write(FILE*, const WearSet&){}
void npc_look_split(NpcEdit&){}
bool npc_worn_foreign(){return false;}
bool model_child(uint64_t){return false;}
bool pe_offered(uint32_t){return true;}
float pe_base_val(uint32_t){return 0;}
struct {bool open=true; std::string search; int page,sel,top,f_sex;} g_cc;
struct {bool on=false; uint32_t real_who;} g_subj;
double g_now=11;
constexpr float CC_MIN_SIZE=.5f, CC_MAX_SIZE=2.f;
std::string g_cc_note;
void logf(const char*,...){}
constexpr int MOVEFILE_REPLACE_EXISTING=1, MOVEFILE_WRITE_THROUGH=8, ERROR_FILE_NOT_FOUND=2;
enum Fault { OK, OPEN, WRITE, CLOSE, REPLACE, REMOVE } fault=OK;
std::filesystem::path npc_file(uint64_t){return "npc.txt";}
FILE* _wfopen(const char* p,const wchar_t*){return fault==OPEN ? nullptr : fopen(p,"wb");}
int checked_close(FILE* f){return fclose(f) || fault==CLOSE;}
bool MoveFileExW(const char* a,const char* b,int flags){
    assert(flags==(MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH));
    return fault!=REPLACE && rename(a,b)==0;
}
int last_error;
bool DeleteFileW(const char* file) {
    if(fault==REMOVE) {last_error=5;return false;}
    if(remove(file)==0) return true;
    last_error=errno==ENOENT ? ERROR_FILE_NOT_FOUND : 1;
    return false;
}
int GetLastError(){return last_error;}
#define ferror(f) (fault==WRITE || std::ferror(f))
#define fclose(f) checked_close(f)
bool g_npc_loaded=true, g_su_reselect=false, g_npc_browse=false;
void npc_load_all(){assert(false);}
std::vector<std::pair<std::string,std::string>> g_people;
std::vector<uint64_t> cc_people_hashes(){return {};}
int cc_tag(std::string){return 0;}
int cc_sex(std::string,int){return 0;}
''' + extract('void pe_begin()', 'void pe_reset()') + r'''
// Model discovery and the game camera are simulated. Use the editor's actual
// selection, close, copy departure and queued Save handlers.
constexpr int P_PEOPLE=7, PERSCHAR_LUCIA=1, PERSCHAR_JASON=2;
uint32_t g_who_played=PERSCHAR_LUCIA;
struct CcDoll {
    enum {Off, On} st=On;
    uint32_t who=31, want_who=31;
    uint64_t model=31;
    uintptr_t ptr=10;
    int up=0;
    bool want=true;
} g_doll;
bool npc_pick_index(int i){
    if(i<0 || i>1) return false;
    g_npc=CcNpc{};
    g_npc.model=g_npc.who=31+i;
    return true;
}
bool npc_pick(){npc_pick_index(0); g_npc.ptr=20; return true;}
bool ol_busy(){return false;}
bool cc_who_go(uint32_t,std::string&){assert(false); return false;}
struct {uint32_t home,want; int state; double until;} g_ccwho;
struct {bool held;} g_ccam;
int g_ccam_show=0, g_ccam_doll_up=0;
bool g_ccam_doll_auto=true;
void su_prev_back(const char*){}
namespace editor_pose {void stop(){}}
void hl_drop(uintptr_t){}
void hold_adopt(uint64_t,uint16_t,uint32_t,IdOut){}
bool coll_valid(uint32_t){return false;}
void coll_release(uint32_t){}
''' + extract('constexpr bool CC_WHO_ON', '// Instead:') + extract('void cc_who_ask(', 'void cc_who_tick(') + r'''
void depart(){
    auto& d=g_doll;
    bool gone=false, relook=false;
''' + extract('        if (!d.want || !g_cc.open || gone', '            if (g_subj.on) {') + r'''
    }
}
struct {bool pending;} g_cc_release;
bool bs_editor_wait(){return false;}
void cc_unfreeze_mark_open(){} void cc_cmp(bool){} void ch_begin(){}
void cc_cam_close(){g_doll.want=false;}
int g_game_open_who,g_cc_who,g_game_open_clothes,g_game_open_fit,g_game_open_full,g_full_model,g_game_open_edit,g_full_edit;
WearSet g_wear;
decltype(g_wear.kinds) g_game_open_set;
int wardrobe_clothes(){return 0;}
bool wd_hair_fitted(){return false;}
void cc_menu_controls(){} void cc_ui_start(){} void cc_ctl_load(){}
std::vector<int> g_cc_ctls;
double g_cc_slots_at;
void cc_guard(bool){} void cc_pad_toggle(){} void cc_publish(){}
void cc_slot_new(){assert(false);}
''' + extract('void cc_toggle()', 'void cc_reset_all()') + r'''
void save(int session){
    struct {int type,a;} e{28,session};
''' + extract('if (e.type == 28) {', '} else if (e.type == 25)') + r'''
    }
}
// The copy (10) and a bystander (20) share a model. Record the tone each
// would receive, including a previously confirmed world edit if present.
constexpr uint64_t CC_DOLL_MODEL=1,CC_DOLL_JASON=2,g_lucia_model=3;
uintptr_t cc_doll_ptr(){return g_doll.ptr;}
template<class F> void sk_each_ped(F f){f(10,g_doll.model); f(20,31); f(30,32);}
std::map<uintptr_t,int> tones;
struct {unsigned load(){return 0;}} g_sk_crowd;
''' + skin_code + r'''
int sk_apply(uintptr_t p,uint64_t,int tone){tones[p]=tone;return SK_OK;}
''' + extract('struct SkTally {', '// ---- script thread', skin) + r'''
int bystander(uintptr_t p=20){
    tones.clear();
    sk_wants(g_sk_wants);
    sk_pass();
    return tones[p];
}
std::string contents() {
    std::ifstream file("npc.txt");
    return {std::istreambuf_iterator<char>(file),{}};
}
void switches(){
    int leaks=0, retained=0, fresh=0, replayed=0;
    // Lucia, Jason, nearest (same model), list (same/different), close/reopen.
    for(int choice : {1,2,4,100,101,0}) for(int prior : {0,4}){
        g_cc.open=true;
        g_doll=CcDoll{};
        g_npc_edits.clear();
        std::ofstream("npc.txt")<<"original";
        npc_pick_index(0);
        pe_begin();
        g_pe.base_ok=true;
        const int old=g_pe.session;
        if(prior){
            g_pe.skin=prior; g_pe.changed();
            save(old); save(old);
        }
        const auto before=contents();
        const auto gen=g_npc_gen;
        g_pe.skin=18; g_pe.changed();
        save(old);
        assert(g_pe.apply_until>g_now && bystander()==prior && tones.at(10)==18);
        cc_who_ask(102);  // refused selection leaves this preview usable
        assert(g_pe.session==old && g_pe.apply_until>g_now);
        if(choice) cc_who_ask(choice);
        else {
            cc_toggle();
            save(old);
            assert(!g_cc.open && bystander()==prior && contents()==before);
            cc_toggle();  // stress a reopen before the copy tick
        }
        // A second click in the same input batch precedes the next copy tick.
        save(old);
        const bool leak=bystander()!=prior || tones.count(30) || contents()!=before || g_npc_gen!=gen;
        if(leak) ++leaks;
        // Rebuilt rows can also carry the departing session's current value.
        const int row=g_pe.session;
        const bool replay=pe_apply_all(row) || pe_apply_all(row);
        if(replay) ++replayed;
        depart();
        if(g_pe.on) ++retained;
        if(!leak && !replay) assert(g_npc_gen==gen && contents()==before && bystander()==prior);
        printf("choice %d prior %d stale %d retained %d\n",choice,prior,leak,g_pe.on);
        npc_pick_index(choice==101 ? 1 : 0);
        g_doll.model=g_npc.model;
        g_doll.who=g_doll.want_who=g_npc.who;
        g_doll.want=true;
        pe_begin();
        if(!leak && !replay) assert(g_pe.skin==(choice==101 ? 0 : prior));
        g_pe.base_ok=true;
        g_pe.skin=22; g_pe.changed();
        const int current=g_pe.session;
        assert(current!=old);
        save(old);
        assert(g_pe.apply_until<g_now);
        save(current);
        save(old);
        assert(g_pe.dirty && g_pe.apply_until>g_now);
        save(current);
        if(!g_pe.dirty && bystander(choice==101 ? 30 : 20)==22 && contents().find("skin 22\n")!=std::string::npos) ++fresh;
        g_pe.skin=45; g_pe.changed();
        save(current);
        cc_toggle();
        depart();
        cc_toggle();
        save(current);
        assert(!g_pe.on && bystander(choice==101 ? 30 : 20)==22);
    }
    printf("stale world writes %d/12, retained sessions %d/12, row replays %d/12, fresh confirmations %d/12\n",leaks,retained,replayed,fresh);
    fflush(stdout);
    assert(!leaks && !retained && !replayed && fresh==12);
}
int main(){
    std::ofstream("npc.txt")<<"original";
    NpcEdit prior;
    prior.model=31; prior.skin=4; prior.look=91; prior.look_items={{1}};
    g_npc_edits.push_back(prior);
    g_npc.model=g_pe.model=31;
    g_npc.fresh={{2},{3},{4}};
    g_pe.session=8;
    g_pe.on=g_pe.base_ok=g_pe.saved=true;
    g_pe.skin=17;
    g_pe.changed();
    assert(!pe_apply_all(8));
    g_pe.skin=18;
    g_pe.changed();
    for(Fault f : {OPEN,WRITE,CLOSE,REPLACE,REMOVE}){
        fault=f;
        if(f==REMOVE){g_pe.skin=0;g_pe.changed();}
        assert(!pe_apply_all(8));
        assert(g_pe.apply_until>g_now);
        assert(!pe_apply_all(8));
        assert(g_pe.apply_until<g_now && g_pe.dirty && g_pe.saved);
        assert(g_npc_gen==0 && g_npc_edits.size()==1 && g_npc_edits[0].skin==4);
        assert(drops==0 && g_npc_restore.empty());
        assert(contents()=="original" && !std::filesystem::exists("npc.txt.tmp"));
    }
    fault=OK;
    g_pe.skin=18;
    g_pe.changed();
    assert(!pe_apply_all(8) && pe_apply_all(8));
    assert(contents().find("skin 18\n")!=std::string::npos);
    assert(!g_pe.dirty && g_pe.saved && g_npc_edits.size()==1 && g_npc_edits[0].skin==18);
    assert(drops==1 && g_npc_restore.size()==1 && g_npc_gen==1);
    g_pe.skin=0;
    g_pe.changed();
    assert(!pe_apply_all(8) && pe_apply_all(8));
    assert(!g_pe.saved && !g_pe.dirty && g_npc_edits.empty() && !std::filesystem::exists("npc.txt"));
    g_pe.changed();
    assert(!pe_apply_all(8) && pe_apply_all(8));
    puts("PASS changed preview requires fresh confirmation, five file failures preserve world and disk, update and reset succeed");
    switches();
}
'''

with tempfile.TemporaryDirectory() as tmp:
    test = Path(tmp) / 'npc.cpp'
    test.write_text(code)
    exe = Path(tmp) / 'npc'
    subprocess.run(['clang++', '-std=c++20', '-O1', '-fsanitize=address,undefined',
                    test, '-o', exe], check=True)
    subprocess.run([exe], check=True, cwd=tmp)
