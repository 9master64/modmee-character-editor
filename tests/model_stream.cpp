#include <algorithm>
#include <cstdint>
#include <cmath>
#include <cstring>
#include <cassert>
#include <cstdio>
#include <random>
#include <limits>
#include <array>
#include "core/model_motion.hpp"
using Link=modmee::motion::Mapping;
using modmee::motion::Motion;
#include <atomic>
#include <thread>
#include <vector>
#include <memory>
uintptr_t g_base=0;struct {uintptr_t rva;} S_SKEL_UPDATE;
void refresh(uintptr_t){}
// MODEL_STREAM
struct alignas(16) Fake {
 uintptr_t buf,x,y,part;
 char skip[0x1d4-32]{};
 int bones=79,n=79;
 alignas(16) float data[12*159]{};
 int16_t map[79];
 Fake(uintptr_t tag):buf(uintptr_t(data)),part(tag){for(int i=0;i<n;++i){map[i]=i;data[i*12+3]=1.f;}}
};
int main(){
 S_SKEL_UPDATE.rva=uintptr_t(&refresh);
 Fake a{11},b{22};auto src=uintptr_t(&a),dst=uintptr_t(&b);
 assert(uintptr_t(&a.bones)-src==0x1D4 && uintptr_t(a.map)-a.buf==159*48);
 auto& l=callbackLinks;l.sc=l.dc=l.count=79;l.src=src;l.dst=dst;l.part=22;l.sourcePart=11;
 for(int i=0;i<79;i++)l.joint[i]={i,78-i,i<2};
 stop();watch=src;active=dst;
 int previous=-1,changed=0,oldChanges=0;
 for(int i=0;i<7200;i++){
   for(int k=0;k<79;k++)a.data[k*12]=(i%100)*.001f;
   assert(!captureSource(dst));assert(captureSource(src));assert(consume(dst));
   assert(!run(src));assert(run(dst));
   if(i%8==0)++oldChanges;
   int current=int(std::round(1000*b.data[0]));
   if(previous!=current)++changed;
   previous=current;assert(current==i%100);
 }
 assert(changed==7200 && repeats==0);
 assert(!lock.test_and_set());assert(consume(dst)&&run(dst));lock.clear();assert(repeats==1);
 b.part=33;assert(!run(dst));b.part=22;
 a.part=44;assert(!captureSource(src));a.part=11;
 stop();assert(!consume(dst)&&!run(dst));watch=src;active=dst;
 std::thread producer([&]{for(int i=0;i<20000;i++){
    for(int k=0;k<79;k++)a.data[k*12]=(i%100)*.001f;
    if(!lock.test_and_set()){assert(captureSource(src)); lock.clear();}
 }});
 for(int i=0;i<20000;i++){
    if(consume(dst)){
       assert(run(dst));
       for(int k=1;k<79;k++)assert(b.data[k*12]==b.data[0]);
    }
 }
 producer.join();stop();assert(!run(dst));
 printf("PASS %d/7200 distinct consecutive poses with simulated script at 1/8 rate (%d script samples), busy source, rig change, stop, 20000 concurrent reads, no torn poses.\n",changed,oldChanges);
}
