// The packed frames of the 3D PC (source/assets/pc3d.bin): complete, readable, and every part can be pointed at.
#include <windows.h>
#include <objidl.h>
#include <shlwapi.h>
#include <algorithm>
using std::min;using std::max;
#include <gdiplus.h>
#include <cstdio>
#include <vector>
#include "pc_art.h"
int main(){int bad=0;auto check=[&](bool ok,const char* what){if(!ok){printf("FAIL %s\n",what);bad++;}};ULONG_PTR t;Gdiplus::GdiplusStartupInput in;Gdiplus::GdiplusStartup(&t,&in,nullptr);{
    std::vector<BYTE> file;FILE* f=fopen("assets/pc3d.bin","rb");check(f,"pc3d.bin");if(!f)return 1;fseek(f,0,SEEK_END);file.resize(ftell(f));rewind(f);check(fread(file.data(),1,file.size(),f)==file.size(),"read");fclose(f);
    auto& p=pcart::pack();p.read(file.data(),100);check(p.items.empty(),"a cut file is refused");p.read(file.data(),(DWORD)file.size());check(p.w==720&&p.h==608,"size");
    for(int i=0;i<80;i++)check(p.find(pcart::Stage::name("open",2,i)),"opening frame");
    for(int i=0;i<41;i++)check(p.find(pcart::Stage::name("turn",2,i)),"turn frame");
    pcart::Stage s;s.back=RGB(22,30,50);s.size(570,480);pcart::State a;a.lights=.5;check(s.draw(a),"closed");
    auto edge=[&](const char* what){for(int x=0;x<570;x+=19){BYTE* q=s.canvas->bits+(size_t)x*4;check(std::abs(q[0]-50)<4&&std::abs(q[1]-30)<4&&std::abs(q[2]-22)<4,what);}};edge("the picture melts into the card (closed)");
    for(int ram:{0,1,2,3,4,8}){a.ram=ram;a.open=.5;a.turn=0;check(s.draw(a),"half open");a.open=1;for(double v:{-1.0,-.3,.3,1.0}){a.turn=v;check(s.draw(a),"turned");}a.turn=0;check(s.draw(a),"open");edge("the picture melts into the card (open)");
        int seen[pcart::Parts]={};for(int y=0;y<480;y+=2)for(int x=0;x<570;x+=2){int k=s.at(x,y,ram);if(k>=0)seen[k]++;}for(int k=0;k<pcart::Parts;k++)if(seen[k]<40){printf("FAIL part %d has only %d points with %d sticks\n",k,seen[k],ram);bad++;}}
    check(s.at(0,0,2)==-1,"empty corner");
    LARGE_INTEGER q,x,y;QueryPerformanceFrequency(&q);QueryPerformanceCounter(&x);for(int i=1;i<79;i++){a.open=i/79.0;a.ram=4;s.draw(a);}QueryPerformanceCounter(&y);printf("frame %.1f ms\n",(y.QuadPart-x.QuadPart)*1000.0/q.QuadPart/78);}
    Gdiplus::GdiplusShutdown(t);if(!bad)puts("PASS");return bad?1:0;}
