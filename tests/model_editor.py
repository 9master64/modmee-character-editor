"""Replay the live model editor without a game window. Stub only platform IO."""
from pathlib import Path
import subprocess
import tempfile

src=Path(__file__).resolve().parents[1]/'source/src'
code=r"""
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <atomic>
#include <mutex>
#include "core/model_body.hpp"
#include "core/model_list.hpp"
#include "core/panel.hpp"
#include "core/view.hpp"
#include "appearance_session.hpp"
using HWND=int;
using DWORD=unsigned;
constexpr int WM_NULL=0,VK_ESCAPE=1,VK_UP=2,VK_DOWN=3,VK_LEFT=4,VK_RIGHT=5,VK_RETURN=6;
constexpr int GENERIC_WRITE=0,CREATE_NEW=0,FILE_ATTRIBUTE_NORMAL=0,MOVEFILE_REPLACE_EXISTING=1,MOVEFILE_WRITE_THROUGH=2;
constexpr FILE* INVALID_HANDLE_VALUE=nullptr;
FILE* CreateFileW(const wchar_t* name,int,int,void*,int,int,void*){return fopen(std::filesystem::path(name).c_str(),"wbx");}
bool WriteFile(FILE* f,const char* data,DWORD len,DWORD* written,void*){*written=fwrite(data,1,len,f);return *written==len;}
bool FlushFileBuffers(FILE*f){return !fflush(f);}
void CloseHandle(FILE*f){fclose(f);}
bool MoveFileExW(const wchar_t* tmp,const char* dest,int){return !rename(std::filesystem::path(tmp).c_str(),dest);}
void DeleteFileW(const wchar_t* name){std::filesystem::remove(name);}
void PostMessageW(int,int,int,int){}
struct CcKey{} g_story_key;
int key=0;
bool cc_key(int n,CcKey&,bool){if(n==key){key=0;return true;}return false;}
std::atomic<int> g_cc_wnd{0};
struct {std::mutex mx;std::vector<CcEv> ev;CcView view;} g_ccui;
struct {int editor_vk=7;}g_cfg;
namespace visual{
struct {uintptr_t model=65;int lead=1;bool hidden=true;}view;
int exits=0;
bool live(){return view.model!=0;}
void leave(const char*){exits++;view.model=0;}
}
std::filesystem::path folder(){return std::filesystem::current_path();}
int bank=2,g_load_over_gen=7,PERSCHAR_LUCIA=1,PERSCHAR_JASON=2;
bool editAfterLoad=true,g_load_black=false,g_load_screen=false,g_bs_sq=false,g_bs_sv=false;
double g_now=0;
struct {double t;int gen,who,key;}g_story_open;
bool in_load(){return false;}bool gameFront(){return true;}
modmee::models::Slot library[8];
modmee::motion::Body leadBody{};
void reset_model_mesh(){}
namespace model_mesh{
bool accepted=true;
bool hasBody(const modmee::motion::Body& b){return b[1]||b[2]||b[0];}
bool preview(const modmee::motion::Body&,int){return accepted;}
}
#include "characters/model_editor.inc"
void click(int i,uint64_t s=0){
 auto b=modmee::panel::edit_button(i,.75f);
 assert(modmee::panel::edit_hit(b.x+b.w/2,b.y+b.h/2,.75f)==i);
 CcEv e{editor_input::ModelEdit,i};assert(e.bind(g_ccui.view));if(s)e.view_session=s;
 g_ccui.ev.push_back(e);studio::update();
}
int main(){
 using namespace studio;
 auto path=folder()/"2/kits/additem-arm3-f/manifest.txt";
 std::filesystem::create_directories(path.parent_path());
 std::ofstream(path)<<"first";
 update();assert(session&&g_ccui.view.model_edit);
 modmee::motion::available=1023;
 for(int i=0;i<20;i++){click(i);assert(shape[i/2]==(i%2?0:-1));}
 for(int i=0;i<10;i++){
    click(i+24);assert(shape[i]==fit::low(i));click(20);assert(shape[i]==0);
 }
 click(7);click(22);assert(read(shape)&&shape[3]==1);
 auto first=session;
 for(int i=0;i<300;i++){
   key=7;update();assert(!session&&visual::live()&&!g_ccui.view.open);
   key=7;update();assert(session&&visual::live()&&g_ccui.view.model_edit);
 }
 click(7,first);assert(shape[3]==1);
 click(21);assert(shape[3]==0);click(20);assert(shape[3]==1);
 key=VK_LEFT;update();assert(shape[0]==-1);
 for(int i=0;i<50;i++)click(0);
 assert(shape[0]==-20);
 modmee::motion::available=0;click(7);assert(shape[3]==1);
 model_mesh::accepted=false;click(1);assert(shape[0]==-20);
 model_mesh::accepted=true;
 auto old=session;click(34);assert(page==1);
 click(1,old);assert(shape[10]==0);
 for(int i=0;i<10;i++){click(2*i+1);assert(shape[10+i]==1);}
 assert(shape[1]==1);click(34);assert(page==2);
 for(int i=0;i<10;i++){click(2*i);assert(shape[20+i]==-1);}
 assert(shape[2]==-1);click(34);assert(page==3);
 for(int i=0;i<10;i++){click(2*i+1);assert(shape[30+i]==1);}
 click(34);assert(page==0);
 fit::set(leadBody,1,9);fit::set(leadBody,2,7);
 click(35);assert(shape[1]==9&&shape[2]==7&&shape[3]==1&&shape[15]==9&&shape[26]==7);
 click(20);assert(shape[1]==1&&shape[2]==-1);
 g_load_black=true;update();assert(!session);g_load_black=false;
 end();update();assert(shape[0]==0&&shape[3]==1);
 end();visual::view.lead=2;update();assert(shape[1]==9&&shape[3]==0&&shape[2]==7);
 key=7;update();click(3);click(22);assert(shape[1]==10&&read(shape));
 end();visual::view.lead=1;update();assert(shape[1]==0&&shape[3]==1);
 std::ofstream(path)<<"replacement";assert(!save());end();update();assert(shape[3]==0);
 key=7;update();g_bs_sq=true;click(23);assert(visual::live());g_bs_sq=false;
 click(23);assert(!visual::live()&&visual::exits==1&&!session&&!g_ccui.view.open);
 assert(g_story_open.who==1);
 visual::view.model=77;visual::view.lead=2;editAfterLoad=true;update();click(23);assert(g_story_open.who==2);
 puts("PASS 300 F5 cycles, all 36 targets, four pages, both lead saves and returns, stale events, undo, fit persistence, replaced model and explicit return");
}
"""
with tempfile.TemporaryDirectory() as d:
    exe=Path(d)/'studio'
    subprocess.run(['clang++','-std=c++20','-O1','-I',src,'-x','c++','-fsanitize=address,undefined',
                    '-fno-sanitize-recover=all','-','-o',exe],input=code.encode(),check=True)
    subprocess.run([exe],check=True,cwd=d)
