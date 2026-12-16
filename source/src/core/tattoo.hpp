#pragma once
#include <string>
#include <string_view>
namespace modmee::ink {
enum Area { Head, Front, Back, Arms, Hands, Legs, Feet, Other, Count };
inline constexpr const char* names[Count] = {
    "Head and neck","Torso front","Back","Arms","Hands and wrists","Legs","Feet and ankles","Other"
};
// The exact placement is more specific than the broad appearance page.
// Match the limb first so the back of a knee never becomes a back piece.
inline Area area(std::string_view s) {
    auto has=[&](std::string_view part){return s.find(part)!=std::string_view::npos;};
    if (has("hand")||has("finger")||has("thumb")||has("wrist")) return Hands;
    if (has("foot")||has("ankle")||has("feet")) return Feet;
    if (has("arm")||has("elbow")||has("shoulder")) return Arms;
    if (has("leg")||has("thigh")||has("knee")||has("hip")) return Legs;
    if (has("neck")||has("ear")||has("face")||has("temple")||has("brow")||has("head")) return Head;
    if (has("back")) return Back;
    if (has("chest")||has("ribs")||has("stomach")||has("collar")||has("torso")) return Front;
    return Other;
}
struct Browser {
    static constexpr unsigned all=(1u<<Count)-1;
    unsigned expanded=0,results=all;
    std::string last;
    void search(const std::string& query) {
        if(last!=query){last=query;results=all;}
    }
    unsigned& mask(){return last.empty()?expanded:results;}
    bool open(int n){return n>=0 && n<Count && (mask()&(1u<<n));}
    void toggle(int n){if(n>=0 && n<Count)mask()^=1u<<n;}
};
}
