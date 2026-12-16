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
#include "core/return_health.hpp"

int main(){
 int health=0;
 assert(bs_return_hp(110,130,110,154,110)==110);
 assert(bs_return_hp(110,130,110,154,-1)==93);
 assert(bs_return_hp(93,130,93,154,93)==93);
 assert(bs_return_hp(93,130,18,154,93)==18);
 assert(bs_return_hp(93,130,130,154,93)==130);
 assert(bs_return_hp(80,130,70,80,80)==70);
 for(int mx:{1,100,130,154,170,200})for(int hp=1;hp<=mx;hp++)for(int other:{1,80,100,154,300}){
   int start=std::min(hp,other);
   assert(bs_return_hp(hp,mx,start,other,start)==hp);
   for(int f=1;f<=other;f++){
    assert(bs_return_hp(hp,mx,f,other,start)==std::clamp(hp+f-start,1,mx));
    assert(bs_return_hp(hp,mx,f,other,-1)==std::clamp(int(std::lround(double(f)*mx/other)),1,mx));
    ++health;
   }
 }
 std::mt19937 gen{763364};
 constexpr int N=82;
 std::array<int16_t,N> src{},dst{};
 std::array<float,12*N> in{},out{},snapshot;
 Link l;
 l.src=44;l.dst=77;l.dc=l.sc=l.count=N;
 for(int i=0;i<N;++i){src[i]=dst[i]=i;l.joint[i]={i,N-i-1,i<2};}
 for(int tries=0;tries<10000;tries++){
    std::shuffle(src.begin(),src.end(),gen);std::shuffle(dst.begin(),dst.end(),gen);
    in.fill(0.f);out.fill(-100);
    for(int i=0;i<N;i++){
        float f=0.002f*(i+1);
        float* s=in.data()+12*src[i];s[3]=sqrt(1.f-f*f);s[1]=f;
        s[4]=f*2;s[5]=f*3;s[6]=f*4;
    }
    snapshot=in;
    Motion m;
    assert(m.sample(l,src.data(),N,in.data()));
    assert(m.apply(out.data(),dst.data(),N,N));
    for(int i=0;i<N;i++){
        float* d=out.data()+12*dst[N-i-1];
        for(int j=0;j<12;j++) assert(d[j]==(j<(i<2?7:4)?in[12*src[i]+j]:-100));
    }
    assert(snapshot==in);
 }
 Motion m;assert(m.sample(l,src.data(),N,in.data()));
 auto safe=out;
 auto broken=dst;broken[29]=N;
 assert(!m.apply(out.data(),broken.data(),N,N)&&out==safe);
 assert(!m.apply(out.data(),dst.data(),N,N-1)&&out==safe);
 assert(!m.apply(nullptr,dst.data(),N,N)&&out==safe);
 broken.fill(-1);assert(!m.apply(out.data(),broken.data(),N,N)&&out==safe);
 assert(!m.sample(l,broken.data(),N,in.data()));
 in.fill(std::numeric_limits<float>::quiet_NaN());
 assert(!m.sample(l,src.data(),N,in.data()));
 l.dst=l.src;assert(!m.sample(l,src.data(),N,in.data()));
 printf("PASS 10000 permutations of %d joints, invalid samples, target protection, source immutable. %d health transitions, 110/130 round trip 110/154 -> 110/130, legacy 93.\n",N,health);
}
