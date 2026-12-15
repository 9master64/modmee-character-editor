"""Compile the shipping parser and picker with file I/O adapted for Linux."""
from pathlib import Path
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
src = root / "source/src"
plugin = (src / "plugin.cpp").read_text()
editor = (src / "creator.inc").read_text()
data = (root / "plugins/modmee_people.txt").read_text()
names = [line.split("=")[0].strip() for line in data.splitlines() if line and not line.startswith("#")]
assert len(names) == len(set(names)) and len(names) > 2000
blocked = set(re.findall(r'// (\w+)', (src / "people_adult.inc").read_text().split("uint64_t CHILD_MODELS")[1]))
assert not blocked.intersection(names)
for line in data.split("# Extended model list.")[1].splitlines()[1:]:
    assert re.fullmatch(r'[a-z0-9_]+ = .+', line)
    assert not re.search(r'kid|baby|child|boy|girl|teen|infant|toddler|junior|_jr|school|student|cousin|mannequin', line.split("=")[0])

def part(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i)]

code = r'''
#include <algorithm>
#include <chrono>
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>
#include <functional>
std::vector<std::pair<std::string,std::string>> g_people;
struct { unsigned f_who=0; int f_age=0,f_skin=0,f_sex=0; std::string search; } g_cc;
bool g_npc_browse=false;
constexpr unsigned PERSCHAR_LUCIA=1;
unsigned g_who_played=0x072B3FF4u;
namespace vise::game {
uint64_t model_hash64(const char* s){return std::hash<std::string>{}(s);}
}
uint64_t refused=0;
bool not_offered(uint64_t h){return h==refused;}
#define _wfopen(path, mode) fopen("modmee_people.txt","rb")
''' + part(plugin, "std::string trim(", "uint64_t parse_hex(") + part(
    plugin, "void people_load()\n{", "void become_menu_shutdown();"
) + part(editor, "std::string cc_lower(", "std::string cc_upper(") + part(
    editor, '#include "people_tags.inc"', '// the person whose look is worn now:'
) + r'''
int main(){
    g_cc.search="M7 Mara";
    auto male=cc_face_people();
    assert(male.size()==4 && g_people.size()==EXPECTED);
    for (const char* n:{"g_m_m_m7mara_00","g_m_m_m7mara_01","g_m_m_m7mara_grd_00","g_m_m_m7mara_ldr_00"})
        assert(std::count_if(male.begin(),male.end(),[&](int k){return g_people[k].first==n;})==1);
    g_who_played=PERSCHAR_LUCIA;
    auto female=cc_face_people();
    assert(female.size()==1 && g_people[female[0]].first=="g_f_m_m7mara_00");
    g_cc.f_sex=0;
    assert(cc_face_people().size()==5);
    g_cc.search="M7MARA_GRD";
    assert(cc_face_people().size()==1);
    refused=vise::game::model_hash64("g_m_m_m7mara_grd_00");
    assert(cc_face_people().empty());
    g_cc.search.clear();
    assert(cc_face_people().size()==EXPECTED-1);
    assert(cc_sex("ie_gange_m_00",nullptr)==2 && cc_sex("s_f_x_aa_airlineattendant_00",nullptr)==1);
    printf("PASS %zu models loaded, four men, one woman, model search and refusal filtering\n",g_people.size());
}
'''
with tempfile.TemporaryDirectory() as td:
    path = Path(td) / "people.cpp"
    path.write_text(code)
    exe = Path(td) / "people"
    subprocess.run(["clang++","-std=c++20","-O1","-fsanitize=address,undefined",
                    f"-DEXPECTED={len(names)}","-I",src,path,"-o",exe],check=True)
    subprocess.run([exe],cwd=root/"plugins",check=True)
