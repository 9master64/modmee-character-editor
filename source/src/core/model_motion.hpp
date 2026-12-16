#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <atomic>
#include <array>

namespace modmee::motion {
inline constexpr int capacity=160;
struct Joint { int source=-1, target=-1; bool position=false; int scale=-1; float clearance=0, ease=0; };
// Use the same macro ranges as F5 Body. The imported mesh carries skin
// weights, not the game's fat and muscle morph streams.
inline constexpr float macroLow[]={-1.f,-.4f},macroHigh[]={1.2f,1.2f};
enum Control { Weight,Fat,Muscle,Torso,Waist,Hips,Arms,Thighs,Calves,Head,Controls };
using Shape=std::array<int,Controls>;
inline constexpr const char* labels[]={"Body weight","Body fat","Muscle","Upper torso","Waist","Hips","Upper arms","Thighs","Calves","Head"};
constexpr int low(int i){return i==Fat || i==Muscle ? int(20*macroLow[i-Fat]) : (i==Head?-10:-20);}
constexpr int high(int i){return i==Fat || i==Muscle ? int(20*macroHigh[i-Fat]) : (i==Head?10:20);}
enum Part { Skull,Chest,Middle,Arm,Leg,Calf,Forearm,Neck,Parts };
inline int scale_group(const char* name){
    if(!std::strcmp(name,"bm_head"))return Skull;
    if(!std::strcmp(name,"bm_spine5"))return Chest;
    if(!std::strcmp(name,"bm_spine0"))return Middle;
    if(!std::strcmp(name,"bm_neck1"))return Neck;
    if(!std::strncmp(name,"bm_l_",5)||!std::strncmp(name,"bm_r_",5)){
        if(!std::strcmp(name+5,"upperarm"))return Arm;
        if(!std::strcmp(name+5,"thigh"))return Leg;
        if(!std::strcmp(name+5,"calf"))return Calf;
        if(!std::strcmp(name+5,"forearm"))return Forearm;
    }
    return -1;
}
// Publish the whole fit in one lock-free word. Zero is the unedited fit.
static_assert(Controls*6<=64 && std::atomic<uint64_t>::is_always_lock_free);
inline uint64_t encode(const Shape& shape){
    uint64_t bits=0;
    for(int i=0;i<Controls;i++)bits|=uint64_t(32+std::clamp(shape[i],low(i),high(i)))<<(6*i);
    return bits;
}
inline Shape decode(uint64_t bits){
    Shape v{};
    if(bits)for(int i=0;i<Controls;i++)
        v[i]=std::clamp(int((bits>>(6*i))&63)-32,low(i),high(i));
    return v;
}
// Width and depth only, as in the native garment fitting pass. Keep
// animation length, joint translations and the original player unchanged.
inline float width(const Shape& v,int part){
    switch(part){
    case Skull:return float(v[Head]);
    case Chest:return float(v[Torso]);
    case Middle:return std::clamp(v[Waist]+v[Hips]*.30f,-20.f,25.f);
    case Arm:return float(v[Arms]);
    case Forearm:return v[Arms]*.55f;
    case Leg:return std::clamp(v[Thighs]+v[Hips]*.55f,-20.f,25.f);
    case Calf:return float(v[Calves]);
    default:return 0;
    }
}
inline unsigned controls(unsigned parts){
    const auto has=[&](int i){return (parts&(1u<<i))!=0;};
    unsigned out=0;

    if(has(Chest))out|=1u<<Torso;
    if(has(Middle))out|=1u<<Waist;
    if(has(Middle)&&has(Leg))out|=1u<<Hips;
    if(has(Arm)||has(Forearm))out|=1u<<Arms;
    if(has(Leg))out|=1u<<Thighs;
    if(has(Calf))out|=1u<<Calves;
    if(has(Skull))out|=1u<<Head;
    return out;
}
inline std::atomic<uint64_t> adjustment{0};
inline std::atomic<unsigned> available{0};
struct Baseline {
    int slot=-1;
    float input[3]{},output[3]{};
    void apply(float* v,int index,float percent,bool uniform){
        if(!percent && slot<0)return;
        for(int i=0;i<3;i++)if(!std::isfinite(v[i])||v[i]<=0.f||v[i]>4.f){slot=-1;return;}
        for(int i=0;i<3;i++){
            if(index!=slot || v[i]!=output[i])input[i]=v[i];
            output[i]=input[i]*(1.f+.01f*(uniform||i>0?percent:0.f));
            v[i]=output[i];
        }
        slot=percent?index:-1;
    }
};
struct Mapping {
    uintptr_t src=0,dst=0,sourcePart=0,part=0;
    int sc=0,dc=0,count=0;
    bool garment=false;
    Joint joint[capacity];
};
struct Sample {
    int bone=0, width=0, scale=-1;
    float data[7]{},span[2]{};
};
struct Motion {
    uintptr_t dst=0,part=0;
    int dc=0,count=0;
    bool garment=false;
    Sample values[capacity];
    bool sample(const Mapping& link,const int16_t* map,int n,const float* data){
        if(n<=0||n>2048||!map||!data||!link.dst||link.src==link.dst||link.count>capacity||link.count<=0)return false;
        *this=Motion{};dst=link.dst;part=link.part;dc=link.dc;garment=link.garment;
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
            auto& out=values[count++];out.bone=j.target;out.width=w;out.scale=j.scale;
            memcpy(out.data,p,sizeof(float)*w);
            // Start from the current source pose every time. GM local X is
            // along the parent. Expand only across it, tapering at the seams.
            if(garment && j.clearance>0 && w==7){
                const float r=std::hypot(p[5],p[6]);
                if(r>=.01f && r<=.50f){
                    const float k=1.f+std::min(.22f,j.clearance/r);
                    out.data[5]*=k;out.data[6]*=k;
                }
            }
            if(garment && j.ease>0 && p[9]>=.4f && p[9]<=2.5f && p[10]>=.4f && p[10]<=2.5f){
                for(int axis=0;axis<2;axis++)out.span[axis]=p[9+axis]*(1.f+std::min(.12f,j.ease));
            }
        }
        return count>=12;
    }
    // Shortest-arc normalized quaternion midpoint. Translation is linear.
    // Only interpolate two samples with the same skeleton and joint mapping.
    bool between(const Motion& first,const Motion& last){
        if(first.garment!=last.garment || first.dst!=last.dst || first.part!=last.part || first.dc!=last.dc ||
           first.count!=last.count || first.count<12 || first.count>capacity)return false;
        *this=last;
        for(int i=0;i<count;i++){
            const auto& a=first.values[i];const auto& b=last.values[i];
            if(a.bone!=b.bone || a.width!=b.width || (a.width!=4 && a.width!=7))return false;
            auto* q=values[i].data;
            float dot=0.f,norm=0.f;
            for(int j=0;j<4;j++)dot+=a.data[j]*b.data[j];
            if(std::abs(dot)<.5f)return false; // large discontinuity
            for(int j=0;j<4;j++){
                q[j]=b.data[j]+(dot<0.f?-a.data[j]:a.data[j]);norm+=q[j]*q[j];
            }
            if(!std::isfinite(norm)||norm<.1f)return false;
            const float scale=1.f/std::sqrt(norm);
            for(int j=0;j<4;j++)q[j]*=scale;
            for(int j=4;j<b.width;j++){
                if(std::abs(a.data[j]-b.data[j])>.3f)return false;
                q[j]=.5f*(a.data[j]+b.data[j]);
            }
        }
        return true;
    }
    void shape(float* dstLocal,const int16_t* map,int n,Baseline* state,uint64_t bits)const{
        const auto fit=decode(bits);
        unsigned parts=0;
        for(int i=0;i<count;i++){
            const auto& v=values[i];
            if(v.scale<0 || v.scale>=Parts || v.bone<0 || v.bone>=dc)continue;
            int slot=map[v.bone];
            if(slot<0 || slot>=n)continue;
            parts|=1u<<v.scale;
            state[v.bone].apply(dstLocal+slot*12+8,slot,width(fit,v.scale),v.scale==Skull);
        }
        unsigned mask=controls(parts);
        if(available.load()!=mask)available.store(mask);
    }
    bool apply(float* dstLocal,const int16_t* map,int n,int bones)const{
        if(!dstLocal||!map||n<1||n>2048||dc!=bones||count<12||count>capacity)return false;
        int slots[capacity]{},available=0;
        // A reduced LOD can collapse several helpers to the same transform.
        // Do not apply an ambiguous garment mapping.
        uint64_t used[32]{};
        for(int i=0;i<count;i++){
            const auto& v=values[i];
            if(v.bone<0||v.bone>=bones||(v.width!=4&&v.width!=7))return false;
            const int slot=map[v.bone];
            if(slot>=n)return false;
            slots[i]=slot;
            if(slot>=0){
                if(garment){
                    auto& bits=used[slot/64];
                    const auto bit=uint64_t(1)<<(slot%64);
                    if(bits&bit)return false;
                    bits|=bit;
                }
                ++available;
            }
        }
        if(available<12)return false;
        for(int i=0;i<count;i++)if(slots[i]>=0){
            const auto& v=values[i];
            auto* dest=dstLocal+12*slots[i];
            memcpy(dest,v.data,v.width*sizeof(float));
            if(garment && v.span[0]>0 && v.span[1]>0){
                dest[9]=v.span[0];dest[10]=v.span[1];
            }
        }
        return true;
    }
};
}
