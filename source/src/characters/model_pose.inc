// Mirror local rotations from the active lead into the disposable rendered model only.
// The destination uses the FR1 rig. Always resolve each side by bone ID, since
// FR1 and story LODs can reassign slots independently during one animation.
namespace model_pose {
using modmee::motion::Mapping;
using modmee::motion::Motion;
using modmee::motion::capacity;
struct Link : Mapping {
    int layerKind=-1,depth=1;
    bool add(const StSkel& a,const StSkel& b,const char* name,bool pos=false,float clearance=0,float ease=0){
        const auto id=st_bone_id(name);
        int i=un_bone_idx(a.obj,id),j=un_bone_idx(b.obj,id);
        if(i<0||i>=sc||j<0||j>=dc||count==capacity)return false;
        for(int k=0;k<count;k++)if(joint[k].target==j)return true;
        const int group=modmee::motion::scale_group(name);
        if(layerKind>=0 && layerKind<=5){
            namespace motion=modmee::motion;
            if(group==motion::Arm)ease=.10f;
            if(group==motion::Forearm)ease=.05f;
            if(group==motion::Chest)ease=.06f;
            if(group==motion::Middle)ease=.035f;
            if(!strncmp(name,"skel_",5) && (strstr(name,"spine") || strstr(name,"clavicle") ||
               strstr(name,"upperarm") || strstr(name,"forearm")))pos=true;
        }
        if(garment && ((layerKind>=10 && layerKind<=14) || layerKind==8 || layerKind==9)){
            namespace motion=modmee::motion;
            if(group==motion::Leg || group==motion::Middle)ease=.04f;
            if(group==motion::Calf)ease=.03f;
        }
        if(garment){
            // A tee between a dress and an open shirt uses half the regular
            // clearance. Expand successive shells from the source, never cumulatively.
            float factor=(layerKind==0 && depth==1)?.50f:1.f+.24f*(depth-1);
            clearance*=factor;ease*=factor;
        }
        joint[count++]={i,j,pos,group,clearance,ease};return true;
    }
    bool bind(const StSkel& a,const StSkel& b){
        if(!a.obj||!b.obj||a.obj==b.obj||!a.n||!b.n||a.count>4096||b.count>4096)return false;
        src=a.obj;dst=b.obj;sc=int(a.count);dc=int(b.count);count=0;
        if(!rd(a.obj+0x18,sourcePart)||!rd(b.obj+0x18,part)||!part||!sourcePart)return false;
        add(a,b,"skel_root",true);
        if(!add(a,b,"skel_pelvis",true)||!add(a,b,"skel_head")||
           !add(a,b,"skel_l_upperarm")||!add(a,b,"skel_r_upperarm")||
           !add(a,b,"skel_l_thigh")||!add(a,b,"skel_r_thigh"))return false;
        for(auto* name:{"skel_spine_root","skel_spine0","skel_spine1","skel_spine2","skel_spine3",
            "skel_spine4","skel_spine5","skel_neck1","skel_neck2","bm_spine_root","bm_spine0",
            "bm_spine1","bm_spine2","bm_spine3","bm_spine4","bm_spine5","bm_neck1","bm_neck2","bm_head"})
            add(a,b,name);
        for(auto* side:{"l","r"}){
            char name[56]{};
            for(auto* group:{"skel","bm"})for(auto* bone:{"clavicle","upperarm","forearm","hand","thigh","calf","foot","toe0","toe1"}){
                snprintf(name,sizeof name,"%s_%s_%s",group,side,bone);add(a,b,name);
            }
            for(int i=0;i<5;i++)for(int j=0;j<3;j++){
                snprintf(name,sizeof name,"skel_%s_finger%d%d",side,i,j);
                add(a,b,name);
            }
        }
        if(layerKind>=0 && layerKind<=5){
            const int original=count;
            // Fit the outer garment to the lead's own moving torso, including
            // body edits. No shared vertex buffers or player scales are edited.
            for(const auto& bone:CF_BONES){
                if(!strncmp(bone.name,"gm_u01_",7) && bone.grp!=3){
                    const float gap=bone.grp==0?.022f:bone.grp==4?.014f:bone.grp==1?.012f:.008f;
                    add(a,b,bone.name,true,gap);
                }else if(!strncmp(bone.name,"bm_stomach",10) || !strcmp(bone.name,"bm_l_breast") || !strcmp(bone.name,"bm_r_breast"))
                    add(a,b,bone.name,true,0,.055f);
            }
            logf("fabric: upper fit %d matched helpers for category %d",count-original,layerKind);
        }
        return count>=16;
    }
};
struct Channel {
// A source callback only reads its own skeleton. Publish a complete pose,
// then release the mailbox before updating the copy. The game can dispatch
// source and copy concurrently. Never wait for another animation job.
std::atomic_flag lock=ATOMIC_FLAG_INIT, rendering=ATOMIC_FLAG_INIT;
std::atomic<uintptr_t> active{0},watch{0};
std::atomic<unsigned> count{0},faults{0},captures{0},repeats{0},fallbacks{0};
std::atomic<unsigned> generation{0};
Motion frame,endpoint;          // accessed only under rendering
unsigned heldFrames=0,halfIntervals=0;
std::atomic<unsigned> interpolated{0};
Motion published;               // accessed only under lock
Link links,callbackLinks;        // script thread, mailbox respectively
unsigned frameGen=0,serial=0,lastSerial=0;
std::atomic<uintptr_t> fittedSource{0};
void stop(){fittedSource.store(0);watch.store(0);active.store(0);++generation;}
bool captureSource(uintptr_t obj){
    if(!obj||watch.load()!=obj||callbackLinks.src!=obj||active.load()!=callbackLinks.dst||
       *reinterpret_cast<uintptr_t*>(obj+0x18)!=callbackLinks.sourcePart)return false;
    const auto buf=*reinterpret_cast<uintptr_t*>(obj);
    const int n=*reinterpret_cast<int*>(obj+0x1D8);
    const int bones=*reinterpret_cast<int*>(obj+0x1D4);
    if(buf<0x10000||(buf&15)||n<1||n>2048||bones<1||bones>4096||bones!=callbackLinks.sc)return false;
    const auto* map=reinterpret_cast<const int16_t*>(buf+size_t(2*n+1)*48);
    Motion next;
    if(!next.sample(callbackLinks,map,n,reinterpret_cast<const float*>(buf)))return false;
    published=next;++serial;++captures;
    return true;
}
bool consume(uintptr_t obj){
    const unsigned gen=generation.load();
    if(!obj||active.load()!=obj)return false;
    bool fresh=false,consecutive=false;
    if(!lock.test_and_set()){
        if(published.dst==obj && (gen!=frameGen||serial!=lastSerial)){
            consecutive=gen==frameGen && serial==lastSerial+1 && endpoint.dst==obj;
            endpoint=published;frameGen=gen;lastSerial=serial;fresh=true;
        }
        lock.clear();
    }
    if(!fresh){
        ++repeats;
        if(heldFrames<3)++heldFrames;
        frame=endpoint;
    }else{
        // With a hidden driver, the game sometimes supplies every second
        // pose. Require repeated evidence before adding one frame of delay.
        if(consecutive && heldFrames==1)halfIntervals=std::min(3u,halfIntervals+1);
        else halfIntervals=0;
        heldFrames=0;
        if(halfIntervals>=2){
            Motion mid;
            if(mid.between(frame,endpoint)){frame=mid;++interpolated;}
            else frame=endpoint;
        }else frame=endpoint;
    }
    return frameGen==gen&&frame.dst==obj&&gen==generation.load()&&active.load()==obj;
}
modmee::motion::Baseline state[4096]{};
unsigned appliedGen=~0u;
bool run(uintptr_t obj){
    if(!obj||obj!=active.load()||obj!=frame.dst||*reinterpret_cast<uintptr_t*>(obj+0x18)!=frame.part)return false;
    auto buf=*reinterpret_cast<uintptr_t*>(obj);
    int n=*reinterpret_cast<int*>(obj+0x1D8);
    int bones=*reinterpret_cast<int*>(obj+0x1D4);
    if(buf<0x10000||(buf&15)||n<=0||n>2048||bones!=frame.dc)return false;
    const auto* map=reinterpret_cast<const int16_t*>(buf+size_t(2*n+1)*48);
    if(!frame.apply(reinterpret_cast<float*>(buf),map,n,bones))return false;
    // Only the visual model receives adjustments, after the verified pose.
    // The script thread publishes the rig values as one atomic snapshot.
    if(appliedGen!=frameGen){
        for(auto& s:state)s.slot=-1;
        appliedGen=frameGen;
    }
    if(!frame.garment && bones<=4096)frame.shape(reinterpret_cast<float*>(buf),map,n,state,modmee::motion::adjustment.load());
    reinterpret_cast<void (*)(uintptr_t)>(g_base+S_SKEL_UPDATE.rva)(obj);
    return true;
}
// The garment source is sampled after the usual body and clothing
// adjustments. Imported models keep the original capture order.
void transfer(uintptr_t obj){
    if(!obj)return;
    if(obj==watch.load()){
        if(lock.test_and_set())return;
        __try {
            __try {captureSource(obj);}
            __except(EXCEPTION_EXECUTE_HANDLER){stop();++faults;}
        } __finally {lock.clear();}
        return;
    }
    if(obj!=active.load()||rendering.test_and_set())return;
    __try {
        __try { if(consume(obj)&&run(obj))++count;else ++faults; }
        __except(EXCEPTION_EXECUTE_HANDLER) {stop();++faults;}
    } __finally {rendering.clear();}
}
void pose(uintptr_t obj){if(obj!=fittedSource.load())transfer(obj);}
void afterFit(uintptr_t obj){if(obj==fittedSource.load())transfer(obj);}
unsigned seen=0;
uint64_t lastCapture=0;
bool sample(uintptr_t source,uintptr_t model,int layerKind=-1,int depth=1){
    const bool wardrobe=layerKind>=0;
    StSkel a{},b{};
    const bool preview=wardrobe && g_cc.open && g_subj.on && !g_subj.cross && !g_pe.on &&
                       source==g_subj.ptr && g_editor_peds.count(source) && g_editor_peds.count(model);
    if(!source||!model||model==source||model==real_player_ptr()||(!preview && source!=real_player_ptr())||
       !st_open(source,a)||!st_open(model,b)||a.obj==b.obj||a.buf==b.buf)return false;
    uintptr_t s=0,d=0,buf=0;
    if(!rd(a.obj+0x18,s)||!rd(b.obj+0x18,d))return false;

    if(links.garment!=wardrobe || links.layerKind!=layerKind || links.depth!=depth || links.src!=a.obj||links.dst!=b.obj||links.sourcePart!=s||links.part!=d||
       links.sc!=int(a.count)||links.dc!=int(b.count)){
        stop();
        Link next;
        next.garment=wardrobe;next.layerKind=layerKind;next.depth=depth;
        if(!next.bind(a,b))return false;
        links=next;
        logf("MODEL joints=%d player=%u model=%u",links.count,a.count,b.count);
    }
    // Seed once or if the game suppresses callbacks on a hidden player.
    // Never replace a new animation sample with an older script-tick copy.
    const auto now=GetTickCount64();
    const unsigned before=captures.load();
    const bool bound=active.load()==b.obj&&watch.load()==a.obj;
    if(bound){
        if(seen!=before){seen=before;lastCapture=now;}
        if(now-lastCapture<120)return true;
    }
    static int16_t map[4096];
    static float local[2048*12];
    int slots=0;
    if(!safe_read(a.slot_tab(),map,size_t(a.count)*2)||!safe_read(a.buf,local,size_t(a.n)*48)||
       !rd(a.obj,buf)||buf!=a.buf||!rd(a.obj+0x1D8,slots)||slots!=a.n)return false;
    Motion next;
    if(!next.sample(links,map,a.n,local))return false;
    if(lock.test_and_set())return active.load()==b.obj;
    if(!bound||before==captures.load()){
        if(!bound){callbackLinks=links;lastCapture=now;seen=before;}
        else ++fallbacks;
        published=next;++serial;
        fittedSource.store(wardrobe?a.obj:0);active.store(b.obj);watch.store(a.obj);
    }
    lock.clear();
    return true;
}
};
Channel body,clothes[WdOuter::limit];
auto& count=body.count;
auto& faults=body.faults;
auto& interpolated=body.interpolated;
auto& captures=body.captures;
auto& repeats=body.repeats;
auto& fallbacks=body.fallbacks;
void stop(){body.stop();}
bool sample(uintptr_t source,uintptr_t model){return body.sample(source,model);}
void pose(uintptr_t obj){
    body.pose(obj);
    for(auto& c:clothes)if(c.active.load(std::memory_order_relaxed)==obj)c.pose(obj);
}
void afterFit(uintptr_t obj){
    for(auto& c:clothes)if(c.fittedSource.load(std::memory_order_relaxed)==obj)c.afterFit(obj);
}
}
