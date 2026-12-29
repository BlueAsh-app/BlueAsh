#pragma once
#include "security_notice.h"
// The phone uses the same relay snapshot; keep checks infrequent and ignore stale snapshots.
ULONGLONG maintenanceNext=0;bool maintenanceBusy=false;int securityCount=-1;ULONGLONG noticeRequestLast=0;
std::mutex noticeTextLock;std::wstring noticeText,noticeTitle;bool noticeHasSecurityLink=true;
// The bell's notices come from the relay (/notices, relay/notices.json): posted and changed without a release. Until the
// relay answers, the single notice of 2.30-2.31 (/security/notice + security-notice.txt) stands in.
struct BellNotice{std::wstring kind,title,body,link,linkText;};
std::vector<BellNotice> bellNotices;bool bellListed=false;int bellScroll=0;
std::wstring securityNoticeTitle(){std::lock_guard<std::mutex> guard(noticeTextLock);return noticeTitle.empty()?securitynotice::title():noticeTitle;}
bool securityNoticeLink(){std::lock_guard<std::mutex> guard(noticeTextLock);return noticeHasSecurityLink;}
std::wstring securityNoticeBody(){std::lock_guard<std::mutex> guard(noticeTextLock);return noticeText.empty()?securitynotice::result(securityCount):noticeText;}
const wchar_t* securityLinkUrl=L"https://www.virustotal.com/gui/file/3aadf541644e94cf29fe23b789c574c06a2db62bb6eaada057bea6ffa3f05e65/detection";
// What the bell shows now: the relay's list, or the old single notice.
struct FeedbackReply;std::vector<BellNotice> replyItems(); /* below */
std::vector<BellNotice> bellItems(){std::vector<BellNotice> out=replyItems();
 {std::lock_guard<std::mutex> guard(noticeTextLock);if(bellListed){out.insert(out.end(),bellNotices.begin(),bellNotices.end());return out;}}
 if(!securityNotice){return out;}bool link=securityNoticeLink();out.push_back(BellNotice{link?L"security":L"general",securityNoticeTitle(),securityNoticeBody(),link?securityLinkUrl:L"",link?securitynotice::link():L""});return out;}
int bellCount(){return (int)bellItems().size();}
// The owner's answer to this PC's last report (relay /feedback/reply, typed in the dashboard). Kept in the registry so it
// shows at start; asked for hourly, only while the last report is under 30 days old, so other installs never ask.
struct FeedbackReply{std::wstring n,at,sent,q,body;};
FeedbackReply parseReply(const std::wstring& t){FeedbackReply r;size_t at=0;auto unline=[](std::wstring v){for(size_t p;(p=v.find(L"\\n"))!=std::wstring::npos;)v.replace(p,2,L"\n");return v;};
 while(at<t.size()){size_t e=t.find(L'\n',at);if(e==std::wstring::npos)e=t.size();std::wstring l=t.substr(at,e-at);at=e+1;auto eq=l.find(L'=');if(eq==std::wstring::npos)continue;auto k=l.substr(0,eq),v=l.substr(eq+1);
  if(k==L"n")r.n=v;else if(k==L"at")r.at=v;else if(k==L"sent")r.sent=v;else if(k==L"q")r.q=unline(v);else if(k==L"body")r.body=unline(v);}
 if(r.at.empty()||r.body.size()>2000||r.q.size()>4000){r=FeedbackReply{};}return r;}
FeedbackReply feedbackReply(){return parseReply(regString(configPath,L"FeedbackReply"));}
ULONGLONG replyNext=0;
std::vector<BellNotice> replyItems(){auto r=feedbackReply();if(r.body.empty()||r.at==regString(configPath,L"FeedbackReplyHidden"))return {}; /* X on the card: hidden on this PC only, the report and answer stay on the server */std::wstring q=r.q,a=r.body;for(auto& ch:q)if(ch==L'\n'||ch==L'\r')ch=L' ';if(q.size()>120)q=q.substr(0,118)+L"…";if(a.size()>220)a=a.substr(0,218)+L"…"; /* the whole talk: 대화 열기 */
 return {BellNotice{L"reply",i18n::text(L"문의하신 내용에 대한 답변"),i18n::text(L"보내신 문의:")+std::wstring(L" ")+q+L"\n\n"+a,L"#reply",i18n::text(L"대화 열기")}};}
// Who asks: a report sent from this PC in the last 30 days (hourly), or - for reports sent before replies existed (2.36.2 and
// older never wrote FeedbackSent) - every install for 30 days after it first ran a version with replies, twice a day.
long long regTime(const wchar_t* k){std::wstring s=regString(configPath,k);return s.empty()?0:wcstoll(s.c_str(),nullptr,10);}
// A talk is going on (something sent in the last two days): asked every 15 minutes, by these few installs only.
bool talking(){long long sent=regTime(L"FeedbackSent");return sent>0&&(long long)time(nullptr)-sent<2LL*86400;}
ULONGLONG replyEvery(){long long now=(long long)time(nullptr),sent=regTime(L"FeedbackSent"),since=regTime(L"FeedbackReplySince");
 if(!since){since=now;saveString(configPath,L"FeedbackReplySince",std::to_wstring(since));}
 if(sent>0&&now-sent<30LL*86400){return talking()?15ULL*60*1000-5000:60ULL*60*1000;}
 return now-since<30LL*86400?12ULL*60*60*1000:0;}
bool replyNew(){auto r=feedbackReply();return !r.body.empty()&&r.at>regString(configPath,L"FeedbackReplySeen");} // the conversation may have shown a later one
// A notice read once stops the red dot (it stays in the list); a new or changed notice brings it back.
std::wstring bellKey(){std::wstring all;for(auto& n:bellItems())all+=n.kind+L"\x1f"+n.title+L"\x1f"+n.body+L"\x1e";wchar_t k[24];swprintf(k,24,L"%016llx",(unsigned long long)std::hash<std::wstring>{}(all));return k;}
bool bellUnseen(){return replyNew()||(bellCount()>0&&bellKey()!=regString(configPath,L"BellSeen"));}
void bellMarkSeen(){saveString(configPath,L"BellSeen",bellKey());auto r=feedbackReply();if(replyNew())saveString(configPath,L"FeedbackReplySeen",r.at);chatTab();}
// key=value lines per notice, notices split by a blank line (relay/notices.js).
std::vector<BellNotice> parseBellNotices(const std::wstring& text){std::vector<BellNotice> out;BellNotice cur;bool any=false;size_t at=0;
 auto flush=[&]{if(any&&!cur.title.empty()&&!cur.body.empty()&&out.size()<10){if(cur.link.rfind(L"https://",0)!=0)cur.link.clear();out.push_back(cur);}cur=BellNotice{};any=false;};
 while(at<=text.size()){size_t e=text.find(L'\n',at);if(e==std::wstring::npos)e=text.size();std::wstring line=text.substr(at,e-at);at=e+1;if(!line.empty()&&line.back()==L'\r')line.pop_back();
  if(line.empty()){flush();continue;}auto eq=line.find(L'=');if(eq==std::wstring::npos)continue;auto k=line.substr(0,eq),v=line.substr(eq+1);any=true;
  if(k==L"kind")cur.kind=v;else if(k==L"title")cur.title=v;else if(k==L"body")cur.body=v;else if(k==L"link")cur.link=v;else if(k==L"linktext")cur.linkText=v;}
 flush();return out;}
bool maintenanceFresh(const std::string& s){int y=0,mo=0,d=0,h=0,mi=0,sec=0;if(sscanf(s.c_str(),"%d-%d-%dT%d:%d:%d",&y,&mo,&d,&h,&mi,&sec)!=6)return false;
 SYSTEMTIME st={};st.wYear=(WORD)y;st.wMonth=(WORD)mo;st.wDay=(WORD)d;st.wHour=(WORD)h;st.wMinute=(WORD)mi;st.wSecond=(WORD)sec;FILETIME f={},now={};if(!SystemTimeToFileTime(&st,&f))return false;GetSystemTimeAsFileTime(&now);
 ULONGLONG a=((ULONGLONG)f.dwHighDateTime<<32)|f.dwLowDateTime,b=((ULONGLONG)now.dwHighDateTime<<32)|now.dwLowDateTime;return a<=b+60ULL*10000000&&b<=a+25ULL*60*10000000;}
// The menu's cards: heights follow the measured text, so any number of notices fits (the list scrolls past 600 px).
struct BellCard{RECT box,linkRect;BellNotice n;};int bellXHover=-1;RECT bellCardX(RECT b){return {b.right-36,b.top+10,b.right-10,b.top+36};}
HFONT smallIcon(){static HFONT f=nullptr;if(!f){LOGFONTW lf={};GetObjectW(iconFont,sizeof(lf),&lf);lf.lfHeight=-14;f=CreateFontIndirectW(&lf);}return f;}
int bellTop(){return false /* maintenance shows on the 게임 도우미 card now, not in the bell */?154:52;}
std::vector<BellCard> bellLayout(HDC dc,int& total){std::vector<BellCard> cards;int y=bellTop();
 for(auto& n:bellItems()){RECT m={0,0,268,0};HGDIOBJ o=SelectObject(dc,smallFont);DrawTextW(dc,n.body.c_str(),-1,&m,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);SelectObject(dc,o);int bodyH=(int)(m.bottom-m.top)+8;
  int h=12+28+6+bodyH+(n.link.empty()?14:40);BellCard c{{12,y,308,y+h},{0,0,0,0},n};if(!n.link.empty())c.linkRect={26,y+h-36,294,y+h-10};cards.push_back(c);y+=h+10;}
 total=y+2;return cards;}
int bellHeight(){HDC dc=dpi::getDC(win);int total=0;bellLayout(dc,total);(ReleaseDC)(win,dc);bool issue=false /* maintenance shows on the 게임 도우미 card now, not in the bell */;int empty=issue?154:108;return std::min(600,std::max(empty,bellItems().empty()?empty:total));}
// Maintenance balloon icon: the game cover (square, rounded) (tray_toast.h adds the wrench badge), so the toast says which game at a glance.
HICON coverAlertIcon(int game){Gdiplus::Bitmap* art=gameart::get(game);if(!art||!painting::token)return nullptr;const int S=128;Gdiplus::Bitmap out(S,S,PixelFormat32bppARGB);
 {Gdiplus::Graphics g(&out);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);g.Clear(Gdiplus::Color(0,0,0,0));
  Gdiplus::GraphicsPath p;painting::path(p,{4,4,S-4,S-4},26);g.SetClip(&p);double iw=art->GetWidth(),ih=art->GetHeight(),k=std::max((S-8)/iw,(S-8)/ih);int dw=(int)(iw*k),dh=(int)(ih*k);
  g.DrawImage(art,4+(S-8-dw)/2,4+(int)((S-8-dh)*gameart::anchor[game]),dw,dh);g.ResetClip();
}
#ifdef BLUEASH_TT
 if(auto o=_wgetenv(L"BLUEASH_ICON_OUT")){UINT n=0,sz=0;Gdiplus::GetImageEncodersSize(&n,&sz);std::vector<BYTE> buf(sz);auto* e=(Gdiplus::ImageCodecInfo*)buf.data();Gdiplus::GetImageEncoders(n,sz,e);for(UINT i=0;i<n;i++)if(!wcscmp(e[i].MimeType,L"image/png"))out.Save(o,&e[i].Clsid,nullptr);}
#endif
 HICON icon=nullptr;out.GetHICON(&icon);return icon;}
void maintenanceDone(int state,int notice,int count){
#ifdef BLUEASH_TT
 if(getenv("BLUEASH_FAKE_MAINT"))state=1; /* test copy: show the maintenance card */
#endif
maintenanceBusy=false;securityCount=count;if(notice>=0)securityNotice=notice==1;{std::lock_guard<std::mutex> guard(noticeTextLock);if(bellListed)securityNotice=!bellNotices.empty();}int event=maintenance.accept(state,state>=0);if(event){const wchar_t* title=i18n::text(event==1?L"타르코프 점검 시작":L"타르코프 점검 끝");const wchar_t* body=i18n::text(event==1?L"지금 타르코프 서버 점검 중입니다. 끝나면 다시 알려 드릴게요.":L"점검이 끝났습니다. 지금 접속할 수 있어요.");
 static HICON shown=nullptr;HICON icon=event==1?coverAlertIcon(0):nullptr;toast::show(title,body,icon);if(shown)DestroyIcon(shown);shown=icon;raidWatch.sound();}
 trayUpdate();if(maintenanceMenu)bellMarkSeen();if(bellUnseen())SetTimer(win,0xB1F,60,nullptr);else KillTimer(win,0xB1F);InvalidateRect(GetDlgItem(win,87),nullptr,FALSE);InvalidateRect(GetDlgItem(win,42),nullptr,FALSE);if(maintenanceMenu){SetWindowPos(maintenanceMenu,nullptr,0,0,320,bellHeight(),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);InvalidateRect(maintenanceMenu,nullptr,FALSE);}}
ULONGLONG balloonReplyAt=0;
// The answer in the corner, like a messenger: its first words, so many need no click (BlueAsh's own pop-up, a few seconds).
void replyBalloon(const FeedbackReply& r){std::wstring s;for(wchar_t c:r.body){if(c==L'\n'||c==L'\r')c=L' ';if(c!=L' '||(!s.empty()&&s.back()!=L' '))s+=c;}if(s.size()>90){s.resize(88);s+=L"…";}
 balloon::show(L"BlueAsh 답장",s.c_str(),L"");saveString(configPath,L"FeedbackReplyShown",r.at);balloonReplyAt=GetTickCount64();}
// An answer older than three days is no news: after an update nobody's last month answer pops up again.
bool recentReply(const std::wstring& at){SYSTEMTIME s;FILETIME f;GetSystemTime(&s);SystemTimeToFileTime(&s,&f);ULARGE_INTEGER u;u.LowPart=f.dwLowDateTime;u.HighPart=f.dwHighDateTime;u.QuadPart-=3ULL*864000000000ULL;f.dwLowDateTime=u.LowPart;f.dwHighDateTime=u.HighPart;FileTimeToSystemTime(&f,&s);wchar_t b[24];swprintf(b,24,L"%04d-%02d-%02dT%02d:%02d",s.wYear,s.wMonth,s.wDay,s.wHour,s.wMinute);return at>b;}
// The pop-up waits for the end of a game (UpdateWatch::gameBusy looks at the running games: every 5 s is enough).
bool replyWaiting=false;
void replyPopup(){static ULONGLONG next=0;if(!replyWaiting||GetTickCount64()<next)return;next=GetTickCount64()+5000;
#ifdef BLUEASH_TT
 if(!getenv("BLUEASH_TT_POPUP_NOW")) /* test copies: their pop-up stands off screen */
#endif
 {if(UpdateWatch::gameBusy())return;}
 replyWaiting=false;auto r=feedbackReply();if(!r.body.empty()&&r.at>regString(configPath,L"FeedbackReplySeen"))replyBalloon(r);}
void replyArrived(const std::wstring& t){if(t==regString(configPath,L"FeedbackReply"))return;saveString(configPath,L"FeedbackReply",t);
 {auto r=parseReply(t);if(!r.body.empty()&&r.at>regString(configPath,L"FeedbackReplySeen")){if(chatWnd&&GetForegroundWindow()==chatWnd)chatFetch(chatWnd);else replyWaiting=true;}}
 chatTab();
 if(maintenanceMenu){bellMarkSeen();SetWindowPos(maintenanceMenu,nullptr,0,0,320,bellHeight(),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);InvalidateRect(maintenanceMenu,nullptr,FALSE);}
 if(bellUnseen()){SetTimer(win,0xB1F,60,nullptr);}InvalidateRect(GetDlgItem(win,87),nullptr,FALSE);}
std::wstring utf8Text(const std::string& s,size_t limit){if(s.empty()||s.size()>limit)return L"";int size=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),nullptr,0);if(size<=0)return L"";std::wstring w(size,L'\0');MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),&w[0],size);return w;}
inline ULONGLONG maintenanceAsked=0;
#ifdef BLUEASH_TT
void traySheet(const std::wstring&); /* tray_menu.h */
#endif
void maintenancePoll(){
#ifdef BLUEASH_TT
 if(auto o=_wgetenv(L"BLUEASH_TT_TRAY")){maintenance.current=1;updateReady=true;updateVersion=L"2.38.4";traySheet(o);ExitProcess(0);}
#endif
 auto now=GetTickCount64();
#ifdef BLUEASH_TT
 {static bool fake=false;wchar_t t[8000];if(!fake&&GetEnvironmentVariableW(L"BLUEASH_TT_REPLY",t,8000)){fake=true;replyArrived(t);}} /* BLUEASH_TT_REPLY: a reply as the relay sends it (n=, at=, sent=, q=, body=) */
#endif
 {static bool once=false;if(!once){once=true;chatTab();auto r=feedbackReply();replyWaiting|=replyNew()&&r.at!=regString(configPath,L"FeedbackReplyShown")&&recentReply(r.at);}} /* the talk's tab, once the window stands; a pop-up that never came because BlueAsh was closed during a game */
 replyPopup();
 if(maintenanceBusy||now<maintenanceNext){return;}maintenanceNext=now+15ULL*60*1000;
 /* once an hour, every 15 min while Tarkov runs (maintenance news in time): every app asking each 15 min was 86k of the 100k free worker requests on 2026-12-13 */
 if(maintenanceAsked&&now-maintenanceAsked<60ULL*60*1000&&!talking()){unsigned long long tarkov=0,pubg=0;phonegame::running(tarkov,pubg);if(!tarkov)return;}
 maintenanceAsked=now;maintenanceBusy=true;noticeRequestLast=now;HWND target=win;std::wstring lang=i18n::languageCode();std::wstring replyId;if(ULONGLONG every=replyEvery()){if(now>=replyNext){replyNext=now+every;replyId=installId();}}
 std::thread([target,lang,replyId]{if(!replyId.empty()){std::string r;if(relayGet(L"/feedback/reply?id="+replyId,r)==200&&r.size()<=32000){std::wstring t=utf8Text(r,32000);if(r.empty()||!parseReply(t).body.empty()){auto* p=new std::wstring(t);if(!PostMessageW(target,WM_APP+187,0,(LPARAM)p))delete p;};}}std::string b;int state=-1,notice=-1,count=-1;if(relayGet(L"/tarkov/status",b)==200&&maintenanceFresh(phonegame::jsonString(b,"checkedAt"))){auto p=b.find("\"state\"");if(p!=std::string::npos&&(p=b.find(':',p))!=std::string::npos){p=b.find_first_not_of(" \t\r\n",p+1);if(p!=std::string::npos&&b[p]>='0'&&b[p]<='3'&&(p+1==b.size()||b[p+1]==','||b[p+1]=='}'||isspace((unsigned char)b[p+1])))state=b[p]-'0';}}
  std::string list;bool listed=false;if(relayGet(L"/notices?lang="+lang,list)==200&&list.size()<=40000){listed=true;auto parsed=parseBellNotices(utf8Text(list,40000));std::lock_guard<std::mutex> guard(noticeTextLock);bellNotices=parsed;bellListed=true;}
  /* the older single notice, three more requests each time: only while the list does not answer (the bell shows the list alone once it has it) */
  if(!listed){std::string n;if(relayGet(L"/security-notice.txt",n)==200){if(n=="active=1\n"||n=="active=1\r\n")notice=1;else if(n=="active=0\n"||n=="active=0\r\n")notice=0;}std::string s;if(relayGet(L"/security/status",s)==200&&phonegame::jsonString(s,"hash")=="3aadf541644e94cf29fe23b789c574c06a2db62bb6eaada057bea6ffa3f05e65"){std::string v=phonegame::jsonString(s,"count");if(!v.empty()&&v.size()<=3&&v.find_first_not_of("0123456789")==std::string::npos){int x=std::stoi(v);if(x<=100)count=x;}}std::string remote;if(relayGet(L"/security/notice?lang="+lang,remote)==200&&!remote.empty()&&remote.size()<=8000){std::wstring text=utf8Text(remote,8000);if(!text.empty()&&text.size()<=2000){auto a=text.find(L'\n'),b=a==std::wstring::npos?a:text.find(L'\n',a+1);if(a!=std::wstring::npos&&b!=std::wstring::npos&&b>a+1&&b+1<text.size()){std::wstring kind=text.substr(0,a);if(kind==L"security"||kind==L"general"){std::lock_guard<std::mutex> guard(noticeTextLock);noticeTitle=text.substr(a+1,b-a-1);noticeText=text.substr(b+1);noticeHasSecurityLink=kind==L"security";}}}}}PostMessageW(target,WM_APP+184,(WPARAM)((state+1)|((count+1)<<8)),(LPARAM)notice);}).detach();}
LRESULT CALLBACK maintenanceProc(HWND h,UINT m,WPARAM w,LPARAM l){switch(m){
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{PAINTSTRUCT ps;HDC screen=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);HDC dc=CreateCompatibleDC(screen);HBITMAP bm=CreateCompatibleBitmap(screen,r.right,r.bottom);auto ob=SelectObject(dc,bm);FillRect(dc,&r,panelBrush); /* drawn off screen, copied once: scrolling no longer flickers */
 bool issue=false /* maintenance shows on the 게임 도우미 card now, not in the bell */;int total=0;auto cards=bellLayout(dc,total);int maxScroll=std::max(0,total-(int)r.bottom);bellScroll=std::clamp(bellScroll,0,maxScroll);
 // cards scroll under a fixed header
 {int saved=SaveDC(dc);IntersectClipRect(dc,0,48,r.right,r.bottom);
  if(issue){const wchar_t* title=i18n::text(maintenance.current==1?L"타르코프 점검 시작":maintenance.current==2?L"일부 불안정":L"접속 불가");textAt(dc,title,{18,52-bellScroll,r.right-18,84-bellScroll},smallBold,maintenance.current==1?danger:ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);if(maintenance.current==1)textAt(dc,i18n::text(L"지금 타르코프 서버 점검 중입니다. 끝나면 다시 알려 드릴게요."),{18,88-bellScroll,r.right-18,146-bellScroll},smallFont,muted,DT_LEFT|DT_WORDBREAK);}
  for(auto& c:cards){RECT b=c.box;OffsetRect(&b,0,-bellScroll);bool sec=c.n.kind==L"security",ans=c.n.kind==L"reply";COLORREF accent=sec?RGB(78,131,255):ans?RGB(255,196,92):RGB(70,208,146);
   if(ans)roundBox(dc,b,RGB(44,36,20),RGB(44,36,20),16);else roundBox(dc,b,rowFill,rowFill,16);roundBox(dc,{b.left+8,b.top+14,b.left+12,b.top+37},accent,accent,2);
   textAt(dc,c.n.title.c_str(),{b.left+20,b.top+12,b.right-(ans?40:14),b.top+40},smallBold,ans?RGB(255,214,140):ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
   if(ans){RECT x=bellCardX(b);if(bellXHover==c.box.top)roundBox(dc,x,RGB(70,58,32),RGB(70,58,32),8);glyph(dc,0xE711,x,smallIcon(),bellXHover==c.box.top?ink:RGB(214,184,120));}
   RECT tb={b.left+14,b.top+46,b.right-14,b.bottom-(c.n.link.empty()?10:40)};size_t cut=ans?c.n.body.find(L"\n\n"):std::wstring::npos;
   if(cut==std::wstring::npos)textAt(dc,c.n.body.c_str(),tb,smallFont,ink,DT_LEFT|DT_WORDBREAK);
   else{std::wstring q=c.n.body.substr(0,cut),a=c.n.body.substr(cut+2);RECT m={0,0,tb.right-tb.left,0};HGDIOBJ o=SelectObject(dc,smallFont);DrawTextW(dc,(q+L"\n").c_str(),-1,&m,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);SelectObject(dc,o); /* the report quoted in grey, the answer below in ink */
    textAt(dc,q,{tb.left,tb.top,tb.right,tb.top+m.bottom},smallFont,muted,DT_LEFT|DT_WORDBREAK);textAt(dc,a,{tb.left,tb.top+m.bottom,tb.right,tb.bottom},smallFont,ink,DT_LEFT|DT_WORDBREAK);}
   if(!c.n.link.empty()){RECT k=c.linkRect;OffsetRect(&k,0,-bellScroll);std::wstring label=c.n.linkText.empty()?std::wstring(sec?securitynotice::link():i18n::text(L"자세히 보기 ↗")):c.n.linkText;textAt(dc,label,k,smallBold,sec?RGB(150,190,255):ans?RGB(255,214,140):RGB(120,220,180),DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}}
  if(cards.empty()&&!issue){textAt(dc,securitynotice::empty(),{18,52,r.right-18,95},smallFont,muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}RestoreDC(dc,saved);}
 {RECT head={0,0,r.right,48};FillRect(dc,&head,panelBrush);}textAt(dc,i18n::text(L"알림"),{18,12,r.right-18,43},boldFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE);BitBlt(screen,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);SelectObject(dc,ob);DeleteObject(bm);DeleteDC(dc);EndPaint(h,&ps);return 0;}
 case WM_MOUSEWHEEL:{bellScroll-=GET_WHEEL_DELTA_WPARAM(w)/2;InvalidateRect(h,nullptr,FALSE);return 0;}
 case WM_LBUTTONUP:{POINT p={(short)LOWORD(l),(short)HIWORD(l)};HDC dc=dpi::getDC(h);int total=0;auto cards=bellLayout(dc,total);(ReleaseDC)(h,dc);
  for(auto& c:cards){RECT b=c.box;OffsetRect(&b,0,-bellScroll);RECT x=bellCardX(b);if(c.n.kind==L"reply"&&p.y>=48&&PtInRect(&x,p)){saveString(configPath,L"FeedbackReplyHidden",feedbackReply().at);bellMarkSeen();bellXHover=-1;SetWindowPos(h,nullptr,0,0,320,bellHeight(),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);InvalidateRect(h,nullptr,FALSE);InvalidateRect(GetDlgItem(win,87),nullptr,FALSE);return 0;}
   RECT k=c.linkRect;OffsetRect(&k,0,-bellScroll);if(!c.n.link.empty()&&p.y>=48&&PtInRect(&k,p)){if(c.n.link==L"#reply"){popfade::close(h);openChat();}else ShellExecuteW(h,L"open",c.n.link.c_str(),nullptr,nullptr,SW_SHOWNORMAL);return 0;}}break;}
 case WM_MOUSEMOVE:{POINT p={(short)LOWORD(l),(short)HIWORD(l)};HDC dc=dpi::getDC(h);int total=0;auto cards=bellLayout(dc,total);(ReleaseDC)(h,dc);int v=-1;for(auto& c:cards){RECT b=c.box;OffsetRect(&b,0,-bellScroll);RECT x=bellCardX(b);if(c.n.kind==L"reply"&&p.y>=48&&PtInRect(&x,p))v=c.box.top;}if(v!=bellXHover){bellXHover=v;InvalidateRect(h,nullptr,FALSE);TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);}return 0;}
 case WM_MOUSELEAVE:if(bellXHover!=-1){bellXHover=-1;InvalidateRect(h,nullptr,FALSE);}return 0;
 case WM_SETCURSOR:{POINT p;GetCursorPos(&p);ScreenToClient(h,&p);HDC dc=dpi::getDC(h);int total=0;auto cards=bellLayout(dc,total);(ReleaseDC)(h,dc);if(bellXHover!=-1){SetCursor(LoadCursor(nullptr,IDC_HAND));return TRUE;}for(auto& c:cards){RECT k=c.linkRect;OffsetRect(&k,0,-bellScroll);if(!c.n.link.empty()&&p.y>=48&&PtInRect(&k,p)){SetCursor(LoadCursor(nullptr,IDC_HAND));return TRUE;}}break;}
 case WM_TIMER:if(popfade::step(h))DestroyWindow(h);return 0;
 case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE)popfade::deactivated(h,GetDlgItem(win,87));return 0;
 case WM_KEYDOWN:if(w==VK_ESCAPE)popfade::close(h);return 0;
 case WM_DESTROY:popfade::gone(h);maintenanceMenu=nullptr;InvalidateRect(GetDlgItem(win,87),nullptr,FALSE);return 0;
 }return DefWindowProcW(h,m,w,l);}
void showMaintenanceMenu(){if(popfade::swallowed(GetDlgItem(win,87)))return;if(maintenanceMenu){if(popfade::closing(maintenanceMenu))popfade::open(maintenanceMenu);else popfade::close(maintenanceMenu);return;}static bool registered=false;if(!registered){WNDCLASSW wc={};wc.lpfnWndProc=maintenanceProc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"BlueAshMaintenance";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&wc);registered=true;}
 if(GetTickCount64()-noticeRequestLast>=15000){maintenanceNext=0;maintenanceAsked=0;maintenancePoll();}RECT b;GetWindowRect(GetDlgItem(win,87),&b);bellScroll=0;int height=bellHeight();maintenanceMenu=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_LAYERED,L"BlueAshMaintenance",L"",WS_POPUP,b.right-320,b.bottom+8,320,height,win,nullptr,GetModuleHandleW(nullptr),nullptr);if(!maintenanceMenu)return;
 bellMarkSeen();int round=2;DwmSetWindowAttribute(maintenanceMenu,33,&round,sizeof(round));COLORREF edge=line;DwmSetWindowAttribute(maintenanceMenu,34,&edge,sizeof(edge));popfade::open(maintenanceMenu);InvalidateRect(GetDlgItem(win,87),nullptr,FALSE);}
