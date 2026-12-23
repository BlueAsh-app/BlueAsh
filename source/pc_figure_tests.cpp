// The PC of 내 PC 성능 체크: opened, every part can be pointed at and stays inside its area at every angle.
#include <windows.h>
#include <objidl.h>
#include <algorithm>
using std::min;using std::max;
#include <gdiplus.h>
#include <cstdio>
#include "pc_figure.h"
int main(){ULONG_PTR t;Gdiplus::GdiplusStartupInput in;Gdiplus::GdiplusStartup(&t,&in,nullptr);int bad=0;{
    Gdiplus::Bitmap b(420,340,PixelFormat32bppARGB);Gdiplus::Graphics g(&b);Gdiplus::RectF r(30,20,360,300);pcfig::Colors c{RGB(17,23,38),RGB(150,164,200),RGB(84,97,132),RGB(52,92,255),RGB(238,241,248)};
    for(double yaw:{-1.0,0.0,1.0})for(double pitch:{-1.0,0.0,1.0})for(int ram:{0,1,2,4,8}){pcfig::State s;s.open=1;s.yaw=yaw;s.pitch=pitch;s.ram=ram;auto o=pcfig::draw(g,r,s,c);bool seen[pcfig::Parts]={};
        for(int y=0;y<340;y+=3)for(int x=0;x<420;x+=3){int p=pcfig::at(o,{(float)x,(float)y});if(p>=0)seen[p]=true;}
        for(int i=0;i<pcfig::Parts;i++){if(!seen[i]){printf("part %d cannot be pointed at (yaw %.0f pitch %.0f ram %d)\n",i,yaw,pitch,ram);bad++;}if(o.shown[i]<.99){printf("part %d not out\n",i);bad++;}}
        for(auto& h:o.hits)for(auto& p:h.poly)if(p.X<r.X-16||p.X>r.GetRight()+16||p.Y<r.Y-16||p.Y>r.GetBottom()+16){printf("part %d leaves the area (%.0f,%.0f)\n",h.part,p.X,p.Y);bad++;}}
    pcfig::State s;auto o=pcfig::draw(g,r,s,c);for(double v:o.shown)if(v>0){puts("labels while closed");bad++;}}
    Gdiplus::GdiplusShutdown(t);if(!bad)puts("PASS");return bad?1:0;}
