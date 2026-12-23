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
// How players want updates (owner survey, 2026-12-11): asked once, the run after the source question was answered or
// skipped (never two cards in one run), only with usage stats on and BlueAsh in front. Two questions on one card: how
// often (required to send) and what bothered them (optional). Sent once to the relay /usage/survey with the install id.
namespace upask {
inline const wchar_t* freqCodes[]={L"now",L"weekly",L"important",L"any"};
inline const wchar_t* painCodes[]={L"gamestart",L"often",L"fine"};
inline const wchar_t* freqLabel(int i){static const wchar_t* k[]={L"고치면 바로 (지금처럼)",L"일주일에 한 번 모아서",L"중요한 수정만",L"상관없음"};return i18n::text(k[i]);}
inline const wchar_t* painLabel(int i){static const wchar_t* k[]={L"게임 시작할 때 떠서",L"너무 자주 와서",L"괜찮았음"};return i18n::text(k[i]);}
inline HWND card=nullptr;inline int hover=-1,freq=-1,pain=-1;inline bool waitedRun=false;inline ULONGLONG startAt=0;inline std::atomic<bool> sending{false};
const int W=520,H=396;
inline RECT freqRect(int i){int w=(W-48-12)/2;return {24+(i%2)*(w+12),112+(i/2)*52,24+(i%2)*(w+12)+w,112+(i/2)*52+42};}
inline RECT painRect(int j){int w=(W-48-24)/3;return {24+j*(w+12),252,24+j*(w+12)+w,294};}
inline RECT sendRect(){return {W-24-130,H-20-38,W-24,H-20};}
inline RECT skipRect(){return {W-24-130-12-110,H-20-38,W-24-130-12,H-20};}
// 0-3 often, 10-12 bothered, 20 send, 21 skip
inline int hit(POINT p){for(int i=0;i<4;i++){RECT r=freqRect(i);if(PtInRect(&r,p))return i;}for(int j=0;j<3;j++){RECT r=painRect(j);if(PtInRect(&r,p))return 10+j;}RECT s=sendRect();if(PtInRect(&s,p))return 20;RECT k=skipRect();return PtInRect(&k,p)?21:-1;}
inline void send(){if(sending||!usageStats())return;std::wstring a=regString(configPath,L"UpdateSurvey");if(a.empty()&&regString(configPath,L"UpdateAsked")==L"1"){a=L"skip|";saveString(configPath,L"UpdateSurvey",a);} /* skipped on 2.36.0, before skips were sent */if(a.empty()||regString(configPath,L"UpdateSurveySent")==a)return;auto id=installId();if(id.empty())return;
    auto bar=a.find(L'|');if(bar==std::wstring::npos)return;std::wstring f=a.substr(0,bar),g=a.substr(bar+1);if(!srcask::valid(f)||!(g.empty()||srcask::valid(g)))return;
    sending=true;std::thread([id,f,g,a]{if(relayRequest(L"GET",L"/usage/survey?id="+id+L"&q=update&a="+f+L"&b="+g)==200)saveString(configPath,L"UpdateSurveySent",a);sending=false;}).detach();}
inline void finish(bool answered){saveString(configPath,L"UpdateSurvey",answered&&freq>=0?std::wstring(freqCodes[freq])+L"|"+(pain>=0?painCodes[pain]:L""):std::wstring(L"skip|")); /* skips are counted too (owner, 2026-12-11) */saveString(configPath,L"UpdateAsked",L"1");if(card)DestroyWindow(card);send();}
inline void option(HDC dc,RECT c,const wchar_t* t,bool on,bool hot){roundBox(dc,c,on?RGB(33,55,119):hot?RGB(25,41,90):well,on?blue:hot?RGB(70,100,170):line,12);textAt(dc,t,c,font,on?RGB(255,255,255):ink,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
inline LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_PAINT:{PAINTSTRUCT ps;HDC screen=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);
        HDC dc=CreateCompatibleDC(screen);HBITMAP bmp=CreateCompatibleBitmap(screen,r.right,r.bottom);HGDIOBJ oldBmp=SelectObject(dc,bmp);FillRect(dc,&r,panelBrush);
        textAt(dc,i18n::text(L"업데이트를 어떻게 받고 싶으세요?"),{24,20,W-24,50},boldFont,ink);
        textAt(dc,i18n::text(L"앞으로 업데이트 방식을 정하는 데 참고합니다. 한 번만 묻고, 답은 익명으로 보냅니다."),{24,54,W-24,100},smallFont,muted,DT_LEFT|DT_WORDBREAK);
        for(int i=0;i<4;i++)option(dc,freqRect(i),freqLabel(i),freq==i,hover==i);
        textAt(dc,i18n::text(L"업데이트가 불편했던 적이 있나요? (선택)"),{24,222,W-24,246},smallFont,muted,DT_LEFT|DT_SINGLELINE|DT_END_ELLIPSIS);
        for(int j=0;j<3;j++)option(dc,painRect(j),painLabel(j),pain==j,hover==10+j);
        RECT k=skipRect();roundBox(dc,k,hover==21?well:panel,line,12);textAt(dc,i18n::text(L"건너뛰기"),k,font,muted,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        RECT s=sendRect();bool ready=freq>=0;roundBox(dc,s,ready?(hover==20?RGB(70,110,255):blue):well,ready?blue:line,12);textAt(dc,i18n::text(L"보내기"),s,font,ready?RGB(255,255,255):muted,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        BitBlt(screen,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);SelectObject(dc,oldBmp);DeleteObject(bmp);DeleteDC(dc);EndPaint(h,&ps);return 0;}
    case WM_ERASEBKGND:return 1;
    case WM_MOUSEMOVE:{POINT p={(short)LOWORD(l),(short)HIWORD(l)};int now=hit(p);if(now!=hover){hover=now;InvalidateRect(h,nullptr,FALSE);}TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);return 0;}
    case WM_MOUSELEAVE:if(hover>=0){hover=-1;InvalidateRect(h,nullptr,FALSE);}return 0;
    case WM_SETCURSOR:{POINT p;GetCursorPos(&p);ScreenToClient(h,&p);int i=hit(p);SetCursor(LoadCursorW(nullptr,i>=0&&!(i==20&&freq<0)?IDC_HAND:IDC_ARROW));return TRUE;}
    case WM_LBUTTONUP:{POINT p={(short)LOWORD(l),(short)HIWORD(l)};int i=hit(p);if(i>=0&&i<4)freq=i;else if(i>=10&&i<13)pain=pain==i-10?-1:i-10;else if(i==20){if(freq>=0)finish(true);return 0;}else if(i==21){finish(false);return 0;}InvalidateRect(h,nullptr,FALSE);return 0;}
    case WM_KEYDOWN:if(w==VK_ESCAPE)finish(false);return 0;
    case WM_DESTROY:if(card==h){card=nullptr;hover=-1;}return 0;
    }return DefWindowProcW(h,m,w,l);
}
inline void show(){static bool registered=false;if(!registered){WNDCLASSW wc={};wc.style=CS_DROPSHADOW;wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"BlueAshUpdateAsk";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&wc);registered=true;}
    RECT b;GetWindowRect(win,&b);int x=(b.left+b.right-W)/2,y=(b.top+b.bottom-H)/2;
    card=CreateWindowExW(WS_EX_TOOLWINDOW,L"BlueAshUpdateAsk",L"",WS_POPUP,x,y,W,H,win,nullptr,GetModuleHandleW(nullptr),nullptr);if(!card)return;
    roundCorners(card);COLORREF edge=line;DwmSetWindowAttribute(card,34,&edge,sizeof(edge));ShowWindow(card,SW_SHOW);
    int shown=_wtoi(regString(configPath,L"UpdateAskCount").c_str())+1;saveString(configPath,L"UpdateAskCount",std::to_wstring(shown));if(shown>=2)saveString(configPath,L"UpdateAsked",L"1");}
inline void poll(){
#ifdef BLUEASH_TT
    {static ULONGLONG t0=GetTickCount64();if(getenv("BLUEASH_TT_UPASK")){if(!card&&!startAt&&GetTickCount64()-t0>3000){startAt=1;if(const char* f=getenv("BLUEASH_TT_UPASK_PICK")){freq=atoi(f)%4;pain=atoi(f)/4-1;}show();}return;}}
#endif
    ULONGLONG now=GetTickCount64();if(!startAt){startAt=now;waitedRun=regString(configPath,L"SourceAsked")==L"1";} /* the source card was settled in an earlier run */
    if(now-startAt<25000||aiStarted()){return;}send();
    {if(card||srcask::card||!waitedRun||!usageStats()||regString(configPath,L"UpdateAsked")==L"1")return;}
    if(!IsWindowVisible(win)||IsIconic(win)||GetForegroundWindow()!=win){return;}show();}
}
