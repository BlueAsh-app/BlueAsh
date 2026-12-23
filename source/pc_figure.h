#pragma once
// The line-drawn PC of 내 PC 성능 체크: a tower that comes apart into its real parts (perf_ui.h drives it, bench/pc_figure.cpp draws it alone).
// Units are about a centimetre: x runs to the front of the case, y out through the side window, z up. Everything is a box seen
// from the front, the window side and above; parts further out are drawn later, so no depth sorting is needed.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
namespace pcfig {
enum {Gpu,Cpu,Ram,Disk,Board,Parts};
struct P3{double x,y,z;};
struct Colors {COLORREF plate,edge,dim,hot,light;};
struct State {double open=0,yaw=0,pitch=0;double hot[Parts]={};int ram=2;double scan=-1;}; // open 0..1, hot = how lit each part is, scan = 0..1 height of the light ring
struct Hit {int part;std::vector<Gdiplus::PointF> poly;};
struct Out {std::vector<Hit> hits;Gdiplus::PointF pin[Parts];double shown[Parts]={};}; // pin = where a part's label is tied
inline double smooth(double v){v=std::clamp(v,0.0,1.0);return v*v*v*(v*(v*6-15)+10);}
// Each part starts a little after the one in front of it: the window first, then the card, the cooler, the small parts, the board.
inline double lag(double open,int step){return smooth(open*1.55-step*.11);}
struct View {double c,s,k,e,S,ox,oy;
    Gdiplus::PointF at(P3 p)const{double a=p.x*c-p.y*s,f=p.x*s+p.y*c;return {(float)(ox+S*a),(float)(oy+S*(f*k-p.z*e))};}
    bool faces(P3 n)const{return n.x*e*s+n.y*e*c+n.z*k>1e-6;}};
struct Pen3 {Gdiplus::Graphics& g;const View& v;Colors c;Out* out;int part=-1;double hot=0,alpha=1,dy=0,turn=0;P3 about{};
    static Gdiplus::Color col(COLORREF a,double al){return Gdiplus::Color((BYTE)std::clamp(al*255,0.0,255.0),GetRValue(a),GetGValue(a),GetBValue(a));}
    static COLORREF mix(COLORREF a,COLORREF b,double t){auto m=[t](int x,int y){return (int)std::lround(x+(y-x)*t);};return RGB(m(GetRValue(a),GetRValue(b)),m(GetGValue(a),GetGValue(b)),m(GetBValue(a),GetBValue(b)));}
    // turn: about a line along x through `about` (the graphics card swings its fans to the front as it comes out).
    P3 rot(P3 p)const{if(turn){double cs=std::cos(turn),sn=std::sin(turn),y=p.y-about.y,z=p.z-about.z;p.y=about.y+y*cs-z*sn;p.z=about.z+y*sn+z*cs;}return p;}
    P3 dir(P3 n)const{double cs=std::cos(turn),sn=std::sin(turn);return {n.x,n.y*cs-n.z*sn,n.y*sn+n.z*cs};}
    Gdiplus::PointF to(P3 p)const{p=rot(p);p.y+=dy;return v.at(p);}
    void face(const std::vector<P3>& q,double tone,double fill=1,bool hit=true){std::vector<Gdiplus::PointF> t;for(auto& p:q)t.push_back(to(p));
        COLORREF f=mix(mix(c.plate,c.light,tone),c.hot,hot*.26);Gdiplus::SolidBrush b(col(f,alpha*fill));g.FillPolygon(&b,t.data(),(int)t.size());
        Gdiplus::Pen p(col(mix(c.edge,mix(c.hot,c.light,.45),hot),alpha),(float)(1+.35*hot));p.SetLineJoin(Gdiplus::LineJoinRound);g.DrawPolygon(&p,t.data(),(int)t.size());
        if(hit&&out&&part>=0)out->hits.push_back({part,t});}
    void line(std::initializer_list<P3> q,double k=1){std::vector<Gdiplus::PointF> t;for(auto& p:q)t.push_back(to(p));Gdiplus::Pen p(col(mix(c.dim,c.hot,hot*.8),alpha*k),1.f);p.SetLineJoin(Gdiplus::LineJoinRound);p.SetStartCap(Gdiplus::LineCapRound);p.SetEndCap(Gdiplus::LineCapRound);g.DrawLines(&p,t.data(),(int)t.size());}
    void box(P3 a,P3 b,double fill=1){auto put=[&](P3 n,std::vector<P3> q,double tone){if(v.faces(dir(n)))face(q,tone,fill);};
        put({0,0,1},{{a.x,a.y,b.z},{b.x,a.y,b.z},{b.x,b.y,b.z},{a.x,b.y,b.z}},.13);put({0,0,-1},{{a.x,a.y,a.z},{b.x,a.y,a.z},{b.x,b.y,a.z},{a.x,b.y,a.z}},.09);
        put({0,1,0},{{a.x,b.y,a.z},{b.x,b.y,a.z},{b.x,b.y,b.z},{a.x,b.y,b.z}},.07);put({0,-1,0},{{a.x,a.y,a.z},{b.x,a.y,a.z},{b.x,a.y,b.z},{a.x,a.y,b.z}},.05);
        put({1,0,0},{{b.x,a.y,a.z},{b.x,b.y,a.z},{b.x,b.y,b.z},{b.x,a.y,b.z}},.03);}
    // A fan: rim, hub and curved blades on the plane through m spanned by u and w (unit vectors), seen from n.
    void fan(P3 m,P3 u,P3 w,P3 n,double r,double spin=0){if(!v.faces(dir(n)))return;auto at=[&](double q,double t){double a=q*std::cos(t),b=q*std::sin(t);return P3{m.x+u.x*a+w.x*b,m.y+u.y*a+w.y*b,m.z+u.z*a+w.z*b};};
        auto ring=[&](double q,double tone){std::vector<P3> o;for(int i=0;i<40;i++)o.push_back(at(q,i*3.14159265*2/40));face(o,tone,1,false);};ring(r,.02);
        for(int i=0;i<9;i++){double t=spin+i*3.14159265*2/9;line({at(r*.30,t),at(r*.52,t+.20),at(r*.74,t+.34),at(r*.93,t+.42)});}ring(r*.28,.12);}};
const double caseX=43,caseY=21,caseZ=46;
inline double outOf(int step,double open){static const double far_[]={0,68,62,41,41,41,23};return far_[step]*lag(open,step);} // 1 card, 2 cooler, 3 memory, 4 processor, 5 drive, 6 board
inline View place(const State& s,const Gdiplus::RectF& r){View v{};double az=(36+s.yaw*11)*3.14159265/180;v.c=std::cos(az);v.s=std::sin(az);v.k=std::clamp(.40+s.pitch*.07,.2,.7);v.e=std::sqrt(1-v.k*v.k);v.S=1;
    auto fit=[&](double yMax,double& S,double& cx,double& cy){double x0=1e9,x1=-1e9,y0=1e9,y1=-1e9;auto add=[&](P3 p){auto q=v.at(p);x0=std::min(x0,(double)q.X);x1=std::max(x1,(double)q.X);y0=std::min(y0,(double)q.Y);y1=std::max(y1,(double)q.Y);};
        for(double x:{0.0,caseX})for(double y:{0.0,caseY})for(double z:{-1.5,caseZ})add({x,y,z});
        if(yMax>caseY)for(double x:{3.0,35.0})for(double z:{9.0,26.0})add({x,yMax,z});
        S=std::min(r.Width/(x1-x0),r.Height/(y1-y0));cx=(x0+x1)/2;cy=(y0+y1)/2;};
    double S0,x0,y0,S1,x1,y1;fit(caseY,S0,x0,y0);fit(84,S1,x1,y1);S0*=.80;double t=smooth(s.open*1.1);v.S=S0+(S1-S0)*t;v.ox=r.X+r.Width/2-(x0+(x1-x0)*t)*v.S;v.oy=r.Y+r.Height/2-(y0+(y1-y0)*t)*v.S;return v;}
inline Out draw(Gdiplus::Graphics& g,const Gdiplus::RectF& r,const State& s,const Colors& c){
    Out out;g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);View v=place(s,r);
    double away=smooth(s.open*1.3);Pen3 k{g,v,c,&out};
    auto set=[&](int part,int step){k.part=part;k.hot=part<0?0:s.hot[part];k.alpha=1;k.turn=0;k.dy=outOf(step,s.open)+(part>=0?s.hot[part]*away*2.6:0);};
    auto shell=[&](bool front){set(-1,0);k.alpha=1-.35*away;
        if(!front){k.box({2,2,-1.5},{7,19,0});k.box({35,2,-1.5},{40,19,0});k.box({0,0,0},{caseX,caseY,1});k.box({0,0,1},{caseX,.8,caseZ});k.box({0,0,1},{1,caseY,caseZ});
            k.box({1,.8,1},{41,caseY-1,10});for(int i=0;i<6;i++)k.line({{5+i*2.2,caseY-1,3.4},{5+i*2.2,caseY-1,7.6}});}
        else{k.box({41,0,1},{caseX,caseY,caseZ},.62);for(double z:{10.5,24.0,37.5})k.fan({caseX,10.5,z},{0,1,0},{0,0,1},{1,0,0},5.9);
            k.box({0,0,caseZ-1},{caseX,caseY,caseZ},.62);for(int i=0;i<9;i++)k.line({{8+i*3.0,5,caseZ},{8+i*3.0,16,caseZ}});}};
    shell(false);bool outside=away>.55;if(outside)shell(true); /* once the parts are through the window they stand in front of the case */
    set(Board,6);k.box({3,1,13},{30,2,44});k.box({3,2,31},{7,6,43});k.box({9,2,41},{21,4,43.4});k.box({21,2,15.5},{27,2.8,21});for(double z:{16.0,19.0})k.line({{7,2,z},{19,2,z}});
    k.line({{11.6,2,30.6},{20.4,2,30.6},{20.4,2,39.4},{11.6,2,39.4},{11.6,2,30.6}});for(int i=0;i<4;i++)k.line({{23.2+i*1.7,2,28.5},{23.2+i*1.7,2,42.5}});k.line({{8,2,24},{19,2,24}});
    out.pin[Board]=k.to({30,2,13});
    set(Disk,5);k.box({8,2.2,22.6},{19,3,25.4});for(double x:{9.2,12.4,15.6})k.box({x,3,23.2},{x+2.4,3.4,24.8});out.pin[Disk]=k.to({8,3,24});
    set(Cpu,4);k.box({12,2.2,31},{20,3,39});k.box({13,3,32},{19,3.7,38});k.line({{12.5,3,31.5},{13,3,31.5}});
    set(Ram,3);{int n=std::clamp(s.ram,1,4);for(int i=0;i<4;i++){bool in=n>=3?i<n:n==2?(i==1||i==3):i==1;if(!in)continue;double x=22.8+i*1.7;k.box({x,2.2,28.8},{x+.8,6.6,42.2});for(int j=0;j<4;j++)k.line({{x+.8,3.4,30+j*3.0},{x+.8,5.6,30+j*3.0},{x+.8,5.6,32+j*3.0},{x+.8,3.4,32+j*3.0},{x+.8,3.4,30+j*3.0}});}out.pin[Ram]=k.to({28.7,4.4,42.2});}
    set(Cpu,2);k.box({10,4,29},{22,10,41});for(int i=0;i<7;i++)k.line({{22,4.8+i*.75,29.8},{22,4.8+i*.75,40.2}},.8);for(int i=0;i<7;i++)k.line({{10.8,4.8+i*.75,41},{21.2,4.8+i*.75,41}},.8);k.box({10,10,29},{22,12,41});k.fan({16,12,35},{1,0,0},{0,0,1},{0,1,0},5.4);
    out.pin[Cpu]=k.to({10,12,41});
    set(Gpu,1);k.about={19,8,17};k.turn=lag(s.open,1)*3.14159265/2;k.box({4,2,14.6},{34,14,19.4});k.box({3.2,1.4,13.6},{4,13,20});
    for(double x:{9.2,19.0,28.8})k.fan({x,8,14.6},{1,0,0},{0,1,0},{0,0,-1},4.5);
    if(v.faces(k.dir({0,0,1}))){for(int i=0;i<3;i++)k.line({{8+i*3.0,4,19.4},{14+i*3.0,12,19.4}});k.line({{24,4,19.4},{31,4,19.4},{31,12,19.4},{24,12,19.4},{24,4,19.4}});}
    if(v.faces(k.dir({0,1,0}))){k.line({{22,14,15.8},{30,14,15.8},{30,14,18.2},{22,14,18.2},{22,14,15.8}});}
    out.pin[Gpu]=k.to({34,2,14.6});
    if(!outside)shell(true);
    double glass=1-smooth(s.open*2.4);if(glass>.01){k.part=-1;k.hot=0;k.turn=0;k.alpha=glass;k.dy=26*smooth(s.open*1.6);k.face({{0,caseY,0},{caseX,caseY,0},{caseX,caseY,caseZ},{0,caseY,caseZ}},.10,.16,false);k.line({{6,caseY,30},{17,caseY,42}});k.line({{6,caseY,24},{23,caseY,42}});}
    if(s.scan>=0){double z=s.scan*caseZ;k.part=-1;k.dy=0;k.turn=0;k.alpha=1;for(int i=3;i>=0;i--){Gdiplus::PointF q[]={v.at({0,caseY,z}),v.at({caseX,caseY,z}),v.at({caseX,0,z})};Gdiplus::Pen p(Pen3::col(Pen3::mix(c.hot,c.light,i?.2:.7),i?.10:.95),i?2.f+i*4.f:1.6f);p.SetLineJoin(Gdiplus::LineJoinRound);p.SetStartCap(Gdiplus::LineCapRound);p.SetEndCap(Gdiplus::LineCapRound);g.DrawLines(&p,q,3);}}
    for(int i=0;i<Parts;i++){static const int step[]={1,2,3,5,6};out.shown[i]=smooth(lag(s.open,step[i])*2-1);}
    return out;}
// The part under a point: the last one drawn is on top.
inline int at(const Out& o,Gdiplus::PointF p){for(size_t i=o.hits.size();i--;){auto& q=o.hits[i].poly;bool in=false;for(size_t a=0,b=q.size()-1;a<q.size();b=a++)if((q[a].Y>p.Y)!=(q[b].Y>p.Y)&&p.X<(q[b].X-q[a].X)*(p.Y-q[a].Y)/(q[b].Y-q[a].Y)+q[a].X)in=!in;if(in)return o.hits[i].part;}return -1;}
}
