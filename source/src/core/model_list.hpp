#pragma once
#include <string>
namespace modmee::models {
// Optional status export. Older slot modules continue to use the step API.
enum Stage { Unknown=0, Checking=1, Creating=2, Dressing=3, First=4, Second=5,
             Returning=6, Complete=7, Held=8, Loading=10, Timeout=20, Save=30, Readback=31, SceneChanged=32,
             CheckingReturn=33 };
inline std::string progress(int stage,bool actor){
    if(stage>=Loading && stage<=Loading+3)return "Loading character   "+std::to_string(stage-Loading)+" / 3";
    switch(stage){
    case Checking:return "Checking the scene...";
    case Creating:return "Creating preview...";
    case Dressing:return "Fitting the outfit...";
    case First:return "Checking textures...";
    case Second:return "Finishing the preview...";
    case Returning:return "Restoring the original character...";
    default:return actor?"Verifying both views...":"Loading model and textures...";
    }
}
inline std::string problem(int result,int stage) {
    if(result<=-7 && result>=-10)
        return std::to_string(-7-result)+" of 3 meshes loaded. Retry this model.";
    if(result==-3&&stage==CheckingReturn)return "Preview removed. Retry to finish the safety checks.";
    if(result==-3&&stage==SceneChanged)return "Nearby outfits changed. Retry this model.";
    if(result==-3&&stage==Save)return "Save interrupted the preview. Retry this model.";
    if(result==-3)return "Previous model still closing. Retry in a moment.";
    if(result==-4)return "An earlier preview is still in use. Choose another character.";
    if(stage>=Timeout && stage<=Timeout+3)
        return "Only "+std::to_string(stage-Timeout)+" of 3 meshes loaded. This preview is unavailable.";
    if(stage==Save)return "A save interrupted loading. Slot cleanup could not be verified.";
    if(stage==SceneChanged)return "Nearby outfits changed. Slot cleanup could not be verified.";
    if(stage==Readback)return "Preview did not match the model. Check the slot files.";
    if(result==-6)return "Could not confirm cleanup. Choose another character.";
    return "Model verification failed. Check the slot log.";
}
struct Slot {
    std::string name,reason;
    bool installed=false,ready=false,worked=false,retry=false;
    std::string status(bool current)const{
        if(!reason.empty())return retry?"Retry":"Unavailable";
        if(!ready)return "Check files";
        if(current)return "Selected";
        return worked?"Played":"Ready";
    }
};
}
