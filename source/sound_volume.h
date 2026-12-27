#pragma once
// The arithmetic behind the sound boost's quiet original (sound_boost.h duck()), apart from Windows so it can be tested.
#include <cmath>
#include <cstdint>
#include <algorithm>
namespace sbvol {
constexpr float by=.001f;
// The volume mixer moves in steps of 1 %: a volume above 0 and at or under 0.15 % was left there by BlueAsh.
inline bool ours(float c){return c>0&&c<=by*1.5f;}
inline float ducked(float c){return c<=0||ours(c)?c:c*by;} // 0 = the player turned PUBG off: stays
// x0.001 undone, twice if an older build ducked an already ducked volume (PUBG was then silent for good)
inline float original(float c){for(int k=0;k<4&&ours(c);k++)c/=by;return std::min(c,1.f);}

// Multiplies the captured sound back. A block louder than a ducked session can be (the volume still going down, a session that
// just opened) is silenced, never amplified. If it stays that loud for 1.5 s, this Windows hands the sound over before the
// volume: it is then passed on as it is. Before this check such a Windows meant no sound at all.
struct Gain {
    bool unscaled=false;uint64_t loudSince=0,quietOut=0;bool in=false;
    void apply(float* v,uint32_t frames,uint64_t ms){float pk=0;for(uint32_t i=0;i<frames*2;i++)pk=std::max(pk,std::fabs(v[i]));
        in=pk>(unscaled?.003f:.003f*by); // PUBG plays something that can be heard
        if(unscaled)return;
        if(pk>by*1.5f){if(!loudSince)loudSince=ms+1;else if(ms>1500&&ms+1-loudSince>1500){unscaled=true;return;}std::fill(v,v+size_t(frames)*2,0.f);}
        else{if(pk>by*.02f)loudSince=0;for(uint32_t i=0;i<frames*2;i++)v[i]/=by;}}
    // true once PUBG has been audible for 4 s of sound while nothing came out of the processing
    bool silent(const float* v,uint32_t frames){float pk=0;for(uint32_t i=0;i<frames*2;i++)pk=std::max(pk,std::fabs(v[i]));
        if(pk>1e-5f)quietOut=0;else if(in)quietOut+=frames;return quietOut>48000*4;}
};
}
