// An overlay on the rendered copy. Leave the actor, camera, player and
// inventory alone while opening, adjusting and closing the editor.
namespace studio {
using Shape=modmee::motion::Body;
int page=0;
bool deferred=false;
namespace fit=modmee::motion;
Shape shape{};
std::vector<Shape> undo;
std::string hint;
uint64_t session=0,identity=0;
uintptr_t owner=0;
int index=-1,selected=0;
CcKey esc,up,down,left,right,enter;
std::filesystem::path file(){
    return folder()/std::to_wstring(index)/(visual::view.lead==PERSCHAR_JASON?L"body-jason-v1.txt":L"body-lucia-v1.txt");
}
uint64_t fingerprint(){
    std::ifstream in(folder()/std::to_wstring(index)/L"kits/additem-arm3-f/manifest.txt",std::ios::binary);
    uint64_t h=14695981039346656037ULL;
    unsigned n=0;char ch;
    while(in.get(ch)){
        if(++n>16384)return 0;
        h=(h^static_cast<unsigned char>(ch))*1099511628211ULL;
    }
    return n && in.eof()?h:0;
}
bool read(Shape& value){
    if(!identity)return false;
    std::ifstream in(file());
    Shape next{};
    uint64_t key=0;
    if(!(in>>key)||key!=identity)return false;
    for(int j=0;j<40;j++)if(!(in>>next[j])||next[j]<fit::bottom(j)||next[j]>fit::top(j))return false;
    if(!(in>>std::ws).eof())return false;
    value=next;return true;
}
bool save(){
    if(!identity || identity!=fingerprint())return false;
    const auto dest=file();
    const auto tmp=dest.wstring()+L"."+std::to_wstring(session)+L".tmp";
    std::string row=std::to_string(identity);
    for(int x:shape)row+=' '+std::to_string(x);
    row+='\n';
    auto h=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    DWORD wrote=0;
    bool ok=WriteFile(h,row.data(),DWORD(row.size()),&wrote,nullptr)&&wrote==row.size()&&FlushFileBuffers(h);
    CloseHandle(h);
    if(!ok || !MoveFileExW(tmp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
        DeleteFileW(tmp.c_str());return false;
    }
    Shape check{};
    return read(check)&&check==shape;
}
void hide(){
    if(!session)return;
    std::lock_guard<std::mutex> lock(g_ccui.mx);
    if(g_ccui.view.import_id==session){
        g_ccui.ev.clear();publish_panel(g_ccui.view,CcView{});
    }
    session=0;
}
void end(){
    hide();reset_model_mesh();deferred=false;owner=0;index=-1;identity=0;undo.clear();shape={};
    modmee::motion::adjustment.store(0);
    modmee::motion::available.store(0);
}
void show(){
    session=appearance::next_sequence();
    page=selected=0;esc={};up={};down={};left={};right={};enter={};
    hint="Click a bar or use arrows";
    std::lock_guard<std::mutex> lock(g_ccui.mx);
    g_ccui.ev.clear();
    if(HWND wnd=g_cc_wnd.load())PostMessageW(wnd,WM_NULL,0,0);
}
void update(){
    if(!visual::live()){end();return;}
    if(in_load()||g_load_black||g_load_screen){hide();return;}
    if(owner!=visual::view.model || index!=bank){
        end();
        if(bank<0||bank>=8)return;
        index=bank;owner=visual::view.model;identity=fingerprint();
        if(!read(shape))shape=leadBody;
        deferred=model_mesh::hasBody(shape);
        modmee::motion::adjustment.store(fit::rig(shape));
        if(editAfterLoad)show();
        editAfterLoad=false;
    }
    if(deferred && visual::view.hidden && !g_bs_sv && !g_bs_sq){
        deferred=false;
        if(!model_mesh::preview(shape,index)){
            shape[0]=shape[1]=shape[2]=0;std::fill(shape.begin()+10,shape.end(),0);
            hint="Mesh not ready. Retry with the lead button.";
        }
    }
    bool front=gameFront();
    if(front && cc_key(g_cfg.editor_vk,g_story_key,false)){
        if(session){hide();return;}
        show();
    }
    if(!session)return;
    std::vector<CcEv> events;
    {
        std::lock_guard<std::mutex> lock(g_ccui.mx);
        if(g_ccui.view.import_id==session)events.swap(g_ccui.ev);
    }
    auto mask=[](){return page?1023u:modmee::motion::available.load()|7u;};
    auto press=[&](int hit,float at=0.f){
        if(hit<0||hit>=36||!session)return;
        if(hit==34){
            page=(page+1)%4;selected=0;session=appearance::next_sequence();
            hint="Click a bar or use arrows";return;
        }
        if(hit==23){
            if(g_bs_sv||g_bs_sq||!front){hint="Wait until the save finishes.";return;}
            const auto lead=visual::view.lead;
            hide();visual::leave("Return to player");end();
            g_story_open={g_now+2.,g_load_over_gen,lead,g_cfg.editor_vk};
            return;
        }
        if(deferred){hint="Waiting for the model.";return;}
        if(hit==22){hint=save()?"Fit saved for this model.":"Could not verify fit file.";return;}
        auto before=shape;
        if(hit==20){
            if(undo.empty()){hint="No earlier adjustment.";return;}
            shape=undo.back();
        }else{
            if(hit==21)shape={};
            else if(hit==35){
                shape[fit::Fat]=leadBody[fit::Fat];shape[fit::Muscle]=leadBody[fit::Muscle];
                std::copy(leadBody.begin()+10,leadBody.end()-1,shape.begin()+10);
            }
            else{
                int j=hit>=24?hit-24:hit/2;selected=j;
                if(!(mask()&(1u<<j))){hint="Bone missing at this detail level.";return;}
                j+=page*10;
                if(hit>=24){
                    if(!std::isfinite(at)||at<0||at>1)return;
                    fit::set(shape,j,fit::bottom(j)+int(std::lround(at*(fit::top(j)-fit::bottom(j)))));
                }else fit::set(shape,j,shape[j]+(hit%2?1:-1));
            }
            if(shape==before)return;
        }
        if(!model_mesh::preview(shape,index)){
            shape=before;
            hint="Mesh not verified. Change skipped.";
            return;
        }
        if(hit==20)undo.pop_back();
        else{
            if(undo.size()>=128)undo.erase(undo.begin());
            undo.push_back(before);
        }
        modmee::motion::adjustment.store(fit::rig(shape));
        hint="Live preview   /   Save fit to keep";
    };
    for(const auto& e:events)if(session && e.view_session==session){
        if(e.type==editor_input::Close)hide();
        else if(e.type==editor_input::ModelEdit)press(e.a,e.f);
    }
    if(!session)return;
    if(front){
        if(cc_key(VK_ESCAPE,esc,false)){hide();return;}
        if(cc_key(VK_UP,up,true))selected=(selected+15)%16;
        if(cc_key(VK_DOWN,down,true))selected=(selected+1)%16;
        if(selected<10 && cc_key(VK_LEFT,left,true))press(selected*2);
        if(selected<10 && cc_key(VK_RIGHT,right,true))press(selected*2+1);
        if(selected>=10 && cc_key(VK_RETURN,enter,false))press(selected>=14?selected+20:selected+10);
    }
    if(!session)return;
    CcView v;v.open=true;v.model_edit=true;v.import_id=v.view_session=session;
    v.base=library[index].name;v.note=hint;v.edit_mask=mask();v.edit_page=page;v.edit_jason=visual::view.lead==PERSCHAR_JASON;v.sel=selected;
    for(int i=0;i<fit::Controls;i++)v.edit_value[i]=shape[page*10+i];
    std::lock_guard<std::mutex> lock(g_ccui.mx);
    publish_panel(g_ccui.view,std::move(v));
}
}
