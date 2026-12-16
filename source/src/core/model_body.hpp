#pragma once
#include "model_motion.hpp"
#include "body_finish.hpp"
namespace modmee::motion {
// The first page is the overall fit. Two more pages carry individual
// regions in the order of the F5 fat pairs and muscle array.
// The last page matches the nine F5 proportions and adds torso depth.
using Body=std::array<int,40>;
enum Region { Back,Belly,Glutes,LowerLeg,Pecs,LowerArm,Pelvis,Shoulders,UpperLeg,UpperArm };
inline constexpr const char* regions[]={"Back","Belly","Butt","Calves","Chest","Forearms","Hips","Shoulders","Thighs","Upper arms"};
constexpr int kind(int i){return i<10?i:i/10;}
constexpr int bottom(int i){return i>=30?-25:low(kind(i));}
constexpr int top(int i){return i>=30?35:high(kind(i));}
inline void set(Body& v,int i,int n){
    v[i]=std::clamp(n,bottom(i),top(i));
    if(i==Fat||i==Muscle)std::fill_n(v.begin()+10*i,10,v[i]);
    if(i>=10 && i<30){
        int sum=0;
        for(int k=0;k<10;k++)sum+=v[10*(i/10)+k];
        v[i/10]=int(std::lround(sum*.1));
    }
}
template<class Pairs,class MuscleIds,class Read>
Body capture_body(const Pairs& pairs,const MuscleIds& muscles,Read value){
    Body v{};
    // Fold adjacent native controls into a single continuous region.
    constexpr int region[]={Back,Belly,Glutes,LowerLeg,Pecs,LowerArm,Pelvis,Belly,Shoulders,Shoulders,UpperLeg,UpperArm,UpperArm,UpperArm};
    int j=0;
    for(const auto& p:pairs)if(p.fat && j<12){
        const int r=region[j++];
        const float f=value(p.m,p.l);
        if(std::isfinite(f)&&std::abs(f)<=4 && std::abs(f*20)>std::abs(v[10+r]))set(v,10+r,int(std::round(f*20)));
    }
    j=0;
    for(auto id:muscles)if(j<14){
        const int r=region[j++];
        const float m=value(id,0);
        if(std::isfinite(m)&&std::abs(m)<=4 && std::abs(m*20)>std::abs(v[20+r]))set(v,20+r,int(std::round(m*20)));
    }
    return v;
}
inline uint64_t rig(const Body& v){
    Shape bones{};
    std::copy(v.begin()+Torso,v.begin()+Controls,bones.begin()+Torso);
    return encode(bones);
}
// Continuous displacement in neutral FR1 model coordinates. A point at a
// material seam receives the same displacement on either surface. All
// layers use the same field. Never move joints or change skinning weights.
inline void deform(const Body& v,double* p){
    auto ramp=[](double a,double b,double x){
        double t=std::clamp((x-a)/(b-a),0.,1.);
        return t*t*(3-2*t);
    };
    const double x=p[0],y=p[1],z=p[2],a=std::abs(x);
    if(z>=.505||z<=-.925||a>=.49)return;
    const double side=x<0?-1.:1.;
    double dx=0,dy=0;
    auto field=[&](int region,double blend,double cx,double cy,double sx,double sy){
        if(blend<=0)return;
        double f=v[10+region]*.05,m=v[20+region]*.05,w=v[Weight]*.05;
        double fx=.10*w+.15*f+sx*m,fy=.10*w+.18*f+sy*m;
        dx+=blend*(x-side*cx)*fx;
        dy+=blend*(y-cy)*fy;
    };
    double front=1-ramp(-.05,.04,y);
    double body=ramp(-.30,-.12,z)*(1-ramp(.39,.505,z))*(1-ramp(.16,.265,a));
    double chest=ramp(.12,.29,z),hip=1-ramp(-.065,.08,z);
    double shoulder=ramp(.30,.42,z)*ramp(.055,.16,a);
    field(Shoulders,body*shoulder,0,0,.16,.075);
    body*=1-shoulder;
    field(Back,body*(1-hip)*(1-front),0,0,.11,.14);
    field(Pecs,body*chest*front,0,0,.08,.16);
    field(Belly,body*(1-chest)*(1-hip)*front,0,0,.04,.055);
    field(Pelvis,body*hip*(.4+.6*front),0,0,.10,.06);
    field(Glutes,body*hip*.6*(1-front),0,0,.09,.19);
    double leg=ramp(-.925,-.72,z)*(1-ramp(-.30,-.12,z))*(1-ramp(.20,.29,a))*ramp(.0,.045,a);
    double knee=ramp(-.59,-.42,z);
    field(UpperLeg,leg*knee,.105,-.01,.15,.13);
    field(LowerLeg,leg*(1-knee),.12,.015,.13,.15);
    double elbow=ramp(.285,.37,a),line=.54-.92*a;
    double arm=ramp(.17,.245,a)*(1-ramp(.405,.49,a))*(1-ramp(.08,.18,std::abs(z-line)));
    field(UpperArm,arm*(1-elbow),a,.0,.0,.19);
    field(LowerArm,arm*elbow,a,-.045,.0,.135);
    const int right=x<0?1:0;
    const double waist=v[30]*.01*ramp(.015,.11,z)*(1-ramp(.155,.26,z));
    const double hips=v[31+right]*.01*hip;
    const double bust=v[37+right]*.01*chest*front*ramp(0,.065,a);
    const double limb=.01*(v[33+right]*knee+v[35+right]*(1-knee));
    dx+=body*(x*(waist+hips)+bust*(x-side*.09))+leg*limb*(x-side*.105);
    dy+=body*y*(waist+hips+bust+.01*v[39])+leg*limb*(y+.01*knee);
    p[0]+=std::clamp(dx,-.045,.045);
    p[1]+=std::clamp(dy,-.055,.055);
}
}
