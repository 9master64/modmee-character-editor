// Publish by value, just like the rest of F5. Requests outlive the editor
// doll. Only accept Close from the displayed import, never another visit.
namespace panel {
std::string name;
uint64_t id=0, started=0, next=0, until=0;
void begin(const std::filesystem::path& path,uint64_t sequence){
    char buf[64]{};
    std::ifstream(path).getline(buf,sizeof buf);
    name=*buf?buf:"Imported character";
    for(auto& c:name) if(c<32||c>126||c=='|') c=' ';
    id=sequence;
    started=GetTickCount64();
    next=until=0;
}
void show(const std::string& message,bool busy=true){
    const auto now=GetTickCount64();
    if(!id||(busy&&now<next))return;
    next=now+120;
    CcView v;
    v.import_id=v.view_session=id;
    v.open=true;
    v.base=name;
    v.note=message;
    v.busy=busy?1+int((now/120)%8):0;
    v.keys=busy?"Keep the game in focus  /  "+std::to_string((now-started)/1000)+" s":"Open the editor to try again.";
    std::lock_guard<std::mutex> lk(g_ccui.mx);
    if(g_ccui.view.import_id!=id)g_ccui.ev.clear();
    const bool opening=v.open && !g_ccui.view.open;
    publish_panel(g_ccui.view,std::move(v));
    if (opening) if (HWND wnd=g_cc_wnd.load()) PostMessageW(wnd,WM_NULL,0,0);
}
void hide(){
    std::lock_guard<std::mutex> lk(g_ccui.mx);
    if(id && g_ccui.view.import_id==id){
        g_ccui.ev.clear();
        publish_panel(g_ccui.view,CcView{});
    }
    id=until=0;
}
bool cancelled(){
    if(!id)return false;
    if(gameFront() && (cc_key(g_cfg.editor_vk,g_story_key,false) || (GetAsyncKeyState(VK_ESCAPE)&0x8000)))return true;
    std::lock_guard<std::mutex> lk(g_ccui.mx);
    if(g_ccui.view.import_id!=id)return false;
    bool cancel=false;
    for(const auto& e:g_ccui.ev)
        if(e.type==editor_input::Close && e.view_session==id)cancel=true;
    g_ccui.ev.clear();
    return cancel;
}
void report(const std::string& message){
    until=GetTickCount64()+5000;
    show(message,false);
}
bool dismissing(uint64_t now){
    if(!until)return false;
    if(now>=until || in_load() || g_cc.open || cancelled())hide();
    return until!=0;
}
}
