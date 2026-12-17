"""Compile the production wardrobe pipeline against synthetic slot and outfit readers."""
from pathlib import Path
import subprocess
import tempfile

src = Path(__file__).resolve().parents[1] / 'source/src'


def part(file, first, after):
    text = (src / file).read_text()
    i = text.index(first)
    return text[i:text.index(after, i)]


code = r'''
#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "zrox_tables.hpp"
#include "people_slots.inc"
''' + part('plugin.cpp','struct Item {','bool g_pool_ok') + part(
    'plugin.cpp','template <size_t N>\nbool in(', 'bool is_known_identity('
) + part('plugin.cpp','#include "people_adult.inc"','bool complete_look_legs(') + r'''
#include "face_copy.inc"
bool held=false,busy=false,forced=false;
size_t releases=0;
uint32_t current=0;
uint32_t coll_new(){assert(!held);held=!busy;return held?1:0;}
bool coll_valid(uint32_t c){return c==1;}
bool coll_insert(uint32_t c,uint32_t h,uint32_t){assert(c==1 && held); current=h;return true;}
std::vector<Item> coll_items(uint32_t c){assert(c==1 && held);return {{current,1}};}
void coll_release(uint32_t c){assert(c==1 && held);held=false;++releases;}
int appear_sub(uint32_t){return -1;}
void logf(const char*,...){}
void tk_lap(const char*){}
double ms(){
    return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
double wd_ms(){static double t=0;return forced ? (t+=.005) : ms();}
''' + part('wear.inc','#include "wardrobe.inc"','double wd_ms()') + part(
    'wear.inc','void wd_kits_tick(', '    uintptr_t cats = 0, dense = 0, groups = 0;'
) + r'''
    const uintptr_t groups=1, dense=2;
    const uint32_t ngroups=1800, cnt=ngroups*16;
    auto safe_read=[](uintptr_t addr,uint8_t* g,size_t bytes){
        memset(g,0,bytes);
        for(uint32_t i=0;i<16;++i){
            uint32_t idx=uint32_t((addr-1)/0xd0)*16+i;
            uint32_t h=idx<std::size(wd::PIECES) ? wd::PIECES[idx].h : 0x60000000+idx;
            memcpy(g+16+i*12,&h,4);
            memcpy(g+20+i*12,&idx,4);
        }
        return true;
    };
    auto rd=[](uintptr_t addr,uint32_t& slot){
        uint32_t idx=uint32_t((addr-2-0x18)/0x58);
        slot=1000+(idx<std::size(wd::PIECES) ? wd::PIECES[idx].cat : idx%20);
        return true;
    };
''' + part('wear.inc','    if (g_wd_slot_groups != ngroups)', '// The game takes a put-on') + part(
    'wear.inc','bool wd_usable(', '// fits the body:'
) + part('wear.inc','const char* const WD_SHORT[]', 'static_assert(std::size(WD_SHORT)') + part(
    'wear_ui.inc','std::string wd_lower(', '// the body in the editor'
) + r'''
std::vector<std::pair<std::string,std::string>> g_people;
namespace vise::game { uint64_t model_hash64(const char* s){return std::stoull(s);} }
int cc_tag(const std::string&){return 0;}
int cc_sex(const std::string&,int){return 1;}
bool dv2_on(){return true;}
int dv2_kind(uint32_t h){return wd_kind_of(h);}
''' + part('wear_ui.inc','const char* const WD_ONE[]', '// ---- lookfilter:') + r'''
struct { bool loaded=true, open=false; } g_cc;
bool g_load_screen=false, g_who_played=true;
bool real_player_ptr(){return true;}
void step(){
''' + part('creator.inc','    if ((!g_wd_slots_done || !g_wd_extra_done || g_wd_refresh)', '    // Resolve once on outfit/lead changes') + r'''
}
int main(int argc,char** argv){
    forced=argc>1;
    g_cc.open=argc>2;
    for(auto m:pp::MODELS) g_people.emplace_back(std::to_string(m),"Person");
    std::vector<double> times;
    while(!g_wd_extra_done){
        busy=times.size()%47==0;
        auto t=ms();
        auto old=releases;
        step();
        times.push_back(ms()-t);
        assert(!held && times.size()<50000);
        if(busy)assert(releases==old);
        if(!g_wd_extra_done)assert(g_wd_extra.empty() && g_wd_extra_kind.empty() && g_wd_extra_of.empty() && g_wd_states.empty());
        if(g_wd_kind_slots.empty())assert(g_wd_slot_kind.empty());
    }
    assert(g_wd_extra.size()>20000 && g_wd_kind_slots.size()==WD_N);
    assert(g_wd_read==std::size(wd::PIECES) && releases==g_wd_read+g_wd_library.next);
    assert(wd_extra(WD_LUCIA_HAIR) && g_wd_extra_kind.size()==WD_N);
    uint64_t hash=1;
    size_t count=0;
    for(size_t k=0;k<WD_N;++k)for(auto i:g_wd_extra_kind[k]){
        const auto& x=g_wd_extra.at(i);
        assert(x.kind==int(k) && (x.stock || wd_extra(x.h)==&x));
        hash=hash*331+x.h;hash=hash*331+x.v;hash=hash*331+k;
        for(unsigned char c:x.label)hash=hash*331+c;
        ++count;
    }
    assert(count==g_wd_extra.size());
    for(int i=0;i<400;++i)step();
    assert(releases==g_wd_read+g_wd_library.next && count==g_wd_extra.size());
    wd_refresh_equipped({{0x70000000u,1}});
    assert(g_wd_refresh);
    int ticks=0;
    while(g_wd_refresh){step();assert(++ticks<2000 && g_wd_extra_done && count==g_wd_extra.size());}
    std::sort(times.begin(),times.end());
    printf("%zu rows %llx | %zu ticks p99 %.3f peak %.3f ms\n",count,(unsigned long long)hash,
           times.size(),times[times.size()*99/100],times.back());
}
'''

with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / 'wardrobe'
    subprocess.run(['clang++','-std=c++20','-O2','-I',src,'-x','c++','-','-o',exe],input=code,text=True,check=True)
    results = []
    for mode in ([], ['forced'], ['forced','open']):
        result = subprocess.check_output([exe,*mode],text=True)
        print(' '.join(mode) or 'real clock',result.strip())
        results.append(result.partition('|')[0])
    assert len(set(results)) == 1, results
    print('PASS identical rows and order across gameplay, forced yields and editor slices')
