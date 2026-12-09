// 반동 분석 검증 벤치: ground truth from a synthetic spray, run through the same code the app uses (match() on real
// rendered frames, then analyse()), many random trials, error statistics. Not part of the app.
//   g++ -std=c++17 -O2 -I.. recoil_validate.cpp -o rv.exe && ./rv.exe [trials] [seed] [stall ms]
// Each trial: a guided up-and-down sweep (the app's step 1), then 3-5 magazines at a wall. Random per trial: frame rate,
// pixels per count, the screen's lag behind the mouse, the gun's climb (a ramp, per-shot kicks, a sideways walk), the share
// of the recoil the hand pulls (the truth: the suggested multiplier is 1/share), the hand's reaction, its shake, muzzle
// flash, picture noise. Mouse events carry their real time, or (stall) arrive in batches as when BlueAsh's UI thread is busy.
#include "recoil_core.h"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <map>
#include <thread>
#include <atomic>
using namespace recoil;
static double texv(double x,double y){return 128+40*std::sin(x*.21)*std::cos(y*.17)+30*std::sin(x*.053+y*.091)+20*std::cos(x*.37-y*.23)+12*std::sin(x*.71+y*.13);}
// the wall, sampled once into a 2048 x 2048 table (wraps), then read bilinear: rendering a frame is cheap
static std::vector<float> tex;const int TS=2048;
static double sample(double x,double y){double fx=std::floor(x),fy=std::floor(y),ax=x-fx,ay=y-fy;int x0=((int)fx%TS+TS)%TS,y0=((int)fy%TS+TS)%TS,x1=(x0+1)%TS,y1=(y0+1)%TS;
    return (tex[y0*TS+x0]*(1-ax)+tex[y0*TS+x1]*ax)*(1-ay)+(tex[y1*TS+x0]*(1-ax)+tex[y1*TS+x1]*ax)*ay;}
static Gray render(int w,int h,double ox,double oy,double flash,std::mt19937& rng,double noise){Gray g;g.w=w;g.h=h;g.p.resize(size_t(w)*h);std::normal_distribution<double> nd(0,noise);
    for(int y=0;y<h;y++){for(int x=0;x<w;x++){double v=sample(x+ox+300,y+oy+300)*(1+flash)+nd(rng);if(std::abs(x-w/2)<2&&std::abs(y-h/2)<14)v=250;g.p[size_t(y)*w+x]=(uint8_t)std::clamp(v,0.0,255.0);}}return g;}
// habit: 0 none, 1 the mouse pad runs out (the pull stops at the same count each magazine), 2 the mouse lifted once mid-spray,
// 3 the pull fades to 55 % over the second half (tired, not the pad), 4 the hand starts pulling 0.25 s before the trigger
struct Trial {double truth=0,fps,k,share,react,shake,stallMs;int lag,mags,habit=0;bool flash;double estRatio=0,estK=0;bool ok=false;std::string why;std::vector<Burst> each;};
static void run(Trial& T,std::mt19937& rng){
    const int W=256,H=160;double dt=1/T.fps,t=0,camX=0,camY=0;std::vector<Shift> s;std::vector<Mouse> m;std::vector<double> hx,hy;
    std::uniform_real_distribution<double> U(0,1);std::normal_distribution<double> N(0,1);
    double climb=220+260*U(rng),fireDt=.075+.03*U(rng),walk=0,carryX=0,carryY=0,calA=0,calB=0;
    struct Ev{double t;long dx,dy;int b;};std::vector<Ev> raw;
    auto frame=[&](double gunX,double gunY){ // the camera: the hand's counts lag frames late, plus the gun
        size_t j=hx.size()>(size_t)T.lag?hx.size()-1-T.lag:0;double hX=hx.empty()?0:T.k*hx[j],hY=hy.empty()?0:T.k*hy[j];camX+=hX+gunX;camY+=hY+gunY;};
    Pyramid prev;bool have=false;double gx=0,gy=0,pcx=0,pcy=0,kickSum=0;int kickN=0;static const bool exact=getenv("RV_EXACT")!=nullptr; // RV_EXACT: the true picture motion, no registration
    auto shoot=[&](bool fl){if(exact){s.push_back({t,-(camX-pcx),-(camY-pcy)});pcx=camX;pcy=camY;return;}Gray g=render(W,H,camX,camY,fl?(.25+.35*U(rng)):0,rng,3);Pyramid now=pyramid(std::move(g));
        if(have){Match mt=match(prev,now,gx,gy,8,W/2-6,W/2+6);if(mt.score>40){Match wd=match(prev,now,0,0,16,W/2-6,W/2+6);if(wd.score<mt.score)mt=wd;}gx=mt.dx;gy=mt.dy;s.push_back({t,mt.dx,mt.dy});}
        else{s.push_back({t,0,0});}prev=std::move(now);have=true;};
    // 0.4 s idle, 2.2 s sweep (aimed in, up and down, no shots), then the magazines with 0.8 s between them
    int idle=(int)(.4*T.fps),sweep=(int)(2.2*T.fps);
    for(int i=0;i<idle+sweep;i++){t+=dt;long mx=0,my=0;if(i>=idle){if(i==idle)calA=t;double ph=(i-idle)*dt;double v=900*std::sin(ph*2*3.14159/.7)*dt;carryY+=v;my=(long)carryY;carryY-=my;carryX+=40*std::sin(ph*5)*dt;mx=(long)carryX;carryX-=mx;calB=t;}
        raw.push_back({t-dt*U(rng),mx,my,0});hx.push_back(mx);hy.push_back(my);frame(0,0);shoot(false);}
    double padCut=.55+.25*U(rng); // where the pad ends, as a share of the magazine's pull
    for(int mg=0;mg<T.mags;mg++){int len=(int)((1.8+1.2*U(rng))*T.fps),rest=(int)(.8*T.fps);double fireT0=t;walk=0;double handLp=0,pulled=0,padAt=1e18;int liftAt=(int)(len*(.4+.3*U(rng))),liftN=(int)((.08+.04*U(rng))*T.fps);
        if(T.habit==1){double ex=0;for(int i=0;i<(int)(1.8*T.fps);i++){double tt=(i+1)*dt;ex+=(tt>T.react?T.share*climb*std::min(1.0,.4+tt/.6):0)*dt/T.k;}padAt=ex*padCut;}
        int preN=T.habit==4?(int)(.25*T.fps):0;raw.push_back({t+dt*.5+preN*dt,0,0,1});
        for(int i=0;i<len+rest;i++){t+=dt;bool f=i>=preN&&i<len;double gunX=0,gunY=0,tt=t-fireT0-preN*dt;
            if(f){double ramp=tt<2*fireDt?2.5:std::min(1.0,.4+tt/.6),kick=std::fmod(tt,fireDt)<dt?1.6:.85;kickSum+=kick;kickN++;gunY=-climb*ramp*kick*dt;walk+=N(rng)*60*dt;gunX=walk*dt;}
            else if(i<len+T.fps*.25){gunY=climb*.15*dt*(1-(i-len)/(T.fps*.25));} // the gun settles back a little
            // the hand: after the reaction, pulls share x the climb (low-passed), with shake; counters some sideways walk
            double want=(f&&tt>T.react)?T.share*climb*(tt<2*fireDt?2.5:std::min(1.0,.4+tt/.6)):(i<preN?T.share*climb*.4:0);if(T.habit==3&&i>len/2)want*=1-.45*(i-len/2.0)/(len/2.0);handLp+=(want-handLp)*std::min(1.0,dt/.06);
            double py=handLp*dt/T.k+N(rng)*T.shake,px=-.5*walk*dt/T.k+N(rng)*T.shake;if(pulled>=padAt){py=N(rng)*T.shake*.3;}
            carryY+=py;carryX+=px;long my=(long)carryY,mx=(long)carryX;carryY-=my;carryX-=mx;pulled+=my;
            if(T.habit==2&&i>=liftAt&&i<liftAt+liftN){mx=my=0;carryX=carryY=0;}
            if(i==len)raw.push_back({t-dt*.5,0,0,-1});
            raw.push_back({t-dt*U(rng),mx,my,0});hx.push_back(mx);hy.push_back(my);frame(gunX,gunY);shoot(f&&T.flash&&U(rng)<.5);}}
    // delivery: exact times, or batches (the UI thread busy for stallMs every ~200 ms: events wait, then all get that time)
    std::sort(raw.begin(),raw.end(),[](const Ev& a,const Ev& b){return a.t<b.t;});
    double busyTill=-1,nextBusy=.1;for(auto& e:raw){double tt=e.t;if(T.stallMs>0){if(tt>=nextBusy){busyTill=nextBusy+T.stallMs/1000;nextBusy+=.2;}if(tt<busyTill)tt=busyTill;}m.push_back({tt,e.dx,e.dy,e.b});}
    std::stable_sort(m.begin(),m.end(),[](const Mouse& a,const Mouse& b){return a.t<b.t;});
    Result r=analyse(s,m,1.0,fireDt,0,0,1,calA,calB);T.truth=(kickN?kickSum/kickN:1)/T.share;T.ok=r.ok;T.why=r.why;T.estRatio=r.ratio;T.estK=r.kV;T.each=r.each;}
int main(int argc,char** argv){int n=argc>1?atoi(argv[1]):200;unsigned seed=argc>2?(unsigned)atoi(argv[2]):1;std::mt19937 rng(seed);std::uniform_real_distribution<double> U(0,1);
    tex.resize(size_t(TS)*TS);for(int y=0;y<TS;y++)for(int x=0;x<TS;x++)tex[size_t(y)*TS+x]=(float)texv(x,y);
    const double fpss[]={60,100,144,165,240};std::vector<Trial> all;
    for(int i=0;i<n;i++){Trial T;T.fps=fpss[i%5];T.k=.3+1.2*U(rng);T.share=.6+.7*U(rng);T.react=.02+.33*U(rng);T.shake=.3+1.5*U(rng);T.lag=(int)(U(rng)*4);T.mags=3+(int)(U(rng)*3);T.flash=!getenv("RV_NOFLASH")&&U(rng)<.7;T.habit=getenv("RV_HABITS")?i/5%5:0;
        T.stallMs=argc>3?atof(argv[3]):0;all.push_back(T);}
    {std::atomic<int> next{0};std::vector<std::thread> th;unsigned hw=std::max(1u,std::thread::hardware_concurrency());for(unsigned w=0;w<hw;w++)th.emplace_back([&,w]{std::mt19937 r(seed*977+w);int i;while((i=next++)<n)run(all[i],r);});for(auto& x:th)x.join();}
    std::vector<double> er,ek;std::map<std::string,int> why;int ok=0;
    for(auto& T:all){if(!T.ok){why[T.why]++;continue;}ok++;er.push_back(std::fabs(T.estRatio/T.truth-1));ek.push_back(std::fabs(T.estK/T.k-1));}
    auto q=[](std::vector<double> v,double p){if(v.empty())return 0.0;std::sort(v.begin(),v.end());return v[std::min(v.size()-1,(size_t)(p*v.size()))];};
    printf("trials %d  analysed %d (%.0f%%)\n",n,ok,100.0*ok/n);for(auto& w:why)printf("  failed: %s %d\n",w.first.c_str(),w.second);
    printf("suggested multiplier error: median %.1f%%  p90 %.1f%%  max %.1f%%\n",100*q(er,.5),100*q(er,.9),100*q(er,1));
    {std::vector<double> sg;for(auto& T:all)if(T.ok)sg.push_back(T.estRatio/T.truth-1);printf("signed (bias): median %+.1f%%  p10 %+.1f%%  p90 %+.1f%%\n",100*q(sg,.5),100*q(sg,.1),100*q(sg,.9));}
    printf("pixels per count error:     median %.1f%%  p90 %.1f%%\n",100*q(ek,.5),100*q(ek,.9));
    for(double f:fpss){std::vector<double> v;for(auto& T:all)if(T.ok&&T.fps==f)v.push_back(std::fabs(T.estRatio/T.truth-1));printf("  %3.0f fps: median %.1f%%  p90 %.1f%% (n=%zu)\n",f,100*q(v,.5),100*q(v,.9),v.size());}
    {std::vector<double> lo,hi;for(auto& T:all)if(T.ok)(T.react>.2?hi:lo).push_back(std::fabs(T.estRatio/T.truth-1));printf("  reaction <0.2 s: median %.1f%%  >=0.2 s: median %.1f%%\n",100*q(lo,.5),100*q(hi,.5));}
    if(getenv("RV_HABITS")){const char* nm[]={"none","pad","lift","fade","pre"};
        for(int h=0;h<5;h++){int n2=0,pad=0,stall=0,lift=0;std::vector<double> jt;for(auto& T:all){if(!T.ok||T.habit!=h)continue;n2++;int sc=0,st=0,lf=0;for(auto& b:T.each){if(b.stallCnt>0)sc++;if(b.stall>.5)st++;lf+=b.lifts;if(b.jitter>=0)jt.push_back(b.jitter);}
            if(sc*2>=(int)T.each.size())pad++;if(st*2>=(int)T.each.size())stall++;if(lf>0)lift++;}
         {std::vector<double> lo,mi,hi,er2;for(auto& T:all){if(!T.ok||T.habit!=h)continue;er2.push_back(std::fabs(T.estRatio/T.truth-1));for(auto& b:T.each)if(b.jitter>=0)(T.shake<.7?lo:T.shake<1.1?mi:hi).push_back(b.jitter);}
          printf("  ratio error median %.1f%%  p90 %.1f%%  jitter by shake <.7 %.0f%%  .7-1.1 %.0f%%  >1.1 %.0f%%\n",100*q(er2,.5),100*q(er2,.9),q(lo,.5),q(mi,.5),q(hi,.5));}
         {int c[HabitCount]={0};for(auto& T:all){if(!T.ok||T.habit!=h)continue;for(auto& hb:habits(T.each,-9))c[hb.code]++;}
          printf("  habits(): PadEnd %d Stop %d Fade %d Lift %d Jitter %d PullSteady %d Smooth %d LateStart %d PrePull %d FirstClimb %d FirstCaught %d\n",c[PadEnd],c[Stop],c[Fade],c[Lift],c[Jitter],c[PullSteady],c[Smooth],c[LateStart],c[PrePull],c[FirstClimb],c[FirstCaught]);}
         {std::vector<double> pp,fq,fs;for(auto& T:all){if(!T.ok||T.habit!=h)continue;for(auto& b:T.each){pp.push_back(b.prePull);(T.react<.12?fq:fs).push_back(b.firstCatch);}}
          printf("  prePull median %.1f%% p90 %.1f%%  firstCatch react<.1 median %.1f%%  react>=.1 median %.1f%% p90 %.1f%%\n",q(pp,.5),q(pp,.9),q(fq,.5),q(fs,.5),q(fs,.1));}
         printf("habit %-4s n=%3d  pad-stop %3d  stalled %3d  lift %3d  jitter median %.0f%%\n",nm[h],n2,pad,stall,lift,q(jt,.5));}}
    return 0;}
