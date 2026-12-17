"""Compile the iris layout check and exercise stock and alternate layouts and partial reads."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
src = root / "source/src"
surface = (src / "iris_surface.inc").read_text()
live = (src / "iris_live.inc").read_text()
sig = live[live.index("uintptr_t probe_site="):live.index("bool abi()",live.index("uintptr_t probe_site="))]
gate = surface[surface.index("const char* incompatible()"):surface.index("struct Material")]
fixture = r"""
#include <cstdint>
#include <cstring>
#include <cassert>
#include <initializer_list>
#include <algorithm>
#include <vector>
constexpr uintptr_t SETTER=0x4f66840, site=0x4f669b0;
std::vector<uint8_t> entry;
bool setter=true;
bool safe_read(uintptr_t addr,void* out,size_t n){
    if(addr==SETTER){
        const uint8_t bytes[]={0x41,0x56,0x56,0x57,0x53,0x48,0x83,0xec,0x28,0x45,0x84,0xc0,0x0f,0x85,0x86,0,0,0,0x48,0x89,0xce};
        if(!setter||n!=sizeof bytes)return false;
        memcpy(out,bytes,n);
        return true;
    }
    assert(addr==site);
    if(n>entry.size())return false;
    memcpy(out,entry.data(),n);
    return true;
}
#define IRIS_AT(x) (x)
namespace tex { bool abi(){return true;} bool bind_abi(){return true;} }
namespace pool {
bool g_fault=false;
bool abi(){return true;}
""" + sig + "}\n" + gate + r"""
int main(){
    const std::vector<uint8_t> stock={0x41,0x57,0x41,0x56,0x41,0x54,0x56,0x57,0x53,0x48,0x83,0xec,0x48};
    const std::vector<uint8_t> previous={0xe9,0xdb,0xa2,0x06,0xfb,0xcc,0x56,0x57,0x53,0x48,0x83,0xec,0x48,0x48,0x8b,0x41,0x30,0x48,0x85,0xc0,0x74,0x6a,0x48,0x89};
    const std::vector<uint8_t> current={0xe9,0x8b,0xa4,0x05,0xfb,0xcc,0x56,0x57,0x53,0x48,0x83,0xec,0x48,0x48,0x8b,0x41,0x30,0x48,0x85,0xc0,0x74,0x6a,0x48,0x89};
    for(auto& layout:{stock,previous,current}){
        entry=layout;
        assert(abi_ok());
        setter=false;assert(!abi_ok()&&pool::probe_site==SETTER);setter=true;
        pool::g_fault=true;assert(!abi_ok());pool::g_fault=false;
        for(size_t i=0;i<layout.size();++i){
            entry=layout;entry[i]^=1;
            assert(!abi_ok()&&pool::probe_site==site);
            entry.resize(i);assert(!abi_ok());
        }
    }
}
"""
with tempfile.TemporaryDirectory() as tmp:
    subprocess.run(["clang++", "-std=c++20", "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                    "-x", "c++", "-", "-o", "gate"], cwd=tmp, input=fixture, text=True, check=True)
    subprocess.run(["./gate"], cwd=tmp, check=True)
print("PASS stock and both alternate iris layouts, 61 mutations, 61 short reads, setter mismatch and fault latch")
