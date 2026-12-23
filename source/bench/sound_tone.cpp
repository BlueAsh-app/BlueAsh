// 사운드 부스트: how much a preset changes the TONE of a step or a shot at each distance (front/back is heard from tone).
//   g++ -std=c++17 -O2 -I.. sound_tone.cpp -o st.exe -lwinmm && ./st.exe   (run where f.wav = FOOT.wav, g.wav = M4_GUN_FIRE.wav)
// Tone = energy around 2.5 and 4.5 kHz over energy around 250 and 600 Hz, output minus input, dB. 0 = untouched. A nearby shot comes 4 s earlier.
#include <windows.h>
#include "sound_dsp.h"
#include "sound_preview.h"
#include <cstdio>
using namespace sbdsp;
static double band(const std::vector<float>& s,size_t a,double hz){double w=2*Pi*hz/Rate,al=std::sin(w)/2,a0=1+al,z[4][2]={},sum=1e-15;for(size_t i=0;i*2<s.size();i++){double x=s[i*2];
    for(auto& q:z){double y=al/a0*x+q[0];q[0]=2*std::cos(w)/a0*y+q[1];q[1]=-al/a0*x-(1-al)/a0*y;x=y;}if(i>=a)sum+=x*x;}return sum;}
static double tone(const std::vector<float>& s,size_t a){return 10*std::log10((band(s,a,2500)+band(s,a,4500))/(band(s,a,250)+band(s,a,600)));}
int main(){auto f=sbprev::readWav(L"f.wav"),g=sbprev::readWav(L"g.wav");if(f.empty()||g.empty())return 1;std::vector<float> one(g.begin(),g.begin()+12000);
    for(int p=0;p<2;p++)for(int kind=0;kind<2;kind++)for(double d:{2.,10.,25.,80.,150.,300.,500.}){if(kind?d<80:d>25)continue;for(double az:{0.,3.14}){
        auto x=sbprev::place(kind?g:f,az,d,sbprev::gainAt(kind,d));size_t a=4*48000;std::vector<float> s(a*2,0.f);for(size_t i=0;i<one.size();i++)s[i*2]=s[i*2+1]=one[i];s.insert(s.end(),x.begin(),x.end());auto in=s;
        Chain c;c.setPreset(p);c.enable(true);for(size_t i=0;i*2<s.size();i+=480)c.process(s.data()+i*2,std::min<size_t>(480,s.size()/2-i));
        double li=0,lo=0;for(size_t i=a*2;i<s.size();i++){li+=in[i]*in[i];lo+=s[i]*s[i];}
        printf("p%d %s %3.0fm %s tone %+.1f dB level %+.1f dB\n",p,kind?"shot":"step",d,az?"back ":"front",tone(s,a)-tone(in,a),10*std::log10(lo/li));}}
    return 0;}
