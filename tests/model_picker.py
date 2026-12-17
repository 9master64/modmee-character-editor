"""Exercise F5 picker code against disposable slot catalogues."""
from pathlib import Path
import subprocess
import tempfile
src=Path(__file__).resolve().parents[1]/'source/src'
s=(src/'imported.inc').read_text()
picker=s[s.index('int choice=-1;'):s.index('    if(action!=981')]+'}\n'
picker='namespace row {'+s[s.index('bool lead()'):s.index('bool quiet_world()')]+'}\n'+picker
cpp=r'''
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <cassert>
#include "core/model_list.hpp"
#include "characters/slot_kits.inc"
namespace fs=std::filesystem;
fs::path g_dir=fs::current_path();
int PERSCHAR_LUCIA=1,PERSCHAR_JASON=2,g_cc_who=1,g_who_played=1,sex=1;
bool g_npc_browse=false;int wd_body_sex(){return sex;}
bool picker=false,blocked32[8]{};
modmee::models::Slot library[8];
std::string note,g_cc_note;
struct {bool cross=false;}g_subj;
struct {bool on=false;}g_pe;
struct {int get(){return 1;}}g_host;
namespace modmee::compat { bool models(int){return true;} }
struct {
    bool waiting=false;
    bool pending()const{return waiting;}
    bool busy()const{return waiting;}
    unsigned sequence()const{return 18;}
    void cancel(){waiting=false;}
}importSwitch;
void release(){}
namespace panel {void hide(){}}
void logf(const char*,...){}
uint64_t ms=10000;
uint64_t GetTickCount64(){return ms;}
struct Row{int act,arg;std::string text,value;int transaction=0,pic=-1;};
struct CcView{std::vector<Row> rows;};
void cc_row(CcView& v,int,const std::string& t,int act=0,int arg=0,const std::string& value={},bool=false){
    v.rows.push_back({act,arg,t,value});
}
''' + picker + r'''
int main(){
    auto has=[](int a,int i,const std::string& status=""){
        CcView v;rows(v);
        for(auto& r:v.rows)if(r.act==a && r.arg==i && (status.empty()||status==r.value))return true;
        return false;
    };
    assert(!has(985,0));
    for(int i:{0,2,5}){
        const auto root=folder()/std::to_string(i);
        fs::create_directories(root/"pack");
        for(auto file:{"modmee_people.txt","modmee.log","pack/verified.txt","custom.txt"})
            std::ofstream(root/file)<<"Local|model";
        if(i!=5)std::ofstream(g_dir/("modmee_character_"+std::to_string(i)+".asi"))<<"fixture";
    }
    std::ofstream(folder()/"selected.txt")<<"2 "<<kit32[2];
    ms+=501;assert(has(981,2,"Keep inventory"));
    press(985,0);assert(has(986,0,"Ready")&&has(986,2,"Selected")&&has(986,5,"Check files"));
    auto link=folder()/"0/retry-for.txt";
    std::ofstream(link)<<"2 "<<kit32[2];ms+=501;
    assert(has(986,0,"Selected")&&!has(986,2)&&has(981,0));
    assert(!library[2].ready); // Never try to pre-stage the hidden original.
    library[0].meshes=0;library[2].meshes=3;ms+=501;
    assert(has(986,2,"Selected")&&!has(986,0)&&has(981,2));
    library[0].meshes=library[2].meshes=-1;
    int older[8]={4,6,0,1,-1,-1,-1,5};
    for(int mask=0;mask<256;mask++){
        modmee::models::Slot slots[8];
        for(int i=0;i<8;i++){
            slots[i].installed=true;slots[i].ready=(mask>>i)&1;
            slots[i].meshes=i==4?3:i==2?0:-1;
        }
        int pick=2;
        modmee::models::groupCopies(slots,older,pick);
        assert(pick==((mask&16)?4:(mask&1)?0:2));
        assert(slots[pick].installed);
    }
    puts("PASS verified resident model wins over empty replacement, 256 slot availability masks");
    for(int known=-1;known<=3;++known)for(int used=0;used<=3;++used)
    for(int n=0;n<=3;++n)for(int loaded=0;loaded<=3;++loaded)for(int ref=0;ref<=2;++ref){
        modmee::models::Slot item;
        item.retry=item.ready=true;item.meshes=known;item.reason="waiting";
        const bool pending=item.emptyRequest(n,loaded,used,ref);
        const bool complete=known==0 && n==3 && loaded==3 && ref==1;
        assert(pending==(complete && !used));
        if(pending)assert(item.status(false)=="0 / 3");
        if(complete && used==3)assert(item.meshes==3 && item.reason.empty());
    }
    puts("PASS 960 mesh rechecks including new loads, stale handles and late delivery");
    std::ofstream(link)<<"2 "<<kit32[3];ms+=501;
    assert(has(986,2)&&library[2].ready);
    fs::remove(link);ms+=501;assert(has(986,2));press(986,2);
    press(986,5);assert(choice==2 && !note.empty());
    press(986,0);ms+=501;assert(choice==0&&has(981,0)&&picker&&note.empty());
    importSwitch.waiting=true;
    press(986,2);assert(choice==0&&has(983,0)&&!has(985,0));
    importSwitch.waiting=false;
    blocked32[0]=true;library[0].reason="Previous model still in use";
    ms+=501;assert(!has(981,2)&&choice==0);assert(has(986,0,"Unavailable"));
    press(986,0);assert(choice==0 && note.find("Previous model")!=std::string::npos);
    blocked32[2]=true;ms+=501;assert(has(986,5,"Check files")&&choice==0);
    assert(!has(981,2));g_cc_who=2;assert(!has(985,0));g_who_played=2;assert(!has(985,0));
    sex=2;assert(has(985,0));g_npc_browse=true;assert(!has(985,0));
    g_npc_browse=false;g_pe.on=true;assert(!has(985,0));
    puts("PASS direct model picker, duplicate labels, session choice, missing module, pending, held, exhausted and lead switch");
}
'''
with tempfile.TemporaryDirectory() as d:
    out=Path(d)/'picker'
    subprocess.run(['clang++','-std=c++20','-I',src,'-fsanitize=address,undefined','-x','c++','-','-o',out],
                   input=cpp.encode(),cwd=d,check=True)
    subprocess.run([out],cwd=d,check=True)
