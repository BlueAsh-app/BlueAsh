#pragma once
// 타르코프 쿠폰 (page 20, a row on 게임 도우미): the promo codes that work now, what each gives, and what this PC already took. 받기 copies the code
// and opens the official page in the user's own browser (they are signed in there; BlueAsh never sees the account and presses nothing on
// the site); a small card stays on top with 받았음 · 다음 쿠폰, which copies the next code, so the page is opened once and codes go in one after another.
#include "coupon_core.h"
namespace couponui {
using coupon::Use;
HWND page=nullptr,card=nullptr;coupon::List data;std::map<std::wstring,Use> uses;std::map<std::string,std::unique_ptr<Gdiplus::Bitmap>> pics;std::map<std::string,bool> noPic;
std::wstring pick;int scroll=0,itemScroll=0,hover=-1;bool loaded=false;std::atomic<int> gen{0};ULONGLONG opened=0;std::wstring cardCode;int cardHover=0;
const RECT list={36,82,372,544},box={384,82,816,544};const int rowH=56,cell=50;const wchar_t* site=L"https://www.escapefromtarkov.com/promo/activate";
std::wstring folder(){wchar_t d[MAX_PATH]={};SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,d);return std::wstring(d)+dataSub();}
std::wstring usesFile(){
#ifdef BLUEASH_TT
    return folder()+L"\\coupons-used-test.txt";
#endif
    return folder()+L"\\coupons-used.txt";}
bool readText(const std::wstring& f,std::wstring& t){std::string b;return modtr::readBytes(f,b,1u<<20)&&modtr::fromUtf8(b,t);}
Use used(const std::wstring& c){auto i=uses.find(c);return i==uses.end()?Use::None:i->second;}
const coupon::Code* find(const std::wstring& c){for(auto& x:data.codes)if(x.code==c)return &x;return nullptr;}
// The list as shown: to take first, then taken, then the ones that did not work.
std::vector<const coupon::Code*> rows(){std::vector<const coupon::Code*> r;for(int k=0;k<4;k++)for(auto& c:data.codes){Use u=used(c.code);int g=u==Use::Got?2:u==Use::Bad?3:c.sure?0:1;if(g==k)r.push_back(&c);}return r;}
bool copy(const std::wstring& t){
#ifdef BLUEASH_TT
    return !t.empty(); // a test copy leaves the clipboard alone
#endif
    HWND h=page?page:win;for(int i=0;i<5;i++){if(OpenClipboard(h)){EmptyClipboard();bool ok=false;if(HGLOBAL g=GlobalAlloc(GMEM_MOVEABLE,(t.size()+1)*sizeof(wchar_t))){memcpy(GlobalLock(g),t.c_str(),(t.size()+1)*sizeof(wchar_t));GlobalUnlock(g);ok=SetClipboardData(CF_UNICODETEXT,g)!=nullptr;if(!ok)GlobalFree(g);}CloseClipboard();return ok;}Sleep(10);}return false;}
struct News {bool isList=false;coupon::List list;std::string id;std::unique_ptr<Gdiplus::Bitmap> pic;};
// On a thread: the bundled list or the last one from our server, then the server's list of now (it leaves out what players say has
// stopped working, so the same date can still be a different list), then the pictures (kept with the map's item icons).
void load(){int g=++gen;std::string have=data.updated;std::thread([g,have]{SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        auto send=[&](News* n){HWND p=page;if(g!=gen||!p||!PostMessageW(p,WM_APP+261,(WPARAM)g,(LPARAM)n))delete n;};coupon::List best;std::wstring t;
        std::wstring root=bundleRoot();if(!root.empty()&&readText(root+L"\\companion\\coupons.txt",t)){best=coupon::parse(t);}if(readText(folder()+L"\\coupons.txt",t)){auto l=coupon::parse(t);if(l.updated>=best.updated&&!l.updated.empty())best=l;}
        (void)have;{auto* n=new News;n->isList=true;n->list=best;send(n);}
        std::string body;if(relayRequest(L"GET",L"/coupons.txt",std::string(),&body)==200&&modtr::fromUtf8(body,t)){auto l=coupon::parse(t);if(l.updated>=best.updated&&!l.updated.empty()){modtr::writeBytes(folder()+L"\\coupons.txt",body);best=l;auto* n=new News;n->isList=true;n->list=l;send(n);}}
        std::wstring dir=folder()+L"\\icons";CreateDirectoryW(dir.c_str(),nullptr);std::map<std::string,bool> seen;
        for(auto& c:best.codes)for(auto& i:c.items){if(g!=gen)break;if(i.id.empty()||seen[i.id]){continue;}seen[i.id]=true;std::wstring id(i.id.begin(),i.id.end());auto* n=new News;n->id=i.id;
            for(const wchar_t* e:{L".jpg",L".png",L".webp"}){if(!n->pic&&modtr::exists(dir+L"\\"+id+e)){n->pic=modui::picture(dir+L"\\"+id+e);}}
            for(const wchar_t* e:{L"jpg",L"webp"})if(!n->pic){std::wstring f=dir+L"\\"+id+L"."+e;if(dlssopti::download(L"https://assets.tarkov.dev/"+id+L"-icon."+e,f,2u<<20).empty())n->pic=modui::picture(f);if(!n->pic)DeleteFileW(f.c_str());}
            send(n);}
        CoUninitialize();}).detach();}
int listMax(){return std::max(0,(int)data.codes.size()*rowH-(int)(list.bottom-list.top-16));}
RECT grid(){return {box.left+16,box.top+92,box.right-12,box.bottom-68};}
int gridMax(){auto* c=find(pick);RECT g=grid();return c?std::max(0,(int)((c->items.size()+1)/2)*cell-(int)(g.bottom-g.top)):0;}
void refresh(){if(!page)return;auto* c=find(pick);Use u=used(pick);
    for(int id:{300,301,302}){ShowWindow(GetDlgItem(page,id),c?SW_SHOWNA:SW_HIDE);}SetDlgItemTextW(page,301,i18n::text(u==Use::Got?L"받음 표시 취소":L"받았음으로 표시"));SetDlgItemTextW(page,302,i18n::text(u==Use::Bad?L"다시 넣기":L"안 되는 쿠폰"));
    EnableWindow(GetDlgItem(page,304),!coupon::left(data,uses).empty());InvalidateRect(page,nullptr,FALSE);}
// 받았음 / 안 되는 쿠폰 also counts for everyone (relay/coupons.js): with the anonymous statistics on, the code and this install's random number only.
void vote(const std::wstring& c,Use u){
#ifndef BLUEASH_TT
    if(!usageStats()){return;}std::wstring q=L"/coupon/vote?id="+installId()+L"&c="+c+L"&r="+(u==Use::Got?L"ok":u==Use::Bad?L"bad":L"none");std::thread([q]{relayRequest(L"GET",q);}).detach();
#else
    (void)c;(void)u;
#endif
}
void setUse(const std::wstring& c,Use u){vote(c,u);if(u==Use::None)uses.erase(c);else uses[c]=u;std::wstring f=usesFile();modtr::writeBytes(f,modtr::utf8(coupon::writeUses(uses)));refresh();}
void choose(const std::wstring& c){pick=c;itemScroll=0;refresh();}
void showCard(const std::wstring& code);
void take(const std::wstring& code){if(code.empty())return;copy(code);choose(code);if(!opened||GetTickCount64()-opened>1200000){opened=GetTickCount64();
#ifndef BLUEASH_TT
        ShellExecuteW(win,L"open",site,nullptr,nullptr,SW_SHOWNORMAL);
#endif
    }showCard(code);}
std::wstring day(const std::string& d){if(!coupon::dateOk(d))return L"";SYSTEMTIME s={};s.wYear=(WORD)atoi(d.substr(0,4).c_str());s.wMonth=(WORD)atoi(d.substr(5,2).c_str());s.wDay=(WORD)atoi(d.substr(8,2).c_str());wchar_t b[64]={};std::wstring l=i18n::languageCode();GetDateFormatEx(l.c_str(),0,&s,l==L"ko"?L"M월 d일":L"d MMM",b,64,nullptr);return b;}
void pill(HDC dc,int right,int y,const std::wstring& t,COLORREF c,COLORREF on){int w=textWidth(dc,captionFont,t.c_str())+20;RECT q={right-w,y,right,y+24};COLORREF b=painting::mixColor(on,c,.20);roundBox(dc,q,b,b,12);textAt(dc,t,q,captionFont,c,DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
const COLORREF green=RGB(96,210,150),amber=RGB(255,190,96),red=RGB(240,128,128),cool=RGB(140,176,255);
void paint(HDC dc){UINT one=DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS;auto r=rows();int left=(int)coupon::left(data,uses).size(),got=0;for(auto* c:r)if(used(c->code)==Use::Got)got++;wchar_t b[128];
    swprintf(b,128,i18n::text(L"받을 수 있는 쿠폰 %d개"),left);textAt(dc,b,{38,20,420,52},cardFont,ink,one);swprintf(b,128,i18n::text(L"받음 %d개"),got);std::wstring s=b;if(!data.updated.empty()){swprintf(b,128,i18n::text(L"%ls 확인"),day(data.updated).c_str());s+=std::wstring(L"  ·  ")+b;}textAt(dc,s,{38,50,420,72},smallFont,muted,one);
    textAt(dc,i18n::text(L"안 되는 쿠폰을 표시해 주시면 목록에서 빠집니다"),{430,46,814,72},captionFont,muted,DT_RIGHT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    roundBox(dc,list,rowFill,line,18);{modui::Clip c(dc,{list.left+1,list.top+8,list.right-1,list.bottom-8});
        for(int i=0;i<(int)r.size();i++){int y=list.top+8+i*rowH-scroll;if(y+rowH<list.top||y>list.bottom)continue;auto& k=*r[i];Use u=used(k.code);bool on=k.code==pick;RECT q={list.left+10,y,list.right-14,y+rowH-6};COLORREF f=on?tint:painting::mixColor(rowFill,RGB(150,180,255),i==hover?.10:.045);roundBox(dc,q,f,on?blue:f,14);
            textAt(dc,k.code,{q.left+14,q.top+4,q.right-92,q.top+28},smallBold,u==Use::None?ink:muted,one);std::wstring d=day(k.date);swprintf(b,128,i18n::text(L"아이템 %d종"),(int)k.items.size());std::wstring sub=k.items.empty()?i18n::text(L"내용이 공개되지 않음"):b;if(!k.sure&&u==Use::None)sub=std::wstring(i18n::text(L"확인 필요"))+L" · "+sub;else if(!d.empty())sub+=L" · "+d;
            textAt(dc,sub,{q.left+14,q.top+26,q.right-92,q.top+46},captionFont,!k.sure&&u==Use::None?amber:muted,one);
            pill(dc,q.right-10,q.top+13,i18n::text(u==Use::Got?L"받았음":u==Use::Bad?L"안 됨":L"미적용"),u==Use::Got?green:u==Use::Bad?red:cool,f);}}
    if(int m=listMax()){int view=list.bottom-list.top-16,h=std::max(40,view*view/(view+m)),y=list.top+8+(view-h)*scroll/m;roundBox(dc,{list.right-9,y,list.right-4,y+h},RGB(60,80,124),CLR_NONE,5);}
    roundBox(dc,box,rowFill,line,18);auto* c=find(pick);if(!c){textAt(dc,i18n::text(data.codes.empty()?(loaded?L"지금 받을 수 있는 쿠폰이 없습니다":L"쿠폰을 불러오는 중…"):L"왼쪽에서 쿠폰을 누르면 주는 아이템이 나옵니다"),box,font,muted,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);return;}
    Use u=used(c->code);textAt(dc,c->code,{box.left+18,box.top+14,box.right-110,box.top+50},cardFont,ink,one);pill(dc,box.right-18,box.top+20,i18n::text(u==Use::Got?L"받았음":u==Use::Bad?L"안 됨":L"미적용"),u==Use::Got?green:u==Use::Bad?red:cool,rowFill);
    textAt(dc,i18n::text(c->limit?L"선착순이라 이미 끝났을 수 있습니다":!c->sure?L"목록마다 달라서 안 될 수도 있습니다":L"계정마다 한 번 받을 수 있습니다"),{box.left+18,box.top+50,box.right-18,box.top+72},smallFont,c->sure?muted:amber,one);
    RECT g=grid();{RECT q={box.left+18,box.top+82,box.right-18,box.top+83};HBRUSH sbr=CreateSolidBrush(line);painting::hairline(dc,q,sbr);DeleteObject(sbr);}
    if(c->items.empty()){textAt(dc,i18n::text(L"어떤 아이템을 주는지 공개된 정보가 없습니다"),g,smallFont,muted,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);return;}
    modui::Clip cl(dc,g);bool ko=i18n::languageCode()==L"ko";int half=(g.right-g.left-8)/2;
    for(size_t i=0;i<c->items.size();i++){auto& it=c->items[i];int x=g.left+(int)(i%2)*half,y=g.top+(int)(i/2)*cell-itemScroll;if(y+cell<g.top||y>g.bottom)continue;RECT p={x,y+3,x+44,y+47};auto f=pics.find(it.id);roundBox(dc,p,RGB(12,20,42),line,10);
        if(f!=pics.end()&&f->second){auto* bm=f->second.get();float k=std::min(38.f/bm->GetWidth(),38.f/bm->GetHeight()),w=bm->GetWidth()*k,h=bm->GetHeight()*k;Gdiplus::Graphics gr(dc);gr.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);gr.DrawImage(bm,p.left+22-w/2,p.top+22-h/2,w,h);}
        else if(!noPic.count(it.id)&&!it.id.empty())painting::skeleton(dc,{p.left+3,p.top+3,p.right-3,p.bottom-3},8,box.left,box.right,RGB(18,29,60),RGB(34,52,96));
        std::wstring n=ko?it.ko:it.en;size_t cut=n.rfind(L" (");if(ko&&cut!=std::wstring::npos&&cut>2)n=n.substr(0,cut);RECT t={x+52,y+2,x+half-8,y+(it.count>1?30:48)};
        if(it.count<2&&textWidth(dc,captionFont,n.c_str())>t.right-t.left){t.top+=6;}else if(it.count<2){t.bottom-=2;}
        textAt(dc,n,t,captionFont,ink,it.count>1||textWidth(dc,captionFont,n.c_str())<=t.right-t.left?one:DT_LEFT|DT_WORDBREAK|DT_END_ELLIPSIS);if(it.count>1){std::wstring q=std::to_wstring(it.count);for(int z=(int)q.size()-3;z>0;z-=3)q.insert(z,L",");textAt(dc,L"×"+q,{x+52,y+26,x+half-8,y+46},captionFont,RGB(232,200,128),one);}}}
void drawInto(HWND h,void(*f)(HDC),bool back){PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT c;GetClientRect(h,&c);HDC mem=CreateCompatibleDC(dc);HBITMAP bmp=CreateCompatibleBitmap(dc,std::max(1L,c.right),std::max(1L,c.bottom));auto old=SelectObject(mem,bmp);if(back)eraseCarbon(h,mem);f(mem);BitBlt(dc,0,0,c.right,c.bottom,mem,0,0,SRCCOPY);SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);EndPaint(h,&ps);}
// ---- the card that stays over the browser
constexpr int CW=460,CH=212;RECT nextBox(){return {24,CH-64,262,CH-20};}RECT badBox(){return {272,CH-64,CW-24,CH-20};}RECT closeBox(){return {CW-48,14,CW-16,46};}RECT againBox(){return {CW-134,48,CW-24,82};}
int cardHit(POINT p){int i=1;for(RECT r:{nextBox(),badBox(),closeBox(),againBox()}){if(PtInRect(&r,p))return i;i++;}return 0;}
void paintCard(HDC dc){RECT all={0,0,CW,CH};HBRUSH b=CreateSolidBrush(panel);FillRect(dc,&all,b);DeleteObject(b);UINT one=DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS;int left=(int)coupon::left(data,uses).size();wchar_t s[128];
    swprintf(s,128,i18n::text(L"타르코프 쿠폰 · %d개 남음"),left);textAt(dc,s,{24,16,CW-60,40},captionFont,muted,one);glyph(dc,0xE711,closeBox(),smallerFont(iconFont,5),cardHover==3?ink:muted);
    bool done=cardCode.empty();textAt(dc,done?std::wstring(i18n::text(L"모두 확인했습니다")):cardCode,{24,46,done?CW-24:CW-146,86},headFont,ink,one);
    if(!done){RECT a=againBox();COLORREF c=painting::mixColor(panel,RGB(150,180,255),cardHover==4?.24:.13);roundBox(dc,a,c,c,12);textAt(dc,i18n::text(L"다시 복사"),a,smallFont,ink,DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
    textAt(dc,i18n::text(done?L"받은 아이템은 게임 안 메신저에서 꺼내세요.":L"복사했습니다. 쿠폰 페이지에서 Ctrl+V로 붙여넣고 활성화를 누르세요."),{24,92,CW-24,138},smallFont,RGB(196,204,222),DT_LEFT|DT_WORDBREAK);
    RECT n=nextBox(),x=badBox();COLORREF p=cardHover==1?RGB(84,124,255):blue;if(done){n.right=CW-24;}roundBox(dc,n,p,p,14);textAt(dc,i18n::text(done?L"닫기":left>1?L"받았음 · 다음 쿠폰":L"받았음"),n,smallBold,RGB(255,255,255),DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    if(!done){COLORREF q=painting::mixColor(panel,RGB(150,180,255),cardHover==2?.22:.12);roundBox(dc,x,q,q,14);textAt(dc,i18n::text(L"안 됨 · 건너뛰기"),x,smallFont,ink,DT_CENTER|DT_VCENTER|DT_SINGLELINE);}}
void advance(Use u){if(cardCode.empty()){DestroyWindow(card);return;}setUse(cardCode,u);auto l=coupon::left(data,uses);cardCode=l.empty()?L"":l[0];if(!cardCode.empty()){copy(cardCode);choose(cardCode);}InvalidateRect(card,nullptr,FALSE);}
LRESULT CALLBACK cardProc(HWND h,UINT m,WPARAM w,LPARAM l){switch(m){
    case WM_ERASEBKGND:return 1;case WM_PAINT:drawInto(h,paintCard,false);return 0;case WM_MOUSEACTIVATE:return MA_NOACTIVATE; // the browser keeps the caret, so Ctrl+V goes straight in
    case WM_NCHITTEST:{LRESULT x=DefWindowProcW(h,m,w,l);if(x!=HTCLIENT)return x;POINT p={(short)LOWORD(l),(short)HIWORD(l)};ScreenToClient(h,&p);return cardHit(p)?HTCLIENT:HTCAPTION;}
    case WM_MOUSEMOVE:{int v=cardHit({(short)LOWORD(l),(short)HIWORD(l)});if(v!=cardHover){cardHover=v;InvalidateRect(h,nullptr,FALSE);}TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);return 0;}
    case WM_MOUSELEAVE:cardHover=0;InvalidateRect(h,nullptr,FALSE);return 0;case WM_SETCURSOR:if(cardHover){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}break;
    case WM_LBUTTONUP:{int v=cardHit({(short)LOWORD(l),(short)HIWORD(l)});if(v==3||(cardCode.empty()&&v))DestroyWindow(h);else if(v==1)advance(Use::Got);else if(v==2)advance(Use::Bad);else if(v==4)copy(cardCode);return 0;}
    case WM_DESTROY:card=nullptr;cardHover=0;return 0;}return DefWindowProcW(h,m,w,l);}
void showCard(const std::wstring& code){cardCode=code;if(!card){static bool reg=false;if(!reg){WNDCLASSW c={};c.lpfnWndProc=cardProc;c.hInstance=GetModuleHandleW(nullptr);c.lpszClassName=L"BlueAshCouponCard";c.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&c);reg=true;}
        MONITORINFO mi={};mi.cbSize=sizeof(mi);GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&mi);int x=mi.rcWork.right-CW-24,y=mi.rcWork.bottom-CH-24;
#ifdef BLUEASH_TT
        {RECT q;GetWindowRect(win,&q);x=q.left+60;y=q.top+60;}
#endif
        card=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"BlueAshCouponCard",L"",WS_POPUP,x,y,CW,CH,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);if(!card)return;roundCorners(card);}
#ifdef BLUEASH_TT
    SetWindowPos(card,win,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
#endif
    ShowWindow(card,SW_SHOWNOACTIVATE);InvalidateRect(card,nullptr,FALSE);}
int rowAt(int x,int y){if(x<list.left||x>=list.right||y<list.top+8||y>=list.bottom-8)return -1;int i=(y-list.top-8+scroll)/rowH;return i<(int)data.codes.size()?i:-1;}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp){switch(msg){
    case WM_CREATE:{page=h;hover=-1;scroll=itemScroll=0;{std::wstring t;uses.clear();if(readText(usesFile(),t))uses=coupon::parseUses(t);}
        pageButton(h,i18n::text(L"안 받은 쿠폰 차례로 받기"),556,556,260,304,true);
        int y=box.bottom-58;HWND a=pageButton(h,i18n::text(L"복사하고 받기"),box.left+16,y,148,300,true),c=pageButton(h,L"",box.left+172,y,132,301),d=pageButton(h,L"",box.left+312,y,104,302);for(HWND k:{a,c,d})SetPropW(k,L"BlueAsh.OnRow",(HANDLE)1);
        if(!find(pick)&&!data.codes.empty()){pick=rows()[0]->code;}refresh();load();SetTimer(h,1,40,nullptr);return 0;}
    case WM_APP+261:{std::unique_ptr<News> n((News*)lp);if((int)wp!=gen)return 0;if(n->isList){loaded=true;data=std::move(n->list);if(!find(pick))pick=data.codes.empty()?L"":rows()[0]->code;scroll=std::min(scroll,listMax());refresh();}else{if(n->pic)pics[n->id]=std::move(n->pic);else noPic[n->id]=true;InvalidateRect(h,&box,FALSE);}return 0;}
    case WM_TIMER:{auto* c=find(pick);bool wait=!c&&!loaded;if(c)for(auto& i:c->items)if(!i.id.empty()&&!pics.count(i.id)&&!noPic.count(i.id))wait=true;if(wait)InvalidateRect(h,&box,FALSE);return 0;}
    case WM_MOUSEMOVE:{int i=rowAt((short)LOWORD(lp),(short)HIWORD(lp));if(i!=hover){hover=i;InvalidateRect(h,&list,FALSE);}TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);return 0;}
    case WM_MOUSELEAVE:if(hover>=0){hover=-1;InvalidateRect(h,&list,FALSE);}return 0;case WM_SETCURSOR:if(hover>=0){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}break;
    case WM_LBUTTONDOWN:{int i=rowAt((short)LOWORD(lp),(short)HIWORD(lp));auto r=rows();if(i>=0&&i<(int)r.size())choose(r[i]->code);return 0;}
    case WM_MOUSEWHEEL:{POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};ScreenToClient(h,&p);int d=GET_WHEEL_DELTA_WPARAM(wp);if(p.x<list.right)scroll=std::clamp(scroll-d*rowH*2/WHEEL_DELTA,0,listMax());else itemScroll=std::clamp(itemScroll-d*cell/WHEEL_DELTA,0,gridMax());InvalidateRect(h,nullptr,FALSE);return 0;}
    case WM_COMMAND:if(HIWORD(wp)==BN_CLICKED){int id=LOWORD(wp);if(id==300)take(pick);else if(id==301)setUse(pick,used(pick)==Use::Got?Use::None:Use::Got);else if(id==302)setUse(pick,used(pick)==Use::Bad?Use::None:Use::Bad);else if(id==304){auto l=coupon::left(data,uses);if(!l.empty())take(l[0]);}}return 0;
    case WM_PAINT:drawInto(h,paint,true);return 0;case WM_ERASEBKGND:return 1;case WM_DRAWITEM:drawButton((DRAWITEMSTRUCT*)lp);return TRUE;
    case WM_DESTROY:page=nullptr;gen++;pics.clear();noPic.clear();return 0; /* pictures must be gone before GDI+ is */
    case WM_CLOSE:DestroyWindow(h);return 0;}return DefWindowProcW(h,msg,wp,lp);}
}
