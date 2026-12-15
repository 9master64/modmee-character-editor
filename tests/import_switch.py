"""Run the production import tick with a simulated synchronous module and clock."""
from pathlib import Path
import subprocess
import tempfile

src = Path(__file__).resolve().parents[1] / "source/src"
source = (src / "imported.inc").read_text()
tick = source[source.index("bool playtick(double dt)"):].split("\n}\n", 1)[0] + "\n}\n"
target = source[source.index("appearance::ImportSwitch::Target target()"):source.index("bool take(H me")]
code = r"""
#include <cassert>
#include <cstdio>
#include <vector>
#include <map>
#include <string>
#include "import_switch.hpp"
using DWORD=uint32_t;
struct LASTINPUTINFO { unsigned size; DWORD dwTime; };
bool GetLastInputInfo(LASTINPUTINFO* p){p->dwTime=1;return true;}
uint64_t ms=10000,deadline=0,magic=10;
uint64_t GetTickCount64(){return ms;}
DWORD GetTickCount(){return DWORD(ms);}
struct {bool open=false;} g_cc;
struct {bool on=false;} g_subj,g_cv,g_pe;
struct {bool held=false;} g_ccam;
struct BodySwap {enum {Off,On} st=Off;} g_bs;
struct Hook {void* cb; bool installed,busy;} *g_cvh=nullptr,*g_cvh2=nullptr;
void cv_frame_cb(){}
void* InterlockedCompareExchangePointer(void**p,void* to,void* from){
    auto old=*p;if(old==from)*p=to;return old;
}
std::vector<int> g_bs_tasks,g_bs_orphans;
std::map<uintptr_t,int> g_editor_peds;
bool g_bs_sv,g_bs_sq,g_npc_browse,g_bs_test,loading,blocked32[8]{};
bool gameFront(){return true;}
bool who_fresh(){return true;}
bool allowed(){return !loading;}
namespace row {bool lucia(){return true;}bool quiet_world(){return true;}}
bool su_tryon_on(){return false;}
bool in_load(){return loading;}
bool coll_valid(int){return false;}
int g_pending=0,bank=3;
uint32_t importedKit=4,g_who_played=1,g_load_over_gen=0;
uintptr_t marked=0,player=100;
uintptr_t real_player_ptr(){return player;}
int real_player_ped(){return 1;}
const char* bs_unsafe(int,bool){return "";}
uintptr_t GetForegroundWindow(){return 10;}
void logf(const char*,...){}
std::string note;
void fail(const std::string& why){note=why;}
appearance::ImportSwitch importSwitch;
""" + target + r"""
bool take(){return importSwitch.accepts(target());}
std::vector<int> modes;
int result;
int entry(uint64_t,double,int mode,DWORD idle,bool(*transfer)(),uintptr_t* actor){
    assert((mode!=3)==transfer());
    if(mode==1)assert(idle==1);
    modes.push_back(mode);*actor=result==1?42:0;
    return result;
}
""" + tick + r"""
void arm(){
    assert(importSwitch.arm(target()));
    deadline=ms+100000;result=1;modes.clear();
    assert(!playtick(0.1));
}
void start(){
    arm();ms+=3499;assert(!playtick(0.1));++ms;
    assert(playtick(0.1) && modes==std::vector<int>{1} && marked==42);
}
int main(){
    arm();++player;ms+=4000;assert(!playtick(.1) && !importSwitch.busy() && modes.empty());
    arm();ms=deadline;assert(!playtick(.1) && !importSwitch.busy() && modes.empty());
    arm();ms+=3000;importSwitch.cancel(); // re-arm before any idle tick
    start();result=2;
    assert(playtick(.1) && modes.back()==2 && !importSwitch.busy() && !marked);
    for(int fault=0;fault<9;++fault){
        start();
        if(fault==0)++player;
        if(fault==1)++g_load_over_gen;
        if(fault==2)++g_who_played;
        if(fault==3)++importedKit;
        if(fault==4)loading=true;
        if(fault==5)g_cc.open=true;
        if(fault==6)g_bs_sv=true;
        if(fault==7)ms=deadline;
        if(fault==8)importSwitch.cancel();
        assert(playtick(.1) && modes.back()==3 && importSwitch.draining());
        loading=g_cc.open=g_bs_sv=false;
        result=-1;
        assert(playtick(.1) && modes.back()==3 && !importSwitch.busy());
        assert(!marked && g_editor_peds.empty() && !blocked32[bank]);
    }
    puts("PASS real import tick: re-arm clock, pending invalidation, timeout, successful transfer, nine abort/drain paths");
}
"""
with tempfile.TemporaryDirectory() as d:
    exe = Path(d) / "switch"
    subprocess.run(["clang++", "-std=c++20", "-O1", "-I", src, "-x", "c++",
                    "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                    "-", "-o", exe], input=code.encode(), check=True)
    subprocess.run([exe], check=True)
