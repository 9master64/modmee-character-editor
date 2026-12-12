"""Exercise the editor's NPC commit path with simulated Windows I/O failures."""
from pathlib import Path
import subprocess
import tempfile

src = Path(__file__).resolve().parents[1] / 'source/src'
creator = (src / 'creator.inc').read_text()


def extract(first, end):
    start = creator.index(first)
    return creator[start:creator.index(end, start)]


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
struct {bool open=true;} g_cc;
struct {bool on=false;} g_subj;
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
''' + extract('bool pe_persist(', 'void pe_reset()') + r'''
std::string contents() {
    std::ifstream file("npc.txt");
    return {std::istreambuf_iterator<char>(file),{}};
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
}
'''

with tempfile.TemporaryDirectory() as tmp:
    test = Path(tmp) / 'npc.cpp'
    test.write_text(code)
    exe = Path(tmp) / 'npc'
    subprocess.run(['clang++', '-std=c++20', '-O1', '-fsanitize=address,undefined',
                    test, '-o', exe], check=True)
    subprocess.run([exe], check=True, cwd=tmp)
