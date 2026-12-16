#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>

namespace modmee::motion {
inline constexpr int capacity=160;
struct Joint { int source=-1, target=-1; bool position=false; };
struct Mapping {
    uintptr_t src=0,dst=0,sourcePart=0,part=0;
    int sc=0,dc=0,count=0;
    Joint joint[capacity];
};
struct Sample {
    int bone=0, width=0;
    float data[7]{};
};
struct Motion {
    uintptr_t dst=0,part=0;
    int dc=0,count=0;
    Sample values[capacity];
    bool sample(const Mapping& link,const int16_t* map,int n,const float* data){
        if(n<=0||n>2048||!map||!data||!link.dst||link.src==link.dst||link.count>capacity||link.count<=0)return false;
        *this=Motion{};dst=link.dst;part=link.part;dc=link.dc;
        for(int i=0;i<link.count;i++){
            const auto& j=link.joint[i];
            if(j.source<0||j.source>=link.sc||j.target<0||j.target>=dc)return false;
            const int slot=map[j.source];
            if(slot<0||slot>=n)continue;
            const auto* p=data+12*slot;
            const int w=j.position?7:4;
            bool ok=true;
            for(int k=0;k<w;k++)if(!std::isfinite(p[k])||std::abs(p[k])>32.f)ok=false;
            float q=p[0]*p[0]+p[1]*p[1]+p[2]*p[2]+p[3]*p[3];
            if(!ok||q<.8f||q>1.2f)continue;
            auto& out=values[count++];out.bone=j.target;out.width=w;
            memcpy(out.data,p,sizeof(float)*w);
        }
        return count>=12;
    }
    bool apply(float* dstLocal,const int16_t* map,int n,int bones)const{
        if(!dstLocal||!map||n<1||n>2048||dc!=bones||count<12||count>capacity)return false;
        int slots[capacity]{},available=0;
        for(int i=0;i<count;i++){
            const auto& v=values[i];
            if(v.bone<0||v.bone>=bones||(v.width!=4&&v.width!=7))return false;
            const int slot=map[v.bone];
            if(slot>=n)return false;
            slots[i]=slot;
            if(slot>=0)++available;
        }
        if(available<12)return false;
        for(int i=0;i<count;i++)if(slots[i]>=0){
            const auto& v=values[i];
            memcpy(dstLocal+12*slots[i],v.data,v.width*sizeof(float));
        }
        return true;
    }
};
}
