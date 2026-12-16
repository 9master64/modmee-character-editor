// Offline Direct2D check. Use the real editor types, layout and painter.
// No core initialization, plugin registration, game calls or window.
#include "plugin.cpp"

int main(int argc,char** argv) {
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
                v.rows.push_back(r);
            }
            v.sel=grid ? 550 : 2;
            if (!su_render(v,w,width,height)) return 1;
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
            if (height==1080 && ver<=4 && !su_save_png(grid ? L"grid.png" : L"panel.png")) return 6;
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
