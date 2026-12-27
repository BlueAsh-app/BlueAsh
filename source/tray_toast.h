// BlueAsh's own corner pop-up (replaces the Windows tray balloon): the BlueAsh mark with a "!" badge, a title, one or
// two lines, a close X. Slides up from the bottom-right of the work area, stays a few seconds (paused while the mouse is
// on it), then fades. Clicking it does what clicking the old balloon did: the main window gets NIN_BALLOONUSERCLICK.
// Never takes focus (WS_EX_NOACTIVATE, SW_SHOWNOACTIVATE), so a game in front keeps its input.
namespace toast {
inline HWND wnd=nullptr;inline std::wstring title,text;inline HICON picture=nullptr;inline int hover=0,H=104,fromY=0,toY=0,X=0;
inline ULONGLONG shownAt=0,stayUntil=0,fadeAt=0;
constexpr int W=384,Tick=0xB2A;
constexpr ULONGLONG Slide=220,Fade=240,Stay=6000;
// The "!" of the badge: a bar that narrows towards the bottom (a drawn exclamation mark, not a font glyph) and a round dot.
inline void mark(HDC dc,RECT r,COLORREF c){Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
 float cx=(r.left+r.right)/2.f,top=(float)r.top,h=(float)(r.bottom-r.top),wt=h*.17f,wb=h*.10f,barB=top+h*.62f;
 Gdiplus::GraphicsPath p;p.AddArc(cx-wt/2,top+h*.12f,wt,wt,180,180);p.AddLine(cx+wt/2,top+h*.12f+wt/2,cx+wb/2,barB);p.AddArc(cx-wb/2,barB-wb/2,wb,wb,0,180);p.CloseFigure();
 Gdiplus::SolidBrush b(Gdiplus::Color(255,GetRValue(c),GetGValue(c),GetBValue(c)));g.FillPath(&b,&p);float d=h*.15f;g.FillEllipse(&b,cx-d/2,top+h*.73f,d,d);}
inline RECT closeBox(){return {W-38,10,W-12,36};}
inline void paint(HDC dc,RECT r){
 HBRUSH b=CreateSolidBrush(panel);FillRect(dc,&r,b);DeleteObject(b);
 RECT logo={20,22,66,68};if(picture){DrawIconEx(dc,logo.left,logo.top,picture,46,46,0,nullptr,DI_NORMAL);}
 else if(!painting::drawLogo(dc,logo)){glyph(dc,0xE7BA,logo,iconBig,blue);}
 RECT badge={50,50,74,74};painting::circle(dc,{badge.left-2,badge.top-2,badge.right+2,badge.bottom+2},panel,CLR_NONE); /* a ring of the panel colour lifts the badge off the mark */
 painting::circle(dc,badge,RGB(255,176,64),CLR_NONE);if(picture&&painting::token){Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);painting::wrench(g,badge.left+4.5f,badge.top+4.5f,15.f,Gdiplus::Color(255,44,26,4));}else mark(dc,{badge.left,badge.top+2,badge.right,badge.bottom-2},RGB(24,18,8));
 textAt(dc,title,{86,18,W-44,40},smallBold,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
 textAt(dc,text,{86,42,W-22,H-16},captionFont,muted,DT_LEFT|DT_WORDBREAK|DT_END_ELLIPSIS);
 RECT x=closeBox();if(hover==2)roundBox(dc,x,well,well,8);glyph(dc,0xE711,x,iconFont,hover==2?ink:muted);}
inline void place(int y,BYTE alpha){if(!wnd)return;SetWindowPos(wnd,HWND_TOPMOST,X,y,W,H,SWP_NOACTIVATE);SetLayeredWindowAttributes(wnd,0,alpha,LWA_ALPHA);}
inline void close(){if(wnd){KillTimer(wnd,Tick);DestroyWindow(wnd);}}
inline double ease(double t){t=std::min(1.0,std::max(0.0,t));return 1-(1-t)*(1-t)*(1-t);}
inline LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_ERASEBKGND:return 1;
 case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
 case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);HDC mem=CreateCompatibleDC(dc);HBITMAP bm=CreateCompatibleBitmap(dc,r.right,r.bottom);auto o=SelectObject(mem,bm);
  paint(mem,r);BitBlt(dc,0,0,r.right,r.bottom,mem,0,0,SRCCOPY);SelectObject(mem,o);DeleteObject(bm);DeleteDC(mem);EndPaint(h,&ps);return 0;}
 case WM_TIMER:{if(w!=Tick)break;ULONGLONG now=GetTickCount64(),t=now-shownAt;
  if(fadeAt){double f=(double)(now-fadeAt)/Fade;if(f>=1){close();return 0;}place(toY,(BYTE)(255*(1-ease(f))));return 0;}
  if(t<Slide){double e=ease((double)t/Slide);place(fromY+(int)((toY-fromY)*e),(BYTE)(255*e));return 0;}
  place(toY,255);if(hover)stayUntil=std::max(stayUntil,now+1500);if(now>=stayUntil)fadeAt=now;return 0;}
 case WM_MOUSEMOVE:{POINT p={(short)LOWORD(l),(short)HIWORD(l)};RECT x=closeBox();int v=PtInRect(&x,p)?2:1;if(v!=hover){hover=v;InvalidateRect(h,nullptr,FALSE);TRACKMOUSEEVENT e={sizeof(e),TME_LEAVE,h,0};TrackMouseEvent(&e);}return 0;}
 case WM_MOUSELEAVE:hover=0;InvalidateRect(h,nullptr,FALSE);return 0;
 case WM_SETCURSOR:SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;
 case WM_LBUTTONUP:{POINT p={(short)LOWORD(l),(short)HIWORD(l)};RECT x=closeBox();bool body=!PtInRect(&x,p);close();if(body)PostMessageW(win,WM_APP+1/*trayMessage*/,1,NIN_BALLOONUSERCLICK);return 0;}
 case WM_DESTROY:wnd=nullptr;hover=0;fadeAt=0;return 0;
 }return DefWindowProcW(h,m,w,l);}
// icon: a picture in place of the BlueAsh mark (a game cover for the maintenance news), owned by the caller.
inline void show(const std::wstring& t,const std::wstring& body,HICON icon=nullptr){
 static bool reg=false;if(!reg){WNDCLASSW wc={};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"BlueAshToast";wc.hCursor=LoadCursor(nullptr,IDC_HAND);RegisterClassW(&wc);reg=true;}
 title=t;text=body;picture=icon;
 {HDC dc=GetDC(nullptr);auto o=SelectObject(dc,captionFont);RECT m={0,0,W-108,0};DrawTextW(dc,text.c_str(),-1,&m,DT_CALCRECT|DT_WORDBREAK);SelectObject(dc,o);ReleaseDC(nullptr,dc);H=std::max(92,std::min(170,(int)m.bottom+62));}
 HMONITOR mon=MonitorFromWindow(win,MONITOR_DEFAULTTOPRIMARY);MONITORINFO mi={};mi.cbSize=sizeof(mi);GetMonitorInfoW(mon,&mi);RECT wa=mi.rcWork;dpi::down(wa);
 X=wa.right-W-16;toY=wa.bottom-H-16;fromY=toY+24;
#ifdef BLUEASH_TT
 if(GetEnvironmentVariableW(L"BLUEASH_TT_TOAST_OFF",nullptr,0)){X=-3000;} /* test builds can keep it off the person's screen */
#endif
 if(!wnd){wnd=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_LAYERED,L"BlueAshToast",L"BlueAsh",WS_POPUP,X,fromY,W,H,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);if(!wnd)return;
  roundCorners(wnd);COLORREF edge=line;DwmSetWindowAttribute(wnd,34,&edge,sizeof(edge));}
 shownAt=GetTickCount64();stayUntil=shownAt+Slide+Stay;fadeAt=0;place(fromY,0);ShowWindow(wnd,SW_SHOWNOACTIVATE);InvalidateRect(wnd,nullptr,FALSE);SetTimer(wnd,Tick,15,nullptr);}
}
