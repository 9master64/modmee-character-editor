// Same script events, view, renderer, WIC and worker, but the panel executable
// reads synthetic pages only. No external actions, clipboard or game.
static int fits_test(){
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    struct Stop { ~Stop(){gf::close();gtafits::shutdown();su_free();CoUninitialize();} } stop;
    g_dir=std::filesystem::temp_directory_path()/L"fits-panel";
    std::filesystem::create_directories(g_dir);
    g_cc.open=true;g_cc.page=P_WD-3;g_cc_who=g_who_played=PERSCHAR_JASON;
    g_cfg.enabled=false;g_cfg.f5_session_yield=false;g_not_offered_read=true;
    g_wd_slots_done=true;g_wd_read=std::size(wd::PIECES);g_wd_kits.resize(g_wd_read);
    for(size_t i=0;i<g_wd_read;++i){
        auto& p=wd::PIECES[i];
        g_wd_kits[i].items={p.h};g_wd_slot[p.h]=p.cat+1;
    }
    auto& w=g_ccw;w=CcWin{};w.W=1920;w.H=1080;w.s=1;g_su_still=true;
    auto& v=w.v;
    unsigned ver=1;
    auto build=[&]{v={};cc_build(v);v.ver=++ver;};
    auto draw=[&](const wchar_t* path){
        build();return su_render(v,w,w.W,w.H)&&su_save_png(path);
    };
    auto find=[&](int act,int arg=-1){
        for(int i=0;i<int(v.rows.size());++i)if(v.rows[i].act==act&&(arg<0||v.rows[i].arg==arg))return i;
        return -1;
    };
    auto click=[&](int act,int arg=-1,int chip=-1){
        build();int i=find(act,arg);if(i<0)return false;
        CcEv e{editor_input::Press,i};if(!e.bind(v)||!e.matches_row(v))return false;
        auto row=v.rows[i];g_cc.sel=i;cc_press(row,chip);return true;
    };
    auto wait=[&](){
        for(int i=0;i<500;++i){build();if(!gf::ui.loading)return gf::ui.error.empty();Sleep(4);}
        return false;
    };
#define CHECK_FITS(x) do{if(!(x)){printf("FAIL line %d %s note=%s error=%s lead=%d count=%d\n",__LINE__,#x,g_cc_note.c_str(),gf::ui.error.c_str(),gf::lead(),gf::count());return 201;}}while(0)
    puts("F5 build");
    build();CHECK_FITS(find(mgs::ui::Open)>=0&&find(gf::Open)>=0);
    CHECK_FITS(click(gf::Open)&&wait()&&gf::ui.cards.size()==36);
    CHECK_FITS(cc_has_search(v));
    auto beforeSearch=v.rows[find(gf::Select,0)];
    g_cc.search="blue";build();
    CHECK_FITS(gf::ui.hits.size()==7&&find(gf::Select,7)>=0&&find(gf::Select,0)<0);
    cc_press(beforeSearch,-1);CHECK_FITS(gf::ui.detail.empty());
    for(int i=0;i<500&&!gf::ui.cards[8].photo;++i){Sleep(5);build();}
    g_cc.sel=find(gf::Select,7);
    CHECK_FITS(gf::ui.cards[8].photo&&draw(L"search.png"));
    CHECK_FITS(click(gf::Page,1)&&click(gf::Select,15)&&wait()&&!cc_has_search(v));
    CHECK_FITS(click(gf::Back));build();
    CHECK_FITS(gf::ui.page==1&&g_cc.search=="blue"&&find(gf::Select,15)>=0);
    g_cc.search="nothing";build();
    CHECK_FITS(gf::ui.page==0&&gf::ui.hits.empty()&&find(gf::Page)<0&&find(gf::Select)<0);
    g_cc.search.clear();build();CHECK_FITS(gf::ui.hits.size()==36);
    g_cc.search="street";build();
    CHECK_FITS(click(gf::Refresh)&&wait()&&g_cc.search.empty());
    g_cc.search="blues";build();
    CHECK_FITS(click(gf::Filter,0,1)&&wait()&&gf::ui.cards.size()==48);
    CHECK_FITS(g_cc.search.empty());
    g_cc.search="WeAr 47";build();CHECK_FITS(find(gf::Select,47)>=0);
    puts("PASS cross-page search, clear, no matches, stale press, review focus, Back, refresh and filter reset");
    CHECK_FITS(click(gf::Filter,0,2)&&wait()&&gf::ui.cards.size()==48);
    CHECK_FITS(click(gf::Filter,0,0)&&wait()&&gf::ui.cards.size()==36);
    CHECK_FITS(click(gf::Page,1)&&click(gf::Page,2));
    for(int i=0;i<500;++i){build();if(gf::ui.cards[15].photo&&gf::ui.cards[14].photo&&gf::ui.cards[12].photo)break;Sleep(5);}
    CHECK_FITS(gf::ui.cards[12].photo&&gf::ui.cards[14].photo&&gf::ui.cards[15].photo);
    g_cc.sel=find(gf::Select,15);
    CHECK_FITS(draw(L"gallery.png")&&w.scroll>0);
    auto original=g_wear.kinds;int scroll=w.scroll,sel=v.sel;
    CHECK_FITS(click(gf::Select,15)&&wait()&&gf::ui.outfit.id=="3015"&&gf::count()==7);
    CHECK_FITS(gf::ui.picks.at(4).adapted && wd_arg_item(gf::ui.picks.at(4).arg).h==0x1cd3f55fu);
    CHECK_FITS(gf::resolve({"Unknown",0},1,1).arg<0);
    CHECK_FITS(gf::resolve({"Wrong label",0x8bf724a7u},1,1).arg<0);
    CHECK_FITS(draw(L"jason.png")&&g_wear.kinds==original&&g_cc_undo.empty());
    auto stale=v.rows[find(gf::Try)];
    CHECK_FITS(click(gf::Toggle,1));cc_press(stale,-1);CHECK_FITS(g_wear.kinds==original&&gf::count()==6);
    CHECK_FITS(click(gf::Toggle,1));
    auto old=g_wd_slot[0x8bf724a7u];g_wd_slot[0x8bf724a7u]=12;
    CHECK_FITS(click(gf::Try)&&g_wear.kinds==original&&g_cc_undo.empty());
    g_wd_slot[0x8bf724a7u]=old;gf::match();
    CHECK_FITS(click(gf::Try)&&g_cc_undo.size()==1&&g_wear.kinds.size()==7);
    auto jason=g_wear.kinds;
    cc_undo(false);CHECK_FITS(g_wear.kinds==original);
    cc_undo(true);CHECK_FITS(g_wear.kinds==jason);
    cc_undo(false);CHECK_FITS(g_wear.kinds==original);
    CHECK_FITS(click(gf::Back)&&draw(L"returned.png")&&gf::ui.page==2&&w.scroll==scroll&&v.sel==sel);
    printf("PASS gallery, filters, JPEG/PNG/WebP, Jason 7, stale events, same-slot rejection, undo redo, scroll %d\n",scroll);
    CHECK_FITS(click(gf::Page,3)&&click(gf::Select,19)&&wait());
    CHECK_FITS(!gf::compatible()&&find(gf::Try)<0&&draw(L"wrong-lead.png"));
    g_cc_who=g_who_played=PERSCHAR_LUCIA;
    CHECK_FITS(draw(L"lucia.png")&&gf::ui.outfit.id=="3019"&&gf::count()==3);
    CHECK_FITS(gf::ui.picks[6].arg<0 && gf::ui.picks[1].conflict && gf::ui.picks[3].conflict);
    CHECK_FITS(click(gf::Toggle,1)&&click(gf::Toggle,2)&&!gf::ui.picks[1].chosen&&click(gf::Toggle,3)&&gf::count()==5);
    CHECK_FITS(g_wear.kinds==original && g_cc_undo.empty());
    build();g_cc.sel=find(gf::Try);
    CHECK_FITS(draw(L"selection.png")&&click(gf::Try)&&g_wear.kinds.size()==5&&g_cc_undo.size()==1);
    CHECK_FITS(g_wear.kinds.at(12).front().h==0x3421f55b&&g_wear.kinds.at(15).front().h==0x536c21f7);
    cc_undo(false);CHECK_FITS(g_wear.kinds==original);
    gf::request("1");gtafits::cancel();CHECK_FITS(draw(L"loading.png"));
    gf::request("1");CHECK_FITS(!wait()&&!gf::ui.loading&&draw(L"offline.png")&&find(gf::Try)<0);
    CHECK_FITS(click(gf::Back)&&click(gf::Close)&&!gf::ui.open&&g_wear.kinds==original);
    puts("PASS wrong lead, Lucia 3+2, independent conflicts, unsupported hair, undo, loading, network error, Back");
    return 0;
#undef CHECK_FITS
}
