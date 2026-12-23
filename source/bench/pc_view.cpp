// Draws the live 3D PC to a contact sheet: g++ -std=c++17 -O2 -municode bench/pc_view.cpp -o x.exe -lgdi32 -lgdiplus -lole32 ; x.exe assets/pc3d-model.bin out.png
#include <windows.h>
#include <objidl.h>
#include <algorithm>
using std::min;using std::max;
#include <gdiplus.h>
#include <cstdio>
#include <string>
#include "../pc_view.h"
int wmain(int,wchar_t** a){ULONG_PTR t;Gdiplus::GdiplusStartupInput in;Gdiplus::GdiplusStartup(&t,&in,nullptr);{std::vector<BYTE> f;FILE* q=_wfopen(a[1],L"rb");fseek(q,0,SEEK_END);f.resize(ftell(q));rewind(q);fread(f.data(),1,f.size(),q);fclose(q);
    LARGE_INTEGER hz,x,y;QueryPerformanceFrequency(&hz);QueryPerformanceCounter(&x);pcview::View v;bool ok=v.make(f.data(),(DWORD)f.size());QueryPerformanceCounter(&y);wprintf(L"made %d in %.0f ms, software %d\n",ok,(y.QuadPart-x.QuadPart)*1e3/hz.QuadPart,v.software);if(!ok)return 1;v.stage=2;const int W=632,H=460;
    Gdiplus::Bitmap b(W*3,H*3,PixelFormat32bppRGB);Gdiplus::Graphics g(&b);for(int i=0;i<9;i++){pcview::State s;s.open=i<2?0:i==2?.45:1;s.yaw=i==1?150:i<4?0:(i-3)*60;s.ram=4;if(i==4)s.hot[0]=1;if(i==1)s.lights=0;ok=v.draw(s,RGB(22,30,50),W,H);if(!ok)return 1;Gdiplus::Bitmap c(W,H,W*4,PixelFormat32bppRGB,v.pixels.data());g.DrawImage(&c,i%3*W,i/3*H,W,H);}
    pcview::State s;s.open=1;QueryPerformanceCounter(&x);for(int i=0;i<120;i++){s.yaw=i*3;v.draw(s,RGB(22,30,50),W,H);}QueryPerformanceCounter(&y);wprintf(L"frame %.2f ms\n",(y.QuadPart-x.QuadPart)*1e3/hz.QuadPart/120);
    // Sparkle: points that jump away from both the frame before and the frame after while the PC turns by a tenth of a degree. bad = share of the drawn points, in 1/10000.
    std::vector<BYTE> p[3];Gdiplus::Bitmap map(W*4,H*2,PixelFormat32bppRGB);long long jump=0,all=0;for(int i=0;i<240;i++){s.open=i<120?0:1;s.yaw=(i%120)*3+(i%3)*.1;if(i%3==0)s.yaw=(i%120)*3;else s.yaw=(i%120-i%3)*3+(i%3)*.1;v.draw(s,RGB(22,30,50),W,H);p[i%3]=v.pixels;if(i%3==2)for(size_t k=0;k<p[0].size();k+=4){int a=p[0][k+1],m=p[1][k+1],c=p[2][k+1];if(m!=30)all++;if(abs(m-(a+c)/2)>9&&abs(a-c)<abs(m-(a+c)/2)){jump++;int px=(int)(k/4),st=i/30;Gdiplus::Color r(255,60,60);map.SetPixel(px%W+st%4*W,px/W+st/4*H,r);}}if(i%30==2){Gdiplus::Bitmap c(W,H,W*4,PixelFormat32bppRGB,p[1].data());Gdiplus::Graphics(&map).DrawImage(&c,i/30%4*W,i/120*H,W,H);}}
    wprintf(L"sparkle %.1f / 10000\n",jump*1e4/all);
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};b.Save(a[2],&png,nullptr);map.Save((std::wstring(a[2])+L".sparkle.png").c_str(),&png,nullptr);}Gdiplus::GdiplusShutdown(t);return 0;}
