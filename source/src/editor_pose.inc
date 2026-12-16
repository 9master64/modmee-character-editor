// Hold only the current F5 copy. Never pause the world or change entity flags.
// Sample local rotations before the fit and face passes. Only the torso/head
// chain needs locked translations, leaving face offsets and scale live.
#ifndef MODMEE_CHARACTER
namespace model_pose { void pose(uintptr_t); }
#endif
namespace editor_pose {
struct Frame {
    uintptr_t skeleton = 0, part = 0;
    int slots = 0, bones = 0;
    int16_t map[4096]{};
    bool hold_position[2048]{};
    float pose[2048][7]{};
    bool captured = false;

    bool apply(float* local, int n, const int16_t* indices, int count) {
        if (!local || !indices || n <= 0 || n > 2048 || count <= 0 || count > 4096 ||
            n != slots || count != bones || memcmp(map, indices, size_t(count)*sizeof(int16_t)))
            return false;
        for (int i=0; i<n; ++i) {
            const int width = hold_position[i] ? 7 : 4;
            if (!captured) {
                for (int j=0; j<width; ++j)
                    if (!std::isfinite(local[12*i+j])) return false;
                memcpy(pose[i], local+12*i, width*sizeof(float));
            } else {
                memcpy(local+12*i, pose[i], width*sizeof(float));
            }
        }
        captured = true;
        return true;
    }
};
Frame frame;
std::atomic_flag busy = ATOMIC_FLAG_INIT;
std::atomic<uintptr_t> active{0};
uintptr_t actor = 0;  // game thread only
void stop() { active.store(0); }

bool run(uintptr_t sk)
{
    if (!sk || active.load()!=sk || frame.skeleton!=sk ||
        *reinterpret_cast<uintptr_t*>(sk+0x18)!=frame.part) return false;
    const uintptr_t buf=*reinterpret_cast<uintptr_t*>(sk);
    const int n=*reinterpret_cast<int*>(sk+0x1D8);
    const int count=*reinterpret_cast<int*>(sk+0x1D4);
    if (buf<0x10000 || (buf&15) || n!=frame.slots || count!=frame.bones) return false;
    const auto* map=reinterpret_cast<const int16_t*>(buf+size_t(2*n+1)*48);
    const bool replay=frame.captured;
    if (!frame.apply(reinterpret_cast<float*>(buf),n,map,count)) return false;
    if (replay)
        reinterpret_cast<void (*)(uintptr_t)>(g_base+S_SKEL_UPDATE.rva)(sk);
    return true;
}
void pose(uintptr_t sk)
{
#ifndef MODMEE_CHARACTER
    model_pose::pose(sk);
#endif
    if (!sk || active.load()!=sk || busy.test_and_set()) return;
    __try {
        if (!run(sk)) stop();
    } __finally { busy.clear(); }
}

bool start(uintptr_t preview)
{
    StSkel s;
    uintptr_t part=0;
    if (!preview || !st_open(preview,s) || !site_ok(S_SKEL_UPDATE) ||
        !site_ok(S_BONE_ID_TO_IDX) || !rd(s.obj+0x18,part) || part<0x10000 ||
        !st_hook_install().empty()) return false;
    Frame next;
    next.skeleton=s.obj;
    next.part=part;
    next.slots=s.n;
    next.bones=int(s.count);
    if (!safe_read(s.slot_tab(),next.map,s.count*sizeof(int16_t))) return false;
    for (const char* name : {"skel_head","skel_neck1","skel_neck2","skel_spine3","skel_spine2",
                             "skel_spine1","skel_spine0","skel_spine_root","skel_pelvis","skel_root"}) {
        const int bone=un_bone_idx(s.obj,st_bone_id(name));
        if (bone>=0 && bone<next.bones && next.map[bone]>=0 && next.map[bone]<s.n)
            next.hold_position[next.map[bone]]=true;
        else if (!strcmp(name,"skel_head")) return false;
    }
    if (busy.test_and_set()) return false;
    frame=next;
    actor=preview;
    active.store(s.obj);
    busy.clear();
    st_hook_attach();
    return true;
}
} // namespace editor_pose
