#pragma once
// Why people remove BlueAsh (owner, 2026-12-12): the uninstaller runs "BlueAsh.exe --report-uninstall" (setup 2.36.0+),
// and that copy of the exe asks once, before the anonymous "removed" report: five reasons or 건너뛰기. The exe asks
// (not the uninstaller) so every 2.36.0+ install gets the question after an update, not only fresh installs.
// --silent (a quiet uninstall) skips it; it closes by itself after 2 minutes so an unattended uninstall never hangs.
namespace unask {
inline const wchar_t* codes[]={L"ban",L"broken",L"antivirus",L"unneeded",L"other"};
inline const wchar_t* label(int i){static const wchar_t* k[]={L"게임 계정 제재가 걱정돼서",L"지도·시세 같은 기능이 제대로 안 돼서",L"백신·Windows 경고가 떠서",L"필요한 기능이 없어서",L"기타"};return i18n::text(k[i]);}
constexpr int W=480,H=446;
inline int pick=-1,hover=-1,result=-1;inline HFONT title,body,small;
inline RECT choice(int i){return {24,112+i*50,W-24,112+i*50+42};}
inline RECT sendRect(){return {W-24-150,H-20-40,W-24,H-20};}
inline RECT skipRect(){return {W-24-150-12-110,H-20-40,W-24-150-12,H-20};}
inline int hit(POINT p){for(int i=0;i<5;i++){RECT r=choice(i);if(PtInRect(&r,p))return i;}RECT s=sendRect();if(PtInRect(&s,p))return 10;RECT k=skipRect();return PtInRect(&k,p)?11:-1;}
inline LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_PAINT:{PAINTSTRUCT ps;HDC screen=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r); /* drawn off-screen and copied once: no flicker on hover */
        HDC dc=CreateCompatibleDC(screen);HBITMAP bmp=CreateCompatibleBitmap(screen,r.right,r.bottom);HGDIOBJ oldBmp=SelectObject(dc,bmp);FillRect(dc,&r,panelBrush);
        textAt(dc,i18n::text(L"BlueAsh를 삭제하시는 이유가 있을까요?"),{24,22,W-24,52},title,ink);
        textAt(dc,i18n::text(L"선택하면 익명으로 보내져 BlueAsh를 고치는 데 쓰입니다. 건너뛰어도 됩니다."),{24,58,W-24,102},small,muted,DT_LEFT|DT_WORDBREAK);
        for(int i=0;i<5;i++){RECT c=choice(i);bool on=pick==i,hot=hover==i;roundBox(dc,c,on?RGB(33,55,119):hot?RGB(25,41,90):well,on?blue:hot?RGB(70,100,170):line,12);
            RECT dot={c.left+16,c.top+14,c.left+30,c.top+28};roundBox(dc,dot,on?blue:panel,on?blue:RGB(90,110,150),14);if(on){RECT in={dot.left+4,dot.top+4,dot.right-4,dot.bottom-4};roundBox(dc,in,RGB(255,255,255),RGB(255,255,255),6);}
            textAt(dc,label(i),{c.left+42,c.top,c.right-14,c.bottom},body,on?RGB(255,255,255):ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
        RECT s=sendRect();bool ready=pick>=0;roundBox(dc,s,ready?(hover==10?RGB(67,119,255):blue):well,ready?blue:line,12);textAt(dc,i18n::text(L"보내고 삭제"),s,body,ready?RGB(255,255,255):muted,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        RECT k=skipRect();roundBox(dc,k,hover==11?well:panel,line,12);textAt(dc,i18n::text(L"건너뛰기"),k,body,muted,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        BitBlt(screen,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);SelectObject(dc,oldBmp);DeleteObject(bmp);DeleteDC(dc);EndPaint(h,&ps);return 0;}
    case WM_ERASEBKGND:return 1;
    case WM_MOUSEMOVE:{POINT p={(short)LOWORD(l),(short)HIWORD(l)};int now=hit(p);if(now!=hover){hover=now;InvalidateRect(h,nullptr,FALSE);}TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);return 0;}
    case WM_MOUSELEAVE:if(hover>=0){hover=-1;InvalidateRect(h,nullptr,FALSE);}return 0;
    case WM_SETCURSOR:{POINT p;GetCursorPos(&p);ScreenToClient(h,&p);int i=hit(p);SetCursor(LoadCursorW(nullptr,i>=0&&(i!=10||pick>=0)?IDC_HAND:IDC_ARROW));return TRUE;}
    case WM_LBUTTONUP:{POINT p={(short)LOWORD(l),(short)HIWORD(l)};int i=hit(p);if(i>=0&&i<5){pick=i;InvalidateRect(h,nullptr,FALSE);}else if(i==10&&pick>=0){result=pick;DestroyWindow(h);}else if(i==11)DestroyWindow(h);return 0;}
    case WM_KEYDOWN:if(w==VK_ESCAPE)DestroyWindow(h);else if(w==VK_RETURN&&pick>=0){result=pick;DestroyWindow(h);}return 0;
    case WM_TIMER:case WM_CLOSE:DestroyWindow(h);return 0;
    case WM_DESTROY:PostQuitMessage(0);return 0;
    }return DefWindowProcW(h,m,w,l);
}
// Shows the card in the middle of the screen and waits; returns the reason code or "" (skipped, closed, timed out).
inline std::wstring ask(){
    auto make=[](int size,int weight){return CreateFontW(-size,0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,i18n::fontFamily());};
    title=make(19,FW_BOLD);body=make(15,FW_NORMAL);small=make(14,FW_NORMAL);
    WNDCLASSW wc={};wc.style=CS_DROPSHADOW;wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"BlueAshUninstallAsk";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&wc);
    int x=(GetSystemMetrics(SM_CXSCREEN)-W)/2,y=(GetSystemMetrics(SM_CYSCREEN)-H)/2;
    HWND h=CreateWindowExW(WS_EX_TOPMOST,L"BlueAshUninstallAsk",L"BlueAsh",WS_POPUP,x,y,W,H,nullptr,nullptr,wc.hInstance,nullptr);
    if(!h)return L"";
    roundCorners(h);COLORREF edge=line;DwmSetWindowAttribute(h,34,&edge,sizeof(edge));
    ShowWindow(h,SW_SHOWNORMAL);ShowWindow(h,SW_SHOWNORMAL); /* the uninstaller starts us with SW_HIDE: the first ShowWindow takes that */
    SetForegroundWindow(h);SetTimer(h,1,120000,nullptr);
    MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    return result>=0?codes[result]:L"";}
}
