// The site's X-ray picture: the PC closed, and the same view with the case taken away and every part lit. x.exe assets/pc3d-model.bin <out folder>
#include <windows.h>
#include <objidl.h>
#include <algorithm>
using std::min;using std::max;
#include <gdiplus.h>
#include <cstdio>
#include <string>
#include "../pc_view.h"
int wmain(int,wchar_t** a){ULONG_PTR t;Gdiplus::GdiplusStartupInput in;Gdiplus::GdiplusStartup(&t,&in,nullptr);{std::vector<BYTE> f;FILE* q=_wfopen(a[1],L"rb");fseek(q,0,SEEK_END);f.resize(ftell(q));rewind(q);if(!fread(f.data(),1,f.size(),q))return 1;fclose(q);
    const int W=1200,H=1200;pcview::View v;if(!v.make(f.data(),(DWORD)f.size()))return 2;v.stage=2;CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    for(int k=0;k<2;k++){pcview::State s;s.yaw=_wtof(a[3]);s.pitch=.26;s.ram=4;s.fans=.4;if(k){for(auto& g:v.groups){wprintf(L"%d ",g.part);if(g.part<0||g.part>=pcview::Parts)g.count=0;}for(double& h:s.hot)h=.75;}if(!v.draw(s,RGB(8,12,24),W,H))return 3;
        Gdiplus::Bitmap b(W,H,W*4,PixelFormat32bppRGB,v.pixels.data());b.Save((std::wstring(a[2])+(k?L"\\xray-in.png":L"\\xray-out.png")).c_str(),&png,nullptr);}}Gdiplus::GdiplusShutdown(t);return 0;}
