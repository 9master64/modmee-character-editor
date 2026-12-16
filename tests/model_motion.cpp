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
 {
    using namespace modmee::motion;
    Motion m;m.count=m.dc=8;
    int16_t slots[]={0,1,2,3,4,5,6,7};
    const char* names[]={"bm_head","bm_spine5","bm_spine0","bm_l_upperarm","bm_r_thigh","bm_l_calf","bm_r_forearm","bm_neck1"};
    Baseline base[8]{};
    float d[96]{};
    Shape change={3,8,15,-8,-6,10,5,7,9,-10};
    assert(decode(encode(change))==change && decode(0)==Shape{});
    for(int i=0;i<8;i++){
        m.values[i].bone=i;m.values[i].scale=scale_group(names[i]);assert(m.values[i].scale==i);
        for(int j=8;j<=10;j++)d[i*12+j]=1;
    }
    for(int i=0;i<3000;i++)m.shape(d,slots,8,base,encode(change));
    assert(available==1016);
    for(int i=0;i<8;i++){
        assert(std::abs(d[12*i+9]-1.f-.01f*width(change,i))<1e-6);
        if(i!=Skull)assert(d[12*i+8]==1);
    }
    d[8]=.6f;
    m.shape(d,slots,8,base,encode(change));assert(std::abs(d[8]-.54f)<1e-6);
    m.shape(d,slots,8,base,0);assert(d[8]==.6f&&d[9]==1.f&&d[69]==1.f);
    slots[5]=-1;m.shape(d,slots,8,base,0);assert(available==(1016u^(1u<<Calves)));
    Shape fat{},muscle{},weight{};
    fat[Fat]=20;muscle[Muscle]=20;weight[Weight]=15;

    for(auto v:{fat,muscle,weight})for(int i=0;i<Parts;i++)assert(width(v,i)==0);
    for(int k=-100;k<=100;k++){
        Shape values{};values.fill(k);
        for(int i=0;i<Controls;i++)assert(decode(encode(values))[i]==std::clamp(k,low(i),high(i)));
        for(int i=0;i<Parts;i++)assert(width(decode(encode(values)),i)>=-20.f&&width(decode(encode(values)),i)<=25.f);
    }
    puts("PASS seven rig controls, three mesh controls isolated, macro limits, unchanged limb length axis, 3000 stable poses, reset and missing bones");
 }
 {
    // Common GM ring and sleeve scale on two differently sized skeletons.
    Link l;l.src=1;l.dst=2;l.dc=l.sc=l.count=16;l.garment=true;
    std::array<int16_t,16> src{},dst{};
    std::array<float,192> in{},out{};
    for(int i=0;i<16;i++){
        src[i]=i;dst[i]=15-i;l.joint[i]={i,i,true,-1,.022f,0};
        in[i*12+3]=1;in[i*12+4]=.007f;in[i*12+5]=.12f;
    }
    l.joint[1]={1,1,false,-1,0,.10f};
    out[14*12+8]=1;
    for(int i=0;i<3000;i++){
        in[12+9]=.7f+.01f*(i%80);in[12+10]=.9f;
        auto before=in;
        Motion m;assert(m.sample(l,src.data(),16,in.data()));
        assert(m.apply(out.data(),dst.data(),16,16));
        assert(out[15*12+4]==.007f && std::abs(out[15*12+5]-.142f)<.00001f);
        assert(out[14*12+8]==1 && std::abs(out[14*12+9]-in[12+9]*1.1f)<.00001f);
        assert(in==before);
        const auto held=out;
        auto alias=dst;alias[0]=alias[1];
        assert(!m.apply(out.data(),alias.data(),16,16) && held==out);
    }
    puts("PASS 3000 garment poses, stable regional clearance, adaptive sleeve width, alias refusal and immutable source");
 }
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
