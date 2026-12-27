// 윈도우 최적화 tabs (page 15, view 6; win_tune.h is the engine, docs/windows-optimization-research.md the research):
//   0 최적화 모드   the existing switch and 내 PC 성능 체크 (perf_ui.h optPaint)
//   1 점검          refresh rate, power plan, GPU scheduling, memory integrity, disk space, restart, busy programs
//   2 백그라운드    two-second resource sample per program, close requests only for programs with windows
//   3 시작 프로그램 switched like Task Manager does (StartupApproved), every switch recorded
//   4 정리          temp / error report / crash dump / driver installer files older than a day, the recycle bin; and what deleted
//                   games left behind (game_leftovers.h, to the recycle bin, saves kept unless the person says otherwise)
//   5 변경 기록     every change with its old value and a 되돌리기 for those that can go back
// Everything slow (process sample, startup list with file versions, folder sizes, display mode change, the clean) runs
// on its own thread; results come back as WM_APP+210..215. Row buttons are painted and hit-tested (tuneHits).
#include "game_leftovers.h"
int tuneTab=0;int tuneScroll[6]={};int tuneContent[6]={};int tuneView[6]={};
// A list area: clipped in logical coordinates (the page paints shifted bitmaps) and its visible height kept for the wheel.
int listClip(HDC dc,int tab,RECT R,int top,int bottom){int saved=SaveDC(dc);IntersectClipRect(dc,R.left,top,R.right,bottom);tuneView[tab]=bottom-top;return saved;}
std::vector<wintune::Monitor> tMon;std::vector<wintune::Plan> tPlans;int tGpu=-1,tHvci=-1;bool tBattery=false;double tFreeGB=0,tFreePct=100;bool tDiagReady=false,tDiagLoading=false;
std::vector<wintune::Proc> tProcs;bool tProcLoading=false;
std::vector<wintune::Startup> tStart;bool tStartLoading=false,tStartReady=false;
std::vector<wintune::Spot> tSpots;std::set<std::wstring> tPick={L"temp",L"reports",L"dumps"};bool tSpotLoading=false,tSpotReady=false,tCleaning=false;
std::vector<leftovers::Left> tLeft;std::set<std::wstring> tLeftPick;bool tLeftLoading=false,tLeftReady=false,tRecycling=false;bool keepSaves(){return regString(configPath,L"CleanKeepSaves")!=L"0";}
std::wstring tuneMsg;bool tuneBad=false;
struct TuneHit {RECT r;int act,arg;bool on;};std::vector<TuneHit> tuneHits;int tuneHover=-1;
void tuneClearHits(){tuneHits.clear();}
std::wstring tunePath(){
#ifdef BLUEASH_TT
    return root()+L"\\tune-history-test.tsv"; /* the test build keeps its own history */
#endif
    return root()+L"\\tune-history.tsv";}
wintune::History tuneHistory(){wintune::History h;h.path=tunePath();return h;}
void tuneSay(const std::wstring& m,bool bad=false){tuneMsg=m;tuneBad=bad;if(page)InvalidateRect(page,nullptr,FALSE);}
// Changes left "pending" by a BlueAsh that stopped in the middle: kept when the new value is in place, dropped otherwise.
void tuneRecover(){auto h=tuneHistory();for(auto& e:h.load()){if(e.state!=L"pending")continue;bool done=false;
        if(e.kind==L"power"){GUID now={},want={};done=wintune::activePlan(now)&&wintune::guidOf(e.after,want)&&IsEqualGUID(now,want);}
        else if(e.kind==L"display"){for(auto& m:wintune::monitors())if(m.device==e.key)done=std::to_wstring(m.cur.hz)==e.after;}
        else if(e.kind==L"startup"){size_t a=e.key.find(L'|'),b=e.key.rfind(L'|');if(a!=std::wstring::npos&&b>a){std::vector<BYTE> v;wintune::readBinary(e.key.substr(0,a)==L"HKLM"?HKEY_LOCAL_MACHINE:HKEY_CURRENT_USER,e.key.substr(a+1,b-a-1),e.key.substr(b+1),v);done=wintune::hex(v)==e.after;}}
        if(done)h.mark(e.id,L"applied");else h.drop(e.id);}}
// ---- The programs' own icons, read on the loading threads (an icon can take a while on a slow drive), drawn from here.
std::mutex tIconLock;auto& tIcons=*new std::map<std::wstring,std::unique_ptr<Gdiplus::Bitmap>>; // never destroyed: GDI+ is already shut down when the program ends
void loadIcon(const std::wstring& file){if(file.empty())return;std::wstring k=wintune::lower(file);{std::lock_guard<std::mutex> g(tIconLock);if(tIcons.count(k))return;}SHFILEINFOW i={};std::unique_ptr<Gdiplus::Bitmap> b;
    if(GetFileAttributesW(file.c_str())!=INVALID_FILE_ATTRIBUTES&&SHGetFileInfoW(file.c_str(),0,&i,sizeof(i),SHGFI_ICON|SHGFI_LARGEICON)&&i.hIcon){b.reset(painting::iconBitmap(i.hIcon));DestroyIcon(i.hIcon);}std::lock_guard<std::mutex> g(tIconLock);tIcons[k]=std::move(b);}
std::wstring fileOf(DWORD pid){std::wstring r;HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);if(!h)return r;wchar_t b[1024]={};DWORD n=1024;if(QueryFullProcessImageNameW(h,0,b,&n))r=b;CloseHandle(h);return r;}
// ---- Loading (threads).
struct DiagData {std::vector<wintune::Monitor> mon;std::vector<wintune::Plan> plans;int gpu,hvci;bool battery;double freeGB=0,freePct=100;};
void tuneLoadDiag(){if(tDiagLoading||!page)return;tDiagLoading=true;HWND pg=page;
    HANDLE t=CreateThread(nullptr,0,[](LPVOID p)->DWORD{auto* d=new DiagData;d->mon=wintune::monitors();d->plans=wintune::plans();d->gpu=wintune::gpuScheduling();d->hvci=wintune::memoryIntegrity();d->battery=wintune::onBattery();wintune::systemDriveFree(d->freeGB,d->freePct);
        if(!PostMessageW((HWND)p,WM_APP+210,0,(LPARAM)d)){delete d;}return 0;},pg,0,nullptr);if(t)CloseHandle(t);else tDiagLoading=false;}
void tuneLoadProcs(){if(tProcLoading||!page)return;tProcLoading=true;InvalidateRect(page,nullptr,FALSE);
    HANDLE t=CreateThread(nullptr,0,[](LPVOID p)->DWORD{auto a=wintune::snapshot();Sleep(2000);auto b=wintune::snapshot();auto* v=new std::vector<wintune::Proc>(wintune::compare(a,b,GetCurrentProcessId()));CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);for(size_t i=0;i<v->size()&&i<30;i++){auto& q=(*v)[i];if(!q.pids.empty())q.file=fileOf(q.pids[0]);loadIcon(q.file);}CoUninitialize();
        if(!PostMessageW((HWND)p,WM_APP+211,0,(LPARAM)v)){delete v;}return 0;},page,0,nullptr);if(t)CloseHandle(t);else tProcLoading=false;}
void tuneLoadStart(){if(tStartLoading||!page)return;tStartLoading=true;
    HANDLE t=CreateThread(nullptr,0,[](LPVOID p)->DWORD{CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);auto* v=new std::vector<wintune::Startup>(wintune::startups());for(auto& s:*v)loadIcon(s.file);CoUninitialize();if(!PostMessageW((HWND)p,WM_APP+212,0,(LPARAM)v)){delete v;}return 0;},page,0,nullptr);
    if(t)CloseHandle(t);else tStartLoading=false;}
void tuneLoadSpots(){if(tSpotLoading||!page)return;tSpotLoading=true;
    HANDLE t=CreateThread(nullptr,0,[](LPVOID p)->DWORD{auto* v=new std::vector<wintune::Spot>(wintune::spots());for(auto& s:*v){for(auto& d:s.dirs){wintune::Swept r;wintune::sweep(d,24,false,r);s.bytes+=r.bytes;s.files+=r.files;if(!r.readable)s.readable=false;}}
        {SHQUERYRBINFO q={};q.cbSize=sizeof(q);if(SHQueryRecycleBinW(nullptr,&q)==S_OK){wintune::Spot b;b.id=L"bin";b.bytes=(unsigned long long)q.i64Size;b.files=(int)q.i64NumItems;v->push_back(b);}}
        if(!PostMessageW((HWND)p,WM_APP+213,0,(LPARAM)v)){delete v;}return 0;},page,0,nullptr);if(t)CloseHandle(t);else tSpotLoading=false;}
void tuneLoadLeft(){if(tLeftLoading||!page)return;tLeftLoading=true;struct J{HWND page;std::wstring folders;};auto* j=new J{page,folders()};
    HANDLE t=CreateThread(nullptr,0,[](LPVOID p)->DWORD{std::unique_ptr<J> j((J*)p);auto* v=new std::vector<leftovers::Left>(leftovers::find(j->folders));if(!PostMessageW(j->page,WM_APP+216,0,(LPARAM)v)){delete v;}return 0;},j,0,nullptr);if(t)CloseHandle(t);else{delete j;tLeftLoading=false;}}
void tuneLoadTab(){if(tuneTab==1){tuneLoadDiag();if(tProcs.empty())tuneLoadProcs();loadHw();}else if(tuneTab==2&&tProcs.empty())tuneLoadProcs();else if(tuneTab==3&&!tStartReady)tuneLoadStart();else if(tuneTab==4){if(!tSpotReady)tuneLoadSpots();if(!tLeftReady)tuneLoadLeft();}}
// ---- Layout pieces.
RECT tuneTabsRect(){RECT pr;GetClientRect(page,&pr);return {36,24,pr.right-36,64};}
RECT tunePanel(){RECT pr;GetClientRect(page,&pr);return {36,80,pr.right-36,pr.bottom-28};}
const wchar_t* tuneTabName(int i){const wchar_t* n[]={L"최적화 모드",L"점검",L"백그라운드",L"시작 프로그램",L"정리",L"변경 기록"};return i18n::text(n[i]);}
// One long rounded track with the six tabs in it; the cobalt marker slides from the old tab to the new one (200 ms), each button
// drawing its own slice of it.
RECT tuneTrack={};int tabX[6]={},tabW[6]={};double tabAt=0;int tabFrom=0;const wchar_t tabSign[]={0xE945,0xE9D9,0xE9F5,0xE768,0xE74D,0xE81C};
double tabK(){double t=std::clamp((nowMs()-tabAt)/200,0.0,1.0);return 1-(1-t)*(1-t)*(1-t);}
void tuneTabDraw(DRAWITEMSTRUCT* ds){int i=(int)ds->CtlID-420;RECT r=ds->rcItem;HDC mem=CreateCompatibleDC(ds->hDC);HBITMAP bmp=CreateCompatibleBitmap(ds->hDC,r.right,r.bottom);auto old=SelectObject(mem,bmp);HBRUSH back=CreateSolidBrush(rowFill);FillRect(mem,&r,back);DeleteObject(back);
    Motion mo=motionOf(ds->hwndItem,hoverControl==ds->hwndItem,(ds->itemState&ODS_SELECTED)!=0);double k=tabK(),x=tabX[tabFrom]+(tabX[tuneTab]-tabX[tabFrom])*k,w=tabW[tabFrom]+(tabW[tuneTab]-tabW[tabFrom])*k,lit=std::clamp((std::min(x+w,(double)tabX[i]+tabW[i])-std::max(x,(double)tabX[i]))/std::max(1,tabW[i]),0.0,1.0);
    if(mo.hover>.01&&lit<.5){COLORREF h=painting::mixColor(rowFill,well,mo.hover);::roundBox(mem,{r.left+2,r.top,r.right-2,r.bottom},h,h,17);}
    if(lit>0){RECT m={(int)std::lround(x)-tabX[i],r.top,(int)std::lround(x+w)-tabX[i],r.bottom};::roundBox(mem,m,blue,RGB(96,132,255),17);}
    wchar_t t[128]={};GetWindowTextW(ds->hwndItem,t,128);COLORREF c=painting::mixColor(painting::mixColor(muted,ink,mo.hover),RGB(255,255,255),lit);HFONT f=lit>.5?smallBold:smallFont;SIZE z={};auto of=SelectObject(mem,f);GetTextExtentPoint32W(mem,t,lstrlenW(t),&z);SelectObject(mem,of);
    int all=std::min<int>(z.cx+24,r.right-10),at=(r.right-all)/2;::glyph(mem,tabSign[i],{at-2,r.top,at+18,r.bottom},smallerFont(iconFont,3),c);::textAt(mem,t,{at+24,r.top,r.right-4,r.bottom},f,c,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
    if((ds->itemState&ODS_FOCUS)&&!(ds->itemState&ODS_NOFOCUSRECT)){RECT q=r;InflateRect(&q,-4,-3);painting::outline(mem,q,ink,14);}
    BitBlt(ds->hDC,0,0,r.right,r.bottom,mem,0,0,SRCCOPY);SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);}
// The room is shared by the length of the names: equal widths cut the long ones (Portuguese, German) while short ones stood half empty.
void tuneLayoutTabs(){RECT T=tuneTabsRect();const int n=6,gap=0,room=T.right-T.left-10;int len[n]={},sum=0;HDC dc=dpi::getDC(page);auto of=SelectObject(dc,smallBold);
    for(int i=0;i<n;i++){std::wstring t=tuneTabName(i);SIZE z={};GetTextExtentPoint32W(dc,t.c_str(),(int)t.size(),&z);len[i]=std::max(72,(int)z.cx+42);sum+=len[i];}SelectObject(dc,of);ReleaseDC(page,dc);
    int x=T.left+5;tuneTrack=T;for(int i=0;i<n;i++){int w=sum<=room?len[i]+(room-sum)/n:len[i]*room/sum;if(i==n-1)w=T.right-5-x;HWND b=GetDlgItem(page,420+i);if(!b)continue;putRaw(b,x,T.top+5,w,34);tabX[i]=x;tabW[i]=w;x+=w+gap;ShowWindow(b,SW_SHOW);SetPropW(b,L"BlueAsh.OnRow",(HANDLE)1);
    LONG_PTR sel=tuneTab==i?4:0;if(GetWindowLongPtrW(b,GWLP_USERDATA)!=sel){SetWindowLongPtrW(b,GWLP_USERDATA,sel);InvalidateRect(b,nullptr,FALSE);}}}
void tuneCreate(HWND h){for(int i=0;i<6;i++){pageButton(h,tuneTabName(i),0,0,120,420+i);ShowWindow(GetDlgItem(h,420+i),SW_HIDE);}}
void tuneHideTabs(){for(int i=0;i<6;i++)ShowWindow(GetDlgItem(page,420+i),SW_HIDE);}
// ---- Painting helpers.
std::wstring sizeText(unsigned long long b){wchar_t t[32];if(b>=1000000000ULL)swprintf(t,32,L"%.1f GB",b/1e9);else if(b>=1000000ULL)swprintf(t,32,L"%.0f MB",b/1e6);else swprintf(t,32,L"%.0f KB",b/1e3);return t;}
// A painted row button: filled (cobalt when primary), brighter while the mouse is on it; recorded for hit-testing.
void tuneButton(HDC dc,RECT r,const std::wstring& t,int act,int arg,bool primary=false,bool enabled=true){int idx=(int)tuneHits.size();tuneHits.push_back({r,act,arg,enabled});bool hov=enabled&&idx==tuneHover;
    COLORREF fill=primary?(hov?RGB(74,112,255):blue):(hov?RGB(39,62,122):well);
    ::roundBox(dc,r,enabled?fill:painting::mixColor(rowFill,well,.4),enabled?fill:painting::mixColor(rowFill,well,.4),16);::textAt(dc,t,r,smallFont,enabled?(primary?RGB(255,255,255):ink):muted,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
int tuneButtonWidth(HDC dc,const std::wstring& t){SIZE s={};auto of=SelectObject(dc,smallFont);GetTextExtentPoint32W(dc,t.c_str(),(int)t.size(),&s);SelectObject(dc,of);return std::max(84,(int)s.cx+32);}
// The evidence level of a check (docs §2): a small outlined pill.
void evidence(HDC dc,int right,int y,int level){const wchar_t* n[]={L"효과 적음",L"상황 따라 효과",L"효과 큼",L"보안 기능"};COLORREF c[]={RGB(120,132,160),RGB(120,170,255),RGB(90,200,140),RGB(230,170,80)};std::wstring t=i18n::text(n[level]);
    SIZE s={};auto of=SelectObject(dc,captionFont);GetTextExtentPoint32W(dc,t.c_str(),(int)t.size(),&s);SelectObject(dc,of);int w=s.cx+20;::roundBox(dc,{right-w,y,right,y+22},painting::mixColor(rowFill,c[level],.14),painting::mixColor(rowFill,c[level],.14),11);::textAt(dc,t,{right-w,y,right,y+22},captionFont,c[level],DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
// The pieces every tab is built from: a quiet card per line, an icon tile in front, and a ring that shows a share.
void rowCard(HDC dc,RECT r,bool hover){COLORREF c=painting::mixColor(rowFill,RGB(150,180,255),hover?.10:.045);::roundBox(dc,r,c,c,16);}
void signTile(HDC dc,RECT t,wchar_t g,COLORREF c){COLORREF b=painting::mixColor(rowFill,c,.20);::roundBox(dc,t,b,b,11);::glyph(dc,g,t,smallerFont(iconFont,1),c);}
void programIcon(HDC dc,RECT t,const std::wstring& file){{std::lock_guard<std::mutex> g(tIconLock);auto it=tIcons.find(wintune::lower(file));if(it!=tIcons.end()&&it->second){Gdiplus::Graphics q(dc);q.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);q.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);q.DrawImage(it->second.get(),Gdiplus::Rect(t.left+3,t.top+3,t.right-t.left-6,t.bottom-t.top-6));return;}}signTile(dc,t,0xECAA,RGB(130,146,184));}
void shareRing(HDC dc,RECT r,double share,COLORREF c,float width){if(!painting::token)return;Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);float in=width/2+1;Gdiplus::RectF b(r.left+in,r.top+in,r.right-r.left-2*in,r.bottom-r.top-2*in);Gdiplus::Pen back(painting::color(painting::mixColor(rowFill,RGB(150,180,255),.14)),width);g.DrawEllipse(&back,b);
    if(share>.002){Gdiplus::Pen p(painting::color(c),width);painting::roundCaps(p);g.DrawArc(&p,b,-90.f,(float)(360*std::min(share,.9999)));}}
void usageBar(HDC dc,int right,int y,int w,double share,COLORREF c){COLORREF b=painting::mixColor(rowFill,RGB(150,180,255),.14);::roundBox(dc,{right-w,y,right,y+4},b,b,4);int f=(int)std::lround(w*std::clamp(share,0.0,1.0));if(f>3)::roundBox(dc,{right-w,y,right-w+f,y+4},c,c,4);}
// One check row: mark, title, one line of detail, then two fixed columns on the right: the effect pill (centred in its
// column) and the action. Every row reserves both, so pills and buttons line up down the list. Actions are only three
// words: 바꾸기 (BlueAsh changes it here), 설정 열기 (a Windows page), 자세히 (another tab of this page).
const wchar_t* const actionWords[]={L"바꾸기",L"설정 열기",L"자세히"};const wchar_t* const effectWords[]={L"효과 적음",L"상황 따라 효과",L"효과 큼",L"보안 기능"};
int widest(HDC dc,HFONT f,const wchar_t* const* w,int n){SIZE s={};int m=0;auto of=SelectObject(dc,f);for(int i=0;i<n;i++){std::wstring t=i18n::text(w[i]);GetTextExtentPoint32W(dc,t.c_str(),(int)t.size(),&s);m=std::max<int>(m,s.cx);}SelectObject(dc,of);return m;}
void diagRow(HDC dc,int x,int y,int w,wchar_t sign,int state,const std::wstring& title,const std::wstring& text,int ev,int action=-1,int act=0,int arg=0,bool enabled=true){
    rowCard(dc,{x-8,y,x+w+8,y+44});signTile(dc,{x,y+6,x+32,y+38},sign,state>0?RGB(110,160,255):state==0?RGB(240,180,90):RGB(120,132,160));int bw=std::max(84,widest(dc,smallFont,actionWords,3)+32),ew=widest(dc,captionFont,effectWords,4)+20,right=x+w;
    if(action>=0){tuneButton(dc,{right-bw,y+6,right,y+38},i18n::text(actionWords[action]),act,arg,false,enabled);}right-=bw+12;
    {std::wstring t=i18n::text(effectWords[ev]);SIZE s={};auto of=SelectObject(dc,captionFont);GetTextExtentPoint32W(dc,t.c_str(),(int)t.size(),&s);SelectObject(dc,of);evidence(dc,right-(ew-(s.cx+20))/2,y+11,ev);}right-=ew+12;
    ::textAt(dc,title,{x+44,y+3,right,y+23},smallBold,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);::textAt(dc,text,{x+44,y+22,right,y+41},captionFont,state==0?RGB(230,170,80):muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
void tuneSkeletonRows(HDC dc,RECT R,int y,int n,int h){for(int i=0;i<n&&y+h<=R.bottom;i++,y+=h+8)painting::skeleton(dc,{R.left+20,y,R.right-20,y+h},10,R.left,R.right,RGB(20,33,72),RGB(96,128,200));}
void tuneFooter(HDC dc,RECT R,const std::wstring& t){::textAt(dc,t,{R.left+20,R.bottom-34,R.right-20,R.bottom-10},captionFont,muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
void tuneHead(HDC dc,RECT R,const wchar_t* title,const std::wstring& sub){::roundBox(dc,R,rowFill,line,16);::textAt(dc,i18n::text(title),{R.left+20,R.top+14,R.right-20,R.top+40},boldFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
    ::textAt(dc,sub,{R.left+20,R.top+40,R.right-20,R.top+62},captionFont,muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
// ---- Tab 1: 점검
void paintChecks(HDC dc,RECT R){SLOW("paintChecks");::roundBox(dc,R,rowFill,line,18);int x=R.left+22,w=R.right-R.left-44,y=R.top+100-tuneScroll[1],step=50;wchar_t b[300];
    if(!tDiagReady){tuneSkeletonRows(dc,R,R.top+22,1,60);int sv=listClip(dc,1,R,R.top+96,R.bottom-12);tuneSkeletonRows(dc,R,R.top+100,7,42);RestoreDC(dc,sv);return;}
    // How many of the checks are fine, as a ring, and what that means in one line.
    {auto& n=optNow();bool saver=false;for(auto& p:tPlans)if(p.active)saver=IsEqualGUID(p.id,GUID{0xa1841308,0x3541,0x4fab,{0xbc,0x81,0xf7,0x15,0x56,0xf2,0x0b,0x4a}})!=0;int bad=0,all=(int)tMon.size()+5;for(auto& m:tMon)bad+=m.maxHz>m.cur.hz;bad+=(saver||tBattery)+(tFreePct<10)+(hwReady&&hw.reboot)+(!tProcs.empty()&&tProcs[0].cpu>=5)+!(n.gameMode&&n.dvr);
        RECT o={x-4,R.top+18,x+60,R.top+82};COLORREF c=bad?RGB(240,180,90):RGB(96,210,150);shareRing(dc,o,(all-bad)/(double)all,c,5.f);swprintf(b,300,L"%d/%d",all-bad,all);::textAt(dc,b,o,boldFont,ink,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        if(bad){swprintf(b,300,i18n::text(L"%d개를 손보면 더 좋아집니다"),bad);}::textAt(dc,bad?std::wstring(b):std::wstring(i18n::text(L"게임하기 좋은 상태입니다")),{x+78,R.top+24,x+w,R.top+52},sectionFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        ::textAt(dc,i18n::text(L"오른쪽 표시는 이 항목이 게임 성능에 주는 효과의 크기입니다. 버튼으로 바로 바꾸거나 설정을 열 수 있습니다."),{x+78,R.top+52,x+w,R.top+76},captionFont,muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
    int saved=listClip(dc,1,R,R.top+96,R.bottom-12);
    for(size_t i=0;i<tMon.size();i++){auto& m=tMon[i];bool low=m.maxHz>m.cur.hz;swprintf(b,300,low?i18n::text(L"지금 %d Hz · 이 해상도의 최대 %d Hz"):i18n::text(L"%d Hz · 최대 주사율로 동작 중"),m.cur.hz,m.maxHz);
        diagRow(dc,x,y,w,0xE7F4,low?0:1,std::wstring(i18n::text(L"모니터 주사율"))+L" · "+m.name,b,2,low?0:1,low?1:8,(int)i);y+=step;}
    {std::wstring cur;bool saver=false;for(auto& p:tPlans){if(p.active){cur=p.name;saver=IsEqualGUID(p.id,GUID{0xa1841308,0x3541,0x4fab,{0xbc,0x81,0xf7,0x15,0x56,0xf2,0x0b,0x4a}})!=0;}}
        bool managed=optApplied();std::wstring t=cur.empty()?std::wstring(L"-"):cur;if(managed)t+=std::wstring(L" · ")+i18n::text(L"최적화 모드가 관리 중");else if(tBattery)t+=std::wstring(L" · ")+i18n::text(L"배터리 사용 중 (전원을 연결하면 성능이 오릅니다)");
        diagRow(dc,x,y,w,0xE945,saver||tBattery?0:1,i18n::text(L"전원 계획"),t,1,0,2,0,!managed&&tPlans.size()>1);y+=step;}
    diagRow(dc,x,y,w,0xE950,tGpu==1?1:-1,i18n::text(L"하드웨어 가속 GPU 예약"),tGpu<0?i18n::text(L"이 PC·드라이버에서 지원하지 않음"):tGpu?i18n::text(L"켜짐"):i18n::text(L"꺼짐 · DLSS 프레임 생성을 쓰려면 켜야 합니다"),0,1,3,0,tGpu>=0);y+=step;
    diagRow(dc,x,y,w,0xEA18,tHvci==0?1:-1,i18n::text(L"메모리 무결성"),tHvci==1?i18n::text(L"켜짐 · 보안 기능이라 BlueAsh는 바꾸지 않습니다"):tHvci==0?i18n::text(L"꺼짐"):i18n::text(L"확인할 수 없음"),3,1,4);y+=step;
    swprintf(b,300,i18n::text(L"남은 공간 %.0f%% (%.0f GB)"),tFreePct,tFreeGB);diagRow(dc,x,y,w,0xEDA2,tFreePct<10?0:1,i18n::text(L"시스템 드라이브 공간"),b,0,2,5);y+=step;
    diagRow(dc,x,y,w,0xE777,!hwReady?-1:hw.reboot?0:1,i18n::text(L"재부팅 대기"),!hwReady?std::wstring(L"…"):hw.reboot?i18n::text(L"재부팅을 기다리는 업데이트·설치가 있음"):i18n::text(L"없음"),1,1,9);y+=step;
    {bool busy=!tProcs.empty()&&tProcs[0].cpu>=5;std::wstring t=tProcLoading?std::wstring(L"…"):i18n::text(L"CPU를 많이 쓰는 프로그램이 없습니다");if(busy&&!tProcLoading){swprintf(b,300,L"%ls · CPU %.0f%%",tProcs[0].name.c_str(),tProcs[0].cpu);t=b;}
        diagRow(dc,x,y,w,0xECAA,tProcLoading?-1:busy?0:1,i18n::text(L"백그라운드 프로그램"),t,1,2,6);y+=step;}
    {auto& n=optNow();int good=(n.gameMode?1:0)+(n.dvr?1:0);swprintf(b,300,i18n::text(L"게임 모드·백그라운드 녹화 중 %d개가 게임에 맞게 설정됨"),good);
        diagRow(dc,x,y,w,0xE7FC,good==2?1:0,i18n::text(L"게임 관련 Windows 설정"),b,1,2,7);y+=step;}
    tuneContent[1]=y+tuneScroll[1]-(R.top+100);RestoreDC(dc,saved);}
// ---- Tab 2: 백그라운드
const wchar_t* kindName(const std::wstring& k){if(k==L"browser")return L"브라우저";if(k==L"launcher")return L"게임 런처";if(k==L"overlay")return L"오버레이·녹화";if(k==L"device")return L"장치·RGB";if(k==L"sync")return L"클라우드 동기화";if(k==L"update")return L"업데이트";return L"";}
void paintProcs(HDC dc,RECT R){tuneHead(dc,R,L"백그라운드",i18n::text(L"2초 동안 잰 사용량입니다. BlueAsh는 프로그램을 강제로 끄지 않고, 창이 있는 프로그램에만 닫기를 요청합니다."));
    {std::wstring t=i18n::text(L"다시 분석");int bw=tuneButtonWidth(dc,t);tuneButton(dc,{R.right-20-bw,R.top+12,R.right-20,R.top+44},t,20,0,false,!tProcLoading);}
    int x=R.left+20,w=R.right-R.left-40;int cCpu=x+w-376,cRam=x+w-282,cDisk=x+w-184;int top=R.top+72;
    for(auto [cx,t]:std::initializer_list<std::pair<int,const wchar_t*>>{{x,L"프로그램"},{cCpu,L"CPU"},{cRam,L"메모리"},{cDisk,L"디스크"}})::textAt(dc,i18n::text(t),{cx,top,cx+(cx==x?200:84),top+20},captionFont,muted,(cx==x?DT_LEFT:DT_RIGHT)|DT_VCENTER|DT_SINGLELINE);
    int saved=listClip(dc,2,R,top+26,R.bottom-48);int y=top+28-tuneScroll[2];
    if(tProcLoading&&tProcs.empty()){tuneSkeletonRows(dc,R,top+28,8,34);}
    else{wchar_t b[64];for(size_t i=0;i<tProcs.size()&&i<30;i++){auto& p=tProcs[i];if(y+42>R.bottom-46)break;rowCard(dc,{x-8,y,x+w+8,y+42});programIcon(dc,{x-2,y+5,x+30,y+37},p.file);
        std::wstring n=p.name;if(p.count>1){n+=L"  ×"+std::to_wstring(p.count);}::textAt(dc,n,{x+40,y,cCpu-120,y+42},smallFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        if(*kindName(p.kind)){std::wstring k=i18n::text(kindName(p.kind));::textAt(dc,k,{cCpu-116,y,cCpu-2,y+42},captionFont,RGB(120,170,255),DT_RIGHT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
        swprintf(b,64,L"%.1f%%",p.cpu);usageBar(dc,cCpu+84,y+30,56,p.cpu/25,p.cpu>=10?RGB(240,180,90):blue);::textAt(dc,b,{cCpu,y+5,cCpu+84,y+27},smallFont,p.cpu>=10?RGB(230,170,80):ink,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
        swprintf(b,64,L"%.0f MB",p.ramMB);usageBar(dc,cRam+84,y+30,56,p.ramMB/4000,p.ramMB>=2000?RGB(240,180,90):blue);::textAt(dc,b,{cRam,y+5,cRam+84,y+27},smallFont,p.ramMB>=2000?RGB(230,170,80):ink,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
        swprintf(b,64,L"%.1f MB/s",p.diskMBs);usageBar(dc,cDisk+84,y+30,56,p.diskMBs/40,p.diskMBs>=20?RGB(240,180,90):blue);::textAt(dc,b,{cDisk,y+5,cDisk+84,y+27},smallFont,p.diskMBs>=20?RGB(230,170,80):ink,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
        if(p.window){tuneButton(dc,{x+w-78,y+6,x+w,y+36},i18n::text(L"닫기"),21,(int)i);}y+=48;}}
    tuneContent[2]=(int)std::min<size_t>(tProcs.size(),30)*48;RestoreDC(dc,saved);tuneFooter(dc,R,i18n::text(L"게임 중에 CPU·디스크를 많이 쓰는 프로그램은 끊김의 원인이 될 수 있습니다."));}
// ---- Tab 3: 시작 프로그램
const wchar_t* whereName(const std::wstring& w){return w==L"user"?L"이 계정":w==L"all"?L"모든 계정":w==L"user-folder"?L"시작 폴더":L"모든 계정 시작 폴더";}
void paintStartups(HDC dc,RECT R){int on=0;bool needAdmin=false;bool el=wintune::elevated();for(auto& s:tStart){if(s.on)on++;if(s.admin&&!el)needAdmin=true;}wchar_t b[200];swprintf(b,200,i18n::text(L"Windows를 켤 때 함께 시작하는 프로그램 · 켜짐 %d개 · 꺼짐 %d개"),on,(int)tStart.size()-on);
    tuneHead(dc,R,L"시작 프로그램",tStartReady?std::wstring(b):std::wstring(L"…"));
    if(needAdmin){std::wstring t=i18n::text(L"관리자 권한으로 다시 실행");int bw=tuneButtonWidth(dc,t);tuneButton(dc,{R.right-20-bw,R.top+12,R.right-20,R.top+44},t,30,0);}
    int x=R.left+20,w=R.right-R.left-40,top=R.top+72;int saved=listClip(dc,3,R,top,R.bottom-48);int y=top-tuneScroll[3];
    if(!tStartReady){tuneSkeletonRows(dc,R,top,7,40);}
    else if(tStart.empty()){::textAt(dc,i18n::text(L"시작 프로그램이 없습니다."),{x,top+20,x+w,top+60},smallFont,muted,DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
    else for(size_t i=0;i<tStart.size();i++){auto& s=tStart[i];if(y+44>R.bottom-46)break;bool locked=s.protectedItem||(s.admin&&!el);
        rowCard(dc,{x-8,y,x+w+8,y+44});programIcon(dc,{x-2,y+6,x+30,y+38},s.file);
        ::textAt(dc,s.name,{x+42,y+2,x+w-180,y+24},smallBold,s.on?ink:muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        std::wstring d=std::wstring(i18n::text(whereName(s.where)));if(!s.publisher.empty())d=s.publisher+L" · "+d;::textAt(dc,d,{x+42,y+22,x+w-180,y+44},captionFont,muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        if(s.protectedItem){::textAt(dc,i18n::text(L"보안·안티치트 · 끄지 않음"),{x+w-240,y,x+w,y+46},captionFont,RGB(230,170,80),DT_RIGHT|DT_VCENTER|DT_SINGLELINE);}
        else{RECT track={x+w-52,y+10,x+w-2,y+34};int idx=(int)tuneHits.size();tuneHits.push_back({{x+w-60,y+4,x+w,y+42},31,(int)i,!locked});drawSwitch(dc,track,s.on?1.0:0.0,idx==tuneHover&&!locked);
            if(s.admin&&!el)::textAt(dc,i18n::text(L"관리자 필요"),{x+w-200,y,x+w-64,y+46},captionFont,muted,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);}
        y+=50;}
    tuneContent[3]=(int)tStart.size()*50;RestoreDC(dc,saved);tuneFooter(dc,R,i18n::text(L"작업 관리자의 '시작 앱'과 같은 방식입니다. 끈 프로그램은 다음 Windows 시작부터 자동으로 켜지지 않으며, 언제든 다시 켤 수 있습니다."));}
// ---- Tab 4: 정리
const wchar_t* spotName(const std::wstring& id){return id==L"temp"?L"사용자 임시 파일":id==L"wintemp"?L"Windows 임시 파일":id==L"reports"?L"오류 보고서":id==L"reports-all"?L"오류 보고서 (모든 계정)":id==L"driver"?L"그래픽 드라이버 설치 파일":id==L"bin"?L"휴지통":L"프로그램 충돌 덤프";}
const wchar_t* spotNote(const std::wstring& id){return id==L"temp"||id==L"wintemp"?L"프로그램이 쓰고 남긴 임시 파일 중 하루 넘게 지난 것":id==L"dumps"?L"프로그램이 비정상 종료될 때 남긴 메모리 덤프":id==L"driver"?L"드라이버를 설치할 때 풀어 두고 남은 파일":id==L"bin"?L"휴지통에 있는 파일을 완전히 지움":L"Windows가 모아 둔 프로그램 오류 보고서";}
RECT cleanLeft(){RECT R=tunePanel();return {R.left,R.top,R.left+334,R.bottom};}RECT cleanRight(){RECT R=tunePanel();return {R.left+346,R.top,R.right,R.bottom};}
std::wstring leftKey(const leftovers::Left& x){return x.kind+x.paths[0];}
const unsigned long long leftMin=100000; // less than this is not worth a line
std::wstring leftNote(const leftovers::Left& x){if(x.size.program)return i18n::text(L"프로그램이 남아 있음 · 직접 넣은 게임이면 지우지 마세요");bool only=leftovers::gain(x,true)<leftMin;std::wstring k=only?L"":i18n::text(x.kind==L"cache"?L"지운 게임의 Steam 캐시·창작마당":x.kind==L"logs"?L"게임 로그·셰이더 캐시":L"게임 폴더");
    if(x.size.saveBytes>=1000){wchar_t b[120];swprintf(b,120,i18n::text(L"세이브·설정 %ls"),sizeText(x.size.saveBytes).c_str());k+=(only?L"":L" · ")+std::wstring(b);}return k;}
// The lines on screen. With saves kept: only what has something to remove, and the small logs of all games as one line; otherwise each game by itself, because its saves go too.
struct LeftRow {std::wstring name,note;unsigned long long bytes=0;bool program=false;std::vector<std::wstring> keys;};
std::vector<LeftRow> leftRows(bool keep,int* hidden=nullptr){std::vector<LeftRow> v;LeftRow logs;int h=0;for(auto& e:tLeft){auto g=leftovers::gain(e,keep);if(g<leftMin){h++;continue;}
        if(keep&&e.kind==L"logs"){logs.bytes+=g;logs.keys.push_back(leftKey(e));continue;}v.push_back({e.kind==L"cache"?L"Steam "+e.name:e.name,leftNote(e),g,e.size.program,{leftKey(e)}});}
    if(!logs.keys.empty()){wchar_t b[120];swprintf(b,120,i18n::text(L"지운 게임 %d개"),(int)logs.keys.size());logs.name=i18n::text(L"게임 로그·셰이더 캐시");logs.note=b;v.push_back(logs);}
    std::sort(v.begin(),v.end(),[](const LeftRow& a,const LeftRow& b){return a.bytes>b.bytes;});if(hidden)*hidden=h;return v;}
bool rowPicked(const LeftRow& r){for(auto& k:r.keys)if(!tLeftPick.count(k))return false;return true;}
// What is chosen without asking: caches and logs, never a folder and never anything that takes saves along.
void defaultPicks(){bool keep=keepSaves();for(auto& e:tLeft){auto k=leftKey(e);if(!keep&&e.size.saveBytes>=1000)tLeftPick.erase(k);else if(e.kind!=L"folder")tLeftPick.insert(k);}}
void paintClean(HDC dc,RECT){SLOW("paintClean");RECT A=cleanLeft(),B=cleanRight();bool el=wintune::elevated();UINT one=DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS;wchar_t b[200];
    // Left: temporary files, deleted for good.
    ::roundBox(dc,A,rowFill,line,18);int x=A.left+20,w=A.right-A.left-40,y=A.top+72;unsigned long long total=0;
    ::textAt(dc,i18n::text(L"빠른 정리"),{x,A.top+14,x+w,A.top+40},boldFont,ink,one);::textAt(dc,i18n::text(L"하루 넘게 지난 파일만 지웁니다"),{x,A.top+40,x+w,A.top+60},captionFont,muted,one);
    if(!tSpotReady){RECT s=A;tuneSkeletonRows(dc,s,y,7,40);}
    else for(size_t i=0;i<tSpots.size();i++){auto& s=tSpots[i];bool locked=s.admin&&!el,pick=tPick.count(s.id)&&!locked;if(pick)total+=s.bytes;int idx=(int)tuneHits.size();RECT q={x-8,y,x+w+8,y+46};tuneHits.push_back({q,40,(int)i,!locked&&!tCleaning});rowCard(dc,q,idx==tuneHover&&!locked);
        drawSwitch(dc,{x,y+11,x+50,y+35},pick?1.0:0.0,idx==tuneHover&&!locked);std::wstring z=(locked&&!s.readable)?L"-":sizeText(s.bytes);SIZE zs={};auto of=SelectObject(dc,smallBold);GetTextExtentPoint32W(dc,z.c_str(),(int)z.size(),&zs);SelectObject(dc,of);
        ::textAt(dc,i18n::text(spotName(s.id)),{x+62,y+3,x+w-zs.cx-8,y+24},smallBold,locked?muted:ink,one);::textAt(dc,locked?i18n::text(L"관리자 권한으로 실행했을 때만 정리합니다"):i18n::text(spotNote(s.id)),{x+62,y+23,x+w+2,y+42},captionFont,muted,one);
        ::textAt(dc,z,{x+w-zs.cx-4,y+3,x+w,y+24},smallBold,s.bytes>=1000000000ULL?RGB(130,175,255):ink,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);y+=51;}
    ::textAt(dc,sizeText(total),{x,A.bottom-58,x+130,A.bottom-18},sectionFont,ink,one);tuneButton(dc,{x+w-150,A.bottom-58,x+w,A.bottom-18},tCleaning?i18n::text(L"정리하는 중…"):i18n::text(L"정리하기"),41,0,true,tSpotReady&&!tCleaning&&total>0);
    // Right: what deleted games left behind, to the recycle bin.
    ::roundBox(dc,B,rowFill,line,18);x=B.left+20;w=B.right-B.left-40;bool keep=keepSaves();total=0;int n=0;
    ::textAt(dc,i18n::text(L"삭제한 게임의 찌꺼기"),{x,B.top+14,x+w,B.top+40},boldFont,ink,one);::textAt(dc,i18n::text(L"게임을 지운 뒤에도 남아 있는 파일입니다. 휴지통으로 옮깁니다."),{x,B.top+40,x+w,B.top+60},captionFont,muted,one);
    {int idx=(int)tuneHits.size();RECT q={x-8,B.top+72,x+w+8,B.top+110};tuneHits.push_back({q,42,0,!tRecycling});rowCard(dc,q,idx==tuneHover);drawSwitch(dc,{x,B.top+79,x+50,B.top+103},keep?1.0:0.0,idx==tuneHover);::textAt(dc,i18n::text(L"세이브·설정은 남기기"),{x+62,B.top+72,x+w,B.top+110},smallBold,ink,one);}
    int top=B.top+120,saved=listClip(dc,4,B,top,B.bottom-70);y=top-tuneScroll[4];
    if(!tLeftReady)tuneSkeletonRows(dc,B,top,5,44);
    int hidden=0;auto rows=tLeftReady?leftRows(keep,&hidden):std::vector<LeftRow>();
    if(tLeftReady&&rows.empty())::textAt(dc,i18n::text(L"삭제한 게임의 찌꺼기가 없습니다"),{x,top+40,x+w,top+90},smallFont,muted,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    for(size_t i=0;i<rows.size();i++,y+=52){auto& e=rows[i];bool pick=rowPicked(e);if(pick){total+=e.bytes;n++;}if(y+46<top||y>B.bottom-70)continue;RECT q={x-8,y,x+w+8,y+46};int idx=-1;if(y+46<=B.bottom-66&&y>=top-6){idx=(int)tuneHits.size();tuneHits.push_back({q,43,(int)i,!tRecycling});}rowCard(dc,q,idx>=0&&idx==tuneHover);
        RECT o={x+2,y+12,x+24,y+34};::roundBox(dc,o,pick?blue:painting::mixColor(rowFill,well,.6),pick?blue:RGB(78,98,148),8);if(pick)painting::check(dc,{o.left+4,o.top+5,o.right-4,o.bottom-5},RGB(255,255,255));
        std::wstring z=sizeText(e.bytes);SIZE zs={};auto of=SelectObject(dc,smallBold);GetTextExtentPoint32W(dc,z.c_str(),(int)z.size(),&zs);SelectObject(dc,of);
        ::textAt(dc,e.name,{x+36,y+3,x+w-zs.cx-10,y+24},smallBold,ink,one);::textAt(dc,e.note,{x+36,y+23,x+w,y+42},captionFont,e.program?RGB(240,180,90):muted,one);::textAt(dc,z,{x+w-zs.cx-4,y+3,x+w,y+24},smallBold,e.bytes>=1000000000ULL?RGB(130,175,255):ink,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);}
    if(hidden){swprintf(b,200,i18n::text(L"세이브·설정만 남은 게임 %d개는 뺐습니다"),hidden);int yy=rows.empty()?top+86:y;::textAt(dc,b,{x,yy,x+w,yy+28},captionFont,muted,rows.empty()?DT_CENTER|DT_VCENTER|DT_SINGLELINE:one);}
    tuneContent[4]=(int)rows.size()*52-6+(hidden?34:0);RestoreDC(dc,saved);
    {int over=tuneContent[4]-tuneView[4];if(tLeftReady&&over>0){int h=tuneView[4],bar=std::max(36,h*h/tuneContent[4]),yy=top+(h-bar)*std::min(tuneScroll[4],over)/over;::roundBox(dc,{B.right-9,yy,B.right-5,yy+bar},RGB(52,80,147),RGB(52,80,147),4);}}
    ::textAt(dc,sizeText(total),{x,B.bottom-58,x+150,B.bottom-18},sectionFont,ink,one);std::wstring t=tRecycling?i18n::text(L"정리하는 중…"):i18n::text(L"휴지통으로 옮기기");int bw=std::max(150,tuneButtonWidth(dc,t));tuneButton(dc,{x+w-bw,B.bottom-58,x+w,B.bottom-18},t,44,0,true,tLeftReady&&!tRecycling&&n>0);swprintf(b,200,L"%d",n);}
// ---- Tab 5: 변경 기록
const wchar_t* stateName(const std::wstring& s){return s==L"applied"?L"적용됨":s==L"restored"?L"되돌림":s==L"pending"?L"진행 중":L"완료";}
bool undoable(const wintune::Entry& e){return e.state==L"applied"&&(e.kind==L"power"||e.kind==L"display"||e.kind==L"startup");}
void paintHistory(HDC dc,RECT R){SLOW("paintHistory");auto all=tuneHistory().load();tuneHead(dc,R,L"변경 기록",i18n::text(L"BlueAsh가 바꾼 Windows 설정과 그 이전 값입니다. 되돌릴 수 있는 것은 버튼이 있습니다."));
    int x=R.left+20,w=R.right-R.left-40,top=R.top+76;int saved=listClip(dc,5,R,top-4,R.bottom-12);int y=top-tuneScroll[5];
    if(all.empty()){::textAt(dc,i18n::text(L"아직 바뀐 설정이 없습니다."),{x,top+20,x+w,top+60},smallFont,muted,DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
    for(int i=(int)all.size()-1;i>=0;i--){auto& e=all[i];if(y+44>R.bottom-12)break;bool can=undoable(e);int right=x+w;rowCard(dc,{x-8,y,x+w+8,y+44});
        if(can){std::wstring t=i18n::text(L"되돌리기");int bw=tuneButtonWidth(dc,t);tuneButton(dc,{right-bw,y+6,right,y+38},t,50,i);right-=bw+12;}
        signTile(dc,{x,y+6,x+32,y+38},e.kind==L"power"?0xE945:e.kind==L"display"?0xE7F4:e.kind==L"startup"?0xE768:e.kind==L"clean"?0xE74D:0xE945,e.state==L"restored"?RGB(120,132,160):RGB(110,160,255));
        if(!can){std::wstring st=e.kind==L"clean"?std::wstring(i18n::text(L"되돌릴 수 없음")):std::wstring(i18n::text(stateName(e.state)));::textAt(dc,st,{right-200,y,right,y+46},captionFont,e.state==L"restored"?muted:RGB(90,200,140),DT_RIGHT|DT_VCENTER|DT_SINGLELINE);right-=210;}
        ::textAt(dc,e.label,{x+44,y+3,right,y+24},smallBold,e.state==L"restored"?muted:ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        std::wstring sub=e.when;if(can)sub+=std::wstring(L" · ")+i18n::text(stateName(e.state));::textAt(dc,sub,{x+44,y+22,right,y+41},captionFont,muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE);y+=50;}
    tuneContent[5]=(int)all.size()*50;RestoreDC(dc,saved);}
// The status line under the panel (results of the last action).
void tunePaint(HDC dc){tuneHits.clear();RECT R=tunePanel();
    if(tuneTab==1)paintChecks(dc,R);else if(tuneTab==2)paintProcs(dc,R);else if(tuneTab==3)paintStartups(dc,R);else if(tuneTab==4)paintClean(dc,R);else if(tuneTab==5)paintHistory(dc,R);
    if(!tuneMsg.empty()){RECT pr;GetClientRect(page,&pr);::textAt(dc,tuneMsg,{R.left+4,R.bottom+2,R.right,pr.bottom-4},captionFont,tuneBad?RGB(235,110,110):RGB(90,200,140),DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}}
// The page is going away: threads still running post to a dead window, so nothing must stay marked as loading.
void tuneDestroy(){tDiagLoading=tProcLoading=tStartLoading=tSpotLoading=tCleaning=tLeftLoading=tRecycling=false;tDiagReady=tStartReady=tSpotReady=tLeftReady=false;tProcs.clear();tuneHits.clear();tuneHover=-1;}
bool tuneLoading(){return (tuneTab==1&&!tDiagReady)||(tuneTab<=2&&tProcLoading)||(tuneTab==3&&!tStartReady)||(tuneTab==4&&(!tSpotReady||!tLeftReady));}
void tuneShimmer(){if(tuneLoading())SetTimer(page,14,40,nullptr);}
// ---- Actions.
bool ask(const std::wstring& q){return MessageBoxW(GetAncestor(page,GA_ROOT),q.c_str(),L"BlueAsh",MB_OKCANCEL|MB_ICONQUESTION)==IDOK;}
void tuneSetTab(int t){SLOW("tuneSetTab",t);if(t==tuneTab)return;tabFrom=tuneTab;tabAt=nowMs();SetTimer(page,15,10,nullptr);tuneTab=t;tuneHover=-1;tuneMsg.clear();tuneLoadTab();tuneShimmer();layout();} // layout draws everything at once: loading starts first, so the page is not drawn twice
void changePlan(){POINT c;GetCursorPos(&c);HMENU m=CreatePopupMenu();for(size_t i=0;i<tPlans.size();i++)AppendMenuW(m,MF_STRING|(tPlans[i].active?MF_CHECKED:0),1+i,tPlans[i].name.c_str());
    int pick=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,c.x,c.y,0,page,nullptr);DestroyMenu(m);if(pick<1||pick>(int)tPlans.size())return;auto& want=tPlans[pick-1];if(want.active)return;
    GUID now={};if(!wintune::activePlan(now))return;std::wstring was;for(auto& p:tPlans)if(p.active)was=p.name;
    wchar_t q[400];swprintf(q,400,i18n::text(L"전원 계획을 '%ls'(으)로 바꿀까요? 변경 기록에서 언제든 되돌릴 수 있습니다."),want.name.c_str());if(!ask(q))return;
    auto h=tuneHistory();std::wstring id=h.add({L"",L"",L"power",wintune::guidText(want.id),wintune::guidText(now),wintune::guidText(want.id),std::wstring(i18n::text(L"전원 계획"))+L": "+was+L" → "+want.name,L"pending"});
    if(wintune::setPlan(want.id)){h.mark(id,L"applied");tuneSay(i18n::text(L"전원 계획을 바꿨습니다."));}else{h.drop(id);tuneSay(i18n::text(L"전원 계획을 바꾸지 못했습니다."),true);}tuneLoadDiag();loadHw();}
struct HzJob {HWND page;std::wstring device,id;int hz;};
void changeHz(int i){if(i<0||i>=(int)tMon.size())return;auto m=tMon[i];wchar_t q[400];swprintf(q,400,i18n::text(L"%ls 모니터를 %d Hz에서 %d Hz로 바꿀까요? 화면이 잠깐 깜빡일 수 있습니다."),m.name.c_str(),m.cur.hz,m.maxHz);if(!ask(q))return;
    auto h=tuneHistory();wchar_t l[200];swprintf(l,200,L"%ls: %ls %d → %d Hz",i18n::text(L"주사율"),m.name.c_str(),m.cur.hz,m.maxHz);std::wstring id=h.add({L"",L"",L"display",m.device,std::to_wstring(m.cur.hz),std::to_wstring(m.maxHz),l,L"pending"});
    auto* j=new HzJob{page,m.device,id,m.maxHz};HANDLE t=CreateThread(nullptr,0,[](LPVOID p)->DWORD{HzJob* j=(HzJob*)p;bool ok=wintune::setHz(j->device,j->hz);if(!PostMessageW(j->page,WM_APP+215,ok,(LPARAM)j)){delete j;}return 0;},j,0,nullptr);
    if(t)CloseHandle(t);else{delete j;h.drop(id);}}
void toggleStartup(int i){if(i<0||i>=(int)tStart.size())return;auto& s=tStart[i];if(s.protectedItem)return;bool turnOn=!s.on;std::wstring name=wintune::approvedName(s);
    if(!turnOn){wchar_t q[400];swprintf(q,400,i18n::text(L"'%ls'이(가) Windows를 켤 때 자동으로 시작하지 않게 할까요? 언제든 다시 켤 수 있습니다."),s.name.c_str());if(!ask(q))return;}
    std::vector<BYTE> old;bool had=wintune::readBinary(s.root,s.approvedKey,name,old);FILETIME now;GetSystemTimeAsFileTime(&now);auto nb=wintune::approvedBytes(turnOn,now);
    auto h=tuneHistory();std::wstring key=std::wstring(s.root==HKEY_LOCAL_MACHINE?L"HKLM|":L"HKCU|")+s.approvedKey+L"|"+name;
    std::wstring id=h.add({L"",L"",L"startup",key,had?wintune::hex(old):L"-",wintune::hex(nb),std::wstring(turnOn?i18n::text(L"시작 프로그램 켬"):i18n::text(L"시작 프로그램 끔"))+L": "+s.name,L"pending"});
    if(wintune::writeBinary(s.root,s.approvedKey,name,nb)){h.mark(id,L"applied");s.on=turnOn;tuneSay(turnOn?i18n::text(L"다음 Windows 시작부터 자동으로 켜집니다."):i18n::text(L"다음 Windows 시작부터 자동으로 켜지지 않습니다."));}
    else{h.drop(id);tuneSay(s.admin?i18n::text(L"모든 계정 항목은 관리자 권한이 필요합니다."):i18n::text(L"바꾸지 못했습니다."),true);}InvalidateRect(page,nullptr,FALSE);}
struct CleanJob {HWND page;std::vector<std::wstring> dirs;bool bin=false;};
void startClean(){bool bin=false;std::vector<std::wstring> dirs;unsigned long long total=0;int files=0;bool el=wintune::elevated();for(auto& s:tSpots){if(!tPick.count(s.id)||(s.admin&&!el))continue;total+=s.bytes;files+=s.files;for(auto& d:s.dirs)dirs.push_back(d);bin=bin||s.id==L"bin";}
    if((dirs.empty()&&!bin)||!total){return;}wchar_t q[400];swprintf(q,400,i18n::text(L"파일 %d개 (%ls)를 지울까요? 지운 파일은 되돌릴 수 없습니다."),files,sizeText(total).c_str());if(!ask(q)){return;}
    tCleaning=true;InvalidateRect(page,nullptr,FALSE);auto* j=new CleanJob{page,dirs,bin};
    HANDLE t=CreateThread(nullptr,0,[](LPVOID p)->DWORD{std::unique_ptr<CleanJob> j((CleanJob*)p);auto* r=new wintune::Swept;for(auto& d:j->dirs){wintune::Swept x;wintune::sweep(d,24,true,x);r->bytes+=x.bytes;r->files+=x.files;r->skipped+=x.skipped;}
        if(j->bin){SHQUERYRBINFO q={};q.cbSize=sizeof(q);CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(SHQueryRecycleBinW(nullptr,&q)==S_OK&&q.i64NumItems&&SHEmptyRecycleBinW(nullptr,nullptr,SHERB_NOCONFIRMATION|SHERB_NOPROGRESSUI|SHERB_NOSOUND)==S_OK){r->bytes+=q.i64Size;r->files+=(int)q.i64NumItems;}CoUninitialize();}
        if(!PostMessageW(j->page,WM_APP+214,0,(LPARAM)r)){delete r;}return 0;},j,0,nullptr);if(t)CloseHandle(t);else{delete j;tCleaning=false;}}
struct RecycleJob {HWND page;std::wstring folders;std::set<std::wstring> pick;bool keep;unsigned long long bytes=0;int left=0;};
void startRecycle(){bool keep=keepSaves(),saves=false;unsigned long long total=0;int n=0;auto* j=new RecycleJob{page,folders(),{},keep};for(auto& e:tLeft){auto g=leftovers::gain(e,keep);if(g<leftMin||!tLeftPick.count(leftKey(e)))continue;total+=g;n++;saves=saves||(!keep&&e.size.saveBytes>=1000);j->pick.insert(leftKey(e));}
    if(!n){delete j;return;}wchar_t q[600];swprintf(q,600,i18n::text(L"%d개 항목 (%ls)을 휴지통으로 옮길까요? 휴지통에 들어가지 않을 만큼 큰 파일은 바로 지워집니다."),n,sizeText(total).c_str());std::wstring t=q;if(saves)t+=std::wstring(L"\n\n")+i18n::text(L"세이브·설정도 함께 지워집니다.");if(!ask(t)){delete j;return;}
    tRecycling=true;InvalidateRect(page,nullptr,FALSE); // looked for again first: a game installed again meanwhile is no longer a leftover
    HANDLE h=CreateThread(nullptr,0,[](LPVOID p)->DWORD{auto* j=(RecycleJob*)p;CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);for(auto& e:leftovers::find(j->folders)){if(!j->pick.count(leftKey(e)))continue;auto v=leftovers::targets(e,j->keep);int gone=leftovers::recycle(v);if(gone==(int)v.size())j->bytes+=leftovers::gain(e,j->keep);else j->left++;}CoUninitialize();
        if(!PostMessageW(j->page,WM_APP+217,0,(LPARAM)j)){delete j;}return 0;},j,0,nullptr);if(h)CloseHandle(h);else{delete j;tRecycling=false;}}
void undo(int i){auto h=tuneHistory();auto all=h.load();if(i<0||i>=(int)all.size())return;auto e=all[i];if(!undoable(e))return;
    wchar_t q[400];swprintf(q,400,i18n::text(L"'%ls'을(를) 이전 값으로 되돌릴까요?"),e.label.c_str());if(!ask(q))return;bool ok=false;
    if(e.kind==L"power"){GUID g={};ok=wintune::guidOf(e.before,g)&&wintune::setPlan(g);}
    else if(e.kind==L"display"){ok=wintune::setHz(e.key,_wtoi(e.before.c_str()));}
    else if(e.kind==L"startup"){size_t a=e.key.find(L'|'),b=e.key.rfind(L'|');if(a!=std::wstring::npos&&b>a){HKEY root=e.key.substr(0,a)==L"HKLM"?HKEY_LOCAL_MACHINE:HKEY_CURRENT_USER;std::wstring k=e.key.substr(a+1,b-a-1),n=e.key.substr(b+1);
        if(e.before==L"-")ok=wintune::removeValue(root,k,n);else{std::vector<BYTE> v;ok=wintune::unhex(e.before,v)&&wintune::writeBinary(root,k,n,v);}}}
    if(ok){h.mark(e.id,L"restored");tuneSay(i18n::text(L"이전 값으로 되돌렸습니다."));tStartReady=false;tDiagReady=false;}else tuneSay(i18n::text(L"되돌리지 못했습니다. 관리자 권한이 필요할 수 있습니다."),true);InvalidateRect(page,nullptr,FALSE);}
void tuneAct(int act,int arg){switch(act){
    case 1:changeHz(arg);break;case 2:changePlan();break;
    case 3:ShellExecuteW(nullptr,L"open",L"ms-settings:display-advancedgraphics",nullptr,nullptr,SW_SHOWNORMAL);break;
    case 4:ShellExecuteW(nullptr,L"open",L"windowsdefender://coreisolation",nullptr,nullptr,SW_SHOWNORMAL);break;
    case 8:ShellExecuteW(nullptr,L"open",L"ms-settings:display-advanced",nullptr,nullptr,SW_SHOWNORMAL);break;
    case 9:ShellExecuteW(nullptr,L"open",L"ms-settings:windowsupdate",nullptr,nullptr,SW_SHOWNORMAL);break;
    case 5:tuneSetTab(4);break;case 6:tuneSetTab(2);break;case 7:tuneSetTab(0);break;
    case 20:tProcs.clear();tuneLoadProcs();tuneShimmer();break;
    case 21:if(arg<(int)tProcs.size()){auto p=tProcs[arg];wchar_t q[400];swprintf(q,400,i18n::text(L"%ls 프로그램에 창 닫기를 요청할까요? 저장하지 않은 작업이 있으면 그 프로그램이 물어봅니다."),p.name.c_str());if(!ask(q))break;
        int n=0;for(DWORD pid:p.pids)n+=perfboost::closeWindows(pid);tuneSay(n?i18n::text(L"닫기를 요청했습니다."):i18n::text(L"닫을 창을 찾지 못했습니다."),!n);tProcs.clear();tuneLoadProcs();tuneShimmer();}break;
    case 30:restartAsAdmin();break;case 31:toggleStartup(arg);break;
    case 40:if(arg<(int)tSpots.size()){auto id=tSpots[arg].id;if(tPick.count(id))tPick.erase(id);else tPick.insert(id);InvalidateRect(page,nullptr,FALSE);}break;
    case 41:startClean();break;case 42:saveString(configPath,L"CleanKeepSaves",keepSaves()?L"0":L"1");defaultPicks();tuneScroll[4]=0;InvalidateRect(page,nullptr,FALSE);break;case 44:startRecycle();break;
    case 43:{auto v=leftRows(keepSaves());if(arg<(int)v.size()){bool on=rowPicked(v[arg]);for(auto& k:v[arg].keys)if(on)tLeftPick.erase(k);else tLeftPick.insert(k);InvalidateRect(page,nullptr,FALSE);}break;}case 50:undo(arg);break;}}
// Messages, mouse and wheel for view 6 (dlss_ui.h proc calls this first; true = handled).
bool tuneHandle(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_APP+210){std::unique_ptr<DiagData> d((DiagData*)lp);tMon=d->mon;tPlans=d->plans;tGpu=d->gpu;tHvci=d->hvci;tBattery=d->battery;tFreeGB=d->freeGB;tFreePct=d->freePct;tDiagReady=true;tDiagLoading=false;InvalidateRect(h,nullptr,FALSE);return true;}
    if(msg==WM_APP+211){std::unique_ptr<std::vector<wintune::Proc>> v((std::vector<wintune::Proc>*)lp);tProcs=*v;tProcLoading=false;InvalidateRect(h,nullptr,FALSE);return true;}
    if(msg==WM_APP+212){std::unique_ptr<std::vector<wintune::Startup>> v((std::vector<wintune::Startup>*)lp);tStart=*v;tStartLoading=false;tStartReady=true;InvalidateRect(h,nullptr,FALSE);return true;}
    if(msg==WM_APP+213){std::unique_ptr<std::vector<wintune::Spot>> v((std::vector<wintune::Spot>*)lp);tSpots=*v;tSpotLoading=false;tSpotReady=true;InvalidateRect(h,nullptr,FALSE);return true;}
    if(msg==WM_APP+214){std::unique_ptr<wintune::Swept> r((wintune::Swept*)lp);tCleaning=false;wchar_t b[300];swprintf(b,300,i18n::text(L"파일 %d개 (%ls)를 정리했습니다. 사용 중인 %d개는 건너뛰었습니다."),r->files,sizeText(r->bytes).c_str(),r->skipped);
        wchar_t l[200];swprintf(l,200,L"%ls: %ls · %d",i18n::text(L"정리"),sizeText(r->bytes).c_str(),r->files);tuneHistory().add({L"",L"",L"clean",L"",L"",std::to_wstring(r->bytes),l,L"done"});tuneSay(b);tSpotReady=false;tuneLoadSpots();tuneShimmer();return true;}
    if(msg==WM_APP+216){std::unique_ptr<std::vector<leftovers::Left>> v((std::vector<leftovers::Left>*)lp);tLeft=*v;tLeftLoading=false;tLeftReady=true;tLeftPick.clear();defaultPicks();tuneScroll[4]=0;InvalidateRect(h,nullptr,FALSE);return true;}
    if(msg==WM_APP+217){std::unique_ptr<RecycleJob> j((RecycleJob*)lp);tRecycling=false;wchar_t b[300];swprintf(b,300,i18n::text(L"%ls를 휴지통으로 옮겼습니다. 휴지통을 비우면 공간이 생깁니다."),sizeText(j->bytes).c_str());std::wstring t=b;if(j->left)t+=std::wstring(L" ")+i18n::text(L"사용 중인 파일은 남겼습니다.");
        if(j->bytes){wchar_t l[200];swprintf(l,200,L"%ls: %ls",i18n::text(L"삭제한 게임의 찌꺼기"),sizeText(j->bytes).c_str());tuneHistory().add({L"",L"",L"clean",L"",L"",std::to_wstring(j->bytes),l,L"done"});}tuneSay(t,j->left>0);tLeftReady=tSpotReady=false;tuneLoadLeft();tuneLoadSpots();tuneShimmer();return true;}
    if(msg==WM_APP+215){std::unique_ptr<HzJob> j((HzJob*)lp);auto hs=tuneHistory();if(wp){hs.mark(j->id,L"applied");tuneSay(i18n::text(L"주사율을 바꿨습니다."));}else{hs.drop(j->id);tuneSay(i18n::text(L"이 모니터가 그 주사율을 받지 않아 바꾸지 않았습니다."),true);}tDiagReady=false;tuneLoadDiag();return true;}
    if(msg==WM_TIMER&&wp==15){if(tabK()>=1){KillTimer(h,15);}for(int i=0;i<6;i++)InvalidateRect(GetDlgItem(h,420+i),nullptr,FALSE);return true;}
    if(msg==WM_TIMER&&wp==14){if(view!=6||!tuneLoading())KillTimer(h,14);RECT R=tunePanel();InvalidateRect(h,&R,FALSE);return true;}
    if(view!=6||tuneTab==0)return false;
    auto at=[&](LPARAM l){POINT p={(int)(short)LOWORD(l),(int)(short)HIWORD(l)};for(int i=(int)tuneHits.size()-1;i>=0;i--)if(PtInRect(&tuneHits[i].r,p))return i;return -1;};
    if(msg==WM_MOUSEMOVE){int i=at(lp);if(i!=tuneHover){tuneHover=i;RECT R=tunePanel();InvalidateRect(h,&R,FALSE);TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);}return true;}
    if(msg==WM_MOUSELEAVE){if(tuneHover>=0){tuneHover=-1;RECT R=tunePanel();InvalidateRect(h,&R,FALSE);}return true;}
    if(msg==WM_SETCURSOR&&LOWORD(lp)==HTCLIENT){POINT c;GetCursorPos(&c);ScreenToClient(h,&c);for(auto& t:tuneHits)if(t.on&&PtInRect(&t.r,c)){SetCursor(LoadCursor(nullptr,IDC_HAND));return true;}return false;}
    if(msg==WM_LBUTTONDOWN){int i=at(lp);if(i>=0&&tuneHits[i].on){auto t=tuneHits[i];tuneAct(t.act,t.arg);}return true;}
    if(msg==WM_MOUSEWHEEL){RECT R=tunePanel();int st=tuneTab==2?48:tuneTab==4?52:tuneTab==3||tuneTab==5||tuneTab==1?50:52,over=tuneContent[tuneTab]-tuneView[tuneTab],mx=over>0?(over+st-1)/st*st:0;int s=tuneScroll[tuneTab]-GET_WHEEL_DELTA_WPARAM(wp)/120*st;s=std::clamp(s,0,mx);
        if(s!=tuneScroll[tuneTab]){tuneScroll[tuneTab]=s;tuneHover=-1;InvalidateRect(h,&R,FALSE);}return true;}
    return false;}
