"""Exercise real image selection and input refusal with synthetic headers and reads."""
from pathlib import Path
import subprocess
import tempfile

src = Path(__file__).resolve().parents[1]/'source/src'
plugin = (src/'plugin.cpp').read_text()

def part(first, after):
    i = plugin.index(first)
    return plugin[i:plugin.index(after,i)]

code = r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
''' + part('struct Site {','const Site S_OUTFIT_REQUEST') + r'''
enum class Stage {Init, WaitModel, Broken};
Stage g_stage=Stage::Init;
uintptr_t g_base=0;
constexpr uintptr_t image=0x10000;
double g_now=1;
int choices=0,reports=0,clears=0,reads=0,mode=0;
bool g_pool_ok=false, present=true;
bool in_load(){return false;}
void choice_tick(){++choices;}
void cc_local_report(){++reports;}
void hh_clear_targets(){++clears;}
void logf(const char*,...){}
using DWORD=unsigned;
enum {MEM_COMMIT=1,PAGE_GUARD=256,PAGE_NOACCESS=2,PAGE_EXECUTE_READ=4,
      PAGE_EXECUTE_READWRITE=8,PAGE_EXECUTE_WRITECOPY=16};
struct MEMORY_BASIC_INFORMATION { const void* BaseAddress; const void* AllocationBase; size_t RegionSize; DWORD State,Protect; };
bool VirtualQuery(const void* p,MEMORY_BASIC_INFORMATION* out,size_t) {
    if(!present || uintptr_t(p)!=image)return false;
    *out={p,p,1u<<27,MEM_COMMIT,0}; // symbolic, never dereferenced
    return true;
}
template<class T> bool rd(uintptr_t a,T& v){
    switch(a-image){
        case 0: v=T(0x5A4D);break;
        case 0x3c:v=T(0x100);break;
        case 0x100:v=T(0x4550);break;
        case 0x100+24+56:v=T(1<<27);break;
        default:assert(false);
    }
    return true;
}
bool readable(uintptr_t,size_t){return true;}
bool safe_read(uintptr_t a,void* buf,size_t n){
    ++reads;
    int index=0;
    for(const Site* s:{&S_OUTFIT_LOOKUP,&S_LOCK_ENTER,&S_LOCK_LEAVE}){
        ++index;
        if(a!=image+s->rva)continue;
        assert(n==s->bytes.size());
        if(mode==index+3)return false;
        memcpy(buf,s->bytes.data(),n);
        if(mode==index)static_cast<uint8_t*>(buf)[0]^=1; // opaque mismatch only
        return true;
    }
    assert(false);return false;
}
#define __try try
#define __except(x) catch(...)
''' + part('enum class PoolResult','// Natives helpers') + r'''
void tick(){
''' + part('    if (g_stage==Stage::Broken && !g_pool_ok)','    tk_lap("hotkeys, commands");') + part(
    '    if (g_stage == Stage::Init) {\n        if (!find_image())','        g_req_ok =') + part(
    '        if (!g_pool_ok) {\n            logf("outfit pool','        load_shape();') + r'''
        g_stage=Stage::WaitModel;
    }
}
int main(int argc,char** argv){
    mode=std::stoi(argv[1]);
    const bool temporary=mode==7;
    if(temporary)mode=5;
    present=false;tick();
    assert(g_stage==Stage::Init && !choices && !reports && !reads);
    present=true;g_now=4;tick();
    if(mode==0){
        assert(g_stage==Stage::WaitModel && g_pool_ok && reads==6 && !reports && g_image_how==1);
        tick();assert(choices==1 && !*pool_hint());
        puts("PASS delayed healthy header, validated once before input");
        return 0;
    }
    assert(!g_pool_ok && !choices && !reports && !g_base && g_stage==Stage::Init);
    const int count=(mode-1)%3+1;
    assert(reads==count);
    if(temporary){
        mode=0;g_now=7;tick();tick();
        assert(g_stage==Stage::WaitModel && g_pool_ok && choices==1 && !reports && g_image_how==1);
        puts("PASS temporary unreadability recovered before selection, all three checks still required");
        return 0;
    }
    g_now=22;tick();tick();
    assert(g_stage==Stage::Broken && !choices && reports==1 && clears==1 && !g_pool_ok);
    assert(reads==count*3 && g_image_how==3);
    std::string expected=std::string(count==1?"lookup":count==2?"enter":"leave")+
                         (mode<=3?" mismatch":" unreadable");
    assert(pool_note()==expected);
    const std::string hint=pool_hint();
    assert((hint.find("LARP_TTAS_SPINFIX=0")!=hint.npos)==(mode==2));
    assert((hint.find("LARP_RECOMP_SYNC")!=hint.npos)==(mode==2 || mode==3));
    printf("PASS %s, stopped before input, report once. %s\n",pool_note(),pool_hint());
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe=Path(tmp)/'startup'
    subprocess.run(['clang++','-std=c++20','-O1','-fsanitize=address,undefined','-x','c++','-','-o',exe],
                   input=code,text=True,check=True)
    for case in range(8):
        subprocess.run([exe,str(case)],check=True)
