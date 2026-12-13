"""Replay the shipped control lists, F5 page order and panel grouping without a game."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
src = root / "source/src"
creator = (src / "creator.inc").read_text()
ui = (src / "shopui.inc").read_text()


def part(start, end, text=creator):
    a = text.index(start)
    return text[a:text.index(end, a)]


code = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
std::filesystem::path g_dir;
constexpr uint32_t PERSCHAR_LUCIA=1;
uint32_t g_cc_who=0;
struct { bool on; } g_pe;
bool g_npc_browse=false;
int FS_N=1, WD_NPAGES=5;
void logf(const char*,...){}
FILE* _wfopen(const char* path,const wchar_t*) { return fopen(path,"rb"); }
struct CcView { std::vector<std::string> tabs; };
''' + part('std::string trim(', 'uint64_t parse_hex(', (src/'plugin.cpp').read_text()) + part(
    'struct CcCtl {', 'bool g_cc_dirty'
) + part('bool cc_other()', '// the size the slider') + part(
    'std::string cc_lower(', '// the measured names'
) + part('struct CcName {', 'const std::pair<std::string, bool>& su_more_guess') + part(
    'void cc_names_apply()', '// ---- the panel:'
) + part('enum CcPage {', 'constexpr int A_WHO_CARD') + part(
    'constexpr int P_SETTINGS =', 'bool cc_fs_scale('
) + part('inline bool su_is_sub(', '// subs:', ui) + part(
    'std::string su_upper(', '// ---- Direct2D', ui
) + r'''
int check(bool npc) {
    g_pe.on=npc;
    CcView v;
    for (int pg:cc_pages()) {
        std::string name;
        if (pg<0) name=pg==P_BODY?"3  Body":pg==P_OUTFITS?"9  Outfits":"Other";
        else {
''' + part('            const std::string& g = g_cc_groups[pg];\n            name =', '            for (const auto& c') + r'''
        }
        v.tabs.push_back(name);
    }
    int named=0, attached=0;
    for (int i=0;i<int(v.tabs.size());++i) {
        int pg=cc_page_of(i);
        assert(cc_tab_of(pg)==i);
        if (pg<0) continue;
        if (g_cc_groups[pg]==CC_UNNAMED) {
            assert(su_group_of(v,i)==i && su_tab_name(v.tabs[i],true)=="MORE");
            continue;
        }
        ++named;
        if (su_group_of(v,i)==cc_tab_of(P_BODY)) ++attached;
    }
    printf("%08x %s: %zu controls, %d/%d named groups under Body, first parent %s\n",
           g_cc_who,npc?"NPC":"player",g_cc_ctls.size(),attached,named,
           named?su_tab_name(v.tabs[su_group_of(v,cc_tab_of(0))],true).c_str():"none");
    if (!named) {
        assert(!su_group_has_subs(v,cc_tab_of(P_BODY)));
        return 0;
    }
    if (attached!=named) return 1;
    assert(su_group_has_subs(v,cc_tab_of(P_BODY)));
    assert(!su_group_has_subs(v,cc_tab_of(P_OUTFITS)));
    assert(su_tab_name(v.tabs[cc_tab_of(P_BODY)+1],true)=="CHEST");
    return 0;
}
int main(int argc,char** argv) {
    g_dir=argv[1];
    int failures=0;
    for (auto who:{PERSCHAR_LUCIA,0x072b3ff4u}) {
        g_cc_who=who;
        cc_ctl_load();
        assert(g_cc_groups.size()>2 && g_cc_groups.front()=="Chest");
        failures+=check(false);
        failures+=check(true);
    }
    g_dir=argv[2]; // missing lists still allow the basic page
    cc_ctl_load();
    assert(g_cc_groups.empty());
    check(false);
    g_npc_browse=true;
    assert((cc_pages()==std::vector<int>{P_WHO,P_PEOPLE}));
    return failures;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "tabs"
    subprocess.run(["c++", "-std=c++17", "-x", "c++", "-", "-o", exe],
                   input=code, text=True, check=True)
    subprocess.run([exe, root/"plugins", tmp], check=True)
