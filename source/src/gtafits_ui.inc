// Clothes page. Network results cannot issue actions. Only Try reaches
// the regular wardrobe edit transaction, after all selected rows revalidate.
namespace gf {
using namespace gtafits;
struct Pick {
    int arg=-1;
    std::string reason;
    bool adapted=false,conflict=false,chosen=false;
};
struct Screen {
    bool open=false,loading=false;
    int filter=0,page=0,saved=1,lead=0;
    std::string detail,error,query;
    std::vector<size_t> hits;
    uint64_t photoDue=0;
    std::vector<Card> cards;
    Outfit outfit;
    std::vector<Pick> picks;
} ui;
uint64_t revision=1;
int lead(){
    return g_cc_who==PERSCHAR_JASON && wd_clothing_body()==2?1:
           g_cc_who==PERSCHAR_LUCIA && wd_clothing_body()==1?2:0;
}
bool indexed(){return wd_kits_ready() && g_wd_slots_done && !g_wd_unavailable;}
std::string fullName(const wd::Piece& p) {
    std::string s=wd::STR[p.name];
    if(p.var)s+=" ("+std::string(wd::STR[p.var])+")";
    return s;
}
Pick resolve(const Tag& t,int owner,int target) {
    auto miss=[](const char* msg){return Pick{-1,msg};};
    auto src=t.hash?wd_find(t.hash):nullptr;
    if(!src || !src->name)return miss("ID unavailable");
    if(fullName(*src)!=t.label)return miss("Name or colour mismatch");
    if(!su_outfit_kind(src->cat))return miss("Outside Clothes and accessories");
    auto exact=src;
    if(src->sex && src->sex!=target){
        if(owner==3 || !wd_garment(src->cat))return miss("Other character");
        exact=nullptr;
        for(auto& p:wd::PIECES)
            if(p.cat==src->cat && p.sex==target && p.name==src->name && p.var==src->var){
                if(exact)return miss("Ambiguous variant");
                exact=&p;
            }
        if(!exact)return miss("No matching cut");
    }
    if(!target || !wd_fits(*exact,3-target))return miss("Other character");
    if(!wd_usable(*exact)||wd_hidden_fit(exact->h))return miss("Unavailable in this wardrobe");
    if(wd_places(exact->h).empty())return miss("Unknown clothing slot");
    return {int(exact-wd::PIECES),{},src!=exact};
}
bool clash(int a,int b){
    if(a<0||b<0)return false;
    int x=wd_arg_kind(a),y=wd_arg_kind(b);
    return x==y || (modmee::wardrobe::blocked(x)&wd_bit(y)) ||
        wd_share_place(wd_places(wd_arg_item(a).h),wd_places(wd_arg_item(b).h));
}
void match(){
    ui.lead=lead();ui.picks.clear();++revision;
    if(!indexed()||!ui.lead)return;
    for(auto& t:ui.outfit.tags)ui.picks.push_back(resolve(t,ui.outfit.lead,ui.lead));
    for(size_t i=0;i<ui.picks.size();++i)for(size_t k=0;k<i;++k)
        if(clash(ui.picks[i].arg,ui.picks[k].arg))ui.picks[i].conflict=ui.picks[k].conflict=true;
    for(auto& p:ui.picks)p.chosen=p.arg>=0 && !p.conflict && ui.outfit.lead!=3;
}
void jump(int sel=1){++revision;++g_cc.top;g_cc.sel=sel;}
void close(){
    if(ui.open){g_cc.search.clear();gtafits::cancel();ui={};++revision;}
}
void photos(){
    ui.photoDue=0;
    Job j;
    for(size_t n=ui.page*pageSize;n<ui.hits.size()&&n<(ui.page+1)*pageSize;++n){
        auto& card=ui.cards[ui.hits[n]];
        if(!card.photo&&!card.file.empty())j.photos.push_back(card);
    }
    if(!j.photos.empty())gtafits::start(std::move(j));
}
void request(std::string id={}){
    ui.photoDue=0;
    if(id.empty()){
        ui.cards.clear();ui.hits.clear();ui.page=0;
        g_cc.search.clear();ui.query.clear();
    }
    ui.detail=id;ui.outfit={};ui.picks.clear();ui.error.clear();
    ui.loading=gtafits::start({ui.filter,id});
    if(!ui.loading)ui.error="Could not start outfit reader.";
    jump();
}
void receive(Result r){
    if(!ui.open)return;
    if(!r.photoId.empty()){
        for(auto& c:ui.cards)if(c.id==r.photoId)c.photo=r.photo;
        return;
    }
    if(!ui.loading)return;
    ui.loading=false;ui.error=r.error;
    if(!ui.error.empty()){++revision;return;}
    if(ui.detail.empty()){
        ui.cards=std::move(r.cards);ui.hits=matches(ui.cards,ui.query);++revision;
        photos();
    }else if(r.outfit.id==ui.detail){
        ui.outfit=std::move(r.outfit);
        match();
    }else ui.error="Outfit changed. Please retry.";
}
std::string clipboard(){
    if(!OpenClipboard(nullptr))return {};
    char ascii[80]{};size_t len=0;
    if(auto h=GetClipboardData(CF_UNICODETEXT)){
        auto count=std::min<size_t>(GlobalSize(h)/sizeof(wchar_t),sizeof ascii);
        if(auto s=static_cast<const wchar_t*>(GlobalLock(h))){
            while(len<count && s[len]>0 && s[len]<128)ascii[len]=char(s[len]),++len;
            if(len==count||s[len]!=0)len=0;
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return gtafits::link(View(ascii,len));
}
bool compatible(){return ui.lead && (ui.outfit.lead==ui.lead||ui.outfit.lead==3);}
int count(){return int(std::count_if(ui.picks.begin(),ui.picks.end(),[](auto& p){return p.chosen;}));}
void apply(){
    if(!compatible()||ui.lead!=lead()||!indexed()||ui.loading||ui.detail.empty()||ui.detail!=ui.outfit.id||
       ui.picks.size()!=ui.outfit.tags.size()||!count()||g_pe.on||g_wear_cross||g_cc.cmp||!g_cc.open||
       g_cc.page!=P_WD-3||su_tryon_on()||g_wd_bake_saved||!sharing::guard()){
        g_cc_note="Character or preview changed. Review again.";return;
    }
    std::vector<int> args;
    for(size_t i=0;i<ui.picks.size();++i){
        auto& p=ui.picks[i];
        if(!p.chosen)continue;
        if(p.arg<0||resolve(ui.outfit.tags[i],ui.outfit.lead,ui.lead).arg!=p.arg||
           std::any_of(args.begin(),args.end(),[&](int a){return clash(a,p.arg);})){
            match();g_cc_note="Wardrobe changed. Review the list again.";return;
        }
        args.push_back(p.arg);
    }
    // Same category replacement as saved outfits, leaving other categories alone.
    // Do not toggle an already worn piece off, even in Layered mode.
    auto next=g_wear;
    for(auto a:args)su_put(next,wd_arg_kind(a),{wd_arg_item(a)});
    for(auto a:args)if(!next.has(wd_arg_kind(a))||next.kinds.at(wd_arg_kind(a))!=std::vector<Item>{wd_arg_item(a)}){
        g_cc_note="These pieces cannot be combined. Nothing applied.";return;
    }
    if(next.kinds==g_wear.kinds){g_cc_note="Already selected.";return;}
    g_wear=std::move(next);
    wd_changed("Trying "+std::to_string(args.size())+" pieces. Undo before closing F5 to revert.");
    ++revision;
}
bool rows(CcView& v){
    if(!ui.open)return false;
    if(ui.detail.empty()&&ui.query!=g_cc.search){
        ui.query=g_cc.search;
        ui.hits=matches(ui.cards,ui.query);
        ui.page=0;
        ++revision;
        // Never cancel a pending list fetch. Delay thumbnails during rapid typing.
        if(!ui.loading){
            gtafits::cancel();
            ui.photoDue=GetTickCount64()+220;
        }
    }
    if(ui.photoDue&&GetTickCount64()>=ui.photoDue)photos();
    Result r;while(gtafits::poll(r))receive(std::move(r));
    bool detail=!ui.detail.empty();
    v.fitsList=(detail?-1:1)*(1+ui.filter*100+ui.page);
    v.keys="Choose an outfit to review   Enter select   Undo reverts a try-on";
    size_t first=v.rows.size();
    if(!detail){
        cc_row(v,2,"GTAFits   /   Browse outfits");
        cc_row(v,7,"Show\x1f" "Latest|Jason|Lucia",Filter,0,ui.filter==0?"100":ui.filter==1?"010":"001");
        cc_row(v,3,g_cc.search,A_SEARCH,0,"Search titles in this feed");
        if(!ui.loading)cc_row(v,0,"Paste outfit link",Paste,0,"gtafits.com");
        cc_row(v,0,"Back to Clothes",Close);
        if(!ui.cards.empty()&&ui.hits.empty())
            cc_row(v,4,"0 matches in this feed. Clear the search or choose another feed.");
        if(!ui.hits.empty()){
            size_t pages=(ui.hits.size()+pageSize-1)/pageSize;
            auto total=std::to_string(ui.hits.size())+(ui.query.empty()?" outfits":ui.hits.size()==1?" match":" matches");
            cc_row(v,2,total+"   /   Page "+std::to_string(ui.page+1)+" of "+std::to_string(pages));
            for(size_t n=ui.page*pageSize;n<ui.hits.size()&&n<(ui.page+1)*pageSize;++n){
                size_t i=ui.hits[n];
                auto& c=ui.cards[i];
                cc_row(v,0,c.title,Select,int(i),ui.filter==1?"Jason   /   Review":ui.filter==2?"Lucia   /   Review":"Review outfit");
                v.rows.back().pic=96;v.rows.back().outfitPhoto=c.photo;
            }
            if(ui.page+1<int(pages))cc_row(v,0,"Next page",Page,ui.page+1);
            if(ui.page)cc_row(v,0,"Previous page",Page,ui.page-1);
        }
    }else{
        cc_row(v,2,"GTAFits   /   Review");
        cc_row(v,0,"Back to outfits",Back);
        if(ui.outfit.lead){
            if(lead()!=ui.lead || (!ui.picks.size() && indexed()&&lead()))match();
            auto& o=ui.outfit;
            cc_row(v,4,std::string(o.lead==3?"Both leads":o.lead==1?"Jason":"Lucia")+"   /   "+o.title);
            if(!compatible())cc_row(v,4,"Wrong lead or body. Switch to the matching character to try this outfit.");
            else if(!indexed())cc_row(v,4,"Waiting for the wardrobe index. Close F5 once in free roam if needed.");
            else {
                cc_row(v,4,"Choose one per conflict. Only selected categories change. Undo before closing F5 to revert.");
                if(o.lead==3)cc_row(v,4,"Couple outfit. Select pieces for the current lead.");
            }
            for(size_t i=0;i<o.tags.size();++i){
                auto& t=o.tags[i];
                if(!compatible()||i>=ui.picks.size()){cc_row(v,4,t.label);continue;}
                auto& p=ui.picks[i];
                if(p.arg<0){cc_row(v,4,t.label+"  /  "+p.reason);continue;}
                std::string hint=p.chosen?"Selected":p.conflict?"Conflict - choose one":"Off";
                if(p.adapted)hint+=ui.lead==1?" / Jason cut":" / Lucia cut";
                cc_row(v,0,t.label,Toggle,int(i),hint+"   /   "+WD_SHORT[wd_arg_kind(p.arg)],p.chosen);
                v.rows.back().pic=97;
            }
            if(compatible()&&count()&&indexed()){
                cc_row(v,0,"Try on selected",Try,count(),std::to_string(count())+" of "+std::to_string(o.tags.size()));
                v.rows.back().pic=82;
            }else if(compatible()&&indexed())cc_row(v,4,"No pieces selected.");
            cc_row(v,0,"Back to outfits",Back);
        }
    }
    if(ui.loading)cc_row(v,4,detail?"Loading outfit...":"Loading GTAFits...");
    if(!ui.error.empty())cc_row(v,4,ui.error);
    if(!ui.loading&&(!detail||!ui.error.empty()))cc_row(v,0,detail?"Retry":"Refresh outfits",Refresh);
    for(size_t i=first;i<v.rows.size();++i)v.rows[i].transaction=revision;
    return true;
}
bool press(const CcRow& r,int chip){
    if(r.act<Open||r.act>Close)return false;
    if(!g_cc.open||g_cc.cmp||g_pe.on||g_wear_cross||g_cc.page!=P_WD-3)return true;
    if(r.act==Open){
        if(!ui.open){
            su_prev_back("GTAFits");g_cc.search.clear();g_cc_note.clear();
            ui.open=true;request();
        }
        return true;
    }
    if(!ui.open||r.transaction!=revision)return true;
    switch(r.act){
    case Filter:
        ui.filter=chip>=0&&chip<3?chip:(ui.filter+1)%3;
        request();break;
    case Refresh:request(ui.detail);break;
    case Page:
        if(r.arg>=0&&size_t(r.arg)*pageSize<ui.hits.size()){
            gtafits::cancel();ui.page=r.arg;jump(6);photos();
        }
        break;
    case Paste:{
        auto id=clipboard();
        if(id.empty()){g_cc_note="Copy https://gtafits.com/outfit/ followed by digits only.";break;}
        ui.saved=g_cc.sel;request(id);break;
    }
    case Select:
        if(r.arg>=0&&std::find(ui.hits.begin(),ui.hits.end(),size_t(r.arg))!=ui.hits.end()){
            ui.saved=g_cc.sel;request(ui.cards[r.arg].id);
        }
        break;
    case Back:
        gtafits::cancel();ui.loading=false;ui.detail.clear();ui.outfit={};ui.picks.clear();ui.error.clear();
        jump(ui.saved);photos();break;
    case Toggle:
        if(compatible()&&r.arg>=0&&size_t(r.arg)<ui.picks.size()){
            auto& p=ui.picks[r.arg];
            if(p.arg>=0){
                if(!p.chosen)for(auto& q:ui.picks)if(q.chosen && clash(p.arg,q.arg))q.chosen=false;
                p.chosen=!p.chosen;++revision;
            }
        }
        break;
    case Try:apply();break;
    case Close:close();jump(0);break;
    }
    return true;
}
}
