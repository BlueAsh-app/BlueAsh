#pragma once
// The conversation with BlueAsh: what was said, its layout, drawing and scrolling (the window around it is chat_window.h).
// My messages on the right, BlueAsh's answers on the left. The last thread is kept in chat/chat.txt, so it shows at once
// and without a connection. Everything over the network runs on threads and comes back as WM_APP+181 (thread) / +182 (a
// picture arrived).
#include "chat_core.h"
#include <functional>
namespace fbchat {
struct Row{int kind=0;RECT r{};int msg=0,pic=0;std::wstring text,time;}; // kind 0 day, 1 bubble, 2 picture; y from the top of the talk
std::vector<chatcore::Msg> talk;std::vector<Row> rows;std::map<std::wstring,Gdiplus::Bitmap*> thumbs;std::set<std::wstring> asked;
int content=0;double pos=0,goal=0;ULONGLONG lastStep=0;bool busy=false,dragging=false;int dragFrom=0;double dragPos=0;
RECT log={0,0,0,0};int logW=0,logH=0;void place(RECT r){log=r;logW=r.right-r.left;logH=r.bottom-r.top;}
std::wstring folder(){wchar_t d[MAX_PATH]={};SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,d);
#ifdef BLUEASH_TT
 return std::wstring(d)+dataSub()+L"\\chat-test";
#else
 return std::wstring(d)+dataSub()+L"\\chat";
#endif
}
std::wstring wide(const std::string& s){int n=MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0);std::wstring w(n,L'\0');if(n)MultiByteToWideChar(CP_UTF8,0,s.data(),(int)s.size(),&w[0],n);return w;}
bool saveFile(const std::wstring& path,const std::string& bytes){CreateDirectoryW(folder().c_str(),nullptr);HANDLE f=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);if(f==INVALID_HANDLE_VALUE)return false;DWORD n=0;bool ok=WriteFile(f,bytes.data(),(DWORD)bytes.size(),&n,nullptr)&&n==bytes.size();CloseHandle(f);return ok;}
std::string readFile(const std::wstring& path){std::string s;HANDLE f=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);if(f==INVALID_HANDLE_VALUE)return s;DWORD size=GetFileSize(f,nullptr),n=0;if(size&&size<(8u<<20)){s.resize(size);if(!ReadFile(f,&s[0],size,&n,nullptr))n=0;s.resize(n);}CloseHandle(f);return s;}
std::wstring picName(int n,int i){return std::to_wstring(n)+L"-"+std::to_wstring(i)+L".jpg";}
bool loadSaved(){talk=chatcore::parse(wide(readFile(folder()+L"\\chat.txt")));return !talk.empty();}
// The answers shown here count as read: no red dot and no pop-up for them.
void markRead(){auto at=chatcore::lastAnswer(talk);if(!at.empty()&&at>regString(configPath,L"FeedbackReplySeen")){saveString(configPath,L"FeedbackReplySeen",at);InvalidateRect(GetDlgItem(win,87),nullptr,FALSE);}}
void fetch(HWND page){
#ifdef BLUEASH_TT
 (void)page;return; // test copies show the file they were given
#endif
 if(busy){return;}auto id=installId();if(id.empty()){return;}busy=true;
 std::thread([page,id]{auto* body=new std::string;DWORD st=relayRequest(L"GET",L"/feedback/thread?id="+id,std::string(),body);if(!PostMessageW(page,WM_APP+181,st,(LPARAM)body)){delete body;busy=false;}}).detach();}
void askPicture(HWND page,int n,int i){std::wstring name=picName(n,i);if(!asked.insert(name).second)return;auto id=installId();
 std::thread([page,id,n,i,name]{std::wstring path=folder()+L"\\"+name;bool have=GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES;
  if(!have){std::string b;have=relayRequest(L"GET",L"/feedback/picture?id="+id+L"&n="+std::to_wstring(n)+L"&i="+std::to_wstring(i),std::string(),&b)==200&&b.size()>100&&saveFile(path,b);}
  Gdiplus::Bitmap* small=nullptr;if(have){Gdiplus::Bitmap src(path.c_str());if(src.GetLastStatus()==Gdiplus::Ok&&src.GetWidth()>1){const int W=304,H=176;small=new Gdiplus::Bitmap(W,H,PixelFormat32bppPARGB);Gdiplus::Graphics g(small);g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
   double k=std::max((double)W/src.GetWidth(),(double)H/src.GetHeight());int w=(int)(src.GetWidth()*k+.5),h=(int)(src.GetHeight()*k+.5);g.DrawImage(&src,(W-w)/2,(H-h)/2,w,h);}}
  auto* got=new std::pair<std::wstring,Gdiplus::Bitmap*>(name,small);if(!PostMessageW(page,WM_APP+182,0,(LPARAM)got)){delete small;delete got;}}).detach();}
SYSTEMTIME local(const std::wstring& iso){int y=2026,mo=1,d=1,h=0,mi=0;swscanf(iso.c_str(),L"%d-%d-%dT%d:%d",&y,&mo,&d,&h,&mi);SYSTEMTIME u={(WORD)y,(WORD)mo,0,(WORD)d,(WORD)h,(WORD)mi,0,0},l;if(!SystemTimeToTzSpecificLocalTime(nullptr,&u,&l))l=u;return l;}
std::wstring clock(const SYSTEMTIME& t){wchar_t s[64]={};GetTimeFormatEx(i18n::languageCode().c_str(),TIME_NOSECONDS,&t,nullptr,s,64);return s;}
std::wstring day(const SYSTEMTIME& t){wchar_t s[128]={};GetDateFormatEx(i18n::languageCode().c_str(),DATE_LONGDATE,&t,nullptr,s,128,nullptr);return s;}
// Someone's own words: drawn as written, never looked up as interface text.
void raw(HDC dc,const std::wstring& t,RECT r,HFONT f,COLORREF c,UINT flags){auto o=SelectObject(dc,f);SetTextColor(dc,c);SetBkMode(dc,TRANSPARENT);DrawTextW(dc,t.c_str(),-1,&r,flags|DT_NOPREFIX);SelectObject(dc,o);}
void layout(HDC dc){rows.clear();int y=14;std::wstring shown;const int most=logW*70/100;
 for(int i=0;i<(int)talk.size();i++){auto& m=talk[i];SYSTEMTIME t=local(m.at);std::wstring d=day(t);
  if(d!=shown){shown=d;Row r;r.kind=0;r.text=d;r.r={0,y,logW,y+26};rows.push_back(r);y+=40;}
  std::wstring time=m.pending?std::wstring(i18n::text(L"보내는 중…")):clock(t);
  if(!m.text.empty()){auto o=SelectObject(dc,font);std::wstring w=wrapWords(dc,m.text,most-34);RECT q={0,0,most-32,0};DrawTextW(dc,w.c_str(),-1,&q,DT_CALCRECT|DT_WORDBREAK|DT_EDITCONTROL|DT_NOPREFIX);SelectObject(dc,o);
   int bw=std::min<int>(most,q.right+34),bh=q.bottom+22;Row r;r.kind=1;r.msg=i;r.text=w;r.time=m.pics?L"":time;int x=m.mine?logW-22-bw:14;r.r={x,y,x+bw,y+bh};rows.push_back(r);y+=bh+8;}
  for(int p=0;p<m.pics;p++){Row r;r.kind=2;r.msg=i;r.pic=p;int inRow=std::min(2,m.pics-p/2*2),x=(m.mine?logW-22-inRow*158+6:14)+p%2*158;r.r={x,y,x+152,y+88};bool end=p==m.pics-1;if(end)r.time=time;rows.push_back(r);if(end)y+=118;else if(p%2)y+=94;} // two in a row, the time under the last
  y+=i+1<(int)talk.size()&&talk[i+1].mine!=m.mine?10:0;}
 content=y+6;}
double deepest(){return std::max(0,content-logH);}
RECT thumb(){int track=logH-8,h=std::max(36,track*logH/std::max(1,content)),y=4+(int)((track-h)*pos/std::max(1.0,deepest()));return {logW-9,y,logW-3,y+h};}
// Drawn off screen in its own small bitmap and copied once: also what every frame of the scrolling paints, nothing else.
void paint(HDC target){HDC dc=CreateCompatibleDC(target);HBITMAP bm=CreateCompatibleBitmap(target,logW,logH);auto ob=SelectObject(dc,bm);RECT all={0,0,logW,logH};FillRect(dc,&all,panelBrush);int off=(int)std::lround(pos);
 for(auto& q:rows){RECT r=q.r;OffsetRect(&r,0,-off);if(r.bottom<-20||r.top>logH+20)continue;
  if(q.kind==0){auto o=SelectObject(dc,captionFont);SIZE z{};GetTextExtentPoint32W(dc,q.text.c_str(),(int)q.text.size(),&z);SelectObject(dc,o);int w=z.cx+28;RECT p={(logW-w)/2,r.top,(logW+w)/2,r.bottom};roundBox(dc,p,bg,bg,26);raw(dc,q.text,p,captionFont,muted,DT_CENTER|DT_VCENTER|DT_SINGLELINE);continue;}
  bool mine=talk[q.msg].mine,wait=talk[q.msg].pending;
  if(q.kind==1){COLORREF f=mine?(wait?painting::mixColor(panel,blue,.55):blue):well;roundBox(dc,r,f,f,28);raw(dc,q.text,{r.left+16,r.top+10,r.right-10,r.bottom-4},font,mine?RGB(255,255,255):ink,DT_LEFT|DT_WORDBREAK|DT_EDITCONTROL);}
  else{auto it=thumbs.find(picName(talk[q.msg].n,q.pic));if(it!=thumbs.end()&&it->second&&painting::token){Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);Gdiplus::GraphicsPath p;painting::path(p,r,20);g.SetClip(&p);g.DrawImage(it->second,(INT)r.left,(INT)r.top,(INT)(r.right-r.left),(INT)(r.bottom-r.top));g.ResetClip();Gdiplus::Pen e(painting::color(line),1.f);g.DrawPath(&e,&p);}
   else{roundBox(dc,r,well,line,20);glyph(dc,0xEB9F,r,iconFont,muted);}}
  if(!q.time.empty()&&q.kind==2)raw(dc,q.time,{14,r.bottom+3,logW-22,r.bottom+22},captionFont,muted,(mine?DT_RIGHT:DT_LEFT)|DT_VCENTER|DT_SINGLELINE);
  else if(!q.time.empty())raw(dc,q.time,mine?RECT{r.left-150,r.bottom-20,r.left-8,r.bottom-1}:RECT{r.right+8,r.bottom-20,r.right+150,r.bottom-1},captionFont,muted,(mine?DT_RIGHT:DT_LEFT)|DT_BOTTOM|DT_SINGLELINE);}
 if(content>logH){RECT t=thumb();COLORREF c=dragging?RGB(120,150,220):RGB(62,86,140);roundBox(dc,t,c,c,6);}
 BitBlt(target,log.left,log.top,logW,logH,dc,0,0,SRCCOPY);SelectObject(dc,ob);DeleteObject(bm);DeleteDC(dc);}
void draw(HWND page){HDC dc=dpi::getDC(page);paint(dc);ReleaseDC(page,dc);}
void scrollTo(HWND page,double to,bool now=false){goal=std::clamp(to,0.0,deepest());if(now){pos=goal;KillTimer(page,3);draw(page);}else{lastStep=GetTickCount64();SetTimer(page,3,10,nullptr);}}
void step(HWND page){ULONGLONG t=GetTickCount64();double k=1-std::exp(-(double)(t-lastStep)/70.0);lastStep=t;pos+=(goal-pos)*k;if(std::fabs(goal-pos)<.6){pos=goal;KillTimer(page,3);}draw(page);}
// New contents: stays where the reader is, except at the end of the talk, which it keeps showing.
void show(HWND page,bool toEnd=false){bool end=toEnd||rows.empty()||goal>=deepest()-24;bool first=rows.empty();HDC dc=dpi::getDC(page);layout(dc);ReleaseDC(page,dc);
 for(auto& m:talk)if(!m.pending)for(int i=0;i<m.pics;i++)askPicture(page,m.n,i);
 if(end)scrollTo(page,deepest(),first||!IsWindowVisible(page));else{pos=goal=std::clamp(goal,0.0,deepest());draw(page);}}
// The relay's answer to fetch(). True when the talk changed (or there is one for the first time).
bool arrived(DWORD status,const std::string& body){busy=false;if(status!=200)return false;auto got=chatcore::merge(talk,chatcore::parse(wide(body)));
 bool same=got.size()==talk.size();for(size_t i=0;same&&i<got.size();i++)same=got[i].at==talk[i].at&&got[i].n==talk[i].n&&got[i].text==talk[i].text&&got[i].pics==talk[i].pics;if(same)return false;talk=got;saveFile(folder()+L"\\chat.txt",body);return true;}
const Row* pictureAt(POINT p){for(auto& q:rows)if(q.kind==2){RECT r=q.r;OffsetRect(&r,log.left,log.top-(int)std::lround(pos));if(PtInRect(&log,p)&&PtInRect(&r,p))return &q;}return nullptr;}
void openPicture(const Row& q){std::wstring f=folder()+L"\\"+picName(talk[q.msg].n,q.pic);if(GetFileAttributesW(f.c_str())!=INVALID_FILE_ATTRIBUTES)ShellExecuteW(win,L"open",f.c_str(),nullptr,nullptr,SW_SHOWNORMAL);}
void leave(){for(auto& t:thumbs)delete t.second;thumbs.clear();asked.clear();rows.clear();pos=goal=0;content=0;busy=false;dragging=false;}
}
