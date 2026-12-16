"""Replay the imported mesh edits using local memory and real packed positions."""
import os
from pathlib import Path
import subprocess
import tempfile

src=Path(__file__).resolve().parents[1]/'source/src'
def part(name,start,end):
    s=(src/name).read_text()
    i=s.index(start)
    return s[i:s.index(end,i)]

code=r'''
#include <cassert>
#include <filesystem>
#include <fstream>
#include <map>
#include <unordered_set>
#include <vector>
#include <cstdio>
#include "core/model_body.hpp"
#include "characters/slot_kits.inc"
using namespace modmee::motion;
using namespace std::filesystem;
std::vector<unsigned char> storage[3];
int bank=4,writes=0;
unsigned importedKit=kit32[4],WD_BASE=1;
bool g_bs_sv=false,g_bs_sq=false,g_load_screen=false,g_load_black=false;
bool in_load(){return false;}
path folder(){return current_path();}
void logf(const char*,...){}
namespace visual {
struct View{uintptr_t model=99;int copy=5;}view;
bool live(){return true;}bool ours(View){return true;}bool original(View){return true;}
}
struct Item{unsigned h,v;};
std::vector<Item> capture(int id){assert(id==5);return {{kit32[4],WD_BASE}};}
bool fm_copy(void* dst,uintptr_t at,size_t n){memcpy(dst,(void*)at,n);return true;}
bool fm_write(uintptr_t at,const uint8_t* src,size_t n){
 for(auto& b:storage)if(at==(uintptr_t)b.data()+128 && n+128==b.size()){
    ++writes;memcpy((void*)at,src,n);return true;
 }
 assert(false);return false;
}
''' +part('facemesh.inc','void fm_dec(', 'void fm_decode_all(')+part('clothmesh.inc','enum { CM_ALL','bool cm_block(')+part('clothmesh.inc','struct CmCand','bool cm_walk(')+part('clothmesh.inc','bool cm_put(','const CmVals* cm_want(')+part('creator.inc','struct CcPair {','const CcPair* cc_pair_of(')+r'''
bool cm_walk(uintptr_t ptr,std::vector<CmCand>& found,std::string&){
    assert(ptr==99);
    for(auto& b:storage)found.push_back({0,0,(uintptr_t)b.data()});
    return true;
}
bool cm_block(uintptr_t at,uint8_t* h,uint32_t& n){
    n=(storage[0].size()-128)/8;return fm_copy(h,at,128);
}
struct FmHead {uint32_t n=0;std::vector<double> P;};
'''+part('sculpt.inc','enum { FS_SW','constexpr int FS_N')+part('sculpt.inc','float fs_ss(','bool fs_mesh_any()')+r'''
#include "characters/model_mesh.inc"
int main(int argc,char** argv){
    auto body=capture_body(CC_PAIRS,CC_MUSCLE,[](uint32_t id,uint32_t){
        return id==0xefc858c0u?.5f:id==0x9e37dc2eu?-.25f:0.f;});
    assert(body[11]==10&&body[28]==-5);
    auto dir=folder()/"4/kits/additem-arm3-f";create_directories(dir);
    std::ofstream(dir/"additem.txt")<<"item f\nkit "<<std::hex<<importedKit<<" sample\n";
    auto path=dir/"sample_whole+hi.zdd";
    auto& bytes=storage[0];
    if(argc>1){
        copy_file(argv[1],path);std::ifstream f(path,std::ios::binary);
        uint32_t h[4];f.read((char*)h,16);int pos=16+(h[2]&0x7ffffff0);
        f.seekg(pos+8);uint32_t slot;f.read((char*)&slot,4);bytes.resize((slot>>8)*2);
        f.seekg(pos);assert(f.read((char*)bytes.data(),bytes.size()));
    }else{
        bytes.resize(128+8*4096);
        float bounds[]={-1,-1,-1,0,1.2e-7f,1.2e-7f,3.1e-5f};memcpy(bytes.data()+96,bounds,28);
        uint32_t clips=0;
        for(int i=0;i<4096;i++){
            double p[]={.012*(i%64-32),i%3?.082:-.083,.023*(i/64-40)};
            auto q=cm_enc(bytes.data(),p,clips);memcpy(bytes.data()+128+i*8,&q,8);
        }
        std::ofstream f(path,std::ios::binary);
        uint32_t h[8]={0x38435352,0,16};f.write((char*)h,32);f.write((char*)bytes.data(),bytes.size());
    }
    storage[1]=storage[2]=bytes;const auto original=bytes;
    storage[1].back()^=1;assert(!model_mesh::preview(body,4)&&writes==0);storage[1]=bytes;
    g_bs_sq=true;assert(!model_mesh::preview(body,4)&&!writes);g_bs_sq=false;
    assert(!model_mesh::preview(body,1)&&!writes);
    for(int j=0;j<56;j++){
        if(j>=3&&j<10)continue;
        Body next{};set(next,j,top(j));
        assert(model_mesh::preview(next,4));assert(bytes!=original&&storage[2]==bytes&&storage[1]==bytes);
        int at=writes;
        for(int k=0;k<100;k++)assert(model_mesh::preview(next,4));
        assert(at==writes);auto positive=bytes;
        set(next,j,bottom(j));assert(model_mesh::preview(next,4));assert(bytes!=positive);
        set(next,j,top(j));assert(model_mesh::preview(next,4)&&positive==bytes);
        assert(model_mesh::preview({},4)&&bytes==original&&storage[1]==bytes&&storage[2]==bytes);
    }
    if(argc>1){
        int supported=0;
        for(int j=57;j<90;j++){
            Body head{};set(head,j,top(j)?100:-100);
            if(model_mesh::preview(head,4)){assert(bytes!=original);supported++;}
            reset_model_mesh();assert(bytes==original);
        }
        printf("Face stream changes %d/33\n",supported);
    }
    assert(model_mesh::preview(body,4));storage[1].back()^=1;auto foreign=storage[1];
    auto next=body;set(next,1,20);assert(!model_mesh::preview(next,4));
    reset_model_mesh();assert(storage[1]==foreign&&bytes==original&&storage[2]==bytes);
    printf("PASS %zu vertices, 49 mesh controls, three detail blocks, 4900 idle checks, reset, mismatch, save and stale data guards\n",(bytes.size()-128)/8);
}
'''
with tempfile.TemporaryDirectory() as d:
    exe=Path(d)/'body'
    subprocess.run(['clang++','-std=c++20','-O1','-I',src,'-x','c++','-fsanitize=address,undefined',
                    '-fno-sanitize-recover=all','-','-o',exe],input=code.encode(),check=True)
    subprocess.run([exe],cwd=d,check=True)
    if 'MODMEE_TEST_MESH' in os.environ:
        with tempfile.TemporaryDirectory() as local:
            subprocess.run([exe,Path(os.environ['MODMEE_TEST_MESH']).resolve()],cwd=local,check=True)
