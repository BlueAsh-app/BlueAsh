#pragma once
// The 3D PC of 내 PC 성능 체크: frames rendered from our own model (source/pc3d/render.py, packed by pack.ps1 into resource 480).
// open 0..1 plays the opening; opened, `turn` -1..1 shows it from another side and each part can be lit while the rest steps back.
// Everything is drawn at the screen's real pixels into one bitmap and copied over in one go.
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <shlwapi.h>
namespace pcart {
enum {Gpu,Cpu,Ram,Disk,Board,Parts};
struct State {double open=0,turn=0,lights=1,hot[Parts]={};int ram=2;}; // lights = the LEDs of the closed PC
struct Item {int x,y,w,h;const BYTE* p;UINT n;};
struct Pack {int w=0,h=0;std::map<std::string,Item> items;
    Pack(){HRSRC r=FindResourceW(nullptr,MAKEINTRESOURCEW(480),(LPCWSTR)RT_RCDATA);HGLOBAL g=r?LoadResource(nullptr,r):nullptr;auto* b=g?(const BYTE*)LockResource(g):nullptr;DWORD size=r?SizeofResource(nullptr,r):0;
        if(b)read(b,size);}
    void read(const BYTE* b,DWORD size){if(size<16||memcmp(b,"BPC1",4))return;int head[3];memcpy(head,b+4,12);if(head[2]<1||head[2]>2000||16+head[2]*36u>size)return;w=head[0];h=head[1];
        for(int i=0;i<head[2];i++){const BYTE* e=b+16+i*36;int v[6];memcpy(v,e+12,24);if(v[4]<0||v[5]<=0||(DWORD)v[4]+(DWORD)v[5]>size)continue;items[std::string((const char*)e,strnlen((const char*)e,12))]={v[0],v[1],v[2],v[3],b+v[4],(UINT)v[5]};}}
    const Item* find(const std::string& n)const{auto i=items.find(n);return i==items.end()?nullptr:&i->second;}};
inline Pack& pack(){static Pack p;return p;}
// A 32-bit bitmap at screen pixels.
struct Sheet {int x=0,y=0,w=0,h=0;HBITMAP b=nullptr;HDC dc=nullptr;HGDIOBJ old=nullptr;BYTE* bits=nullptr;
    Sheet(int W,int H):w(W),h(H){BITMAPINFO i={};i.bmiHeader.biSize=sizeof(i.bmiHeader);i.bmiHeader.biWidth=W;i.bmiHeader.biHeight=-H;i.bmiHeader.biPlanes=1;i.bmiHeader.biBitCount=32;dc=CreateCompatibleDC(nullptr);b=CreateDIBSection(dc,&i,DIB_RGB_COLORS,(void**)&bits,nullptr,0);if(b)old=SelectObject(dc,b);}
    ~Sheet(){if(old)SelectObject(dc,old);if(b)DeleteObject(b);if(dc)DeleteDC(dc);}
    Sheet(const Sheet&)=delete;Sheet& operator=(const Sheet&)=delete;
    bool ok()const{return b&&bits;}
    void over(const Sheet& s,double a){if(a<=.004)return;BLENDFUNCTION f={AC_SRC_OVER,0,(BYTE)std::clamp((int)std::lround(a*255),0,255),AC_SRC_ALPHA};GdiAlphaBlend(dc,s.x,s.y,s.w,s.h,s.dc,0,0,s.w,s.h,f);}};
// Drawing size, the working bitmap and the pictures kept at that size (the still ones; the moving frames are decoded as they pass).
struct Stage {int w=0,h=0;double k=1;int ox=0,oy=0;COLORREF back=0;std::unique_ptr<Sheet> canvas,veil;std::map<std::string,std::unique_ptr<Sheet>> kept;
    void size(int W,int H){if(W==w&&H==h&&canvas)return;clear();w=W;h=H;canvas=std::make_unique<Sheet>(W,H);auto& p=pack();k=p.w?std::min(W/(double)p.w,H/(double)p.h):1;ox=(int)((W-p.w*k)/2);oy=(int)((H-p.h*k)/2);}
    void clear(){kept.clear();canvas.reset();veil.reset();w=h=0;}
    void paint(HDC dc,const Item& i,int dx,int dy){IStream* s=SHCreateMemStream(i.p,i.n);if(!s)return;{Gdiplus::Bitmap m(s);Gdiplus::Graphics g(dc);g.SetInterpolationMode(k<1?Gdiplus::InterpolationModeHighQualityBilinear:Gdiplus::InterpolationModeHighQualityBicubic);g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        Gdiplus::ImageAttributes a;a.SetWrapMode(Gdiplus::WrapModeTileFlipXY);g.DrawImage(&m,Gdiplus::RectF((float)(ox+i.x*k-dx),(float)(oy+i.y*k-dy),(float)(i.w*k),(float)(i.h*k)),0,0,(float)i.w,(float)i.h,Gdiplus::UnitPixel,&a);}s->Release();}
    // A part's own picture (PNG with transparency) at drawing size.
    Sheet* keep(const std::string& n){auto& s=kept[n];if(!s){auto* i=pack().find(n);if(!i)return nullptr;int x=(int)std::floor(ox+i->x*k),y=(int)std::floor(oy+i->y*k);s=std::make_unique<Sheet>((int)std::ceil(i->w*k)+2,(int)std::ceil(i->h*k)+2);s->x=x;s->y=y;if(s->ok()){memset(s->bits,0,(size_t)s->w*s->h*4);
            Gdiplus::Bitmap b(s->w,s->h,s->w*4,PixelFormat32bppPARGB,s->bits);IStream* m=SHCreateMemStream(i->p,i->n);if(m){{Gdiplus::Bitmap src(m);Gdiplus::Graphics g(&b);g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);g.DrawImage(&src,Gdiplus::RectF((float)(ox+i->x*k-x),(float)(oy+i->y*k-y),(float)(i->w*k),(float)(i->h*k)),0,0,(float)i->w,(float)i->h,Gdiplus::UnitPixel);}m->Release();}}}
        return s->ok()?s.get():nullptr;}
    // A whole still frame for the memory fitted, opaque.
    Sheet* whole(const char* kind,int ram,int f){std::string n=kind+std::to_string(ram)+"_"+std::to_string(f);auto& s=kept[n];if(!s){s=std::make_unique<Sheet>(w,h);if(s->ok()){fill(s->dc);for(int r:{2,ram==2?0:ram}){if(r)if(auto* i=pack().find(f<0?kind+std::to_string(r):name(kind,r,f)))paint(s->dc,*i,0,0);}GdiFlush();for(size_t q=3;q<(size_t)w*h*4;q+=4)s->bits[q]=255;}}return s->ok()?s.get():nullptr;}
    void fill(HDC dc){RECT all={0,0,w,h};HBRUSH b=CreateSolidBrush(back);FillRect(dc,&all,b);DeleteObject(b);}
    static std::string name(const char* kind,int ram,int frame){char b[16];snprintf(b,16,"%s%d_%03d",kind,ram,frame);return b;}
    // One picture for the memory actually fitted: the two-stick frame, then the area that looks different with one or four.
    void frame(const char* kind,int ram,int f){for(int r:{2,ram==2?0:ram}){if(!r)continue;std::string n=name(kind,r,f);if(auto* i=pack().find(n))paint(canvas->dc,*i,0,0);}}
    void still(int ram,int f){if(auto* s=whole("open",ram,f))BitBlt(canvas->dc,0,0,w,h,s->dc,0,0,SRCCOPY);}
    bool draw(const State& s){if(!canvas||!canvas->ok()||!pack().w)return false;int ram=s.ram<=0?2:s.ram==1?1:s.ram==2?2:4;fill(canvas->dc);
        int f=std::clamp((int)std::lround(s.open*79),0,79);
        if(f==0){still(ram,0);if(s.lights<.996)if(auto* o=whole("off",ram,-1))canvas->over(*o,1-s.lights);}
        else if(f==79&&std::fabs(s.turn)<.012)still(ram,79);
        else if(f==79)frame("turn",ram,std::clamp((int)std::lround((s.turn+1)*20),0,40));
        else frame("open",ram,f);
        if(f==79&&std::fabs(s.turn)<.012){double top=0;for(double v:s.hot)top=std::max(top,v);if(top>.004){if(!veil){veil=std::make_unique<Sheet>(1,1);}if(veil->ok()){veil->bits[0]=GetBValue(back);veil->bits[1]=GetGValue(back);veil->bits[2]=GetRValue(back);veil->bits[3]=255;BLENDFUNCTION q={AC_SRC_OVER,0,(BYTE)std::lround(std::min(top,1.0)*255*.60),0};GdiAlphaBlend(canvas->dc,0,0,w,h,veil->dc,0,0,1,1,q);}
            for(int i=0;i<Parts;i++)if(s.hot[i]>.004)if(auto* l=lit(i,ram))canvas->over(*l,s.hot[i]);}}
        GdiFlush();return true;}
    Sheet* lit(int part,int ram){static const char* n[]={"gpu","cpu","ram","disk","board"};char b[16];snprintf(b,16,"lit%d_%s",ram,n[part]);return keep(b);}
    // Which part is at this pixel of the opened PC: the lit pictures only hold what is visible of their part.
    int at(int x,int y,int ram){ram=ram<=0?2:ram==1?1:ram==2?2:4;for(int i=0;i<Parts;i++)if(auto* s=lit(i,ram)){int a=x-s->x,c=y-s->y;if(a>=0&&c>=0&&a<s->w&&c<s->h&&s->bits[(c*s->w+a)*4+3]>60)return i;}return -1;}
};
inline double smooth(double v){v=std::clamp(v,0.0,1.0);return v*v*v*(v*(v*6-15)+10);}
}
