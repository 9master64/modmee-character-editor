"""Exercise the live F5-to-player colour handoff with simulated game materials."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess

src = Path(__file__).resolve().parents[1] / "source" / "src"
body = (src / "garment_rgb.inc").read_text()
session = body[body.index("std::vector<Choice> choices;"):body.index("void rows(")]
code = r"""
#include "garment_rgb.hpp"
#include <cassert>
#include <cstdio>
#include <string>
namespace material_rgb { struct {int rgb=0xff0018;} garment; }
namespace clothing_rgb {
constexpr int P_WHO=1, next=973, prev=976, apply=974, reset=975, toggle=972;
uint32_t g_cc_who=7, g_who_played=7;
struct {bool open=true; int page=1; bool cmp=false;} g_cc;
struct {bool on=false;} g_pe;
double g_now=1;
bool g_load_screen=false, g_load_now=false, saving=false, open=true;
int revision=1, calls=0;
std::string g_cc_note;
std::vector<Snapshot> worn;
std::vector<Preview> edits;
size_t current=0;
bool busy(){return saving;}
bool eligibleWorld(){return true;}
uintptr_t actor(){return 1;}
uintptr_t real_player_ptr(){return 2;}
bool profile(){return true;}
void logf(const char*,...){}
bool safe_read(uintptr_t a,void* p,size_t n){memcpy(p,(void*)a,n);return true;}
Snapshot doll,player;
bool sample(uintptr_t ped,unsigned slot, Snapshot& s){
    auto& a=ped==1?doll:player;
    if(a.g.slot!=slot)return false;
    s=a;
    return true;
}
bool invoke(const Garment& g,uintptr_t arg){
    auto& a=g.actor==1?doll:player;
    ++calls;
    if(arg==g.preset){a.offset=3840;return true;}
    uintptr_t tab=0,param=0;
    safe_read(arg+8,&tab,8);
    safe_read(tab+0x80,&param,8);
    Parameter entry{};
    safe_read(param,&entry,sizeof entry);
    a.offset=0x1000000+unpack(entry.value);
    return true;
}
""" + session + r"""
void advance(int n=3){while(n--){g_now+=1;sync();}}
void edit(int action){
    worn={doll};
    g_now++;
    press(action,revision);
}
void check(){
    std::array<uint8_t,0x1d8> outer{};
    std::array<uint8_t,0x100> inner{};
    doll.params={{tile,0xff212121,0,0,0}};
    auto &g=doll.g;
    g.actor=1;g.slot=5;g.size=1;g.item=10;g.place=11;g.piece=50;
    g.preset=uintptr_t(outer.data());g.table=uintptr_t(inner.data());
    g.colours=uintptr_t(doll.params.data());
    memcpy(outer.data()+8,&g.table,8);memcpy(inner.data()+0x7c,&g.size,4);
    memcpy(inner.data()+0x80,&g.colours,8);
    doll.offset=3840;player=doll;player.g.actor=2;player.g.slot=14;
    saving=true;edit(apply);assert(!calls);
    saving=false;edit(apply);assert(calls==1 && choices.size()==1);
    g_cc.open=false;
    saving=true;advance();saving=false;
    g_who_played=9;advance();g_who_played=7;
    player.g.item=11;advance();player.g.item=10;player.g.piece=51;
    advance(1);assert(calls==1);
    advance(1);assert(calls==2&&player.offset==0x1ff0018);
    advance(100);assert(calls==2);
    for(int visit=0;visit<12;++visit){
        g_cc.open=true;doll.offset=3840;edits.clear();
        advance();assert(doll.offset==player.offset && edits.size()==1);
        g_cc.open=false;advance();
    }
    g_cc.open=true;
    material_rgb::garment.rgb=0x0995f5;
    edit(apply);assert(doll.offset==0x10995f5&&player.offset==0x1ff0018);
    edit(reset);assert(doll.offset==3840);
    g_cc.open=false;advance();assert(player.offset==3840&&choices.empty());
    g_pe.on=true;g_cc.open=true;edit(apply);
    assert(choices.empty()&&doll.offset==0x10995f5);
    edit(reset);assert(doll.offset==3840);
    g_pe.on=false;edit(apply);g_cc.open=false;advance();
    assert(player.offset==0x10995f5);
    g_cc.open=true;edit(reset);
    player.offset=7680;
    auto before=calls;g_cc.open=false;advance();
    assert(choices.empty()&&player.offset==7680&&calls==before);
    puts("PASS F5 colour handoff, 12 reopens, repeated edits, NPC isolation, save and stale restore guards");
}
}
int main(){clothing_rgb::check();}
"""
with TemporaryDirectory() as tmp:
    runner = Path(tmp) / "session"
    subprocess.run(["clang++", "-std=c++20", "-O1", "-g", "-Isource/src",
                    "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                    "-no-pie", "-x", "c++", "-", "-o", str(runner)], cwd=src.parents[1],
                   input=code, text=True, check=True)
    subprocess.run([str(runner)], check=True)
