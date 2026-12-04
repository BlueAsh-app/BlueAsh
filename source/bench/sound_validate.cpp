// 사운드 부스트 검증 벤치: the shipped recordings (a nearby footstep, an M4 shot) through the real chain (sound_dsp.h), with
// numbers a player can feel. Not part of the app.
//   g++ -std=c++17 -O2 -I.. sound_validate.cpp -o sv.exe -lwinmm && ./sv.exe <footstep.wav> <gunshot.wav>
// For each game volume (0, -10, -20 dB) and each setting (off, 밸런스, 발소리 집중, and a plain compressor with make-up, the
// usual "loudness" approach, as a baseline): the footstep's level, the shot's peak and loudness, the footstep's margin over
// the shot, how far a footstep 0.3 s / 1.0 s after a shot is pushed down (pumping), and the latency.
// The game has been loud before (one shot 4 s earlier), as in a match, so the chain knows the game's level.
#include <windows.h>
#include "sound_dsp.h"
#include "sound_preview.h"
#include <cstdio>
using namespace sbdsp;
static double db(double v){return v>1e-9?20*std::log10(v):-180;}
static double rms(const std::vector<float>& s,size_t a,size_t b){double e=0;size_t n=0;for(size_t i=a;i<b&&i*2+1<s.size();i++){e+=s[i*2]*s[i*2]+s[i*2+1]*s[i*2+1];n+=2;}return n?std::sqrt(e/n):0;}
static double peak(const std::vector<float>& s,size_t a,size_t b){double p=0;for(size_t i=a;i<b&&i*2+1<s.size();i++)p=std::max({p,(double)std::fabs(s[i*2]),(double)std::fabs(s[i*2+1])});return p;}
static double loud50(const std::vector<float>& s,size_t a,size_t b){double m=0;size_t w=2400;for(size_t i=a;i+w<=b;i+=480)m=std::max(m,rms(s,i,i+w));return m;}
// a plain feed-forward compressor (-30 dBFS, 4:1, 5 ms / 120 ms) with make-up so a footstep comes out as loud as in 발소리 집중
struct Plain {double env=-120,mk=1;void run(std::vector<float>& s){double at=std::exp(-1/(.005*Rate)),rl=std::exp(-1/(.12*Rate));for(size_t i=0;i*2+1<s.size();i++){double x=std::max(std::fabs(s[i*2]),std::fabs(s[i*2+1])),d=db(x);env=d>env?at*env+(1-at)*d:rl*env+(1-rl)*d;double g=env>-30?(-30+(env+30)/4)-env:0,k=std::pow(10,g/20)*mk;
    for(int c=0;c<2;c++)s[i*2+c]=(float)std::clamp(s[i*2+c]*k,-.891,.891);}}};
// mode: -1 off, 0/1 the presets, 9 plain; the scene: (prime shot) 4 s, then the parts at their times
static std::vector<float> render(int mode,double plainMk,const std::vector<std::pair<const std::vector<float>*,double>>& parts,double gain,size_t total){
    std::vector<float> s(total*2,0.f);for(auto& p:parts){size_t at=(size_t)(p.second*Rate);for(size_t i=0;i<p.first->size()&&at+i<total;i++){float v=(float)((*p.first)[i]*gain);s[(at+i)*2]+=v;s[(at+i)*2+1]+=v;}}
    if(mode<0)return s;if(mode==9){Plain p;p.mk=plainMk;p.run(s);return s;}
    Chain c;c.setPreset(mode);c.enable(true);for(size_t i=0;i<total;i+=480)c.process(s.data()+i*2,std::min<size_t>(480,total-i));return s;}
int main(int argc,char** argv){if(argc<3){printf("usage: sv footstep.wav gunshot.wav\n");return 1;}
    auto w=[](const char* a){std::wstring p;for(const char* c=a;*c;c++)p+=(wchar_t)(unsigned char)*c;return sbprev::readWav(p);};
    std::wstring fp,gp;{int n=MultiByteToWideChar(CP_UTF8,0,argv[1],-1,nullptr,0);fp.resize(n);MultiByteToWideChar(CP_UTF8,0,argv[1],-1,&fp[0],n);fp.pop_back();n=MultiByteToWideChar(CP_UTF8,0,argv[2],-1,nullptr,0);gp.resize(n);MultiByteToWideChar(CP_UTF8,0,argv[2],-1,&gp[0],n);gp.pop_back();}(void)w;
    auto foot=sbprev::readWav(fp),gun=sbprev::readWav(gp);if(foot.empty()||gun.empty()){printf("cannot read the recordings\n");return 1;}
    // the shot alone is about 0.4 s of the recording: the first burst (the M4 file has five shots)
    std::vector<float> shot(gun.begin(),gun.begin()+std::min<size_t>(gun.size(),(size_t)(.25*Rate)));
    double fs=foot.size()/Rate;size_t T=(size_t)((4.2+1.0+fs+.5)*Rate);
    // the plain baseline's make-up: match 발소리 집중's footstep level at 0 dB
    double mk=1;{auto ref=render(1,1,{{&shot,0},{&foot,4.2}},1,T);auto pl=render(9,1,{{&shot,0},{&foot,4.2}},1,T);size_t a=(size_t)(4.2*Rate),b=a+foot.size();mk=rms(ref,a,b)/std::max(1e-9,rms(pl,a,b));}
    const char* names[]={"off","balance","footstep","plain comp"};int modes[]={-1,0,1,9};
    printf("game vol | setting     | footstep  | shot peak | shot loud | margin  | step .3s after | step 1s after | \n");
    for(double gdb:{0.0,-10.0,-20.0}){double g=std::pow(10,gdb/20);size_t a=(size_t)(4.2*Rate),b=a+foot.size();
        double offF=0,offP=0,offL=0;
        for(int k=0;k<4;k++){int m=modes[k];
            auto sf=render(m,mk,{{&shot,0},{&foot,4.2}},g,T);auto sg=render(m,mk,{{&shot,0},{&shot,4.2}},g,T);
            double F=rms(sf,a,b),P=peak(sg,a,a+shot.size()+480),Lg=loud50(sg,a,a+shot.size()+480);
            // footsteps right after a shot: the footstep alone (rendered the same way) vs the footstep after the shot
            double after[2];int ai=0;for(double dt:{.3,1.0}){auto x=render(m,mk,{{&shot,0},{&shot,4.2},{&foot,4.2+dt}},g,T);auto y=render(m,mk,{{&shot,0},{&foot,4.2+dt}},g,T);size_t a2=(size_t)((4.2+dt)*Rate);
                // compare only the footstep: subtract the shot's own tail rendered alone is not possible after the chain, so use the
                // footstep window once the shot has died (0.3 s: the M4 tail is under -40 dB by then)
                after[ai++]=db(rms(x,a2,a2+foot.size()))-db(rms(y,a2,a2+foot.size()));}
            if(m<0){offF=F;offP=P;offL=Lg;}
            printf("%5.0f dB | %-11s | %+6.1f dB | %+6.1f dB | %+6.1f dB | %5.1f dB | %+6.1f dB       | %+6.1f dB      |\n",gdb,names[k],db(F)-db(offF),db(P)-db(offP),db(Lg)-db(offL),db(F)-db(Lg),after[0],after[1]);}}
    // latency: a click through 발소리 집중
    {std::vector<float> s(48000*2,0.f);s[24000*2]=s[24000*2+1]=.3f;Chain c;c.setPreset(1);c.enable(true);for(size_t i=0;i<48000;i+=480)c.process(s.data()+i*2,480);size_t at=0;double p=0;for(size_t i=0;i<48000;i++)if(std::fabs(s[i*2])>p){p=std::fabs(s[i*2]);at=i;}
     printf("latency: %.1f ms\n",(double)((long)at-24000)/48.0);}
    return 0;}
