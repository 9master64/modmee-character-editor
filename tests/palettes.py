"""Run portable hair and NPC isolation checks against the actual editor functions."""
from pathlib import Path
import tempfile, subprocess

src = Path(__file__).resolve().parents[1] / 'source/src'
def extract(file, first, end):
    code = (src / file).read_text()
    pos = code.index(first)
    return code[pos:code.index(end, pos)]

creator = (src/'creator.inc').read_text()
assert creator.count("pe_apply_all(") == 3
assert 'pe_save();' not in creator
assert 'npc_file(' not in (src/'impex.inc').read_text().split('// either kind onto the person')[1]
assert 'ix_restore_npc' not in (src/'impex.inc').read_text()
assert 'g_pe.skin' not in extract('skin.inc','void sk_wants(', '// the wanted tones')
code = r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <string>
#include <cstdio>
#include "impex_fmt.h"
#include "haircol.inc"
struct PeSession {
    bool on=true,dirty=true,base_ok=true;
    int session=5, model=31;
    std::string label="Someone";
    double apply_until=-1;
} g_pe;
struct { bool open=true,loaded=true; } g_cc;
struct { bool on=false,cross=false; uintptr_t ptr=0; uint32_t who=1; } g_subj;
struct { int model=31; } g_npc;
std::string g_cc_note;
bool model_child(int){return false;}
double g_now=1, g_hc_scan_at=0;
uint32_t g_cc_who=1, g_who_played=1;
constexpr int HC_SLOTS=8;
uint64_t CC_DOLL_MODEL=10,CC_DOLL_JASON=20,g_lucia_model=11;
struct {uint32_t who; uint64_t model;} g_sk_chars[2]={{1,10},{2,20}};
uintptr_t real_player_ptr(){return 100;}
uint64_t sk_model_of(uintptr_t){return 31;}
void hc_mem_files(){}
''' + extract('creator.inc','bool pe_apply_all(', '    NpcEdit e;') + ' return true; }\n'
code += extract('skin.inc','bool sk_story_model(', 'void sk_chars_tick')
code += extract('haircol_game.inc','struct HcSlot {','struct HcPed {')
code += extract('haircol_game.inc','struct HcMem {','bool hc_poke(')
code += extract('haircol_game.inc','HcMem* hc_mem(', '// Once: Lucia')
code += extract('haircol_game.inc','void hc_wants()', '// the records of a live slot')
code += extract('haircol_game.inc','// the record of a ramp of ours','uint32_t hc_set_avg').replace('void hc_ramp_image', 'constexpr int HC_R_STOPS=16,HC_R_PX=164,HC_R_AVG=160,HC_R_CURVE=80; unsigned char g_hc_curve[80]={}; void hc_ramp_image')
code += r'''
int main() {
    HcSpec old;
    assert(hc_read_line("haircol 0 1 35 90 60 1 200 100 100 30",old));
    assert(old.t[0].tip && !old.t[0].mapped);
    HcMapColours base;
    hc_palette(old.t[0],base);
    for(int r=0;r<=4;r++) for(int a=0;a<=4;a++) {
        g_cc_hair=old;
        auto& c=g_cc_hair.t[0];
        hc_paint(c,{r,a},300,100,100);
        HcMapColours result;
        hc_palette(c,result);
        for(int k=0;k<4;k++) {
            for(int j=0;j<16;j++) {
                if((r && k!=r-1) || (a && abs(j-5*(a-1))>=5)) assert(result.px[k][j]==base.px[k][j]);
                else if(!a || j==5*(a-1)) assert(result.px[k][j]==0xffff00ffu);
            }
            unsigned char rec[240]; uint32_t avg=0;
            float st[4][4][3]; hc_stops(c,st);
            hc_ramp_image(rec,9,st[k],avg,c.mapped?c.colours.px[k]:nullptr);
            assert(memcmp(rec+HC_R_PX,result.px[k],64)==0);
        }
        FILE* f=tmpfile(); assert(f); hc_write(f); rewind(f);
        char line[1200]; HcSpec read;
        std::string text="modmee character 1\nkind saved\nwho lucia\nname Test\n---\n";
        while(fgets(line,sizeof line,f)){text+=line; assert(hc_read_line(line,read));}
        fclose(f);
        assert(read==g_cc_hair);
        ix::File parsed;
        assert(ix::parse(text,parsed,[](uint32_t){return true;}));
        for(bool jason:{false,true}) {
            HcSpec shared;
            for(const auto& row:ix::sharing_rows(ix::saved_rows(parsed,jason))) hc_read_line(row.c_str(),shared);
            assert(shared==read);
        }
    }
    HcSpec corrupt=old;
    hc_read_line("hairmap1 4 5 abcd",corrupt);
    assert(corrupt==old);
    hc_paint(g_cc_hair.t[0],{1,1},0,100,100);
    hc_paint(g_cc_hair.t[0],{1,4},120,100,100);
    hc_paint(g_cc_hair.t[0],{2,4},240,100,100);
    auto& px=g_cc_hair.t[0].colours.px;
    assert(px[0][0]==0xff0000ff && px[0][15]==0xff00ff00 && px[1][15]==0xffff0000);
    puts("PASS 25 targets, GPU record bytes, legacy gradients, independent edits, file and shared-character round trips");
    hc_wants();
    assert(hc_slot_for(100,31)>=0 && hc_slot_for(200,31)<0 && hc_slot_for(201,20)<0);
    g_subj={true,true,300,1};
    hc_wants();
    assert(hc_slot_for(300,31)>=0 && hc_slot_for(200,31)<0);
    assert(!pe_apply_all(5));
    g_subj={}; hc_wants(); assert(hc_slot_for(300,31)<0);
    g_pe.on=false; assert(!pe_apply_all(5));
    g_pe.on=true; assert(!pe_apply_all(4));
    assert(!pe_apply_all(5)); g_now+=5; assert(!pe_apply_all(5));
    assert(pe_apply_all(5)); assert(!pe_apply_all(5));
    g_cc.open=false; assert(!pe_apply_all(5));
    puts("PASS same-model bystander excluded, preview release, story/closed/stale session blocked, explicit NPC confirmation");
}
'''
with tempfile.TemporaryDirectory() as root:
    test = Path(root) / 'test.cpp'
    test.write_text(code)
    exe = Path(root) / 'check'
    subprocess.run(['clang++','-std=c++20','-O1','-fsanitize=address,undefined','-I',src,test,'-o',exe],check=True)
    subprocess.run([exe],check=True)
