#pragma once
// The card "모니터가 내장 그래픽에 연결되어 있습니다": the back of a PC with the port in use (red) and the one to move the
// cable to (green). Shown a few seconds after the start, never over a game, again after a week unless switched off with
// 다시 보지 않기 (GpuLinkOff); it closes by itself once the cable is moved.
namespace gpucard {
constexpr int W=600,H=412,Again=7;
inline HWND wnd=nullptr;inline gpulink::Link link;inline int hover=0;
void CALLBACK later(HWND,UINT,UINT_PTR,DWORD);
inline RECT offBox(){return {24,H-60,204,H-20};}inline RECT okBox(){return {W-164,H-60,W-24,H-20};}
inline long today(){FILETIME f;GetSystemTimeAsFileTime(&f);return (long)((((ULONGLONG)f.dwHighDateTime<<32)|f.dwLowDateTime)/864000000000ULL);}
// Runs in the background; the answer comes back as WM_APP+253 (a Link the receiver owns).
inline void look(){std::thread([]{auto* l=new gpulink::Link(gpulink::check());
#ifdef BLUEASH_TT
    if(getenv("BLUEASH_TT_GPULINK")){*l={true,L"Intel(R) UHD Graphics 770",L"NVIDIA GeForce RTX 4070 Ti SUPER"};}
#endif
    if(!PostMessageW(win,WM_APP+253,0,(LPARAM)l)){delete l;}}).detach();}
// The tower seen from behind: motherboard ports above, the graphics card's bracket below, the cable's way between them.
inline void picture(HDC dc){
    if(!painting::token){return;}using namespace Gdiplus;Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
    auto box=[&](float x,float y,float w,float h,float r,Color fill,Color edge,float t){GraphicsPath p;float d=r*2;p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);p.CloseFigure();SolidBrush b(fill);g.FillPath(&b,&p);if(t>0){Pen e(edge,t);g.DrawPath(&e,&p);}};
    Color steel(255,30,46,88),rim(255,72,96,158),dark(255,12,21,46),port(255,120,142,194),red(255,236,86,104),green(255,64,204,130),none(0,0,0,0);
    box(52,132,128,186,10,steel,rim,1.5f);
    box(62,142,34,72,5,dark,red,2);                                             // the motherboard's ports
    box(69,150,20,9,2,port,none,0);box(69,164,20,9,2,red,none,0);box(69,178,9,9,2,port,none,0);box(80,178,9,9,2,port,none,0);box(69,192,20,14,2,port,none,0);
    {SolidBrush b(dark);g.FillEllipse(&b,108.f,144.f,62.f,62.f);Pen e(rim,1.5f);g.DrawEllipse(&e,108.f,144.f,62.f,62.f);for(int i=1;i<3;i++){g.DrawEllipse(&e,108.f+i*10,144.f+i*10,62.f-i*20,62.f-i*20);}} // the fan
    box(62,230,108,30,5,dark,green,2);                                          // the graphics card
    for(int i=0;i<4;i++){box(70.f+i*24,240,17,10,2,i==1?green:port,none,0);}
    for(int i=0;i<3;i++){box(62,272.f+i*13,108,7,2,dark,none,0);}               // empty slots
    Pen way(green,2.4f);way.SetDashStyle(DashStyleDash);way.SetStartCap(LineCapRound);AdjustableArrowCap head(4,4,TRUE);way.SetCustomEndCap(&head);g.DrawBezier(&way,PointF(92,169),PointF(112,176),PointF(104,204),PointF(103,235)); // where the cable goes
    }
inline void paint(HDC dc,RECT r){
    HBRUSH b=CreateSolidBrush(panel);FillRect(dc,&r,b);DeleteObject(b);
    painting::circle(dc,{24,26,60,62},RGB(255,176,64),CLR_NONE);toast::mark(dc,{24,32,60,58},RGB(24,18,8));
    textAt(dc,i18n::text(L"모니터가 내장 그래픽에 연결되어 있습니다"),{74,22,W-24,66},sectionFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    textAt(dc,i18n::text(L"그래픽카드가 있는데 화면이 내장 그래픽에서 나와 게임이 느려질 수 있습니다."),{24,70,W-24,110},font,muted,DT_LEFT|DT_WORDBREAK|DT_END_ELLIPSIS);
    roundBox(dc,{24,120,W-24,330},rowFill,line,16);picture(dc);
    auto row=[&](int y,bool good,const wchar_t* label,const std::wstring& name){
        RECT c={212,y+6,236,y+30};painting::circle(dc,c,good?RGB(46,176,108):RGB(236,86,104),CLR_NONE);
        if(painting::token){Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);Gdiplus::Pen p(Gdiplus::Color(255,255,255,255),2.2f);p.SetStartCap(Gdiplus::LineCapRound);p.SetEndCap(Gdiplus::LineCapRound);p.SetLineJoin(Gdiplus::LineJoinRound);float x=224,z=y+18.f;
            if(good){Gdiplus::PointF q[3]={{x-5,z},{x-1.5f,z+4},{x+5.5f,z-4}};g.DrawLines(&p,q,3);}else{g.DrawLine(&p,x-4,z-4,x+4,z+4);g.DrawLine(&p,x+4,z-4,x-4,z+4);}}
        textAt(dc,i18n::text(label),{248,y-4,W-40,y+16},captionFont,muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        textAt(dc,name,{248,y+16,W-40,y+40},smallBold,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);};
    row(138,false,L"지금 연결된 곳 · 메인보드 단자",link.now);row(196,true,L"옮겨 꽂을 곳 · 그래픽카드 단자",link.card);
    {RECT q={212,248,W-40,249};HBRUSH s=CreateSolidBrush(line);painting::hairline(dc,q,s);DeleteObject(s);}
    textAt(dc,i18n::text(L"PC 뒷면에서 모니터 케이블을 빼서 그래픽카드 단자에 꽂아 주세요."),{212,258,W-40,322},font,ink,DT_LEFT|DT_WORDBREAK|DT_END_ELLIPSIS);
    RECT o=offBox(),k=okBox();textAt(dc,i18n::text(L"다시 보지 않기"),o,font,hover==1?ink:muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    COLORREF c=hover==2?RGB(84,124,255):blue;roundBox(dc,k,c,c,12);textAt(dc,i18n::text(L"닫기"),k,smallBold,RGB(255,255,255),DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
inline int hit(POINT p){RECT a=offBox(),b=okBox();return PtInRect(&a,p)?1:PtInRect(&b,p)?2:0;}
inline LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);HDC mem=CreateCompatibleDC(dc);HBITMAP b=CreateCompatibleBitmap(dc,r.right,r.bottom);auto o=SelectObject(mem,b);
        paint(mem,r);BitBlt(dc,0,0,r.right,r.bottom,mem,0,0,SRCCOPY);SelectObject(mem,o);DeleteObject(b);DeleteDC(mem);EndPaint(h,&ps);return 0;}
    case WM_NCHITTEST:{LRESULT x=DefWindowProcW(h,m,w,l);if(x!=HTCLIENT)return x;POINT p={(short)LOWORD(l),(short)HIWORD(l)};ScreenToClient(h,&p);return hit(p)?HTCLIENT:HTCAPTION;}
    case WM_MOUSEMOVE:{POINT p={(short)LOWORD(l),(short)HIWORD(l)};int v=hit(p);if(v!=hover){hover=v;InvalidateRect(h,nullptr,FALSE);TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);}return 0;}
    case WM_MOUSELEAVE:if(hover){hover=0;InvalidateRect(h,nullptr,FALSE);}return 0;
    case WM_SETCURSOR:if(hover){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}break;
    case WM_LBUTTONUP:{POINT p={(short)LOWORD(l),(short)HIWORD(l)};int v=hit(p);if(v==1){saveString(configPath,L"GpuLinkOff",L"1");}if(v){DestroyWindow(h);}return 0;}
    case WM_KEYDOWN:if(w==VK_ESCAPE||w==VK_RETURN){DestroyWindow(h);}return 0;
    case WM_DESTROY:wnd=nullptr;hover=0;return 0;
    }return DefWindowProcW(h,m,w,l);}
inline bool gameOn(){
#ifdef BLUEASH_TT
    if(getenv("BLUEASH_TT_GPULINK_NOW")){return false;}
#endif
    return tarkovPid||pubggame::gamePid()||stabui::fullScreenBusy();}
inline void show(){
    static bool reg=false;if(!reg){WNDCLASSW wc={};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"BlueAshGpuLink";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&wc);reg=true;}
    MONITORINFO mi={};mi.cbSize=sizeof(mi);GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTOPRIMARY),&mi);RECT wa=mi.rcWork;dpi::down(wa);int x=(wa.left+wa.right-W)/2,y=(wa.top+wa.bottom-H)/2;
#ifdef BLUEASH_TT
    x=-3000; /* test builds: off screen */
#endif
    wnd=CreateWindowExW(WS_EX_TOPMOST,L"BlueAshGpuLink",L"BlueAsh",WS_POPUP,x,y,W,H,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);if(!wnd){return;}
    COLORREF edge=line;roundCorners(wnd);DwmSetWindowAttribute(wnd,34,&edge,sizeof(edge));ShowWindow(wnd,SW_SHOWNOACTIVATE);
    saveString(configPath,L"GpuLinkDay",std::to_wstring(today()));}
// The answer of look(), on the UI thread.
inline void answer(const gpulink::Link& l){link=l;
    if(!l.wrong){KillTimer(win,0xB2C);if(wnd){DestroyWindow(wnd);}return;} // the cable was moved: nothing left to say
    if(wnd||regString(configPath,L"GpuLinkOff")==L"1"){return;}
#ifndef BLUEASH_TT
    {long day=_wtol(regString(configPath,L"GpuLinkDay").c_str()),now=today();if(day&&now>=day&&now-day<Again){return;}}
#endif
    if(gameOn()){SetTimer(win,0xB2C,3000,later);return;}show();}
inline void CALLBACK later(HWND,UINT,UINT_PTR,DWORD){if(gameOn()){return;}KillTimer(win,0xB2C);if(!wnd&&link.wrong){show();}}
}
