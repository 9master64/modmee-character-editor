"""Exercise the native wardrobe picker with the real catalogue, without a game."""
import subprocess
import tempfile
from pathlib import Path

src = Path(__file__).resolve().parents[1] / "source/src"

def part(file, start, end="\n}"):
    body = (src / file).read_text()
    a = body.index(start)
    b = body.index(end, a)
    return body[a:b + (2 if end == "\n}" else 0)] + "\n"

code = r'''
#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
#include "wardrobe.inc"
using namespace std;
struct Item { uint32_t h, v; bool operator==(const Item&) const = default; };
struct Row { string text; int act,arg; bool on; int kind; };
struct CcView { string keys; vector<Row> rows; };
void cc_row(CcView& v,int kind, const string& s,int a=0,int i=0,const string& = {},bool on=false) {
    v.rows.push_back({s,a,i,on,kind});
}
enum { A_WD_PIECE=1, A_WD_DEFAULT };
constexpr uint32_t PERSCHAR_LUCIA=1, PERSCHAR_JASON=2;
uint32_t g_cc_who=PERSCHAR_LUCIA;
struct {bool on=false;} g_pe;
struct { int page=3,top=0; string search; } g_cc;
bool cc_is_wd(int p) {return p>=0 && p<5;}
int cc_wd_index(int p) {return p;}
string cr_default_word(){ return "default"; }
bool g_wear_cross=false;
bool g_wd_slots_done=true;
int g_wd_sel[5]={};
vector<Item> g_wd_seen;
unordered_map<uint32_t,uint32_t> g_wd_slot;
'''
code += part("wear.inc", "constexpr int WD_N =", "double wd_ms()")
code += part("wear.inc", "uint32_t wd_slot(uint32_t h)")
code += part("wear.inc", "std::vector<uint32_t> wd_places(uint32_t h)")
code += part("wear.inc", "bool wd_usable(const wd::Piece& p)", "// What a body wears with the set")
code += part("wear.inc", "void wd_write(FILE*", "WearSet g_wear;")
code += part("wear_ui.inc", "std::string wd_lower(std::string s)")
code += part("wear_ui.inc", "const std::vector<uint16_t>& wd_kind_list(int k)")
code += part("wear_ui.inc", "const std::string& wd_label_lower(size_t i)")
code += part("wear_ui.inc", "struct WdSearch {", "// ---- People's own pieces")
code += part("creator.inc", "std::string cc_upper(std::string s)")
code += part("creator.inc", "std::string cc_flags(int n, int on)\n{")
code += r'''
#include "clothcolour.inc"
int main() {
    set<tuple<int,int,int>> designs;
    int presets=0, switched=0;
    g_wd_kits.resize(size(wd::PIECES));
    for (auto& kit:g_wd_kits) kit.items.push_back(1);
    g_wd_read=g_wd_kits.size();
    for (const auto& p:wd::PIECES) {
        int k=p.cat;
        if (!clothcolour_available(k) || !p.name) continue;
        WearSet w;
        w.kinds[k]={{p.h, WD_BASE}};
        auto before=w.kinds;
        g_wd_sel[3]=k;
        clothcolour_press(k,1);
        CcView v;
        assert(clothcolour_rows(v,k,0,w));
        int hits=0, other=-1;
        set<string> labels;
        for (auto& r:v.rows) if(r.act==A_WD_PIECE) {
            assert(r.kind==6);
            auto& alt=wd::PIECES[r.arg];
            assert(p.name==alt.name && p.cat==alt.cat && p.sex==alt.sex);
            assert(labels.insert(r.text).second);
            if(r.on) {assert(p.h==alt.h); ++hits;}
            else other=r.arg;
        }
        assert(hits==1 && w.kinds==before);
        if(other<0) continue;
        designs.emplace(k,p.name,p.sex);
        ++presets;
        if (!switched++) {
            auto& q=wd::PIECES[other];
            g_wd_seen=w.kinds[k];
            WearSet empty;
            assert(clothcolour_current(empty,k,0)==&p);
            g_wd_seen.push_back({q.h,WD_BASE});
            assert(!clothcolour_current(empty,k,0));
            assert(clothcolour_current(w,k,0)==&p);
            empty.kinds[k]={};
            assert(!clothcolour_current(empty,k,0));
            g_wd_slot[q.h]=9;
            CcView filtered;
            assert(clothcolour_rows(filtered,k,0,w));
            auto present=[](const CcView& page,int i) {
                for(auto& r:page.rows) if(r.act==A_WD_PIECE && r.arg==i) return true;
                return false;
            };
            // One accepted variant missing its slot. Previewing the known one
            // must not redirect the selection by rebuilding a different list.
            assert(present(filtered,other));
            WearSet preview;
            preview.kinds[k]={{q.h,WD_BASE}};
            CcView tried;
            assert(clothcolour_rows(tried,k,0,preview));
            assert(tried.rows.size()==filtered.rows.size());
            for(size_t i=0;i<tried.rows.size();++i)
                assert(tried.rows[i].arg==filtered.rows[i].arg);
            g_wd_slot[p.h]=10;
            filtered={};
            assert(clothcolour_rows(filtered,k,0,w));
            for (auto& r:filtered.rows) assert(r.act!=A_WD_PIECE || r.arg!=other);
            g_wd_slot.erase(q.h);
            g_wd_slot[1]=9;
            g_wd_kits[&p-wd::PIECES].items={p.h};
            filtered={};
            assert(clothcolour_rows(filtered,k,0,w) && !present(filtered,other));
            g_wd_kits[&p-wd::PIECES].items={1};
            g_wd_slots_done=false;
            filtered={};
            assert(clothcolour_rows(filtered,k,0,w) && !present(filtered,other));
            g_wd_slots_done=true;
            g_wd_slot.clear();
            g_wd_kits[other].items.clear();
            filtered={};
            assert(clothcolour_rows(filtered,k,0,w));
            for (auto& r:filtered.rows) assert(r.act!=A_WD_PIECE || r.arg!=other);
            g_wd_kits[other].items.push_back(1);
            char id[11];
            snprintf(id,sizeof id,"0X%08x",q.h);
            g_cc.search=id;
            filtered={};
            assert(clothcolour_rows(filtered,k,0,w) && present(filtered,other));
            for (auto& r:filtered.rows) assert(r.act!=A_WD_PIECE || r.arg==other);
            g_cc.search="never_a_colour";
            filtered={};
            assert(clothcolour_rows(filtered,k,0,w));
            for (auto& r:filtered.rows) assert(r.act!=A_WD_PIECE);
            g_cc.search.clear();
            g_pe.on=true;
            assert(!clothcolour_rows(filtered,k,0,w));
            clothcolour_press(k,1);
            assert(g_clothcolour.kind==-1);
            g_pe.on=false;
            clothcolour_press(k,1);
            g_cc_who=PERSCHAR_JASON;
            assert(!clothcolour_rows(filtered,k,0,w));
            clothcolour_press(k,1);
            g_wear_cross=true;
            assert(!clothcolour_rows(filtered,k,0,w));
            g_wear_cross=false;
            assert(w.kinds==before);
            w.kinds[k]={{q.h,WD_BASE}};
            FILE* f=tmpfile(); assert(f);
            wd_write(f,w); rewind(f);
            char line[200]; assert(fgets(line,sizeof line,f)); fclose(f);
            WearSet loaded;
            assert(wd_read_line(line,loaded));
            assert(loaded.kinds==w.kinds && clothcolour_current(loaded,k,0)==&q);
        }
    }
    assert(designs.size()>600 && presets>2900);
    printf("PASS %zu design/fit groups with %d native variations. Owner, NPC, fit, slot, search, refusal and save checks passed.\n",designs.size(),presets);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp) / "clothcolour"
    subprocess.run(["clang++", "-std=c++20", "-O1", "-fsanitize=address,undefined", "-I", src,
                    "-x", "c++", "-", "-o", binary], input=code, text=True, check=True)
    subprocess.run([binary], check=True)
