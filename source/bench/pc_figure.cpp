// Draws the PC of 내 PC 성능 체크 (pc_figure.h) on its own: g++ -std=c++17 -O2 bench/pc_figure.cpp -o x.exe -lgdiplus -lgdi32 -lole32 ; x.exe out.png
#include <windows.h>
#include <objidl.h>
#include <algorithm>
using std::min;using std::max;
#include <gdiplus.h>
#include "../pc_figure.h"
#include <cstdio>
int wmain(int,wchar_t** a){ULONG_PTR t;Gdiplus::GdiplusStartupInput in;Gdiplus::GdiplusStartup(&t,&in,nullptr);const int W=630,H=640;{Gdiplus::Bitmap b(W*3,H*2,PixelFormat32bppARGB);Gdiplus::Graphics g(&b);g.Clear(Gdiplus::Color(255,22,29,46));
    pcfig::Colors c{RGB(17,23,38),RGB(150,164,200),RGB(84,97,132),RGB(52,92,255),RGB(238,241,248)};double open[]={0,.3,.6,1,1,1};
    for(int i=0;i<6;i++){pcfig::State s;s.open=open[i];if(i==0)s.scan=.6;if(i==4){s.hot[pcfig::Gpu]=1;s.yaw=1;}if(i==5){s.hot[pcfig::Cpu]=1;s.yaw=-1;s.pitch=1;}
        LARGE_INTEGER f,x,y;QueryPerformanceFrequency(&f);QueryPerformanceCounter(&x);auto o=pcfig::draw(g,{(float)(i%3*W+20),(float)(i/3*H+20),W-40.f,H-40.f},s,c);g.Flush(Gdiplus::FlushIntentionSync);QueryPerformanceCounter(&y);
        for(int k=0;k<pcfig::Parts;k++){Gdiplus::SolidBrush r(Gdiplus::Color((BYTE)(255*o.shown[k]),255,200,80));g.FillEllipse(&r,o.pin[k].X-4,o.pin[k].Y-4,8.f,8.f);}wprintf(L"%d: %.1f ms\n",i,(y.QuadPart-x.QuadPart)*1000.0/f.QuadPart);}
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};b.Save(a[1],&png,nullptr);}Gdiplus::GdiplusShutdown(t);return 0;}
