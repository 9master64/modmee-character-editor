// Only the disposable visual copy, and only streams whose base, step and
// complete position data agree with this slot's verified local mesh.
namespace model_mesh {
using modmee::motion::Body;
CmPiece piece;
Body applied{};
bool hasBody(const Body& v){
    return v[0]||std::any_of(v.begin()+10,v.end(),[](int x){return x!=0;});
}
bool sameBody(const Body& a,const Body& b){
    return a[0]==b[0]&&std::equal(a.begin()+10,a.end(),b.begin()+10);
}
bool matches(const CmLod& l,const std::vector<uint8_t>& original){
    if(original.size()!=128+l.orig.size()*8 || l.orig.empty())return false;
    return !memcmp(l.hdr+96,original.data()+96,28) &&
           !memcmp(l.orig.data(),original.data()+128,l.orig.size()*8);
}
bool bind_verified(const std::filesystem::path& root,const std::vector<CmCand>& found){
    if(found.empty()||found.size()>12)return false;
    std::ifstream list(root/"additem.txt");
    std::string word,stem;
    uint32_t kit=0;
    while(list>>word)if(word=="kit"){list>>std::hex>>kit>>stem;break;}
    if(!kit||kit!=importedKit||stem.empty()||stem.size()>100||
        stem.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")!=stem.npos)return false;
    std::ifstream file(root/(stem+"_whole+hi.zdd"),std::ios::binary);
    uint32_t h[4]{};
    if(!file.read(reinterpret_cast<char*>(h),16)||h[0]!=0x38435352)return false;
    const auto offset=h[2]&0x7ffffff0u;
    if(!offset||offset>16777216)return false;
    file.seekg(16+offset);
    std::vector<uint8_t> original;
    CmPiece next{};
    for(const auto& c:found){
        if(std::any_of(next.lods.begin(),next.lods.end(),[&](const CmLod& l){return c.at==l.at;}))continue;
        CmLod l;l.at=c.at;l.el=c.el;l.slot=c.slot;
        if(g_cm_ours.count(c.at)||!cm_block(l.at,l.hdr,l.n)||l.n>65535)continue;
        l.orig.resize(l.n);
        if(original.empty()){
            original.resize(128+8*l.n);
            if(!file.read(reinterpret_cast<char*>(original.data()),original.size()))return false;
        }
        if(!fm_copy(l.orig.data(),l.at+128,8*l.n)||!matches(l,original))continue;
        next.lods.push_back(std::move(l));
    }
    std::unordered_set<uintptr_t> all;
    for(const auto& c:found)all.insert(c.at);
    if(next.lods.empty()||next.lods.size()!=all.size())return false;
    for(const auto& l:next.lods)if(l.orig!=next.lods.front().orig)return false;
    piece=std::move(next);
    return true;
}
void reset(){
    cm_give_back(piece,"imported body closed");
    piece={};applied={};
}
bool preview(const Body& value,int index){
    if(sameBody(applied,value))return true;
    if(!hasBody(value)){reset();return true;}
    if(index<0||index>=8||index!=bank||kit32[index]!=importedKit||
       !visual::live()||!visual::ours(visual::view)||!visual::original(visual::view)||
       g_bs_sv||g_bs_sq||in_load()||g_load_screen||g_load_black)return false;
    const auto worn=capture(visual::view.copy);
    if(worn.size()!=1||worn[0].h!=importedKit||worn[0].v!=WD_BASE)return false;
    std::vector<CmCand> found;
    std::string why;
    if(!cm_walk(visual::view.model,found,why))return false;
    if(piece.lods.empty()&&!bind_verified(folder()/std::to_wstring(index)/"kits/additem-arm3-f",found))return false;
    for(auto& c:found)if(std::none_of(piece.lods.begin(),piece.lods.end(),[&](const CmLod& l){return l.at==c.at;}))return false;
    for(auto& l:piece.lods){
        if(std::none_of(found.begin(),found.end(),[&](const CmCand& c){return l.at==c.at;})||
            !cm_holds(l,l.mine?l.hdr_now:l.hdr,l.mine?l.cur:l.orig))return false;
    }
    // Calculate once for identical detail levels. Preserve the packed box,
    // keep the original depth order and always derive from the unedited data.
    const auto& base=piece.lods.front();
    auto words=base.orig;
    uint32_t clamped=0;
    for(size_t i=0;i<words.size();i++){
        double p[3];cm_dec(base,base.orig[i],p);
        modmee::motion::deform(value,p);
        words[i]=cm_enc(base.hdr,p,clamped);
    }
    if(words==base.orig)return false;
    for(auto& l:piece.lods)if(!cm_put(l,words,l.hdr,"imported body")){
        reset();return false;
    }
    applied=value;
    return true;
}
}
void reset_model_mesh(){model_mesh::reset();}
