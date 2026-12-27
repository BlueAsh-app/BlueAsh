#pragma once
// The conversation, like a messenger. With BlueAsh open it stands inside BlueAsh's window at the right and folds into a tab
// on the right edge (the tab folds it out again and carries the red dot of an answer not read yet). From the answer's
// pop-up while BlueAsh sits in the tray, or taken off with its button, it is a window of its own with a place in the
// taskbar. Folding only hides it: what was being typed stays. The relay is asked every 20 s while it is in front and
// someone is at the PC, every 5 minutes while it or its tab is on screen, and not at all with both out of sight (the bell's own checks go on).
#include "feedback_chat.h"
#include <chrono>
void chatTab();
namespace chatwin {
constexpr int W=440,H=680,Foot=H-150;
const RECT box={14,Foot+10,W-14,H-58};int hover=0;bool bad=false,diag=false;std::wstring status;int ticks=0;std::wstring quietAt; // the last message the diagnostics were switched on for
bool docked=false,out=false;double seen=0;std::chrono::steady_clock::time_point stepAt;HWND tab=nullptr;bool tabHover=false;
const RECT tabBox={1126,596,1160,696},dockBox={680,60,1120,740};static_assert(1120-680==W&&740-60==H,"the docked window fills its place");
RECT closeBox(){return {W-46,16,W-14,48};}RECT smallBox(){return {W-82,16,W-50,48};}
RECT shotBox(int i){return {20+i*(shotW+10),Foot-shotH-10,20+i*(shotW+10)+shotW,Foot-10};}
int shotHit(POINT p){for(int i=0;i<(int)chatShots.size();i++){RECT r=shotBox(i);if(PtInRect(&r,p))return i;}return -1;}
int topHit(POINT p){RECT a=closeBox(),b=smallBox();return PtInRect(&a,p)?1:PtInRect(&b,p)?2:0;}
// The talk gives way to the pictures waiting to be sent.
void arrange(){fbchat::place({4,132,W-4,Foot-(chatShots.empty()?0:shotH+20)});}
void paint(HWND h,HDC dc){RECT all={0,0,W,H};FillRect(dc,&all,panelBrush);
 {RECT top={0,0,W,72},foot={0,Foot,W,H};FillRect(dc,&top,rowBrush);FillRect(dc,&foot,rowBrush);}
 if(!painting::drawLogo(dc,{16,16,56,56}))glyph(dc,0xE8BD,{16,16,56,56},iconFont,blue);
 textAt(dc,L"BlueAsh",{70,12,W-90,36},boldFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
 // One quiet line under the name; what just went wrong takes its place.
 if(status.empty())textAt(dc,i18n::text(L"답장이 오면 알려 드립니다"),{70,36,W-90,58},captionFont,muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
 else textAt(dc,status,{70,35,W-90,71},captionFont,bad?danger:muted,DT_LEFT|DT_WORDBREAK);
 for(int i=1;i<3;i++){RECT r=i==1?closeBox():smallBox();if(hover==i)roundBox(dc,r,i==1&&!docked?RGB(196,43,60):well,i==1&&!docked?RGB(196,43,60):well,10);glyph(dc,i==1?(docked?0xE76C:0xE711):(docked?0xE8A7:0xE738),r,smallerFont(iconFont,4),hover==i?RGB(255,255,255):muted);}
 // Pinned above the talk: who answers, and how soon. A messenger's looks promise an answer at once otherwise.
 roundBox(dc,{14,82,W-14,128},well,well,14);glyph(dc,0xE946,{22,82,50,128},smallerFont(iconFont,2),RGB(157,178,255));
 textAt(dc,i18n::text(L"개발자가 직접 읽고 답합니다. 보통 1~2일 걸립니다."),{56,84,W-24,126},smallFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
 fbchat::paint(dc);
 if(!chatShots.empty()&&painting::token){Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);for(int i=0;i<(int)chatShots.size();i++){RECT r=shotBox(i);Gdiplus::GraphicsPath p;painting::path(p,r,12);g.SetClip(&p);g.DrawImage(chatShots[i].thumb,(INT)r.left,(INT)r.top,shotW,shotH);g.ResetClip();Gdiplus::Pen e(painting::color(line),1.f);g.DrawPath(&e,&p);
  int cx=r.right-12,cy=r.top+12;Gdiplus::SolidBrush d(Gdiplus::Color(210,7,12,24));g.FillEllipse(&d,cx-9,cy-9,18,18);Gdiplus::Pen x(painting::color(ink),1.6f);g.DrawLine(&x,cx-4,cy-4,cx+4,cy+4);g.DrawLine(&x,cx+4,cy-4,cx-4,cy+4);}}
 roundBox(dc,box,bg,GetFocus()==GetDlgItem(h,240)?blue:line,16);
 textAt(dc,i18n::text(L"진단 정보"),{182,H-50,318,H-10},captionFont,muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
void freshDiag(HWND h);
bool mainShown(){return IsWindowVisible(win)&&!IsIconic(win);}
bool unread(){auto at=chatcore::lastAnswer(fbchat::talk);return replyNew()||(!at.empty()&&at>regString(configPath,L"FeedbackReplySeen"));}
bool shown(){return chatWnd&&IsWindowVisible(chatWnd)&&!out;}
void tabPaint(){if(tab)InvalidateRect(tab,nullptr,FALSE);}
// One frame of folding in or out: Windows blends the finished picture while it moves to or from the tab.
void frame(HWND h){double e=1-(1-seen)*(1-seen)*(1-seen);SetLayeredWindowAttributes(h,0,(BYTE)std::lround(255*e),LWA_ALPHA);
 if(docked){RECT m;GetWindowRect(win,&m);SetWindowPos(h,nullptr,m.left+dockBox.left+(int)std::lround(44*(1-e)),m.top+dockBox.top,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);}}
void step(HWND h){auto now=std::chrono::steady_clock::now();double d=std::min(40.0,std::chrono::duration<double,std::milli>(now-stepAt).count());stepAt=now;seen=std::clamp(seen+(out?-d/170:d/210),0.0,1.0);frame(h);
 if(seen>=1||seen<=0){KillTimer(h,1);}
 if(out&&seen<=0){ShowWindow(h,SW_HIDE);out=false;}}
void fold(HWND h,bool now=false){if(!IsWindowVisible(h)||(out&&!now)){return;}now=now||IsIconic(h);bool active=GetForegroundWindow()==h;if(now){KillTimer(h,1);seen=0;out=false;ShowWindow(h,SW_HIDE);}else{out=true;stepAt=std::chrono::steady_clock::now();SetTimer(h,1,10,nullptr);}
 if(active&&mainShown()){SetForegroundWindow(win);}
 tabPaint();}
// Inside BlueAsh, or on its own. The owner and the taskbar place can only change while it is hidden.
void stand(HWND h,bool inside){if(IsWindowVisible(h))ShowWindow(h,SW_HIDE);bool changed=docked!=inside;docked=inside;SetWindowLongPtrW(h,GWLP_HWNDPARENT,(LONG_PTR)(inside?win:nullptr));LONG_PTR ex=GetWindowLongPtrW(h,GWL_EXSTYLE);SetWindowLongPtrW(h,GWL_EXSTYLE,inside?(ex&~WS_EX_APPWINDOW)|WS_EX_TOOLWINDOW:(ex&~WS_EX_TOOLWINDOW)|WS_EX_APPWINDOW);
 if(!inside){MONITORINFO mi={};mi.cbSize=sizeof(mi);GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTOPRIMARY),&mi);RECT wa=mi.rcWork;dpi::down(wa);if(changed||!MonitorFromWindow(h,MONITOR_DEFAULTTONULL))SetWindowPos(h,nullptr,
#ifdef BLUEASH_TT
  -3000, /* test builds: off screen */
#else
  wa.right-W-24, /* beside the pop-up it usually opens from */
#endif
  std::max<int>(wa.top+8,wa.bottom-H-24),0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);}}
void unfold(HWND h){out=false;hover=0;if(!IsWindowVisible(h)){freshDiag(h);seen=0;frame(h);ShowWindow(h,SW_SHOWNOACTIVATE);frame(h);RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_ALLCHILDREN);}
 stepAt=std::chrono::steady_clock::now();SetTimer(h,1,10,nullptr);
#ifndef BLUEASH_TT
 SetForegroundWindow(h);SetFocus(GetDlgItem(h,240));
#endif
 chatFetch(h);tabPaint();}
WNDPROC editBaseProc=nullptr;
LRESULT CALLBACK edit(HWND h,UINT m,WPARAM w,LPARAM l){HWND page=GetParent(h);
 if(m==WM_CHAR&&w==L'\r'&&GetKeyState(VK_SHIFT)>=0){SendMessageW(page,WM_COMMAND,245,(LPARAM)GetDlgItem(page,245));return 0;}
 if(m==WM_CHAR&&w==27){return 0;}
 if(m==WM_CHAR&&w==1){SendMessageW(h,EM_SETSEL,0,-1);return 0;} // Ctrl+A: Windows only knows it in boxes of one line
 if(m==WM_KEYDOWN&&w==VK_ESCAPE){fold(page);return 0;}
 if(m==WM_MOUSEWHEEL&&SendMessageW(h,EM_GETLINECOUNT,0,0)<4){return SendMessageW(page,m,w,l);} // a short message has nothing to scroll: the talk does
 if(m==WM_PASTE&&!IsClipboardFormatAvailable(CF_UNICODETEXT)&&IsClipboardFormatAvailable(CF_BITMAP)){if(IsWindowEnabled(GetDlgItem(page,247)))pasteShot(page);return 0;}
 LRESULT x=CallWindowProcW(editBaseProc,h,m,w,l);
 if((m==WM_PAINT||m==WM_PRINTCLIENT)&&!GetWindowTextLengthW(h)){RECT r;GetClientRect(h,&r);r.left+=5;HideCaret(h);HDC dc=m==WM_PAINT?dpi::getDC(h):(HDC)w;textAt(dc,i18n::text(L"메시지를 쓰세요. Enter로 보내고, Shift+Enter로 줄을 바꿉니다."),r,smallFont,RGB(112,126,160),DT_LEFT|DT_WORDBREAK);if(m==WM_PAINT)ReleaseDC(h,dc);ShowCaret(h);}
 return x;}
void enable(HWND h,bool on){EnableWindow(GetDlgItem(h,245),on);for(int id:{246,247})EnableWindow(GetDlgItem(h,id),on&&chatShots.size()<3);}
bool front(HWND h){return GetForegroundWindow()==h&&!IsIconic(h);}
void send(HWND h){std::wstring text=controlText(GetDlgItem(h,240));if(!IsWindowEnabled(GetDlgItem(h,245))){return;}
 if(text.find_first_not_of(L" \r\n\t")==std::wstring::npos){if(!chatShots.empty()){feedbackStatus(h,i18n::text(L"보낼 내용을 적어 주세요."),true);}SetFocus(GetDlgItem(h,240));return;}
 auto id=installId();if(id.empty()){feedbackStatus(h,i18n::text(L"보내지 못했습니다. 잠시 뒤 다시 시도해 주세요."),true);return;}
 std::string images="[";for(size_t i=0;i<chatShots.size();i++){auto b=base64(chatShots[i].jpeg);images+=(i?",\"":"\"")+std::string(b.begin(),b.end())+"\"";}images+="]";
 std::string body="{\"id\":"+jsonText(id)+",\"v\":"+jsonText(appVersion)+",\"lang\":"+jsonText(i18n::languageCode())+",\"text\":"+jsonText(text)+",\"contact\":\"\",\"diag\":"+jsonText(diag?maskProfile(diagnosticsText()):L"")+",\"images\":"+images+"}";
 if(GetFocus()&&GetParent(GetFocus())==h){SetFocus(GetDlgItem(h,240));} /* the next message is typed right on */
 enable(h,false);SYSTEMTIME u;GetSystemTime(&u);wchar_t at[40];swprintf(at,40,L"%04d-%02d-%02dT%02d:%02d:%02d.%03dZ",u.wYear,u.wMonth,u.wDay,u.wHour,u.wMinute,u.wSecond,u.wMilliseconds);
 chatcore::Msg m;m.mine=m.pending=true;m.at=at;m.text=text;fbchat::talk.push_back(m);SetDlgItemTextW(h,240,L"");feedbackStatus(h,L"");fbchat::show(h,true); // it stands in the talk at once
#ifdef BLUEASH_TT
 PostMessageW(h,WM_APP+180,GetEnvironmentVariableW(L"BLUEASH_TT_SENDFAIL",nullptr,0)?500:200,900);return; // a test copy never writes to the developer
#endif
 std::thread([h,body]{std::string got;DWORD s=relayRequest(L"POST",L"/feedback",body,&got);size_t n=got.find("\"n\":");PostMessageW(h,WM_APP+180,s,n==std::string::npos?0:atoi(got.c_str()+n+4));}).detach();}
void sent(HWND h,DWORD st,int n){auto it=std::find_if(fbchat::talk.begin(),fbchat::talk.end(),[](const chatcore::Msg& m){return m.pending;});
 if(it==fbchat::talk.end()){st=200;} // the relay has shown it to us already: only its answer to the sending was lost
 if(st==200){saveString(configPath,L"FeedbackSent",std::to_wstring((long long)time(nullptr)));
  // My pictures are here already: kept under the number the relay gave the message, so they are not downloaded again.
  for(size_t i=0;n>0&&i<chatShots.size();i++)fbchat::saveFile(fbchat::folder()+L"\\"+fbchat::picName(n,(int)i),chatShots[i].jpeg);
  if(it!=fbchat::talk.end()){it->pending=false;it->n=n;it->pics=n>0?(int)chatShots.size():0;}
  clearShots(chatShots);diag=false;checkBox(h,242,false);arrange();InvalidateRect(h,nullptr,FALSE);fbchat::show(h,true);chatFetch(h);}
 else{ // back into the box, in front of anything typed meanwhile
  if(it!=fbchat::talk.end()){std::wstring back=it->text,more=controlText(GetDlgItem(h,240));fbchat::talk.erase(it);SetDlgItemTextW(h,240,(more.empty()?back:back+L"\r\n"+more).c_str());fbchat::show(h);}
  feedbackStatus(h,st==429?i18n::text(L"너무 자주 보냈습니다. 한 시간쯤 뒤에 다시 보내 주세요."):st==413?i18n::text(L"사진이 너무 큽니다. 사진을 빼고 다시 보내 주세요."):st?i18n::text(L"보내지 못했습니다. 잠시 뒤 다시 시도해 주세요."):i18n::text(L"서버에 연결하지 못했습니다. 인터넷 연결을 확인하세요."),true);}
 enable(h,true);}
// The diagnostics go along by themselves only when the talk had gone quiet for a day (a new problem, most likely); the switch shows it.
bool quiet(){if(fbchat::talk.empty()){return false;}int y=0,mo=0,d=0,hh=0,mi=0;if(swscanf(fbchat::talk.back().at.c_str(),L"%d-%d-%dT%d:%d",&y,&mo,&d,&hh,&mi)!=5){return false;}
 SYSTEMTIME s={(WORD)y,(WORD)mo,0,(WORD)d,(WORD)hh,(WORD)mi,0,0},u;GetSystemTime(&u);FILETIME a,b;if(!SystemTimeToFileTime(&s,&a)||!SystemTimeToFileTime(&u,&b)){return false;}
 return (((long long)b.dwHighDateTime<<32|b.dwLowDateTime)-((long long)a.dwHighDateTime<<32|a.dwLowDateTime))/10000000>86400;}
void freshDiag(HWND h){if(quiet()&&fbchat::talk.back().at!=quietAt){quietAt=fbchat::talk.back().at;diag=true;checkBox(h,242,true);}} // once for each quiet spell: switched off by hand, it stays off
bool away(){LASTINPUTINFO i={sizeof(i),0};return GetLastInputInfo(&i)&&GetTickCount()-i.dwTime>120000;}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp){switch(msg){
 case WM_CREATE:{chatWnd=h;docked=out=false;seen=0;status.clear();bad=false;hover=0;ticks=0;clearShots(chatShots);arrange();
#ifdef BLUEASH_TT
  {wchar_t p[MAX_PATH];if(GetEnvironmentVariableW(L"BLUEASH_TT_CHAT",p,MAX_PATH))fbchat::talk=chatcore::parse(fbchat::wide(fbchat::readFile(p)));} // a thread as the relay sends it
#else
  fbchat::loadSaved();
#endif
  HWND e=addSetting(h,L"EDIT",L"",WS_TABSTOP|ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN,box.left+12,box.top+8,box.right-box.left-24,box.bottom-box.top-16,240);SendMessageW(e,EM_SETLIMITTEXT,2000,0);SetPropW(e,L"BlueAsh.Plain",(HANDLE)1);
  {WNDPROC old=(WNDPROC)SetWindowLongPtrW(e,GWLP_WNDPROC,(LONG_PTR)edit);if(!editBaseProc)editBaseProc=old;}
  iconButton(pageButton(h,i18n::text(L"사진 추가"),14,H-50,44,246),0xEB9F);iconButton(pageButton(h,i18n::text(L"캡처 붙여넣기"),64,H-50,44,247),0xE77F);
  pageSwitch(h,i18n::text(L"진단 정보 같이 보내기"),120,H-44,54,28,242);pageButton(h,i18n::text(L"보내기"),W-114,H-50,100,245,true);
  for(int id:{242,245,246,247})SetPropW(GetDlgItem(h,id),L"BlueAsh.OnRow",(HANDLE)1);
  diag=false;checkBox(h,242,false);if(!fbchat::talk.empty())fbchat::show(h,true);chatFetch(h);SetTimer(h,4,20000,nullptr);
#ifdef BLUEASH_TT
  {wchar_t p[MAX_PATH];if(GetEnvironmentVariableW(L"BLUEASH_TT_SHOT",p,MAX_PATH))for(int i=0;i<2;i++)addShot(h,new Gdiplus::Bitmap(p));} // pictures waiting to be sent
#endif
  return 0;}
 case WM_ACTIVATE:if(LOWORD(wp)!=WA_INACTIVE&&!out){fbchat::markRead();tabPaint();FLASHWINFO f={sizeof(f),h,FLASHW_STOP,0,0};FlashWindowEx(&f);if(!HIWORD(wp))SetFocus(GetDlgItem(h,240));}return 0;
 case WM_TIMER:if(wp==1)step(h);else if(wp==3)fbchat::step(h);else if(wp==4&&((front(h)&&!away())||(++ticks%15==0&&((shown()&&!IsIconic(h))||mainShown()))))chatFetch(h);return 0;
 case WM_APP+180:sent(h,(DWORD)wp,(int)lp);return 0;
 case WM_APP+181:{std::unique_ptr<std::string> body((std::string*)lp);std::wstring was=chatcore::lastAnswer(fbchat::talk);if(!fbchat::arrived((DWORD)wp,*body))return 0;fbchat::show(h);
  if(shown()&&front(h))fbchat::markRead();else if(!docked&&shown()&&chatcore::lastAnswer(fbchat::talk)>was&&!was.empty()){FLASHWINFO f={sizeof(f),h,FLASHW_TRAY|FLASHW_TIMERNOFG,3,0};FlashWindowEx(&f);}tabPaint();return 0;}
 case WM_APP+182:{std::unique_ptr<std::pair<std::wstring,Gdiplus::Bitmap*>> got((std::pair<std::wstring,Gdiplus::Bitmap*>*)lp);if(!got->second)fbchat::asked.erase(got->first);auto& old=fbchat::thumbs[got->first];delete old;old=got->second;fbchat::draw(h);return 0;}
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{PAINTSTRUCT ps;HDC to=BeginPaint(h,&ps);HDC dc=CreateCompatibleDC(to);HBITMAP b=CreateCompatibleBitmap(to,W,H);auto o=SelectObject(dc,b);paint(h,dc);BitBlt(to,0,0,W,H,dc,0,0,SRCCOPY);SelectObject(dc,o);DeleteObject(b);DeleteDC(dc);EndPaint(h,&ps);return 0;}
 case WM_NCHITTEST:{LRESULT x=DefWindowProcW(h,msg,wp,lp);if(x!=HTCLIENT)return x;POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};ScreenToClient(h,&p);return !docked&&p.y<72&&!topHit(p)?HTCAPTION:HTCLIENT;}
 case WM_NCLBUTTONDBLCLK:return 0; // no maximised form
 case WM_MOUSEWHEEL:fbchat::scrollTo(h,fbchat::goal-GET_WHEEL_DELTA_WPARAM(wp)*.8);return 0;
 case WM_MOUSEMOVE:{POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};if(fbchat::dragging){RECT t=fbchat::thumb();fbchat::scrollTo(h,fbchat::dragPos+(p.y-fbchat::dragFrom)*fbchat::deepest()/std::max(1,fbchat::logH-8-(int)(t.bottom-t.top)),true);return 0;}
  int v=topHit(p);if(v!=hover){hover=v;RECT r={W-90,8,W,56};InvalidateRect(h,&r,FALSE);TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);}return 0;}
 case WM_MOUSELEAVE:if(hover){hover=0;RECT r={W-90,8,W,56};InvalidateRect(h,&r,FALSE);}return 0;
 case WM_LBUTTONDOWN:{POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};int s=shotHit(p);
  if(s>=0){if(IsWindowEnabled(GetDlgItem(h,245))){delete chatShots[s].thumb;chatShots.erase(chatShots.begin()+s);chatShotsChanged();}return 0;}
  if(auto* q=fbchat::pictureAt(p)){fbchat::openPicture(*q);return 0;}
  if(PtInRect(&box,p))SetFocus(GetDlgItem(h,240));
  else if(fbchat::content>fbchat::logH&&PtInRect(&fbchat::log,p)&&p.x>=fbchat::log.right-16){RECT t=fbchat::thumb();OffsetRect(&t,0,fbchat::log.top);if(p.y<t.top||p.y>=t.bottom)fbchat::scrollTo(h,(p.y-fbchat::log.top-(t.bottom-t.top)/2.0)*fbchat::deepest()/std::max(1L,fbchat::logH-8-(t.bottom-t.top)),true);
   fbchat::dragging=true;fbchat::dragFrom=p.y;fbchat::dragPos=fbchat::pos;SetCapture(h);fbchat::draw(h);}return 0;}
 case WM_LBUTTONUP:{if(fbchat::dragging){ReleaseCapture();return 0;}POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};int v=topHit(p);if(v==1)fold(h);else if(v==2){if(docked){stand(h,false);unfold(h);}else ShowWindow(h,SW_MINIMIZE);}return 0;}
 case WM_CAPTURECHANGED:if(fbchat::dragging){fbchat::dragging=false;fbchat::draw(h);}return 0;
 case WM_SETCURSOR:if((HWND)wp==h){POINT p;GetCursorPos(&p);ScreenToClient(h,&p);if(topHit(p)||shotHit(p)>=0||fbchat::pictureAt(p)){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}}break;
 case WM_COMMAND:{int id=LOWORD(wp);if(id==240){if(HIWORD(wp)==EN_SETFOCUS||HIWORD(wp)==EN_KILLFOCUS)InvalidateRect(h,&box,FALSE);else if(HIWORD(wp)==EN_CHANGE&&GetWindowTextLengthW((HWND)lp)<2)InvalidateRect((HWND)lp,nullptr,TRUE);return 0;}
  if(HIWORD(wp)!=BN_CLICKED)return 0;
  if(id==245)send(h);else if(id==246)pickShotFile(h);else if(id==247)pasteShot(h);else if(id==242){diag=!diag;checkBox(h,242,diag);}
  return 0;}
 case WM_CTLCOLOREDIT:{HDC dc=(HDC)wp;SetTextColor(dc,ink);SetBkColor(dc,bg);static HBRUSH in=CreateSolidBrush(bg);return (LRESULT)in;}
 case WM_DRAWITEM:drawButton((DRAWITEMSTRUCT*)lp);return TRUE;
 case WM_CLOSE:fold(h);return 0;
 case WM_DESTROY:clearShots(chatShots);fbchat::leave();chatWnd=nullptr;return 0;
 }return DefWindowProcW(h,msg,wp,lp);}
LRESULT CALLBACK tabProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){switch(msg){
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{PAINTSTRUCT ps;HDC to=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);HDC dc=CreateCompatibleDC(to);HBITMAP b=CreateCompatibleBitmap(to,r.right,r.bottom);auto o=SelectObject(dc,b);
  if(!copyBackdrop(dc,r,{tabBox.left,tabBox.top})){FillRect(dc,&r,backgroundBrush);}bool open=shown()&&docked;COLORREF f=open?blue:tabHover?well:rowFill;
  roundBox(dc,{r.left,r.top,r.right+20,r.bottom},f,f,20); // rounded on the left, flush with the window's edge
  glyph(dc,0xE8BD,{2,18,r.right,48},iconFont,open||tabHover?RGB(255,255,255):ink);glyph(dc,open?0xE76C:0xE76B,{2,56,r.right,80},smallerFont(iconFont,5),open?RGB(255,255,255):muted);
  if(!open&&unread())painting::circle(dc,{r.right-13,10,r.right-3,20},RGB(255,86,96),CLR_NONE);
  BitBlt(to,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);SelectObject(dc,o);DeleteObject(b);DeleteDC(dc);EndPaint(h,&ps);return 0;}
 case WM_MOUSEMOVE:if(!tabHover){tabHover=true;InvalidateRect(h,nullptr,FALSE);TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);}return 0;
 case WM_MOUSELEAVE:tabHover=false;InvalidateRect(h,nullptr,FALSE);return 0;
 case WM_LBUTTONUP:if(shown()&&docked)fold(chatWnd);else openChat();return 0;
 case WM_NCDESTROY:tab=nullptr;break;
 }return DefWindowProcW(h,msg,wp,lp);}
}
// The tab stands on BlueAsh's right edge from the first message on.
void chatTab(){using namespace chatwin;if(!tab&&win&&(chatWnd||chatExists())){static bool reg=false;if(!reg){WNDCLASSW wc={};wc.lpfnWndProc=tabProc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"BlueAshChatTab";wc.hCursor=LoadCursor(nullptr,IDC_HAND);RegisterClassW(&wc);reg=true;}
  if(!chatWnd&&fbchat::talk.empty())fbchat::loadSaved(); // for the red dot
  tab=CreateWindowExW(0,L"BlueAshChatTab",i18n::text(L"대화 열기"),WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS,tabBox.left,tabBox.top,tabBox.right-tabBox.left,tabBox.bottom-tabBox.top,win,nullptr,GetModuleHandleW(nullptr),nullptr);
  if(tab&&tips){TOOLINFOW tool={};tool.cbSize=TTTOOLINFOW_V2_SIZE;tool.uFlags=TTF_IDISHWND|TTF_SUBCLASS;tool.hwnd=win;tool.uId=(UINT_PTR)tab;tool.lpszText=(LPWSTR)i18n::text(L"BlueAsh와 대화");SendMessageW(tips,TTM_ADDTOOLW,0,(LPARAM)&tool);}}
 else tabPaint();}
// BlueAsh's window moved or went to the tray: the docked talk goes with it.
void chatFollow(bool hidden){if(!chatWnd||!chatwin::docked)return;if(hidden)chatwin::fold(chatWnd,true);else if(!IsIconic(win))chatwin::frame(chatWnd);} // also while Windows hides it with a minimised BlueAsh: it comes back in its place
void chatStatus(const wchar_t* text,bool bad){chatwin::status=text;chatwin::bad=bad;if(chatWnd){RECT r={66,34,chatwin::W,72};InvalidateRect(chatWnd,&r,FALSE);}}
void chatShotsChanged(){chatwin::arrange();chatwin::enable(chatWnd,true);chatStatus(L"",false);InvalidateRect(chatWnd,nullptr,FALSE);fbchat::show(chatWnd,true);}
bool chatExists(){
#ifdef BLUEASH_TT
 return GetEnvironmentVariableW(L"BLUEASH_TT_CHAT",nullptr,0)!=0;
#else
 return GetFileAttributesW((fbchat::folder()+L"\\chat.txt").c_str())!=INVALID_FILE_ATTRIBUTES;
#endif
}
// Asks the relay for the talk. For the 문제·건의 page (no conversation window) only whether there is one: WM_APP+183.
void chatFetch(HWND target){if(target==chatWnd){fbchat::fetch(target);return;}
#ifndef BLUEASH_TT
 if(chatExists()){return;}auto id=installId();if(id.empty()){return;}
 std::thread([target,id]{std::string b;if(relayRequest(L"GET",L"/feedback/thread?id="+id,std::string(),&b)==200&&!chatcore::parse(fbchat::wide(b)).empty()&&fbchat::saveFile(fbchat::folder()+L"\\chat.txt",b))PostMessageW(target,WM_APP+183,0,0);}).detach();
#endif
}
void openChat(){using namespace chatwin;
 if(!chatWnd){static bool reg=false;if(!reg){WNDCLASSW wc={};wc.lpfnWndProc=chatwin::proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"BlueAshChat";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&wc);reg=true;}
  HWND h=CreateWindowExW(WS_EX_APPWINDOW|WS_EX_CONTROLPARENT|WS_EX_LAYERED,L"BlueAshChat",L"BlueAsh",WS_POPUP|WS_MINIMIZEBOX|WS_SYSMENU|WS_CLIPCHILDREN,-3000,0,W,H,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);if(!h){return;}
  for(int big:{0,1})SendMessageW(h,WM_SETICON,big,SendMessageW(win,WM_GETICON,big,0));
  roundCorners(h);COLORREF edge=line;DwmSetWindowAttribute(h,34,&edge,sizeof(edge));chatTab();}
 if(IsWindowVisible(chatWnd)&&(!out||docked)){if(IsIconic(chatWnd))ShowWindow(chatWnd,SW_RESTORE);} // already open where it stands, or still folding: back out from there
 else stand(chatWnd,mainShown());
 unfold(chatWnd);}
