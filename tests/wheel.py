"""Replay real wheel request shapes through the production gate, without a game.

Run python3 tests/wheel.py. Simulate the catalogue, native callbacks, streaming
and apply results. Never ship user outfits or game log files.
"""
from pathlib import Path
import subprocess
import tempfile

src = Path(__file__).resolve().parents[1] / "source/src"
gate = (src/"dressgate.inc").read_text()
repair = (src/"story_repair.inc").read_text()
wear = (src/"wear.inc").read_text()
def section(text, first, after):
    start = text.index(first)
    return text[start:text.index(after, start)]

head = (Path(__file__).parent / "story_visibility.cpp").read_text().split("namespace vise")[0]
code = head + r"""
#include <cstring>
#include <unordered_map>
#include <unordered_set>
std::unordered_map<uint32_t,uint32_t> g_wd_slot;
bool g_wd_slots_done=true;
uint32_t g_wd_slot_at=4096;
""" + section(wear, "bool g_wd_refresh =", "void wd_slots_tick(") + r"""
int wd_kind_of(uint32_t h){
    if(h==0x250779e3) return 1;
    if(h==0x29f12aa7) return 10;
    if(h==0x49d8ccb5) return 22;
    if(h==0xe7cf39d5) return 17;
    if(h==0xc69879c5) return 19;
    if(h==0x7c0f552b) return 20;
    if(h==0xabfccb87) return 15;
    if(h==0x0b33daf3) return 17;
    if(h==0xc514d9f1) return 13;
    if(h==0xee3464f3) return 6;
    if(h==0xea01734b) return 20;
    if(h==0xf7c0504c && g_wd_slot.count(h)) return 20;
    return -1;
}
#include "wheel.inc"
constexpr size_t GT_MAX=255;
struct { bool enabled=true,body_meshes=true,dress_gate=true; }g_cfg;
enum class Stage {Ready}; Stage g_stage=Stage::Ready;
enum class OlState {Apply,On};
struct {uint32_t who=PERSCHAR_JASON; List items; bool kill=false; OlState st=OlState::On;}g_ol;
List g_src_items;
bool ol_on(){return true;}
bool ol_busy(){return false;}
bool un_manual_on(){return false;}
bool orig_due_for(uint32_t){return false;}
bool full_pending(uint32_t){return false;}
struct {bool on=false,open=false;}g_cc,g_pe,g_subj;
bool g_bs_on,g_game_cut,g_load_now,g_load_screen,g_gt_test,g_story_manual,
     g_own_back_real,g_ol_back_real,g_ol_backing_real,g_story_editor_hide,g_bs_sv,g_bs_sq;
uint32_t g_who_played,g_cc_who,g_load_over_gen=8,g_wd_gen=9;
double g_now=8;
std::atomic<uint32_t> g_gt_seen_seq{0},g_story_dresses{1},g_outfit_epoch{10};
uintptr_t real_player_ptr(){return 11;}
""" + section(gate,"struct ShowerOutfit {","unsigned activity_layers(") + r"""
bool shower_active(uint32_t who){return g_shower.active(who,11,g_load_over_gen,g_now);}
""" + section(repair,"bool story_saving()", "bool story_model(") + section(gate,"const char* gt_why_not(","bool ol_recovery_wait(") + r"""
wheel::Snapshot g_wheel;
""" + section(gate,"bool wheel_current(","// The played one's set") + r"""
struct WearSet {std::map<int,List> kinds,was;} g_gt_eff, saved;
const WearSet& gt_base_set(uint32_t){return saved;}
""" + section(gate,"const WearSet& gt_main_set(","// A kind picked") + r"""
int g_gt_cur=-1, g_gt_pend=-1, g_gt_done=0, g_gt_me_put=0;
uint32_t g_gt_pend_gen=0;
double g_gt_pend_at=0;
bool g_load_had_screen=false;
""" + section(gate,"struct StoryPending {","uint32_t g_gt_pend_gen") + section(gate,"struct MissedDress {","SRWLOCK g_gt_miss_mx") + r"""
struct GtRegs{uintptr_t rcx=11;int given=-1;};
""" + section(gate,"struct GtGame {","// Pin the actual complete outfit") + r"""
GtOut outfit(const List& items,uint8_t id=0){
    GtOut o;o.look[0]=id;o.want=items;return o;
}
int fit,ready_through=0;
int gt_out_find(const List& w){
    for(int i=0;i<int(g_gt_outs.size());++i) if(g_gt_outs[i].want==w) return i;
    return -1;
}
int gt_out_make(const List& w,void*,uint32_t*){
    int index=int(g_gt_outs.size());g_gt_outs.push_back(outfit(w,uint8_t(index)));return index;
}
int gt_fits_raw(const uint8_t* look,uint64_t,uint64_t*){return look[0]<=ready_through?1:fit;}
void gt_hand(GtRegs* r,const uint8_t* look){r->given=look[0];}
std::string gt_diff(const List&,const List&){return {};}
void gt_say(const char*,...){}
""" + section(gate,"bool wheel_allowed(","void wheel_sample(") + section(gate,"bool wheel_answer(","// One request of the game's to dress") + r"""
struct Ped {bool valid()const{return true;}};
Ped real_player_ped(){return {};}
uint32_t gt_who_of(uintptr_t){return g_who_played;}
// A wheel request must never use the fade exception for scripted outfits.
List capture(Ped){assert(false);return {};}
bool who_fresh(){return true;}
bool game_layers(uint32_t){return false;}
bool gt_same_clothes(const List&,const List&){return false;}
List gt_want(uint32_t,const List&){return {};}
bool accept=true;
int attempts=0,expected_id=1;
bool apply_request(Ped,std::pair<uint64_t,uint64_t> id){
    ++attempts;assert(id.first==uint64_t(expected_id) && id.second==0);return accept;
}
void tick(){
""" + section(gate,"    if (g_gt_pend>=0 && g_story_pending.wheel","    // copies of the played character: gone") + r"""
}
int early=0,leaked=0,finished=0,refused=0,interrupted=0;
void pending(uint32_t who,const List& active,const List& incoming){
    // Start with a saved hat, or a different hat variant chosen on the wheel.
    const Item hat{0x0b33daf3,story_body::base},previous{hat.h,123};
    saved.kinds[17]={hat};
    enum Outcome {Ready,Timeout,Missing,Refusal,Superseded,InvalidToken};
    for(bool prior:{false,true}) for(bool missed:{false,true}){
        for(auto outcome:{Ready,Timeout,Missing,Refusal,Superseded,InvalidToken}){
            auto worn=active;worn.push_back(prior?previous:hat);
            g_wheel={who,8,9,10,11,worn};
            g_wheel_picked=prior;g_wheel_picks=prior?List{previous}:List{};
            g_gt_outs={outfit(worn)};g_gt_pend=-1;
            fit=missed?1:-1;attempts=0;
            const auto before=gt_main_set(who).kinds;
            GtRegs r;
            MissedDress miss{11,who,g_gt_seen_seq.load(),1,10};
            assert(wheel_answer(missed?nullptr:&r,who,incoming,0,missed?&miss:nullptr));
            assert(g_gt_pend==1 && g_story_pending.wheel);
            const bool held=gt_main_set(who).kinds==before;
            fit=1;accept=true;
            switch(outcome){
                case Ready: break;
                case Timeout: fit=-1;g_now+=5.1;break;
                case Missing: fit=0;break;
                case Refusal: accept=false;break;
                case Superseded: ++g_story_dresses;break;
                case InvalidToken: fit=-2;break;
            }
            tick();
            if(outcome==Superseded)--g_story_dresses;
            assert(g_gt_pend==-1 && attempts==(outcome==Ready || outcome==Refusal));
            const auto after=gt_main_set(who).kinds;
            if(!held)++early;
            if(outcome==Ready)assert(after.at(17)==wheel::select(incoming,true));
            else {
                ++refused;
                if(after!=before)++leaked;
            }
            assert(saved.kinds.at(17)==List{hat});
            ++finished;
        }
    }
    // The activity can start between an accepted request and its ready tick.
    enum Interruption {Cutscene,Bed,Wardrobe,Loading};
    for(auto reason:{Cutscene,Bed,Wardrobe,Loading}){
        auto worn=active;worn.push_back(hat);
        g_wheel={who,8,9,10,11,worn};
        g_gt_outs={outfit(worn)};g_gt_pend=-1;
        g_wheel_picked=false;fit=-1;attempts=0;
        GtRegs r;
        assert(wheel_answer(&r,who,incoming,0) && g_gt_pend==1);
        if(reason==Cutscene)g_game_cut=true;
        if(reason==Bed)g_shower.observe(who,11,8,g_now,who==PERSCHAR_JASON?
                                       ShowerOutfit::jason_bed:ShowerOutfit::lucia_bed);
        if(reason==Wardrobe)++g_wd_gen;
        if(reason==Loading)++g_load_over_gen;
        fit=1;tick();
        g_game_cut=false;g_shower={};g_wd_gen=9;g_load_over_gen=8;
        tick();
        assert(!attempts && g_gt_pend==-1 && gt_main_set(who).kinds==saved.kinds);
        ++interrupted;
    }
    saved={};accept=true;
}
// Two callbacks can arrive before the next equipped read. Keep the original
// sample fixed and let the game stream only the newly requested collection.
int reversals=0,ignored=0,changes=0,rolled_back=0,ordinary=0;
void rapid(uint32_t who,const List& active,const List& raw){
    const uint32_t ids[]={0x0b33daf3,0x7c0f552b,0xc69879c5};
    auto row=[&](List items,int mask){
        for(int k=0;k<3;++k)if(mask&(1<<k))items.push_back({ids[k],story_body::base});
        return items;
    };
    if(story_body::own(who,story_body::inspect(raw))){
        // Neither stale work nor a collection with another outfit may turn an
        // unchanged native wardrobe request into a wheel reversal.
        auto previous=row(active,1);
        g_wheel={who,8,9,10,11,active};
        g_gt_outs={outfit(active),outfit(previous,1)};
        g_gt_outs[1].who=who;
        g_gt_cur=0;g_gt_pend=-1;g_wheel_picked=false;fit=1;
        auto unchanged=[&]{
            GtRegs r;
            assert(!wheel_answer(&r,who,raw,0) && r.given==-1);
            ++ordinary;
        };
        unchanged();
        gt_queue_story(1,11,who);++g_story_dresses;
        unchanged(); // scripted request
        g_story_pending.wheel=true;++g_story_dresses;
        unchanged(); // older than the previous callback
        g_gt_pend=-1;g_gt_cur=1;g_wheel_picked=true;
        g_wheel_picks=wheel::select(previous,true);
        g_gt_outs[1].want[0].v=123;
        unchanged(); // same hat, different head
        g_gt_outs[1].want=previous;g_gt_outs[1].who=0;
        unchanged(); // no matching actor
    }
    enum First {Immediate,Loaded,Waiting};
    for(int mask=0;mask<8;++mask)for(int slot=0;slot<3;++slot){
        const int first=mask^(1<<slot);
        const auto initial=row(active,mask);
        for(auto mode:{Immediate,Loaded,Waiting})for(bool undo:{true,false}){
            if(!undo && mode==Waiting)continue;
            g_wheel={who,8,9,10,11,initial};
            g_gt_outs={outfit(initial)};g_gt_cur=0;g_gt_pend=-1;
            g_wheel_picked=false;g_wheel_picks.clear();
            g_story_dresses=1;ready_through=0;expected_id=1;
            GtRegs r;
            fit=mode==Immediate?1:-1;
            assert(wheel_answer(&r,who,row(raw,first),0));
            if(mode==Loaded){fit=1;tick();}
            assert(g_gt_cur==(mode==Waiting?0:1));
            ++g_story_dresses;attempts=0;r.given=-1;
            if(undo){
                ++reversals;
                const bool handled=wheel_answer(&r,who,row(raw,mask),0);
                fit=1;tick();
                if(!handled || r.given!=0 || g_gt_pend!=-1 || attempts ||
                   g_gt_cur!=0 || g_gt_outs.at(0).want!=initial ||
                   !g_wheel_picked || g_wheel_picks!=wheel::select(initial,true))++ignored;
            }else{
                const int second=first^(1<<((slot+1)%3));
                ready_through=1;fit=-1;expected_id=2;
                assert(wheel_answer(&r,who,row(raw,second),0) && g_gt_pend==2);
                ++changes;
                if(r.given!=1 || g_gt_outs.at(1).want!=row(active,first))++rolled_back;
                fit=1;tick();
                assert(attempts==1 && g_gt_cur==2 && g_gt_outs.at(2).want==row(active,second));
            }
        }
    }
    ready_through=0;expected_id=1;g_story_dresses=1;fit=1;
}
void replay(){
    using namespace story_body;
    const Item shirt{0x250779e3,base},pants{0x29f12aa7,base},chain{0x49d8ccb5,base};
    const List male{{0xcfc08679,base},{0x3cd54088,base},{0x0eafad52,base}};
    const List female{{0x9ab7ebb0,base},{0x6675a3a8,base},{0x06bed6f8,base}};
    const uint32_t ids[]={0x0b33daf3,0x7c0f552b,0xc69879c5};
    int scenarios=0, guards=0;
    for(auto who:{PERSCHAR_JASON,PERSCHAR_LUCIA}) for(const auto& donor:{male,female}) {
        g_who_played=g_cc_who=who;
        g_ol.items=g_src_items=donor;
        List active=donor;
        active.insert(active.end(),{shirt,pants,chain});
        assert(story_ok(who,active));
        for(int kind=0;kind<3;kind++){
            List raw{pants,chain,shirt};
            auto add=[&](const auto& parts){for(auto p:parts)
                if(kind!=2||!essential(p.place))raw.push_back({p.h,p.variant});};
            if((who==PERSCHAR_JASON)==(kind==0)) add(jason); else add(lucia);
            rapid(who,active,raw);
            for(int mask=0;mask<8;++mask) for(int slot=0;slot<3;++slot) for(int style=0;style<2;++style){
                if(style && !(mask&(1<<slot)))continue;
                auto worn=active,request=raw,expected=active;
                for(int k=0;k<3;++k){
                    const bool on=mask&(1<<k);
                    if(on)worn.push_back({ids[k],base});
                    if(k==slot ? (!on||style) : on){
                        Item x{ids[k],k==slot && style ? 0x1e2f0834u : base};
                        expected.push_back(x);request.push_back(x);
                    }
                }
                for(int mode:{1,-1,2}){
                    fit=mode==2?1:mode;
                    g_wheel={who,8,9,10,11,worn};
                    g_gt_outs={outfit(worn)};g_gt_pend=-1;
                    g_wheel_picked=false;g_wheel_picks.clear();
                    GtRegs r;
                    MissedDress miss{11,who,g_gt_seen_seq.load(),1,10};
                    if(mode==2)assert(wheel_answer(nullptr,who,request,0,&miss));
                    else assert(wheel_answer(&r,who,request,0));
                    const int result=mode==1?r.given:g_gt_pend;
                    assert(result==1 && g_gt_outs.at(result).want==expected);
                    if(mode==-1)assert(r.given==0 && g_gt_outs[0].want==worn);
                    if(mode!=1){
                        assert(g_story_pending.wheel && g_story_pending.current(11,who,8,9,1,false));
                        fit=1;attempts=0;tick();
                        assert(attempts==1 && g_gt_cur==1 && g_gt_pend==-1);
                    }
                    assert(g_wheel_picked && g_wheel_picks==wheel::select(expected,true));
                    assert(story_ok(who,expected) && !foreign_anatomy(who,expected));
                    ++scenarios;
                }
            }
        }
        List incoming{pants,chain,shirt,{ids[0],456},{who==PERSCHAR_JASON?0x9a20772du:0x1ffa54dcu,base}};
        pending(who,active,incoming);
        g_wheel={who,8,9,10,11,active};
        auto blocked=[&](uintptr_t actor=11){
            GtRegs r{actor};g_gt_pend=-1;g_gt_outs={outfit(active)};
            assert(!wheel_answer(&r,who,incoming,0) && r.given==-1 && g_gt_pend==-1);
            ++guards;
        };
        for(bool* flag:{&g_game_cut,&g_load_now,&g_load_screen,&g_cc.open,&g_pe.on,&g_subj.on,
             &g_bs_on,&g_bs_sv,&g_bs_sq,&g_story_manual,&g_own_back_real,&g_story_editor_hide}){
            *flag=true;blocked();*flag=false;
        }
        blocked(12);
        for(auto slot:{ShowerOutfit::key,who==PERSCHAR_JASON?ShowerOutfit::jason_bed:ShowerOutfit::lucia_bed}){
            g_shower.observe(who,11,8,g_now,slot);blocked();g_shower={};
        }
        incoming[0].v=123;blocked();incoming[0].v=base;
        incoming.push_back({0x7998a2d4,base});blocked();incoming.pop_back();
        incoming.push_back({zt::CHILD_ITEMS[0],base});blocked();incoming.pop_back();
        ++g_load_over_gen;blocked();--g_load_over_gen;
        ++g_wd_gen;blocked();--g_wd_gen;
        ++g_outfit_epoch;blocked();--g_outfit_epoch;
        MissedDress old{11,who,0,0,10};
        assert(!wheel_answer(nullptr,who,incoming,0,&old));
    }
    const Item glasses{0xf7c0504c,base};
    assert(!wheel::accessory(glasses));
    wd_refresh_equipped({glasses});assert(g_wd_refresh && g_wd_slot_at==0);
    g_wd_slot[glasses.h]=0xaa762282;g_wd_refresh=false;
    assert(wheel::accessory(glasses));
    wd_refresh_equipped({glasses});assert(!g_wd_refresh);
    fprintf(stderr,"%d/%d selections changed before apply, %d/%d failed or cancelled changes persisted\n",
            early,finished,leaked,refused);
    assert(!early && !leaked);
    fprintf(stderr,"%d/%d rapid reversals missed, %d/%d extra changes reverted the first pick while loading\n",
            ignored,reversals,rolled_back,changes);
    assert(!ignored && !rolled_back);
    printf("PASS %d unchanged wardrobe requests left to the game\n",ordinary);
    printf("PASS %d queued changes interrupted by cutscene, sleep, wardrobe edit or load\n",interrupted);
    printf("PASS %d wheel requests across both protagonists and both donor bodies, %d blocked transitions, late slots\n",scenarios,guards);
}
int main(){
    replay();
    using namespace story_body;
    const List source{{0xc98dae8b,base},{0x8c352341,base},{0x6326fdcb,base}};
    const Item shirt{0x250779e3,0x4d27f6a9},pants{0x29f12aa7,base},chain{0x49d8ccb5,base};
    List before=source;
    before.insert(before.end(),{shirt,pants,chain});
    int count=0;
    for(auto who:{PERSCHAR_JASON,PERSCHAR_LUCIA}){
        wheel::Snapshot snap{who,8,9,10,11,before};
        assert(snap.matches(who,11,8,9,10));
        assert(!snap.matches(who,12,8,9,10) && !snap.matches(who,11,7,9,10));
        assert(!snap.matches(who,11,8,8,10) && !snap.matches(who,11,8,9,11));
        assert(!snap.matches(who==PERSCHAR_LUCIA?PERSCHAR_JASON:PERSCHAR_LUCIA,11,8,9,10));
        List game{pants,shirt,chain};
        for(auto p:jason) if(who==PERSCHAR_LUCIA || !essential(p.place)) game.push_back({p.h,p.variant});
        if(who==PERSCHAR_JASON) game.push_back({0x9a20772d,base});
        assert(inspect(game).mixed(who));
        for(auto h:{0xe7cf39d5u,0xc69879c5u,0x7c0f552bu}){
            game.push_back({h,base});
            auto on=wheel::compose(before,game);
            assert(on.size()==before.size()+1 && on.back()==game.back());
            assert(selected(inspect(on),on,source,true,who) && !foreign_anatomy(who,on));
            game.back().v=0x12345678;
            auto change=wheel::compose(on,game);
            assert(change.size()==on.size() && change.back()==game.back());
            game.pop_back();
            assert(wheel::compose(change,game)==before);
            count+=3;
        }
        game[1].v=base;
        assert(wheel::compose(before,game).empty());
        game[1]=shirt;
        game.push_back({zt::CHILD_ITEMS[0],base});
        assert(wheel::compose(before,game).empty());
        assert(wheel::compose(source,source).empty());
    }
    const Item shoes{0xabfccb87,0x1e2f0834}, hat{0x0b33daf3,base};
    List switched{{0xc514d9f1,base},{0xee3464f3,base},{0xea01734b,base}};
    auto request=switched;
    switched.insert(switched.end(),source.begin(),source.end());
    request.insert(request.end(),{{0x9a20772d,base},shoes,hat});
    assert(wheel::compose(switched,request).empty());
    auto cap=wheel::compose(switched,request,true);
    assert(cap.size()==switched.size()+1 && contains(cap,hat.h) && !contains(cap,shoes.h));
    assert(selected(inspect(cap),cap,source,true,PERSCHAR_JASON));
    request[0].v=42;
    assert(wheel::compose(switched,request,true).empty());
    request[0].v=base;
    switched.push_back({shoes.h,base});
    assert(wheel::compose(switched,request,true).empty());
    printf("PASS %d hat/mask/glasses changes, actor, load, set, reset and clothing guards\n",count);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "wheel"
    subprocess.run(["clang++","-std=c++20","-O0","-fsanitize=address,undefined",
                    "-I",src,"-x","c++","-","-o",exe],input=code,text=True,check=True)
    subprocess.run([exe],check=True)
