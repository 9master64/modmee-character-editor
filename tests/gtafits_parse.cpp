#include "gtafits.hpp"
#include <fstream>
#include <cassert>
#include <cstdio>
using namespace gtafits;
std::string read(std::string name) {
    std::ifstream f(name+".public",std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f),{});
}
int main(){
    for(auto s:{"http://gtafits.com/outfit/1","https://gtafits.com@evil.com/outfit/1","https://gtafits.com/outfit/01","https://gtafits.com/outfit/1?x","https://gtafits.com/outfit/2/","https://gtafits.com/outfit/-1","https://gtafits.com/outfit/12345678901","file:///a","https://gtafits.com/outfit/%31"})assert(link(s).empty());
    assert(link("https://gtafits.com/outfit/3015")=="3015");
    assert(!imageName("../a.png")&&!imageName("12345678-aaaa-aaaa-bbbb-123456789012.jpg?x"));
    assert(!parse(std::string(maxHtml+1,' '),"1").lead);
    assert(listing("offline",0).empty());
    assert(parse(read("3020"),"3020").lead==3);
    auto bad=read("list");
    bad.replace(bad.find("<img src=\"https://cdn.gtafits.com/gta6/comps/")+18,3,"bad");
    assert(listing(bad,0).front().file.empty());
    int i=0;
    for(auto file:{"list","listoutfits-jason","listoutfits-lucia"}) {
        auto cards=listing(read(file),i);
        assert(cards.size()==(i?48:36));
        assert(matches(cards,"").size()==cards.size());
        auto hits=matches(cards,"bLuE");
        assert(hits.size()==7 && hits[6]==15 && hits[0]==7);
        assert(matches(cards,"blue & go")==std::vector<size_t>{11});
        assert(matches(cards,"not listed").empty());
        if(i)assert(matches(cards,"wear 47")==std::vector<size_t>{47});
        for(auto& c:cards)assert(imageName(c.file));
        printf("list %d: %zu cards\n",i++,cards.size());
    }
    for(std::string id:{"3015","3019"}) {
        auto s=read(id);auto o=parse(s,id);
        assert(o.lead==(id=="3015"?1:2) && o.tags.size()==size_t(o.lead+6));
        for(auto& t:o.tags){assert(t.hash);printf("%08x %s\n",t.hash,t.label.c_str());}
        assert(!parse(s,"1").lead && !parse(s.substr(0,s.find("</tbody>")),id).lead);
        auto swapped=s;swapped.replace(swapped.find("href=\"/outfits/"),15,"blocked");
        assert(!parse(swapped,id).lead);
        auto pos=s.find(" tagged pieces");s[pos-1]='9';assert(!parse(s,id).lead);
    }
}
