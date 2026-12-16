// Only the disposable visual copy, and only streams whose base, step and
// complete position data agree with this slot's verified local mesh.
namespace model_mesh {
using modmee::motion::Body;
CmPiece piece;
Body applied{};
bool hasBody(const Body& v){
    for(int k=10;k<int(v.size());k++)if(k!=modmee::motion::Height&&k!=modmee::motion::Follow&&v[k])return true;
    return v[0]!=0;
}
bool sameBody(const Body& a,const Body& b){
    for(int k=10;k<int(a.size());k++)if(k!=modmee::motion::Height&&a[k]!=b[k])return false;
    return a[0]==b[0];
}
bool matches(const CmLod& l,const std::vector<uint8_t>& original){
    if(original.size()!=128+l.orig.size()*8 || l.orig.empty())return false;
    return !memcmp(l.hdr+96,original.data()+96,28) &&
           !memcmp(l.orig.data(),original.data()+128,l.orig.size()*8);
}
// An optional edit map is bound to the exact sequence of packed positions.
// Old slots work without a map. Never guess at face parts or garment borders.
struct Regions {
    std::vector<uint8_t> tags;
    unsigned mask=0;
    uint64_t hash=0;
    double center[5][3]{};
    static int group(unsigned code,double x){return code==11?4:2*(int(code)-9)+(x>0);}
    bool matches(const std::vector<uint64_t>& words)const{
        if(tags.size()!=words.size())return false;
        auto p=reinterpret_cast<const uint8_t*>(words.data());
        uint64_t h=14695981039346656037ULL;
        for(size_t i=0;i<8*words.size();++i)h=(h^p[i])*1099511628211ULL;
        for(auto t:tags)h=(h^t)*1099511628211ULL;
        return h==hash;
    }
    void locate(const CmLod& base){
        int n[5]{};
        memset(center,0,sizeof center);
        for(size_t i=0;i<tags.size();i++)if(tags[i]>=9){
            double point[3];cm_dec(base,base.orig[i],point);
            int k=group(tags[i],point[0]);
            ++n[k];
            for(int j=0;j<3;j++)center[k][j]+=point[j];
        }
        for(int k=0;k<5;k++)if(n[k])for(double& x:center[k])x/=n[k];
    }
    void detail(const Body& v,unsigned code,const double* base,double* p)const{
        if(code<9)return;
        using namespace modmee::motion;
        auto origin=center[group(code,base[0])];
        auto delta=[&](int i){
            auto& ctl=FS_CTLS[faceControl(i-Face)];
            return v[i]*.01*(v[i]>0?ctl.hi:-ctl.lo);
        };
        double scale=delta(code==9?Iris:code==10?Pupil:TeethSize);
        for(int j=0;j<3;j++)if(j!=1||code==11)p[j]+=std::clamp((base[j]-origin[j])*scale,-.025,.025);
        if(code==11){p[2]+=delta(TeethUp);p[1]-=delta(TeethForward);}
    }
} regions;
bool kit_name(const std::filesystem::path& root,std::string& stem){
    std::ifstream list(root/"additem.txt");
    std::string word;
    uint32_t kit=0;
    while(list>>word)if(word=="kit"){list>>std::hex>>kit>>stem;break;}
    if(!kit||kit!=importedKit||stem.empty()||stem.size()>100||
        stem.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_")!=stem.npos)return false;
    return true;
}
void prepare(int index){
    regions={};
    if(index<0||index>=8||kit32[index]!=importedKit)return;
    auto root=folder()/std::to_wstring(index)/"kits/additem-arm3-f";
    std::ifstream input(root/"regions.bin",std::ios::binary);
    uint32_t h[2]{};
    Regions next;
    if(!input.read(reinterpret_cast<char*>(h),8)||h[0]!=0x31524d4du||!h[1]||h[1]>65535||
       !input.read(reinterpret_cast<char*>(&next.hash),8))return;
    next.tags.resize(h[1]);
    if(!input.read(reinterpret_cast<char*>(next.tags.data()),h[1])||input.peek()!=EOF)return;
    for(unsigned tag:next.tags){
        if(tag>11)return;
        if(tag)next.mask|=1u<<tag;
    }
    std::string stem;
    if(!kit_name(root,stem))return;
    std::ifstream model(root/(stem+"_whole+hi.zdd"),std::ios::binary);
    uint32_t file[4]{};
    if(!model.read(reinterpret_cast<char*>(file),16)||file[0]!=0x38435352)return;
    const auto offset=file[2]&0x7ffffff0u;
    if(!offset||offset>16777216)return;
    model.seekg(16+offset+128);
    std::vector<uint64_t> words(h[1]);
    if(!model.read(reinterpret_cast<char*>(words.data()),8*h[1])||!next.matches(words))return;
    regions=std::move(next);
}
bool bind_verified(const std::filesystem::path& root,const std::vector<CmCand>& found){
    if(found.empty()||found.size()>12)return false;
    std::string stem;
    if(!kit_name(root,stem))return false;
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
    if(regions.mask){
        if(!regions.matches(next.lods.front().orig))return false;
        regions.locate(next.lods.front());
    }
    piece=std::move(next);
    return true;
}
void reset(){
    cm_give_back(piece,"imported body closed");
    piece={};applied={};
}
// Use the same landmark check and displacement functions as the stock
// head. Isolate the head first because an import is a single whole mesh.
bool face_points(const CmLod& base,FsLm& marks){
    FmHead head{};
    for(auto word:base.orig){
        double p[3];cm_dec(base,word,p);
        if(std::abs(p[0])>.125||p[2]<.50||p[2]>.79||p[1]>.14||p[1]<-.225)continue;
        head.P.insert(head.P.end(),p,p+3);++head.n;
    }
    return fs_landmarks(head,marks);
}
// Smooth local fields for regions lacking separate native bone weights.
// The head centre and depth follow this model's own face landmarks.
void detail(int k,float amount,const float* p,const FsLm& marks,float* d){
    float side=p[0]<0?-1.f:1.f,x=std::abs(p[0]),y=p[1]-marks.tipY,z=p[2]-marks.tipZ;
    auto fall=[](float v,float radius){return 1-fs_ss(.25f*radius,radius,std::abs(v));};
    if(k>=20&&k<=23){
        float dx=x-.033f,dz=z-.028f;
        float w=fall(dx,.029f)*fall(dz,.025f)*fall(y-.025f,.05f)*amount;
        if(k==20){d[0]+=side*w*dx;d[2]+=w*dz;}
        if(k==21)d[0]+=side*w;
        if(k==22)d[2]+=w;
        if(k==23)d[1]-=w;
    }else if(k>=26&&k<=31){
        float dx=x-.081f,dz=z-.006f,dy=y-.106f;
        float w=fall(dx,.03f)*fall(dz,.055f)*fall(dy,.048f)*amount;
        if(k==26||k==29){
            if(k==29){dz+=.022f;w*=fall(dz,.023f);}
            d[0]+=w*dx*side;d[1]+=w*dy;d[2]+=w*dz;
        }else if(k==27)d[0]+=side*w;
        else if(k==28)d[2]+=w;
        else d[k==30?2:0]+=w*fs_ss(.005f,.025f,dz)*(k==30?1.f:side);
    }else if(k==36)d[1]+=amount*fs_ss(.126f,.19f,y)*fall(z-.04f,.095f);
    else if(k==37)d[1]-=amount*fall(x,.035f)*fall(z+.095f,.049f)*fall(y-.065f,.055f);
    else if(k==38)d[0]+=amount*side*fall(x-.052f,.036f)*fall(z+.097f,.053f);
}
bool preview(const Body& value,int index){
    for(int k=modmee::motion::Iris;k<int(value.size());k++)
        if(value[k]&&!modmee::motion::supported(k,regions.mask))return false;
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
    constexpr int face=modmee::motion::Face;
    const bool sculpt=std::any_of(value.begin()+face+3,value.begin()+modmee::motion::Iris,[](int x){return x!=0;});
    FsLm marks{};
    if(sculpt&&!face_points(base,marks))return false;
    auto words=base.orig;
    uint32_t clamped=0;
    for(size_t i=0;i<words.size();i++){
        double p[3];cm_dec(base,base.orig[i],p);
        double initial[]={p[0],p[1],p[2]};
        unsigned tag=regions.mask?regions.tags[i]:0;
        if(p[2]>.47 && std::abs(p[0])<.17){
            const double w=fs_ss(.47f,.55f,float(p[2]))*(1-fs_ss(.11f,.17f,float(std::abs(p[0]))));
            const float point[]={float(p[0]),float(p[1]),float(p[2])};
            float d[3]{};
            for(int k=0;k<modmee::motion::Iris-face;++k){
                const int x=value[face+k];if(!x)continue;
                const auto& ctl=FS_CTLS[modmee::motion::faceControl(k)];
                const float delta=x*.01f*(x>0?ctl.hi:-ctl.lo);
                if(k<3){
                    int axis=k==0?0:k==1?2:1;
                    d[axis]+=delta*(point[axis]-(axis==2?.59f:0.f));
                }else if(ctl.mesh>=0)fs_field(ctl.mesh,delta,point,marks,d);
                else detail(modmee::motion::faceControl(k),delta,point,marks,d);
            }
            for(int j=0;j<3;j++)p[j]+=w*std::clamp(d[j],-.025f,.025f);
        }
        regions.detail(value,tag,initial,p);
        modmee::motion::deform(value,p);
        if(tag>=1&&tag<=8&&value[modmee::motion::Follow]){
            double amount=1.+.01*value[modmee::motion::Follow];
            for(int j=0;j<3;j++)p[j]=initial[j]+(p[j]-initial[j])*amount;
        }
        modmee::motion::garment(value,tag,initial,p);
        if(!std::equal(initial,initial+3,p))words[i]=cm_enc(base.hdr,p,clamped);
    }
    if(words==base.orig)return false;
    for(auto& l:piece.lods)if(!cm_put(l,words,l.hdr,"imported body")){
        reset();return false;
    }
    applied=value;
    return true;
}
}
void reset_model_mesh(){model_mesh::reset();model_mesh::regions={};}
