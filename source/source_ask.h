#pragma once
// Where people come from (owner stats: where promotion works). Once per install, with usage stats on:
//  - the tag the setup program found in its own file name (blueash.app "-from_<tag>", registry InstallSource), and
//  - the answer to a one-time question card "BlueAsh를 어디서 알게 되셨나요?" (skippable; asked at most 3 times when it
//    is closed without an answer). Both go to the relay /usage/source with the install id only.
namespace srcask {
inline const wchar_t* codes[]={L"dc",L"yt",L"search",L"friend",L"community",L"other"};
inline const wchar_t* label(int i){
    if(i==0)return (i18n::languageCode()!=L"ko")?L"Reddit":L"디시인사이드"; /* the Korean gallery means nothing elsewhere */
    static const wchar_t* k[]={nullptr,L"유튜브",L"검색",L"친구·지인",L"디스코드·커뮤니티",L"기타"};return i18n::text(k[i]);}
inline std::wstring code(int i){return i==0&&(i18n::languageCode()!=L"ko")?L"reddit":codes[i];}
inline HWND card=nullptr;inline int hover=-1;inline ULONGLONG startAt=0;inline std::atomic<bool> sending{false};
inline bool valid(const std::wstring& v){if(v.empty()||v.size()>20)return false;for(wchar_t c:v)if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')))return false;return true;}
// Sends what is not sent yet (SourceSent keeps "src|how"); offline: tried again on the next poll.
inline void send(){if(sending||!usageStats())return;auto id=installId();if(id.empty())return;std::wstring src=regString(configPath,L"InstallSource"),how=regString(configPath,L"SourceAnswer");
    {if(!valid(src))src.clear();if(!valid(how))how.clear();}if(src.empty()&&how.empty())return;std::wstring both=src+L"|"+how;if(regString(configPath,L"SourceSent")==both)return;
    sending=true;std::thread([id,src,how,both]{if(relayRequest(L"GET",L"/usage/source?id="+id+L"&src="+src+L"&how="+how)==200)saveString(configPath,L"SourceSent",both);sending=false;}).detach();}
// Layout in the card's client area: six choices in two columns, 건너뛰기 bottom right.
inline RECT choice(int i){return {24+(i%2)*218,104+(i/2)*52,24+(i%2)*218+206,104+(i/2)*52+42};}
inline RECT skipRect(HWND h){RECT r;GetClientRect(h,&r);return {r.right-24-110,r.bottom-20-36,r.right-24,r.bottom-20};}
inline int hit(HWND h,POINT p){for(int i=0;i<6;i++){RECT c=choice(i);if(PtInRect(&c,p))return i;}RECT s=skipRect(h);return PtInRect(&s,p)?6:-1;}
inline void answer(int i){if(i>=0&&i<6)saveString(configPath,L"SourceAnswer",code(i));saveString(configPath,L"SourceAsked",L"1");if(card)DestroyWindow(card);send();}
inline LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_PAINT:{PAINTSTRUCT ps;HDC screen=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r); /* drawn off-screen and copied once: no flicker on hover */
        HDC dc=CreateCompatibleDC(screen);HBITMAP bmp=CreateCompatibleBitmap(screen,r.right,r.bottom);HGDIOBJ oldBmp=SelectObject(dc,bmp);FillRect(dc,&r,panelBrush);
        textAt(dc,i18n::text(L"BlueAsh를 어디서 알게 되셨나요?"),{24,20,r.right-24,50},boldFont,ink);
        textAt(dc,i18n::text(L"더 많은 분께 알리는 데 참고합니다. 한 번만 묻고, 답은 익명으로 보냅니다."),{24,54,r.right-24,96},smallFont,muted,DT_LEFT|DT_WORDBREAK);
        for(int i=0;i<6;i++){RECT c=choice(i);bool on=hover==i;roundBox(dc,c,on?RGB(33,55,119):well,on?blue:line,12);textAt(dc,label(i),c,font,ink,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
        RECT s=skipRect(h);roundBox(dc,s,hover==6?well:panel,line,12);textAt(dc,i18n::text(L"건너뛰기"),s,font,muted,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        BitBlt(screen,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);SelectObject(dc,oldBmp);DeleteObject(bmp);DeleteDC(dc);EndPaint(h,&ps);return 0;}
    case WM_ERASEBKGND:return 1;
    case WM_MOUSEMOVE:{POINT p={(short)LOWORD(l),(short)HIWORD(l)};int now=hit(h,p);if(now!=hover){hover=now;InvalidateRect(h,nullptr,FALSE);}TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);return 0;}
    case WM_MOUSELEAVE:if(hover>=0){hover=-1;InvalidateRect(h,nullptr,FALSE);}return 0;
    case WM_SETCURSOR:{POINT p;GetCursorPos(&p);ScreenToClient(h,&p);SetCursor(LoadCursorW(nullptr,hit(h,p)>=0?IDC_HAND:IDC_ARROW));return TRUE;}
    case WM_LBUTTONUP:{POINT p={(short)LOWORD(l),(short)HIWORD(l)};int i=hit(h,p);if(i>=0)answer(i==6?-1:i);return 0;}
    case WM_KEYDOWN:if(w==VK_ESCAPE)answer(-1);return 0;
    case WM_DESTROY:if(card==h){card=nullptr;hover=-1;}return 0;
    }return DefWindowProcW(h,m,w,l);
}
// Shown over the main window once it has been up 20 s and is in front (not to the tray, not over a game).
inline void show(){static bool registered=false;if(!registered){WNDCLASSW wc={};wc.style=CS_DROPSHADOW;wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"BlueAshSourceAsk";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&wc);registered=true;}
    RECT b;GetWindowRect(win,&b);const int width=472,height=332;int x=(b.left+b.right-width)/2,y=(b.top+b.bottom-height)/2;
    card=CreateWindowExW(WS_EX_TOOLWINDOW,L"BlueAshSourceAsk",L"",WS_POPUP,x,y,width,height,win,nullptr,GetModuleHandleW(nullptr),nullptr);if(!card)return;
    roundCorners(card);COLORREF edge=line;DwmSetWindowAttribute(card,34,&edge,sizeof(edge));ShowWindow(card,SW_SHOW);
    int shown=_wtoi(regString(configPath,L"SourceAskCount").c_str())+1;saveString(configPath,L"SourceAskCount",std::to_wstring(shown));if(shown>=3)saveString(configPath,L"SourceAsked",L"1");}
inline void poll(){
#ifdef BLUEASH_TT
    {static ULONGLONG t0=GetTickCount64();if(getenv("BLUEASH_TT_ASK")){if(!card&&!startAt&&GetTickCount64()-t0>3000){startAt=1;show();}return;}} /* test copy: show the card at once for a capture */
#endif
    ULONGLONG now=GetTickCount64();if(!startAt)startAt=now;if(now-startAt<20000||aiStarted()){return;}send();
    {if(card||!usageStats()||regString(configPath,L"SourceAsked")==L"1")return;}
    if(!IsWindowVisible(win)||IsIconic(win)||GetForegroundWindow()!=win){return;}show();}
}
