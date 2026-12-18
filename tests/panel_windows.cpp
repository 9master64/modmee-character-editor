// Offline Direct2D check. Use the real editor types, layout and painter.
// No core initialization, plugin registration, game calls or window.
#define MODMEE_SHARING_TEST
#include "plugin.cpp"
#include "sharing_windows.inc"
#include "finder_windows.inc"

static bool pool_read_test() {
    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    const auto page=info.dwPageSize;
    auto* mem=static_cast<unsigned char*>(VirtualAlloc(nullptr,2*page,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!mem)return false;
    RawPool pool{};
    pool.slots=uintptr_t(mem+page)-sizeof(uint32_t);
    pool.capacity=2;
    uint32_t data[2]={17,28}, copy[2]{};
    memcpy(reinterpret_cast<void*>(pool.slots),data,sizeof data);
    DWORD old=0;
    MEMORY_BASIC_INFORMATION mbi{};
    const bool ok=read_pool_states(pool,0,copy,2) && copy[0]==17 && copy[1]==28 &&
        VirtualProtect(mem+page,page,PAGE_NOACCESS,&old) &&
        !read_pool_states(pool,0,copy,2) && read_pool_states(pool,0,copy,1) &&
        VirtualProtect(mem+page,page,PAGE_READWRITE|PAGE_GUARD,&old) &&
        !read_pool_states(pool,0,copy,2) && VirtualQuery(mem+page,&mbi,sizeof mbi) &&
        (mbi.Protect&PAGE_GUARD);
    VirtualFree(mem,0,MEM_RELEASE);
    if(ok) puts("PASS exact pool reads, partial access refused and guard intact");
    return ok;
}

// Exercise a real card, event binding and atomic file save in an isolated
// directory. No game, active profile, thumbnail pack or player is required.
static bool favorite_test() {
    g_dir=std::filesystem::temp_directory_path() /
        (L"modmee-stars-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    if (!std::filesystem::create_directory(g_dir)) return false;
    const auto before=g_wear;
    g_cc.page=P_WD-3;
    CcView v;
    v.who=1; v.sel=1;
    for (const auto hash:{0x9406a31eu,0x0300020bu}) {
        CcRow row;
        row.kind=6; row.act=A_WD_PIECE; row.key=hash;
        row.arg=int(wd_find(hash)-wd::PIECES);
        row.favorite_key=wd_favorite_key(row.arg);
        v.rows.push_back(row);
    }
    CcEv click{editor_input::Favorite,su_card_shown(v,0,1)};
    if (click.a!=1 || !click.bind(v) || !click.matches_row(v)) return false;
    auto changed=v;
    std::swap(changed.rows[0],changed.rows[1]);
    if (click.matches_row(changed)) return false;
    auto& selected=v.rows[click.a];
    wd_toggle_favorite(selected);
    WdFavorites from_disk;
    if (!wd_read_favorites(wd_favorites_path(),from_disk) || from_disk.items.size()!=1 ||
        !from_disk.has(selected.favorite_key) || !wd_set_same(before,g_wear)) return false;
    wd_toggle_favorite(selected);
    if (!wd_read_favorites(wd_favorites_path(),from_disk) || !from_disk.items.empty() ||
        !wd_set_same(before,g_wear)) return false;
    std::filesystem::remove(wd_favorites_path());
    std::filesystem::remove(g_dir);
    g_dir.clear();
    puts("PASS star selects the visible style, refuses a reordered card and persists without changing clothes");
    return true;
}

static bool editor_tools_test() {
    using namespace modmee::editor;
    const Part groups[]={Hair,Cosmetics,Cosmetics,Clothes,Accessories};
    for (int page=0;page<WD_NPAGES;++page)
        for (int k:WD_PAGES[page].kinds)
            if (kindPart(k)!=groups[page]) return false;
    g_cc_who=PERSCHAR_LUCIA;
    cc_options().toggle(0);
    cc_entry().state.wowner=g_cc_who;
    cc_entry().state.entire=true;
    cc_entry().generation=g_load_over_gen;
    if (!cc_entry().ready()) return false;
    g_cc_who=PERSCHAR_JASON;
    if (cc_options().keepLook() || cc_entry().ready()) return false;
    g_cc_who=PERSCHAR_LUCIA;
    if (!cc_options().locked(0)) return false;
    ++g_load_over_gen;
    if (cc_entry().ready()) return false;
    --g_load_over_gen;
    cc_entry()={};
    cc_options()={};
    modmee::Document doc;
    if (!doc.parse("size 1.0\nwear 23 12121212\nwear 31 13131313\nwear 38 14141414\nxwear 23 15151515\nwearwas 23 16161616\n",WD_N)) return false;
    for (auto pair:{std::pair{Accessories,23},std::pair{Hair,31},std::pair{Cosmetics,38}}) {
        WearSet out;
        if (!cc_prepare_items(doc,pair.first,out) || out.kinds.size()!=1 || !out.was.empty() ||
            !out.has(pair.second) || out.kinds.at(pair.second).size()!=1) return false;
    }
    tk_reset();
    g_tkp.part[0]={"editor camera",300,300};
    g_tkp.n=1;
    g_tkp.ticks=1;
    tk_reset();
    g_tkp.part[0]={"wardrobe reads",4,3};
    g_tkp.n=1;
    g_tkp.ticks=2;
    g_tkp.tick_sum=4;
    tk_game_sample();
    g_dir=std::filesystem::temp_directory_path() / L"diagnostics-test";
    if (!std::filesystem::create_directory(g_dir)) return false;
    cc_local_report();
    const auto path=g_dir / L"modmee_diagnostics.txt";
    std::ifstream stream(path);
    std::string data((std::istreambuf_iterator<char>(stream)),{});
    stream.close();
    if (data.find(CORE_VERSION)==data.npos || data.find("lead table")==data.npos ||
        data.find("Windows device searches")==data.npos ||
        data.find("Outfit layout mismatch")==data.npos || data.find("editor camera")!=data.npos ||
        data.find("wardrobe reads")==data.npos || data.find("diagnostics-test")!=data.npos) return false;
    std::filesystem::remove(path);
    std::filesystem::remove(g_dir);
    g_dir.clear();
    tk_reset();
    g_cc_who=0;
    puts("PASS partial wardrobes, category map, locks, recovery ownership, load invalidation, local diagnostics and gameplay isolation");
    return true;
}

static bool shape_library_test() {
    using namespace shape_library;
    g_dir=std::filesystem::temp_directory_path() /
        (L"modmee-shapes-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    if (!std::filesystem::create_directory(g_dir)) return false;
    const auto folder=g_dir/L"modmee_shapes"/L"female";
    if (!std::filesystem::create_directories(folder)) return false;
    std::ofstream(folder/L"one.shape",std::ios::binary)<<"Modmee shape 1 female\nRunner\ngcweightbelly -0.6\ngcmuscleback 0.4\nend\n";
    std::ofstream(folder/L"bad.shape",std::ios::binary)<<"Modmee shape 1 male\nOther\ngcmuscleback 0.5\nend\n";
    g_cc_who=PERSCHAR_LUCIA;
    g_cc.page=P_BODY;
    reload();
    if (active().entries.size()!=1 || active().entries.front().name!="Runner") return false;
    CcView v;
    rows(v);
    if (v.rows.size()!=4 || v.rows.back().act!=A_SHAPES_APPLY) return false;
    press(v.rows[2],1);
    if (active().strength!=1) return false;
    g_cc_who=PERSCHAR_JASON;
    if (active().shown || active().strength!=3 || !active().entries.empty()) return false;
    g_cc_who=PERSCHAR_LUCIA;
    g_cc_ctls={{0xefc858c0u,1.f},{0x74a5940eu,1.f},{0x083e8443u,1.f}};
    g_subj.on=true;
    g_subj.who=g_cc_who;
    g_doll.st=CcDoll::On;
    reload();
    press(v.rows.back(),-1);
    if (!g_cc_undo.empty() || !g_cc_over.empty()) return false;
    v.rows.clear();
    rows(v);
    press(v.rows.back(),-1);
    if (g_cc_undo.size()!=1 || g_cc_over.size()!=2 ||
        std::fabs(cg_pair(0xefc858c0u,0x74a5940eu)+.3f)>.0001f ||
        std::fabs(cg_pair(0x083e8443u,0)-.2f)>.0001f) return false;
    g_cc_undo.clear(); g_cc_over.clear(); g_cc_ctls.clear();
    g_cc_undo_key=0; g_cc_dirty=false;
    g_subj.on=false; g_subj.who=0;
    g_doll.st=CcDoll::Off;
    active()=Library{};
    g_cc_who=0;
    std::filesystem::remove_all(g_dir);
    g_dir.clear();
    puts("PASS imported shapes, partial blending, actor isolation, stale clicks and grouped undo");
    return true;
}

int main(int argc,char** argv) {
    if(argc==2 && !strcmp(argv[1],"--finder"))return finder_test();
    if(argc==3 && !strcmp(argv[1],"--sharing")) return sharing_test(argv[2]);
    if(!pool_read_test())return 70;
    if (!shape_library_test()) return 25;
    if (!editor_tools_test()) return 24;
    if(!favorite_test())return 23;
    const HRESULT co=CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    g_su_still=true;
    unsigned ver=0;
    for (int height:{720,1080,1440,1080}) {
        const int width=height*16/9;
        auto& w=g_ccw;
        w=CcWin{};
        w.W=width;
        w.H=height;
        w.s=std::clamp(height/1080.f,0.75f,2.5f);
        auto& v=w.v;
        v.open=true;
        v.who=1;
        v.base="Lucia";
        v.tabs={"Character","Face","Body","Clothes","Hair","Settings"};
        v.tab_changed.resize(v.tabs.size());
        v.keys="Keyboard";
        {
            auto previous=v;
            v.tab=5;
            su_settings_rows(v);
            v.ver=++ver;
            for(int j=0;j<int(v.rows.size());++j)
                if(v.rows[j].act==A_SETTING){v.sel=j;break;}
            if(v.rows.size()<4 || v.rows[1].text!="worldsmith by worldsmithh" ||
               v.rows[3].text!="Research by KLVS and Z-ROX" || !su_render(v,w,width,height))return 119;
            const auto creditArea=su_lay();
            if(!g_su.fmt[SF_HELPW] || w.scroll!=0 || su_row_hh(v,1)<=0 ||
               su_row_top(v,3)+su_row_hh(v,3)>creditArea.bot-creditArea.top)return 120;
            printf("PASS Settings credits visible at %d pixels: %s, %s\n",height,v.rows[1].text.c_str(),v.rows[3].text.c_str());
            v=previous;
            auto& b=finder_ui::box;
            b.active=true;
            b.index.push_back({P_FACE,A_FS,1,-1,"Nose bridge","Face","Nose","nose bridge 鼻梁"});
            b.query="鼻梁";b.refresh();finder_ui::draw(v);v.ver=++ver;
            if(v.sel!=2||!su_render(v,w,width,height))return 116;
            v=previous;b.numeric=true;b.row.text="Nose bridge";b.range={-5,5,"mm"};b.query="-1,5";
            finder_ui::draw(v);v.ver=++ver;
            if(v.rows.size()!=4||!su_render(v,w,width,height))return 117;
            b={};v=previous;
            variants::ui.page=variants::Browser::Crowd;
            variants::ui.crowd.resize(2);
            variants::ui.selected=1;variants::ui.suggested=0;
            g_people={{"fixture","Alex"}};
            variants::rows(v);v.ver=++ver;
            if(v.rows.back().act!=variants::ConfirmAdult||!su_render(v,w,width,height))return 118;
            variants::ui={};g_people.clear();v=previous;
            printf("PASS search, decimal and nearby confirmation panels at %d pixels\n",height);
        }
        {
            const auto previous=v;
            v.who=3;
            v.tab=1;
            v.tabs={"Character","Choose who to edit"};
            v.tab_changed.resize(2);
            v.base="NPC variants";
            auto& state=variants::ui;
            state.page=variants::Browser::Outfits;
            state.model=21;
            state.kits={{5,true},{99,false},{101,true}};
            v.ver=++ver;
            variants::rows(v);
            if (v.rows.size()!=7 || v.rows[5].act!=variants::Kit || v.rows[5].arg!=1) return 81;
            v.sel=5;
            CcEv queued;
            queued.type=editor_input::Press;
            queued.a=v.sel;
            if (!queued.bind(v) || !queued.matches_row(v) || !su_render(v,w,width,height)) return 82;
            ++state.revision;
            v.rows.clear();
            variants::rows(v);
            if (queued.matches_row(v)) return 83;
            state.page=variants::Browser::Preview;
            state.session=27;
            state.checked=state.equipped=true;
            state.target.model=21;
            state.target.kit=99;
            state.target.frame=state.target.size=1;
            state.target.outfit={{1,3},{2,4},{3,5}};
            g_pe.base_ok=true;
            v.rows.clear();
            v.ver=++ver;
            v.npc="Test NPC";
            v.npc_session=state.session;
            variants::rows(v);
            if (v.rows.back().act!=variants::Export || !su_render(v,w,width,height)) return 84;
            g_pe.base_ok=false;
            state=variants::Browser{};
            v=previous;
            printf("PASS NPC outfit rows, stale click rejection and partial preview at %d pixels\n",height);
        }
        {
            const auto previous=v;
            const auto savedDir=g_dir;
            g_dir=std::filesystem::temp_directory_path()/L"sharing-paint";
            mockDocs=g_dir/L"Documents";
            g_pe.on=g_pe.base_ok=true;
            g_pe.session=21;
            v.tab=1;v.tabs={"Character","Saved characters"};v.tab_changed.resize(2);
            v.who=3;v.npc="NPC";v.npc_session=21;
            v.ver=++ver;
            sharing::rows(v);
            if (v.rows.size()<4 || v.rows[0].act!=sharing::SaveNPC || v.rows[1].act!=A_IX_PASTE) return 97;
            cc_row(v,6,"NPC / Élodie 東京  [ab42ce]",sharing::Person,0);
            v.rows.back().shareable=true;
            v.rows.back().transaction=122;
            v.sel=int(v.rows.size())-1;
            CcEv click{editor_input::Press,v.sel};
            if (!click.bind(v) || !click.matches_row(v) || !su_render(v,w,width,height)) return 98;
            ++v.rows.back().transaction;
            if (click.matches_row(v)) return 99;
            v.rows.back().naming=true;
            v.ver=++ver;
            if(!su_render(v,w,width,height))return 100;
            g_pe={};g_dir=savedDir;v=previous;
            printf("PASS private Save, Import, Share, naming and stale draft click at %d pixels\n",height);
        }
        for (int grid:{0,1}) {
            v.tab=grid ? 3 : 2;
            v.ver=++ver;
            v.rows.clear();
            for (int i=0;i<(grid ? 1101 : 12);++i) {
                CcRow r;
                r.kind=grid ? 6 : 1;
                r.pic=grid ? (i%3 ? 52 : 50) : -1;
                r.gx=i%3;
                r.text=grid ? (i%3==1 ? "Long sleeve patterned overshirt" : "Shirt "+std::to_string(i+1))
                            : "Adjustment "+std::to_string(i+1);
                r.value=grid ? "" : "50";
                r.frac=.5f;
                r.wk=0;
                if(grid) {
                    r.favorite_key=uint64_t(i+1)<<32;
                    r.favorite=(i%2)==0;
                }
                v.rows.push_back(r);
            }
            v.sel=grid ? 550 : 2;
            if (!su_render(v,w,width,height)) return 1;
            if(grid) {
                unsigned stars=0;
                for(const auto& box:g_suh.boxes) if(box.kind==19) {
                    int hit=-1;
                    if(su_hit_box(int((box.x0+box.x1)/2),int((box.y0+box.y1)/2),&hit)!=19 || hit!=box.i) return 21;
                    ++stars;
                }
                if(!stars) return 22;
            }
            const auto area=su_lay();
            if (area.bot<=area.top || cc_row_y(int(v.rows.size()))<=0) return 2;
            if (!grid && su_row_at(area,area.list_x0+4,area.top+1)!=0) return 3;
            if (grid && (su_row_top(v,550)!=su_row_top(v,549) || su_row_hh(v,550)<=0)) return 4;
            auto start=std::chrono::steady_clock::now();
            for (int i=0;i<30;++i) {
                if (!su_render(v,w,width,height)) return 5;
            }
            const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
            printf("height %d grid %d mean ms %.4f\n",height,grid,ms/30);
            if (height==1080 && !std::filesystem::exists(grid ? L"grid.png" : L"panel.png") && !su_save_png(grid ? L"grid.png" : L"panel.png")) return 6;
        }
        // Render both states without calling the game or opening any wardrobe.
        {
            auto prior=v;
            auto state=g_cc;
            const auto who=g_cc_who, player=g_who_played;
            g_cc.open=true;
            g_cc.page=P_OUTFITS;
            for(int lead:{1,2}){
                g_cc_who=g_who_played=lead==1?PERSCHAR_LUCIA:PERSCHAR_JASON;
                v.who=lead;v.base=lead==1?"Lucia":"Jason";v.tab=3;v.tabs[3]="Outfits";
                CcEv check{editor_input::Press,3};
                for(bool confirm:{false,true}){
                    if(confirm){
                        gtaward::Book b;
                        b.who=g_cc_who;b.load=g_load_over_gen;b.copy=g_doll.ptr;b.gen=g_wd_gen;
                        b.clothes.resize(6);
                        gtaward::pending={g_now,8,b};
                    }
                    v.rows.clear();v.sel=3;v.ver=++ver;w.scroll=0;
                    cc_row(v,2,lead==1?"OUTFITS - LUCIA":"OUTFITS - JASON");
                    wd_clothes_filter_row(v);
                    gtaward::row(v);
                    cc_row(v,2,"MODMEE PRESETS");
                    cc_row(v,0,"Save what "+v.base+" wears now as a Modmee preset",A_OUTFIT_NEW);
                    if(v.rows.size()!=7 || v.rows[3].act!=(confirm?gtaward::Confirm:gtaward::Check))return 86;
                    if(!confirm && (!check.bind(v)||!check.matches_row(v)))return 87;
                    if(confirm && (check.matches_row(v)||v.rows[3].arg!=8))return 88;
                    if(!su_render(v,w,width,height))return 89;
                    if(lead==1 && height==1080 && !su_save_png(confirm?L"confirm.png":L"wardrobe.png"))return 90;
                }
                gtaward::cancel();
            }
            g_cc=state;g_cc_who=who;g_who_played=player;v=prior;
            puts("PASS GTA wardrobe and confirmation on both leads, stale click blocked");
        }
        // Retain a frequently used card across 2,554 synthetic local loads.
        // Use real Direct2D references and the live cache hit and eviction paths.
        {
            su_thumbs_free();
            auto old=g_su_thumb_dir;
            g_su_thumb_dir=L"unpopulated/";
            for(unsigned n=1;n<=2554;++n) {
                ID2D1Bitmap* bm=nullptr;
                const auto props=D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
                if(FAILED(g_su.rt->CreateBitmap(D2D1::SizeU(1,1),nullptr,0,&props,&bm)))return 61;
                g_su_thumbs.emplace(n,SuThumb{bm,++g_su_visit});++g_su_thumbs_have;
                su_trim_local();
                if(!su_thumb(g_su.rt,1,0)||g_su_thumbs_have>96)return 62;
            }
            if(g_su_thumbs.count(2)||!g_su_thumbs.count(2554)||g_su_thumbs.size()!=96)return 63;
            for(unsigned i=0;i<4200;i++)if(su_thumb(g_su.rt,i+3000,1))return 64;
            if(g_su_missing.size()!=4096||g_su_thumbs.size()!=96)return 65;
            su_thumbs_gen(g_su_tgen_seen+1);
            if(!g_su_missing.empty() || g_su_thumbs_have!=96)return 66;
            su_thumbs_free();g_su_thumb_dir=old;
            if(g_su_thumbs_have||!g_su_thumbs.empty())return 67;
            puts("PASS local card cache 2554 loads, 96 retained, hot card kept, 4200 misses, 0 after release");
        }
        // Give real catalogue items synthetic, deliberately shared placements.
        // Verify the clothing-style strip, search terms and routing at every scale.
        {
            auto prior=v;
            v.rows.clear();v.tab=3;v.tabs[3]="Tattoos";v.sel=0;v.ver=++ver;w.scroll=0;
            g_wd_read=std::size(wd::PIECES);g_wd_kits.resize(g_wd_read);
            g_wd_slots_done=true;g_wd_kind_slots.resize(WD_N);
            std::vector<uint16_t> ink;
            constexpr uint32_t slots[]={0x13090c0c,0x13090c0c,0xcdd20c03,0x40520ccd,0x1509eaff,0x17c09418,0x12926679,0x256a3a62};
            for(uint16_t i=0;i<g_wd_read && ink.size()<std::size(slots);++i)if(wd::PIECES[i].cat==38){
                const auto h=wd::PIECES[i].h;
                g_wd_slot[h]=slots[ink.size()];g_wd_kits[i].items={h};ink.push_back(i);
            }
            if(ink.size()!=8)return 51;
            const auto priorPage=g_cc.page;
            g_cc.page=P_WD-2;g_ink_groups={};g_cc.search.clear();
            auto draw=[&]{
                v.rows.clear();
                cc_row(v,3,"",A_SEARCH,0,"Search by design, body area or item ID");
                su_wd_cards(v,38,ink,{},0,nullptr);
                arrange_cards(v.rows,0,1);
            };
            draw();
            if(v.kinds.size()!=8 || v.kind_count.size()!=8 || v.kind!=0 || v.kind_count[0]!=8)return 52;
            auto back=std::find(v.kinds.begin(),v.kinds.end(),"Back");
            if(back==v.kinds.end())return 53;
            const int ix=int(back-v.kinds.begin());
            su_kind_pick(ix);
            draw();
            if(v.kind!=ix || v.kind_count[ix]!=2)return 53;
            for(int j=0;j<int(v.rows.size());++j)if(v.rows[j].act==A_WD_PIECE){v.sel=j;break;}
            if(std::count_if(v.rows.begin(),v.rows.end(),[](auto& r){return r.act==A_WD_PIECE;})!=2)return 54;
            for(auto q:{"upper back","torso front","knee right","left hand","arm right","neck","ankle left"}){
                unsigned found=0;
                for(auto i:ink){
                    const auto h=wd::PIECES[i].h;
                    found+=WdSearch(q).matches(h,su_ink_location(h,i).terms);
                }
                if(found!=(!strcmp(q,"upper back")?2u:1u))return 55;
            }
            if(!su_render(v,w,width,height))return 56;
            if(height==1080 && !su_save_png(L"tattoos.png"))return 57;
            for(int i=0;i<8;++i){
                su_kind_pick(i);draw();
                if(v.kind!=i || std::count_if(v.rows.begin(),v.rows.end(),[](auto& r){return r.act==A_WD_PIECE;})!=v.kind_count[i])return 58;
            }
            g_cc.page=priorPage;g_ink_groups={};
            printf("PASS tattoo browser height %d, 7 areas, placement search and wardrobe strip routing\n",height);
            v=prior;g_wd_slots_done=false;g_wd_read=0;g_wd_kits.clear();g_wd_slot.clear();g_wd_kind_slots.clear();
        }
        // Exercise the same hit routing as the real mouse path, at every DPI.
        v.rows.clear();v.tab=1;v.sel=0;v.ver=++ver;w.scroll=0;
        cc_row(v,7,"Pose\x1f" "Live|Hold|Left|Sway|Right|Nod|Shake|Tilt",A_STUDIO_POSE,0,"00000100");
        v.rows.back().pic=60;
        if(!su_render(v,w,width,height))return 30;
        int mask=0;
        for(auto& b:g_suh.boxes)if(b.kind==21){
            int hit=-1;
            if(su_hit_box(int((b.x0+b.x1)/2),int((b.y0+b.y1)/2),&hit)!=21 || hit!=b.i)return 31;
            mask|=1<<b.i;
        }
        if(mask!=255)return 32;
        if(height==1080 && !su_save_png(L"studio.png"))return 33;
        for(int style:{1,2}){
            v.ver=++ver;v.rows.clear();v.tab=3;v.card_style=style;
            for(int j=0;j<12;++j){
                cc_row(v,6,"Cotton jacket",A_WD_PIECE,j);
                auto& r=v.rows.back();r.pic=j?51:50;r.var="Style "+std::to_string(j+1);r.wk=0;
            }
            arrange_cards(v.rows,0,style);
            if(!su_render(v,w,width,height))return 34;
            bool more=false;
            for(auto& b:g_suh.boxes)if(b.kind==20){
                int hit=-1;
                if(su_hit_box(int((b.x0+b.x1)/2),int((b.y0+b.y1)/2),&hit)!=20 || hit!=b.i)return 35;
                more=true;
            }
            if(more!=(style==1))return 36;
            if(style==2 && (v.rows[1].gx!=1||v.rows[2].pic!=50||su_row_top(v,2)<=su_row_top(v,1)))return 37;
        }
        v.card_style=0;
        puts("PASS preview pose wheel, larger cards and expanded variants");
        if(height==1080){
            v.ver=++ver;v.rows.clear();v.tab=0;v.sel=2;
            cc_row(v,0,"Custom characters",985,0,"Hide list",true);v.rows.back().pic=80;
            cc_row(v,8,"Miku",986,4,"Ready");v.rows.back().pic=81;
            cc_row(v,8,"Trevor",986,6,"Selected",true);v.rows.back().pic=81;
            cc_row(v,8,"Firefighter",986,5,"Played");v.rows.back().pic=81;
            cc_row(v,0,"Play as Trevor",981,6,"Keep inventory");v.rows.back().pic=82;
            cc_row(v,0,"Switch bodies",984,6,"No story inventory");
            if(!su_render(v,w,width,height)||!su_save_png(L"models.png"))return 38;
            auto previous=v;
            g_ccui.view=v;
            imported::panel::begin(L"fixture/none",7,true);
            imported::panel::name="Trevor";
            imported::panel::show("Checking textures...");
            v=g_ccui.view;v.ver=++ver;
            if(!v.inline_load||v.rows.size()!=3||v.rows[2].act!=983||v.tabs!=previous.tabs||
               !su_render(v,w,width,height)||!g_suh.boxes.empty()||!su_save_png(L"viewer-load.png"))return 41;
            imported::panel::report("Nearby outfits changed. Retry this model.");
            v=g_ccui.view;v.ver=++ver;
            if(v.busy||v.rows.size()!=3||v.rows[2].text!="Back to characters"||
               !su_render(v,w,width,height)||!g_suh.boxes.empty()||!su_save_png(L"viewer-retry.png"))return 42;
            imported::panel::hide();
            v=previous;v.ver=++ver;
            namespace studio=imported::studio;
            studio::session=8;imported::model_mesh::regions.mask=0xe06u;
            studio::shape[1]=10;studio::shape[2]=6;studio::shape[4]=-8;
            studio::hint="Live preview   /   Save fit to keep";
            for(int pg=0;pg<studio::PageCount;pg++){
                studio::page=pg;v=CcView{};
                studio::rows(v,"Astronaut + jacket",pg!=studio::BodyPage,1023);
                v.ver=++ver;
                if(v.rows.empty()||!su_render(v,w,width,height))return 39;
                const wchar_t* image=pg==studio::FacePage?L"regional.png":pg==studio::ArmsPage?L"muscle.png":
                    pg==studio::Proportions?L"sides.png":pg==studio::BodyPage?L"model-edit.png":pg==studio::ClothingPage?L"layer-fit.png":nullptr;
                if(image&&!su_save_png(image))return 40;
            }
            namespace closet=imported::outfits;
            size_t candidates=0,listed=0,kinds=0,groups=0;
            for(int page:{3,4})for(int k:WD_PAGES[page].kinds){
                ++kinds;closet::browse(k);groups+=closet::state.catalog.size();
                for(int arg:wd_kind_list(k)){
                    const auto item=wd_arg_item(arg);
                    if(!closet::available({arg,k,item}))continue;
                    ++candidates;
                    const auto& group=closet::state.variants.at(closet::family(item.h));
                    listed+=std::count_if(group.begin(),group.end(),[&](auto x){return x.arg==arg&&x.item==item;});
                }
                for(int offset=0;offset<int(closet::state.catalog.size());offset+=closet::limit){
                    closet::state.offset=offset;
                    CcView check{};closet::rows(check);
                    size_t count=0;
                    for(auto& r:check.rows)if(r.act==closet::Try||r.act==closet::Variants){
                        if(!wd_arg_ok(r.arg)||wd_arg_kind(r.arg)!=k)return 42;
                        count++;
                    }
                    if(count!=std::min(size_t(closet::limit),closet::state.catalog.size()-offset))return 43;
                }
            }
            if(candidates!=listed||listed<1000||kinds!=34||groups>=listed)return 44;
            printf("PASS %zu grouped styles with all color choices preserved\n",groups);
            printf("PASS imported wardrobe %zu catalog choices across %zu categories and all pages\n",listed,kinds);
            closet::browse(4);studio::page=studio::ClothingPage;v=CcView{};
            studio::rows(v,"Astronaut + jacket",true,1023);v.ver=++ver;
            if(!su_render(v,w,width,height)||!su_save_png(L"game-clothes.png"))return 45;
            closet::clear();studio::session=0;studio::shape={};imported::model_mesh::regions={};v=previous;v.ver=++ver;
            puts("PASS F5 imported model normal rows on all pages");
        }
        for(int busy:{1,0}) {
            CcView progress;
            progress.open=true;
            progress.import_id=12;
            progress.base="Imported character";
            progress.busy=busy;
            progress.note=busy?"Loading model and textures...":"Model unavailable this session.";
            progress.keys=busy?"Keep the game in focus  /  3 s":"Open the editor to try again.";
            if(!su_render(progress,w,width,height)||!g_suh.boxes.empty())return 10;
            auto button=modmee::panel::import_button(w.s);
            if(!button.contains(36*w.s,200*w.s)||button.contains(36*w.s,185*w.s))return 11;
            if(busy && height==1080 && !su_save_png(L"import.png"))return 12;
        }
        if (height==1440) su_free();
    }
    if (argc>1 && !strcmp(argv[1],"--soak")) {
        auto& w=g_ccw;
        auto& v=w.v;
        const auto self=GetCurrentProcess();
        const auto handles=GetGuiResources(self,GR_GDIOBJECTS);
        DWORD peak=handles;
        for (int i=0;i<3000;++i) {
            v.sel=(i*37)%int(v.rows.size());
            if (i%100==0) {
                su_free();
                w.H=(i/100)%2 ? 1080 : 720;
                w.W=w.H*16/9;
                w.s=std::clamp(w.H/1080.f,.75f,2.5f);
                v.ver=++ver;
            }
            if (!su_render(v,w,w.W,w.H)) return 7;
            const auto l=su_lay();
            const auto y=l.top+su_row_top(v,v.sel)-su_scroll_now();
            if (y<l.top || y>=l.bot) return 8;
            peak=std::max(peak,GetGuiResources(self,GR_GDIOBJECTS));
        }
        const auto finalCount=GetGuiResources(self,GR_GDIOBJECTS);
        printf("GDI objects start %lu peak %lu final %lu\n",handles,peak,finalCount);
        if (finalCount>handles+2 || peak>handles+4) return 9;
        puts("PASS 3000 scrolled frames with 30 renderer resets");
    }
    su_free();
    if (SUCCEEDED(co)) CoUninitialize();
    puts("PASS 8 import panels and button bounds");
    puts("PASS 248 offscreen paints, resize and recreate");
}
