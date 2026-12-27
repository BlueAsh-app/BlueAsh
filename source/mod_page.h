#pragma once
// 모드 번역 (page 16, the third card on 게임 도우미): the PC games with mods (store records, as on the profile list),
// a banner of the chosen game (‹ › to the next one), its mods in a scrolling list, what the pressed mod is (mod_about.h), and 모드 자동번역 /
// 원본으로 되돌리기, with ‹ 게임 도우미 at the bottom left. Finding mods, translating and restoring run on threads (mod_translate.h); the page only draws what they
// left in the globals below. Everything is drawn here (no static labels) into one off-screen picture per paint.
#include <mutex>
#include <atomic>
#include "mod_translate.h"
#include "local_ai.h"
#include "mod_about.h"
#include <wincodec.h>
namespace modui {
struct Row {dlsslib::Game g;std::vector<modtr::Mod> mods;int ready=0,lines=0,done=0,native=0;};
std::vector<Row> rows;bool scanning=false,busy=false;HWND page=nullptr;
std::mutex lock;std::vector<Row>* pending=nullptr; // a finished scan waiting for the page
int pick=0,modScroll=0,hoverGame=-1,hoverMod=-1;bool barHover=false,barDrag=false;int barGrab=0;double shownK=0;
// While translating: 0 gathering, 1 fetching the AI translator (MB), 2 starting it, 3 translating (lines).
std::atomic<int> phase{0},dlDone{0},dlTotal{0},doneN{0},totalN{0};std::atomic<bool> needDl{false};std::wstring note;COLORREF noteColor=0;
const RECT banner={36,20,816,138},refreshRect={772,28,806,62},list={36,150,456,544},card={468,150,816,544};const int rowH=54;
std::wstring store(){wchar_t d[MAX_PATH]={};SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,d);std::wstring r=std::wstring(d)+dataSub();CreateDirectoryW(r.c_str(),nullptr);r+=L"\\mod-translate";CreateDirectoryW(r.c_str(),nullptr);return r;}
int target(){return modtr::uiIndex(i18n::languageCode());}
void count(Row& r,const std::vector<modtr::Record>& recs){r.ready=r.lines=r.done=r.native=0;std::wstring lang=modtr::langs()[std::max(0,target())].ui;
    for(auto& m:r.mods){m.done=modtr::translatedFiles(m,recs,lang);if(m.strings){r.ready++;r.lines+=m.strings;}if(m.done)r.done++;if(m.native)r.native++;}}
// The games and their mods, on a thread. Games without mods are left out; those with something to translate come first.
void scan(){if(scanning)return;scanning=true;std::wstring* folders=new std::wstring(regString(configPath,L"DlssFolders"));
    HANDLE t=CreateThread(nullptr,0,[](LPVOID p)->DWORD{SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);std::unique_ptr<std::wstring> f((std::wstring*)p);
        auto* out=new std::vector<Row>;int tg=target();auto recs=modtr::records(store());auto fin=modtr::finishedIn(recs,tg>0?modtr::langs()[tg].ui:L"");
        for(auto& g:dlsslib::scan(*f,false)){if(g.v.status==dlss::Status::Blocked){continue;}Row r;r.g=g;r.mods=modtr::find(g.e.dir);if(r.mods.empty()){continue;}
            for(auto& m:r.mods){modtr::plan(m,tg,fin);}count(r,recs);
            auto rank=[](const modtr::Mod& m){return m.strings?0:m.done?1:m.native?2:3;};std::stable_sort(r.mods.begin(),r.mods.end(),[&](const modtr::Mod& a,const modtr::Mod& b){return rank(a)<rank(b);}); // what can be translated first
            out->push_back(std::move(r));}
        std::stable_sort(out->begin(),out->end(),[](const Row& a,const Row& b){if((a.ready>0)!=(b.ready>0)){return a.ready>0;}return _wcsicmp(a.g.e.name.c_str(),b.g.e.name.c_str())<0;});
        {std::lock_guard<std::mutex> g(lock);delete pending;pending=out;}if(page)PostMessageW(page,WM_APP+202,0,0);return 0;},folders,0,nullptr);
    if(t)CloseHandle(t);else{delete folders;scanning=false;}}
Row* chosen(){return pick>=0&&pick<(int)rows.size()?&rows[pick]:nullptr;}
int listHeight(){Row* r=chosen();return r?(int)r->mods.size()*rowH:0;}
void clampScroll(){int maxM=std::max(0,listHeight()-(int)(list.bottom-list.top-12));modScroll=std::clamp(modScroll,0,maxM);}
void buttons(){Row* r=chosen();EnableWindow(GetDlgItem(page,261),!busy&&!scanning&&r&&r->ready>0&&target()>0);EnableWindow(GetDlgItem(page,260),!busy&&r&&r->done>0);}
void setNote(const std::wstring& s,COLORREF c){note=s;noteColor=c;if(page)InvalidateRect(page,nullptr,FALSE);}
std::wstring fmt(const wchar_t* key,int a,int b=0){wchar_t s[512];swprintf(s,512,i18n::text(key),a,b);return s;}
std::wstring gameName(const Row& r){return r.g.e.name.empty()?r.g.e.dir.substr(r.g.e.dir.find_last_of(L'\\')+1):r.g.e.name;}
// ---- What the pressed mod is. One thread, started at the first press: the mod's own files at once, then Nexus (kept in store\about), then
// the translation when the AI translator is on this PC and no game runs. Its server stays up a minute for the next mod.
struct Shown {int gen=0;std::wstring title,text,author,link;std::vector<int> changes;std::unique_ptr<Gdiplus::Bitmap> pic;bool loading=false;};
struct Ask {int gen=0;modtr::Mod mod;std::wstring game,dir;};
Shown about;int modPick=-1,askGen=0;std::mutex askLock;std::unique_ptr<Ask> askNext;HANDLE askEvent=nullptr;std::atomic<bool> askRunning{false},pageBusy{false};
// The mod's picture, at most 900 wide. Nexus sends WebP, which GDI+ cannot read: Windows' own image codecs can. Needs COM on this thread.
std::unique_ptr<Gdiplus::Bitmap> picture(const std::wstring& f){std::unique_ptr<Gdiplus::Bitmap> out;IWICImagingFactory* w=nullptr;IWICBitmapDecoder* d=nullptr;IWICBitmapFrameDecode* fr=nullptr;IWICBitmapScaler* sc=nullptr;IWICFormatConverter* cv=nullptr;UINT x=0,y=0;
    if(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_IWICImagingFactory,(void**)&w))&&SUCCEEDED(w->CreateDecoderFromFilename(f.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&d))&&SUCCEEDED(d->GetFrame(0,&fr))&&SUCCEEDED(fr->GetSize(&x,&y))&&x>8&&y>8&&x<20000&&y<20000){
        double k=std::min(1.0,900.0/x);UINT W=std::max(1u,(UINT)(x*k)),H=std::max(1u,(UINT)(y*k));
        if(H<4000&&SUCCEEDED(w->CreateBitmapScaler(&sc))&&SUCCEEDED(sc->Initialize(fr,W,H,WICBitmapInterpolationModeFant))&&SUCCEEDED(w->CreateFormatConverter(&cv))&&SUCCEEDED(cv->Initialize(sc,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))){
            out.reset(new Gdiplus::Bitmap((INT)W,(INT)H,PixelFormat32bppPARGB));Gdiplus::BitmapData b;Gdiplus::Rect all(0,0,(INT)W,(INT)H);bool ok=out->LockBits(&all,Gdiplus::ImageLockModeWrite,PixelFormat32bppPARGB,&b)==Gdiplus::Ok;
            if(ok){ok=SUCCEEDED(cv->CopyPixels(nullptr,(UINT)b.Stride,(UINT)b.Stride*H,(BYTE*)b.Scan0));out->UnlockBits(&b);}if(!ok)out.reset();}}
    for(IUnknown* u:std::initializer_list<IUnknown*>{cv,sc,fr,d,w}){if(u)u->Release();}return out;}
void aboutThread(){localai::Server s;ULONGLONG used=0;CoInitializeEx(nullptr,COINIT_MULTITHREADED);std::wstring dir=store()+L"\\about";CreateDirectoryW(dir.c_str(),nullptr);
    for(;;){bool woke=WaitForSingleObject(askEvent,1000)==WAIT_OBJECT_0;if(s.proc&&(!page||GetTickCount64()-used>60000)){localai::stop(s);}if(!woke)continue;std::unique_ptr<Ask> a;{std::lock_guard<std::mutex> g(askLock);a=std::move(askNext);}if(!a)continue;
        auto newer=[&]{std::lock_guard<std::mutex> g(askLock);return askNext!=nullptr||!page;};auto send=[&](Shown* x){HWND p=page;if(!p||!PostMessageW(p,WM_APP+209,(WPARAM)a->gen,(LPARAM)x))delete x;};
        std::wstring dom=modabout::domain(a->mod.store),id=modabout::nexusId(a->mod.source),own=modabout::ownText(a->mod),lang=i18n::languageCode();modabout::Info n;std::wstring key=dir+L"\\"+dom+L"-"+id;bool web=betaChannel()&&!dom.empty()&&!id.empty(); /* asking Nexus: the developer's PC only until Nexus agrees to a public app without a key */
        auto make=[&](const std::wstring& text,bool loading){auto* x=new Shown;x->gen=a->gen;x->title=n.title.empty()?a->mod.name:n.title;x->text=text;x->author=n.author;x->link=modabout::link(dom,id);x->changes=modabout::changes(a->mod);x->loading=loading;
            if(!n.picture.empty())x->pic=picture(key+L".img");
            return x;};
        send(make(own,web));if(web){std::string b;std::wstring t;if(!modtr::readBytes(key+L".json",b,1u<<20)||!modtr::fromUtf8(b,t)||!modabout::parse(t).ok){b=modabout::ask(dom,id,appVersion);if(modtr::fromUtf8(b,t)&&modabout::parse(t).ok)modtr::writeBytes(key+L".json",b);else t.clear();}
            n=modabout::parse(t);if(n.ok&&!n.picture.empty()&&!modtr::exists(key+L".img")&&!dlssopti::download(n.picture,key+L".img",12u<<20).empty())DeleteFileW((key+L".img").c_str());}
        if(newer()){continue;}std::wstring text=n.summary.empty()?own:n.summary,done;
        bool foreign=lang!=L"en"&&!text.empty();for(wchar_t c:text)if(modtr::foreignScript(c)){foreign=false;break;}
        std::wstring keep=(web?key:dir+L"\\own-"+std::to_wstring(std::hash<std::wstring>()(text)))+L"."+lang+L".txt";
        if(foreign){std::string b;if(modtr::readBytes(keep,b,1u<<20)&&modtr::fromUtf8(b,done)&&!done.empty()){text=done;foreign=false;}}
        bool can=foreign&&!pageBusy&&localai::fileSize(localai::modelPath())==localai::modelSize&&!dlssui::gameRuns();send(make(text,can));if(!can)continue;
        if(!s.proc&&localai::start(s,[&]{return !page||pageBusy.load();})){continue;}used=GetTickCount64();std::vector<std::wstring> out;
        if(modtr::arrayOf(localai::chat(s,modtr::instructions(a->game,lang,modtr::wordsIn(modtr::gameWords(a->dir,modtr::langs()[std::max(0,target())].w3),{text})),modtr::jsonArray({text})),1,out)&&!out[0].empty()){text=out[0];modtr::writeBytes(keep,modtr::utf8(text));}
        used=GetTickCount64();if(pageBusy){localai::stop(s);}if(!newer())send(make(text,false));}}
void showMod(int i){Row* r=chosen();modPick=i;about=Shown();if(r&&i>=0&&i<(int)r->mods.size()){about.gen=++askGen;about.title=r->mods[i].name;about.changes=modabout::changes(r->mods[i]);about.loading=true;{std::lock_guard<std::mutex> g(askLock);askNext.reset(new Ask{askGen,r->mods[i],gameName(*r),r->g.e.dir});}
        if(!askEvent){askEvent=CreateEventW(nullptr,FALSE,FALSE,nullptr);}if(!askRunning.exchange(true)){try{std::thread(aboutThread).detach();}catch(...){askRunning=false;about.loading=false;}}SetEvent(askEvent);SetTimer(page,6,40,nullptr);}
    ShowWindow(GetDlgItem(page,263),SW_HIDE);InvalidateRect(page,nullptr,FALSE);}
void showGame(int i){if(rows.empty()||busy)return;int n=(int)rows.size();pick=(i%n+n)%n;modScroll=0;note.clear();clampScroll();buttons();showMod(-1);}
// 다시 찾기: the icon by the game count turns once on a click (0.7 s, eased) and keeps turning while the scan runs.
bool refreshHover=false;ULONGLONG spinAt=0;
double spinAngle(){if(!spinAt){return 0;}double t=(GetTickCount64()-spinAt)/700.0;if(t<1){double u=1-t;return 360*(1-u*u*u);}return scanning?360*(t-1-(int)(t-1)):0;}
void rescan(){if(busy||scanning||!page)return;spinAt=GetTickCount64();note.clear();scan();SetTimer(page,5,15,nullptr);SetTimer(page,4,40,nullptr);}
void repaint(){if(page)PostMessageW(page,WM_APP+203,0,0);}
// On a thread: the game's own words (The Witcher 3), then the AI translator started on the first batch that needs it
// (fetched first if missing) and stopped at the end. A batch whose answer is not a matching array goes line by line.
void translate(){Row* r=chosen();if(!r||busy)return;busy=true;pageBusy=true;phase=0;doneN=0;totalN=0;shownK=0;needDl=localai::fileSize(localai::modelPath())!=localai::modelSize;setNote(L"",0);buttons();SetTimer(page,4,16,nullptr);
    struct Job {std::vector<modtr::Mod> mods;int tg;std::wstring game,dir;};auto* job=new Job{r->mods,target(),gameName(*r),r->g.e.dir};
    HANDLE t=CreateThread(nullptr,0,[](LPVOID p)->DWORD{std::unique_ptr<Job> j((Job*)p);const std::wstring ui=modtr::langs()[j->tg].ui;
        auto dict=modtr::gameWords(j->dir,modtr::langs()[j->tg].w3);localai::Server s;int failed=0;bool started=false;
        auto send=[&](const std::vector<std::wstring>& in,std::vector<std::wstring>& out)->int{
            if(!started){started=true;phase=1;failed=localai::ensure([](ULONGLONG b,ULONGLONG t){dlDone=(int)(b>>20);dlTotal=(int)(t>>20);repaint();});
                if(!failed){phase=2;repaint();failed=localai::start(s);}if(!failed){phase=3;}repaint();}
            if(failed){return failed;}
            std::wstring task=modtr::instructions(j->game,ui,modtr::wordsIn(dict,in));
            if(modtr::arrayOf(localai::chat(s,task,modtr::jsonArray(in)),in.size(),out)){return 0;}
            out.assign(in.size(),L"");bool any=false;
            for(size_t i=0;i<in.size();i++){std::vector<std::wstring> one;std::wstring a=localai::chat(s,task,modtr::jsonArray({in[i]}));if(!a.empty()){any=true;}if(modtr::arrayOf(a,1,one)){out[i]=one[0];}}
            return any?0:(int)localai::Start;};
        auto o=modtr::translate(j->mods,j->tg,store(),send,[](int d,int n){doneN=d;totalN=n;repaint();},&dict);localai::stop(s);
        auto* res=new modtr::Outcome(o);if(!page||!PostMessageW(page,WM_APP+204,0,(LPARAM)res)){delete res;busy=false;pageBusy=false;}return 0;},job,0,nullptr);
    if(t)CloseHandle(t);else{delete job;busy=false;pageBusy=false;buttons();}}
void restore(){Row* r=chosen();if(!r||busy)return;
    if(MessageBoxW(win,i18n::text(L"이 게임에서 번역한 모드 파일을 원래대로 되돌릴까요?"),i18n::text(L"모드 번역"),MB_YESNO|MB_ICONQUESTION)!=IDYES)return;
    busy=true;buttons();auto* mods=new std::vector<modtr::Mod>(r->mods);
    HANDLE t=CreateThread(nullptr,0,[](LPVOID p)->DWORD{std::unique_ptr<std::vector<modtr::Mod>> m((std::vector<modtr::Mod>*)p);auto back=modtr::restoreAll(*m,store());
        if(!page||!PostMessageW(page,WM_APP+205,(WPARAM)back.first,(LPARAM)back.second)){busy=false;}return 0;},mods,0,nullptr);
    if(t)CloseHandle(t);else{delete mods;busy=false;buttons();}}
// One percentage for the whole run (fetching the translator, if needed, is its first 30 %, starting it the next 2 %, the
// lines the rest).
double progress(){int base=needDl?32:2;double k=0;
    if(phase==1)k=dlTotal>0?.30*dlDone/dlTotal:0;else if(phase==2)k=(base-2)/100.0;else if(phase==3)k=(base+(100-base)*(totalN>0?(double)doneN/totalN:1.0))/100.0;return std::clamp(k,0.0,1.0);}
// While translating, 모드 자동번역 itself is the progress bar: a cobalt fill growing from the left with a slow light sweep,
// and the percentage in the middle. Drawn over the button's own picture off screen, then copied in one go.
void drawProgress(DRAWITEMSTRUCT* ds){RECT r=ds->rcItem;int w=r.right-r.left,hh=r.bottom-r.top;if(w<=0||hh<=0)return;
    HDC mem=CreateCompatibleDC(ds->hDC);HBITMAP bmp=CreateCompatibleBitmap(ds->hDC,r.right,r.bottom);auto old=SelectObject(mem,bmp);DRAWITEMSTRUCT copy=*ds;copy.hDC=mem;drawButtonTo(&copy);
    if(painting::token){Gdiplus::Graphics g(mem);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);Gdiplus::GraphicsPath p;painting::path(p,r,14);
        Gdiplus::SolidBrush track(painting::color(RGB(19,32,68)));g.FillPath(&track,&p);g.SetClip(&p);
        float fw=(float)(w*shownK);if(fw>1){Gdiplus::RectF fill((float)r.left,(float)r.top,fw,(float)hh);
            Gdiplus::LinearGradientBrush b(Gdiplus::PointF((float)r.left-1,0),Gdiplus::PointF((float)r.left+std::max(fw,2.f)+1,0),painting::color(RGB(30,82,226)),painting::color(RGB(74,140,255)));g.FillRectangle(&b,fill);
            // the sweep: a soft light band crossing the filled part every 1.6 s
            float t=(GetTickCount64()%1600)/1600.f,cx=r.left-70+(fw+140)*t;Gdiplus::RectF band(cx-70,(float)r.top,140,(float)hh);
            Gdiplus::LinearGradientBrush sh(Gdiplus::PointF(cx-71,0),Gdiplus::PointF(cx+71,0),Gdiplus::Color(0,255,255,255),Gdiplus::Color(0,255,255,255));Gdiplus::Color cs[3]={Gdiplus::Color(0,255,255,255),Gdiplus::Color(46,255,255,255),Gdiplus::Color(0,255,255,255)};Gdiplus::REAL ps[3]={0,.5f,1};sh.SetInterpolationColors(cs,ps,3);
            Gdiplus::Region keep(fill);g.SetClip(&keep,Gdiplus::CombineModeIntersect);g.FillRectangle(&sh,band);
            // a bright edge where the fill ends
            Gdiplus::SolidBrush edge(Gdiplus::Color(150,170,205,255));if(shownK<.995)g.FillRectangle(&edge,(float)r.left+fw-2,(float)r.top,2.f,(float)hh);}
        g.ResetClip();Gdiplus::Pen pen(painting::color(RGB(58,96,190)),1.f);g.DrawPath(&pen,&p);}
    textAt(mem,std::to_wstring((int)std::lround(shownK*100))+L"%",r,boldFont,ink,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    BitBlt(ds->hDC,r.left,r.top,w,hh,mem,r.left,r.top,SRCCOPY);SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);}
// The mod list's scroll bar (design coordinates): where its thumb is, and the scroll for a thumb top.
bool barRect(RECT& t){int total=listHeight(),view=list.bottom-list.top-12;if(total<=view)return false;int bar=std::max(40,view*view/total),y=list.top+6+(view-bar)*modScroll/std::max(1,total-view);t={list.right-16,y,list.right-1,y+bar};return true;}
void scrollToBar(int top){int total=listHeight(),view=list.bottom-list.top-12,bar=std::max(40,view*view/total);modScroll=(int)std::lround(std::clamp((top-list.top-6)/(double)std::max(1,view-bar),0.0,1.0)*(total-view));clampScroll();}
RECT arrowRect(int side){return side<0?RECT{690,96,722,128}:RECT{774,96,806,128};}
int gameAt(int x,int y){if(rows.size()<2||busy)return -1;for(int s:{-1,1}){RECT a=arrowRect(s);if(x>=a.left&&x<a.right&&y>=a.top&&y<a.bottom)return s<0?0:1;}return -1;} // 0 / 1: the arrows on the banner
int modAt(int x,int y){Row* r=chosen();if(!r||x<list.left||x>=list.right||y<list.top+6||y>=list.bottom-6){return -1;}int i=(y-list.top-6+modScroll)/rowH;return i<(int)r->mods.size()?i:-1;}
// Clipped to a rectangle.
struct Clip {HDC dc;Clip(HDC d,RECT r):dc(d){SaveDC(dc);IntersectClipRect(dc,r.left,r.top,r.right,r.bottom);}~Clip(){RestoreDC(dc,-1);}};
const wchar_t* changeName(int k){const wchar_t* n[]={L"그림·텍스처",L"3D 모델",L"게임 동작",L"소리·음성",L"메뉴·대사 글",L"설정 파일",L"게임 데이터"};return n[k];}
void paintAbout(HDC dc){UINT one=DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS;roundBox(dc,card,rowFill,line,18);int x=card.left+18,w=card.right-18,y=card.top+16;
    if(modPick<0){RECT t={(x+w)/2-30,card.top+118,(x+w)/2+30,card.top+178};COLORREF b=painting::mixColor(rowFill,blue,.18);roundBox(dc,t,b,b,20);glyph(dc,0xE8C1,t,tileFont,RGB(130,170,255));textAt(dc,i18n::text(L"모드를 누르면 어떤 모드인지 보여 드립니다"),{x+10,card.top+194,w-10,card.top+250},smallFont,muted,DT_CENTER|DT_WORDBREAK);return;}
    UINT wrap=DT_LEFT|DT_WORDBREAK|DT_END_ELLIPSIS;int foot=card.bottom-14-(about.link.empty()?0:52);
    // At the bottom: what the files change, one row (the kinds that do not fit are counted).
    std::vector<int> kinds;for(int k=0;k<(int)about.changes.size();k++)if(about.changes[k])kinds.push_back(k);int cy=foot;
    if(!kinds.empty()){cy=foot-52;textAt(dc,i18n::text(L"이 모드가 바꾸는 것"),{x,cy,w,cy+20},captionFont,muted,one);int cx=x;for(size_t i=0;i<kinds.size();i++){std::wstring s=i18n::text(changeName(kinds[i]));int cw=textWidth(dc,captionFont,s.c_str())+18,left=(int)(kinds.size()-i);bool last=left==1;
            if(cx+cw>w-(last?0:36)){s=L"+"+std::to_wstring(left);cw=32;last=true;i=kinds.size();}RECT q={cx,cy+23,cx+cw,cy+47};COLORREF b=painting::mixColor(rowFill,RGB(150,180,255),.12);roundBox(dc,q,b,b,12);textAt(dc,s,q,captionFont,RGB(176,200,255),DT_CENTER|DT_VCENTER|DT_SINGLELINE);cx+=cw+6;}}
    // The picture gets what the words leave.
    int need=0;{auto of=SelectObject(dc,smallFont);std::wstring s=about.text.empty()?i18n::text(L"모드 파일에서 설명을 찾지 못했습니다."):about.text,wr=wrapWords(dc,s,w-x);RECT m={0,0,w-x,0};DrawTextW(dc,wr.c_str(),-1,&m,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);SelectObject(dc,of);need=std::max<int>(m.bottom,about.loading?60:0);}
    if(about.pic){int h=std::clamp(cy-10-need-52-14-(int)card.top-12,84,164);RECT p={card.left+12,card.top+12,card.right-12,card.top+12+h};painting::art(dc,p,about.pic.get(),14,.4f);y=p.bottom+12;}
    textAt(dc,about.title,{x,y,w,y+26},sectionFont,ink,one);y+=28;
    if(!about.author.empty()){wchar_t b[256];swprintf(b,256,i18n::text(L"만든 사람 %ls"),about.author.c_str());textAt(dc,b,{x,y,w,y+18},captionFont,muted,one);y+=24;}else y+=4;
    if(about.text.empty()){if(about.loading)for(int i=0;i<4;i++)painting::skeleton(dc,{x,y+4+i*24,i==3?(x+w)/2:w,y+18+i*24},6,x,w,RGB(26,43,94),RGB(50,74,132));else textAt(dc,i18n::text(L"모드 파일에서 설명을 찾지 못했습니다."),{x,y,w,cy-8},smallFont,muted,wrap);}
    else textAt(dc,about.text,{x,y,w,cy-8},smallFont,mint,wrap);}
void paint(HDC dc){UINT one=DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS;int tg=target();Row* r=chosen();
    // The game: its cover fades in from the right, the name and the counts on the left.
    if(!r&&scanning)painting::skeleton(dc,banner,22,36,816,rowFill,RGB(37,62,135));
    else{auto* art=r?dlssui::coverFor(r->g):nullptr;if(!art||!painting::hero(dc,banner,art,nullptr,true,rowFill,line))roundBox(dc,banner,rowFill,line,22);
        if(!r)textAt(dc,i18n::text(L"모드가 설치된 게임을 찾지 못했습니다."),banner,font,muted,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        else{textAt(dc,gameName(*r),{58,38,560,74},cardFont,ink,one);int x=58;auto pill=[&](const std::wstring& t,COLORREF c){SIZE z={};auto of=SelectObject(dc,smallBold);GetTextExtentPoint32W(dc,t.c_str(),(int)t.size(),&z);SelectObject(dc,of);RECT q={x,86,x+z.cx+24,114};COLORREF b=painting::mixColor(rowFill,c,.18);roundBox(dc,q,b,b,14);textAt(dc,t,q,smallBold,c,DT_CENTER|DT_VCENTER|DT_SINGLELINE);x=q.right+8;};
            pill(fmt(L"모드 %d개",(int)r->mods.size()),RGB(176,196,236));if(r->ready)pill(fmt(L"번역할 문장 %d개",r->lines),RGB(130,170,255));if(r->done)pill(L"\x2713 "+std::wstring(i18n::text(L"번역됨"))+L" "+std::to_wstring(r->done),RGB(96,210,150));
            if(rows.size()>1){for(int s:{-1,1}){RECT a=arrowRect(s);bool hv=hoverGame==(s<0?0:1);painting::glass(dc,a,16,hv?230:170);glyph(dc,s<0?0xE76B:0xE76C,a,smallerFont(iconFont,4),ink);}RECT m={722,96,774,128};textAt(dc,std::to_wstring(pick+1)+L" / "+std::to_wstring(rows.size()),m,smallBold,ink,DT_CENTER|DT_VCENTER|DT_SINGLELINE);}}
        RECT b=refreshRect;bool live=spinAt||scanning;painting::glass(dc,b,16,refreshHover&&!busy?230:150);COLORREF ic=busy?RGB(100,116,150):live?RGB(130,170,255):ink;double deg=spinAngle();
        if(deg!=0){RECT s=b;double a=deg*3.14159265358979/180,c=std::cos(a),n=std::sin(a),cx=(s.left+s.right)/2.0,cy=(s.top+s.bottom)/2.0;int mode=SetGraphicsMode(dc,GM_ADVANCED);XFORM keep={};GetWorldTransform(dc,&keep); /* keep the display scale (dpi.h): rotate inside it */
            XFORM x={(FLOAT)c,(FLOAT)n,(FLOAT)-n,(FLOAT)c,(FLOAT)(cx-cx*c+cy*n),(FLOAT)(cy-cx*n-cy*c)};ModifyWorldTransform(dc,&x,MWT_LEFTMULTIPLY);glyph(dc,0xE72C,b,smallerFont(iconFont,2),ic);SetWorldTransform(dc,&keep);SetGraphicsMode(dc,mode);}
        else glyph(dc,0xE72C,b,smallerFont(iconFont,2),ic);}
    roundBox(dc,list,rowFill,line,18);
    if(r){Clip c(dc,{list.left+1,list.top+8,list.right-1,list.bottom-8});
        for(int i=0;i<(int)r->mods.size();i++){int y=list.top+8+i*rowH-modScroll;if(y+rowH<list.top||y>list.bottom){continue;}auto& m=r->mods[i];RECT row={list.left+10,y,list.right-14,y+rowH-6};bool on=i==modPick;
            COLORREF f=on?tint:painting::mixColor(rowFill,RGB(150,180,255),i==hoverMod?.10:.045);roundBox(dc,row,f,on?blue:f,16);
            std::wstring st;COLORREF sc=muted;wchar_t g=0xE8B7;if(m.strings&&tg>0){st=fmt(L"번역할 문장 %d개",m.strings);sc=RGB(130,170,255);g=0xE8C1;}else if(m.done){st=i18n::text(L"번역됨");sc=RGB(96,210,150);g=0xE73E;}
            else if(m.native){st=i18n::text(L"이미 이 언어 파일이 있음");g=0xE774;}else st=i18n::text(L"번역할 글 없음");
            RECT t={row.left+8,row.top+7,row.left+42,row.top+41};COLORREF tb=painting::mixColor(f,sc,.20);roundBox(dc,t,tb,tb,12);glyph(dc,g,t,smallerFont(iconFont,2),sc);
            textAt(dc,m.name,{row.left+54,row.top+4,row.right-10,row.top+27},smallBold,ink,one);textAt(dc,st,{row.left+54,row.top+25,row.right-10,row.top+45},captionFont,sc,one);}
        RECT t;if(barRect(t)){bool on=barHover||barDrag;COLORREF c=on?RGB(96,124,186):RGB(60,80,124);roundBox(dc,{list.right-(on?10:8),t.top,list.right-4,t.bottom},c,c,6);}}
    else if(scanning)for(int i=0;i<6;i++)painting::skeleton(dc,{list.left+12,list.top+10+i*rowH,list.right-12,list.top+10+i*rowH+rowH-8},14,list.left,list.right,RGB(26,43,94),RGB(40,60,104));
    paintAbout(dc);
    // the outcome (while working, the progress is in 모드 자동번역)
    if(!busy){std::wstring n=note;COLORREF c=noteColor?noteColor:muted;if(n.empty()){c=muted;n=tg==0?i18n::text(L"영어로 쓰는 중이라 번역할 필요가 없습니다."):localai::fileSize(localai::modelPath())==localai::modelSize?L"":i18n::text(L"처음 한 번 약 2.5GB를 받습니다.");}
        textAt(dc,n,{232,550,424,600},smallFont,c,DT_LEFT|DT_VCENTER|DT_WORDBREAK|DT_END_ELLIPSIS);}
}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE:page=h;note.clear();noteColor=0;hoverGame=hoverMod=-1;refreshHover=false;spinAt=0;
        pageButton(h,i18n::text(L"‹  게임 도우미"),36,556,180,262);pageButton(h,i18n::text(L"원본으로 되돌리기"),432,556,172,260);pageButton(h,i18n::text(L"모드 자동번역"),616,556,200,261,true);{HWND b=pageButton(h,i18n::text(L"Nexus Mods에서 보기"),card.left+16,card.bottom-56,card.right-card.left-32,263);SetPropW(b,L"BlueAsh.OnRow",(HANDLE)1);ShowWindow(b,SW_HIDE);}modPick=-1;about=Shown();
        {std::lock_guard<std::mutex> g(lock);if(pending){rows=std::move(*pending);delete pending;pending=nullptr;scanning=false;}}
        clampScroll();buttons();scan();if(scanning)SetTimer(h,4,40,nullptr);buttons();
#ifdef BLUEASH_TT
        if(const char* k=getenv("BLUEASH_FAKE_PROGRESS")){busy=true;phase=3;totalN=100;doneN=atoi(k);shownK=atoi(k)/100.0;buttons();SetTimer(h,4,16,nullptr);}
#endif
        return 0;
    case WM_APP+202:{std::vector<Row>* got=nullptr;{std::lock_guard<std::mutex> g(lock);got=pending;pending=nullptr;}scanning=false;
        if(got){std::wstring was=chosen()?chosen()->g.e.dir:L"";rows=std::move(*got);delete got;pick=0;for(int i=0;i<(int)rows.size();i++)if(rows[i].g.e.dir==was)pick=i;}
        modPick=-1;about=Shown();ShowWindow(GetDlgItem(h,263),SW_HIDE);
        clampScroll();buttons();InvalidateRect(h,nullptr,FALSE);return 0;}
    case WM_APP+209:{std::unique_ptr<Shown> x((Shown*)lp);if((int)wp==askGen&&modPick>=0){about=std::move(*x);ShowWindow(GetDlgItem(h,263),about.link.empty()?SW_HIDE:SW_SHOWNA);InvalidateRect(h,&card,FALSE);}return 0;}
    case WM_APP+203:InvalidateRect(h,nullptr,FALSE);return 0;
    case WM_APP+204:{std::unique_ptr<modtr::Outcome> o((modtr::Outcome*)lp);busy=false;pageBusy=false;std::wstring s;COLORREF c=RGB(96,210,150);
        if(o->status){std::wstring why=o->status==localai::Disk?i18n::text(L"디스크 공간이 부족합니다. AI 번역기에 약 3GB가 필요합니다."):o->status==localai::Network||o->status==localai::Mismatch?i18n::text(L"AI 번역기를 받지 못했습니다. 인터넷 연결을 확인하고 다시 시도해 주세요."):i18n::text(L"AI 번역기를 시작하지 못했습니다.");
            s=o->lines?fmt(L"번역이 중간에 멈췄습니다 · 모드 %d개만 번역했습니다",o->mods)+L" · "+why:why;c=RGB(240,120,120);}
        else if(o->lines)s=fmt(L"한국어로 번역되었습니다 · 모드 %d개, 문장 %d개",o->mods,o->lines);
        else{s=i18n::text(L"번역할 글이 없습니다.");c=muted;}
        if(o->failed){s+=L" · "+fmt(L"파일 %d개를 쓰지 못했습니다. 게임을 끄고 다시 시도해 주세요.",o->failed);c=RGB(240,180,90);}
        setNote(s,c);scan();if(scanning)SetTimer(h,4,40,nullptr);buttons();return 0;}
    case WM_APP+205:busy=false;setNote(fmt(L"원래대로 되돌렸습니다 · 파일 %d개",(int)wp)+(lp?L" · "+fmt(L"모드가 바뀐 파일 %d개는 그대로 두었습니다.",(int)lp):L""),muted);scan();buttons();return 0;
    case WM_MOUSEMOVE:{int x=(short)LOWORD(lp),y=(short)HIWORD(lp);if(barDrag){scrollToBar(y-barGrab);InvalidateRect(h,nullptr,FALSE);return 0;}
        {RECT t;bool on=barRect(t)&&x>=t.left&&x<t.right&&y>=t.top&&y<t.bottom;if(on!=barHover){barHover=on;InvalidateRect(h,nullptr,FALSE);}}
        {bool on=x>=refreshRect.left&&x<refreshRect.right&&y>=refreshRect.top&&y<refreshRect.bottom;if(on!=refreshHover){refreshHover=on;InvalidateRect(h,nullptr,FALSE);}}
        int g=gameAt(x,y),m=modAt(x,y);if(g!=hoverGame||m!=hoverMod){hoverGame=g;hoverMod=m;InvalidateRect(h,nullptr,FALSE);}
        TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);return 0;}
    case WM_LBUTTONUP:if(barDrag)ReleaseCapture();return 0;
    case WM_CAPTURECHANGED:if(barDrag){barDrag=false;InvalidateRect(h,nullptr,FALSE);}return 0;
    case WM_MOUSELEAVE:if(hoverGame>=0||hoverMod>=0||barHover||refreshHover){hoverGame=hoverMod=-1;barHover=refreshHover=false;InvalidateRect(h,nullptr,FALSE);}return 0;
    case WM_SETCURSOR:if(hoverGame>=0||hoverMod>=0||(refreshHover&&!busy)){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}break;
    case WM_LBUTTONDOWN:{int x=(short)LOWORD(lp),y=(short)HIWORD(lp);RECT t;
        if(x>=refreshRect.left&&x<refreshRect.right&&y>=refreshRect.top&&y<refreshRect.bottom){rescan();return 0;}
        // the list's bar: drag it; a click beside it on the track brings its middle there first
        if(barRect(t)&&x>=t.left&&x<t.right&&y>=list.top+6&&y<list.bottom-6){if(y<t.top||y>=t.bottom){scrollToBar(y-(t.bottom-t.top)/2);barRect(t);}barDrag=true;barGrab=y-t.top;SetCapture(h);InvalidateRect(h,nullptr,FALSE);return 0;}
        int g=gameAt(x,y);if(g>=0){showGame(pick+(g?1:-1));return 0;}int m=modAt(x,y);if(m>=0&&m!=modPick)showMod(m);return 0;}
    case WM_MOUSEWHEEL:{POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};ScreenToClient(h,&p);int d=GET_WHEEL_DELTA_WPARAM(wp);
        modScroll-=d*rowH*3/WHEEL_DELTA;clampScroll();InvalidateRect(h,nullptr,FALSE);return 0;}
    case WM_COMMAND:if(HIWORD(wp)==BN_CLICKED){if(LOWORD(wp)==261)translate();else if(LOWORD(wp)==260)restore();else if(LOWORD(wp)==263){if(about.link.rfind(L"https://www.nexusmods.com/",0)==0)ShellExecuteW(h,L"open",about.link.c_str(),nullptr,nullptr,SW_SHOWNORMAL);}else if(LOWORD(wp)==262)PostMessageW(win,WM_COMMAND,49,0);}return 0;
    case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT c;GetClientRect(h,&c);HDC mem=CreateCompatibleDC(dc);HBITMAP bmp=CreateCompatibleBitmap(dc,std::max(1L,c.right),std::max(1L,c.bottom));auto old=SelectObject(mem,bmp);
        eraseCarbon(h,mem);paint(mem);BitBlt(dc,0,0,c.right,c.bottom,mem,0,0,SRCCOPY);SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);EndPaint(h,&ps);return 0;}
    case WM_TIMER:if(wp==6){if(!about.loading||!about.text.empty()){KillTimer(h,6);}InvalidateRect(h,&card,FALSE);return 0;}
        if(wp==5){if(GetTickCount64()-spinAt>=700&&!scanning){spinAt=0;KillTimer(h,5);}InvalidateRect(h,nullptr,FALSE);return 0;}
        if(wp==4){if(!scanning&&!busy){KillTimer(h,4);return 0;}
        // the button's percentage eases toward the real one; only the button repaints unless a list is loading
        if(busy){double k=progress();shownK+=(k-shownK)*.18;if(std::abs(k-shownK)<.002)shownK=k;InvalidateRect(GetDlgItem(h,261),nullptr,FALSE);}if(scanning)InvalidateRect(h,nullptr,FALSE);}return 0;
    case WM_ERASEBKGND:return 1; // WM_PAINT draws the whole page off-screen
    case WM_DRAWITEM:{auto* ds=(DRAWITEMSTRUCT*)lp;if(ds->CtlID==261&&busy)drawProgress(ds);else drawButton(ds);return TRUE;}
    case WM_DESTROY:page=nullptr;scanning=false;about=Shown();return 0; /* its picture must be gone before GDI+ is */ // a scan cut short by leaving: the next page scans again
    case WM_CLOSE:DestroyWindow(h);return 0;
    }return DefWindowProcW(h,msg,wp,lp);
}
}
