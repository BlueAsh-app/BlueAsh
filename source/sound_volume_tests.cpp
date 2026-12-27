// g++ -std=c++17 -Wall -Wextra -Werror sound_volume_tests.cpp
#include "sound_volume.h"
#include <cstdio>
#include <vector>
static int bad=0;static void ok(bool c,const char* n){if(!c){bad++;printf("FAIL %s\n",n);}}
static bool same(float a,float b){return std::fabs(a-b)<1e-4f;}
int main(){using namespace sbvol;
    for(float v:{1.f,.7f,.05f,.01f}){float d=ducked(v);ok(ours(d),"ducked is ours");ok(ducked(d)==d,"not ducked twice");ok(same(original(d),v),"own level back");ok(original(v)==v,"a player's level is left alone");}
    ok(same(original(.001f*.001f),1.f),"ducked twice by an older build: back to 100 %");ok(ducked(0)==0&&original(0)==0,"0 stays the player's choice");
    auto run=[](Gain& g,float level,int blocks,uint64_t& ms,float& out){for(int b=0;b<blocks;b++,ms+=10){std::vector<float> v(960,level);g.apply(v.data(),480,ms);out=v[0];}};
    {Gain g;uint64_t ms=0;float o=0;run(g,.0005f,50,ms,o);ok(same(o,.5f),"scaled back");run(g,.5f,50,ms,o);ok(o==0,"a loud block is never amplified");run(g,.0005f,50,ms,o);ok(same(o,.5f)&&!g.unscaled,"and the gain is kept");}
    {Gain g;uint64_t ms=0;float o=0;run(g,.3f,400,ms,o);ok(g.unscaled&&same(o,.3f),"capture not scaled: passed on as it is");}
    {Gain g;std::vector<float> z(960,0.f);bool s=false;for(int b=0;b<500&&!s;b++){std::vector<float> v(960,.0005f);g.apply(v.data(),480,b*10);s=g.silent(z.data(),480);}ok(s,"PUBG plays and nothing comes out: noticed");}
    {Gain g;std::vector<float> z(960,0.f);bool s=false;for(int b=0;b<900;b++){std::vector<float> v(960,0.f);g.apply(v.data(),480,b*10);s=s||g.silent(z.data(),480);}ok(!s,"a silent lobby is not an error");}
    printf(bad?"FAILED\n":"PASS\n");return bad;}
