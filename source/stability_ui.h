#pragma once
// PC 안정성 (page 17, Stability Guard): sudden power-offs, blue screens, graphics driver timeouts, hardware (WHEA) and disk
// errors and game crashes found in the Windows logs of the last 30 days, each explained in plain words (what happened, what
// is suspected, how sure, what to try first) with a technical view of the very same records (event IDs with providers,
// bug check / exception codes, modules, WHEA data, the raw message and XML) for searching or asking someone. Local only.
#include "stability_collect.h"
#include <shlwapi.h>
void openPage(WNDPROC callback,const wchar_t* className,int page); // ModeSwitch.cpp, defined after the feature headers
namespace stabui {
using namespace stability;
HWND page=nullptr;int drag=0,dragY0=0,dragTop0=0,hover=-1,listY=0; // drag: 1 the list's scroll bar, 2 the technical view's; hover: the problem under the pointer in the list; listY: how far the list is scrolled
Time wantTime=0; // set by the alert's 원인 분석: select the incident nearest to it
std::wstring techBody;std::vector<std::wstring> techLines;int techTop=0,techWidth=0;std::vector<Incident> incidents;int sel=0,tab=0;bool loading=false,tech=false,denied=false;std::wstring collectError,gpuName,gpuDriver,status;
std::vector<stabcollect::Row> rows;HFONT mono=nullptr;
std::vector<Event> lastEvents;Power power;std::vector<std::pair<RECT,int>> psuChips; // power check: this PC, and the PSU chips drawn on the power card
const int psuChoices[]={550,650,750,850,1000,1200};
const COLORREF amber=RGB(255,184,77);
COLORREF severityColor(int s){return s>=2?danger:s==1?amber:blue;}
const wchar_t* levelWord(Level l){return l==Level::High?L"높음":l==Level::Medium?L"보통":l==Level::Low?L"낮음":L"판단 불가";}
// Dates in BlueAsh's language, not Windows' region format (an English screen showed "2026년 11월" and 오전/오후).
const wchar_t* uiLocale(){static const wchar_t* const names[]={L"ko-KR",L"en-US",L"zh-CN",L"ja-JP",L"ru-RU",L"es-ES",L"pt-BR",L"de-DE",L"fr-FR",L"it-IT",L"pl-PL",L"tr-TR",L"zh-TW"};
    int i=i18n::language.load();return i>=0&&i<(int)(sizeof names/sizeof*names)?names[i]:LOCALE_NAME_USER_DEFAULT;}
std::wstring when(Time t){if(!t)return i18n::text(L"기록 없음");FILETIME f={(DWORD)t,(DWORD)(t>>32)},l;SYSTEMTIME s;FileTimeToLocalFileTime(&f,&l);FileTimeToSystemTime(&l,&s);
    wchar_t d[64]={},h[64]={};GetDateFormatEx(uiLocale(),DATE_SHORTDATE,&s,nullptr,d,64,nullptr);GetTimeFormatEx(uiLocale(),TIME_NOSECONDS,&s,nullptr,h,64);return std::wstring(d)+L" "+h;}
const Incident* current(){return sel>=0&&sel<(int)incidents.size()?&incidents[sel]:nullptr;}
// ---- What the PC was doing: the last reading at or before the incident (within 15 minutes), and BlueAsh's own changes
// in the 72 hours before it.
const stabcollect::Row* before(const Incident& c){const stabcollect::Row* best=nullptr;for(auto& r:rows)if(r.time<=c.time+minute&&r.time+15*minute>=c.time)best=&r;return best;}
std::vector<stabcollect::Change> changesBefore(const Incident& c){std::vector<stabcollect::Change> out;Time from=c.time>72*60*minute?c.time-72*60*minute:0;
    for(auto& e:dlssui::tuneHistory().load()){Time t=stabcollect::localText(e.when);if(t&&t>=from&&t<=c.time+minute&&(e.state==L"applied"||e.state==L"done"))out.push_back({t,std::wstring(i18n::text(L"윈도우 최적화"))+L" · "+e.label,88});}
    WIN32_FIND_DATAW f;HANDLE h=FindFirstFileW((dlssui::root()+L"\\*").c_str(),&f);
    if(h!=INVALID_HANDLE_VALUE){do{if(!(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||f.cFileName[0]==L'.')continue;std::wstring dir=dlssui::root()+L"\\"+f.cFileName,name=f.cFileName;
            for(auto& g:dlssui::games)if(dlssui::keyOf(g)==name)name=g.e.name;
            for(const wchar_t* file:{L"\\applied.txt",L"\\written.txt"}){Time t=stabcollect::fileTime(dir+file);if(t&&t>=from&&t<=c.time+minute){out.push_back({t,std::wstring(i18n::text(L"DLSS 5 적용"))+L" · DLSS 5 · "+name,86});break;}}}while(FindNextFileW(h,&f));FindClose(h);}
    std::sort(out.begin(),out.end(),[](auto& a,auto& b){return a.time>b.time;});return out;}

std::wstring programAt(const Incident& c,const std::vector<stabcollect::Row>& readings);
// ---- Technical text, drawn by the page itself in a monospace font and scrolled with the wheel (a system edit box
// painted outside its own area under the display scaling; copying goes through the copy and export buttons). Built from the same incident as the easy view; English field names as Windows uses them.
std::wstring crlf(std::wstring s){std::wstring o;for(size_t i=0;i<s.size();i++){if(s[i]==L'\n'&&(i==0||s[i-1]!=L'\r'))o+=L'\r';o+=s[i];}return o;}
std::wstring pretty(const std::wstring& xml){std::wstring o;for(size_t i=0;i<xml.size();i++){o+=xml[i];if(xml[i]==L'>'&&i+1<xml.size()&&xml[i+1]==L'<')o+=L"\r\n";}return o;}
std::wstring levelName(int l){return l==1?L"Critical":l==2?L"Error":l==3?L"Warning":l==4||l==0?L"Information":l==5?L"Verbose":std::to_wstring(l);}
std::wstring kindName(Kind k){switch(k){case Kind::PowerLoss:return L"Unexpected shutdown (Kernel-Power 41)";case Kind::BugCheck:return L"Bug check (BSOD)";case Kind::GpuTimeout:return L"GPU driver timeout (TDR)";
    case Kind::Hardware:return L"WHEA hardware error";case Kind::Disk:return L"Storage error";case Kind::GameCrash:return L"Application crash (game)";case Kind::GameHang:return L"Application hang (game)";case Kind::BlueAshCrash:return L"Application crash (BlueAsh)";default:return L"-";}}
std::wstring windowsBuild(){typedef LONG(WINAPI*Rtl)(OSVERSIONINFOW*);OSVERSIONINFOW v={};v.dwOSVersionInfoSize=sizeof(v);auto f=(Rtl)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlGetVersion");if(f)f(&v);
    return L"Windows "+std::to_wstring(v.dwMajorVersion)+L"."+std::to_wstring(v.dwMinorVersion)+L" build "+std::to_wstring(v.dwBuildNumber);}
std::wstring field(const std::wstring& k,const std::wstring& v){return v.empty()?L"":k+L": "+v+L"\r\n";}
std::wstring eventFields(const Event& e,bool full){std::wstring s=field(L"Event Provider",e.provider)+field(L"Event ID",std::to_wstring(e.id))+field(L"Log Channel",e.channel)+field(L"Event Record ID",e.record?std::to_wstring(e.record):L"")
    +field(L"Level",levelName(e.level))+field(L"Event Timestamp",when(e.time));
    if(isLive(e)){s+=field(L"WER Event Name",L"LiveKernelEvent")+field(L"WER Problem Code (P1)",e.get(L"P1")+(stopName(liveCode(e)).empty()?L"":L" ("+stopName(liveCode(e))+L")"));for(int i=2;i<=4;i++)s+=field(L"P"+std::to_wstring(i),e.get((L"P"+std::to_wstring(i)).c_str()));
        s+=field(L"Attached Files",e.get(L"AttachedFiles"))+field(L"Report ID",e.get(L"ReportId"));}
    else if(full)for(auto& d:e.data){if(d.second.empty())continue;std::wstring v=d.second;if(v.size()>160)v=v.substr(0,160)+L"…";s+=field(L"  "+d.first,v);}
    return s;}
std::wstring techText(const Incident& c,int which){std::wstring s;
    if(which==0){s+=field(L"Error Type",kindName(c.kind))+field(L"Severity",c.severity>=2?L"High":c.severity==1?L"Medium":L"Low")+field(L"Occurred (estimated)",when(c.time));if(c.boot)s+=field(L"Restart record time",when(c.boot));
        s+=field(L"Windows Boot Time (this session)",when(stabcollect::bootTime()))+field(L"Windows Version",windowsBuild())+field(L"Faulting Process",c.process);
        s+=field(L"Program in use (BlueAsh estimate)",programAt(c,rows));
        s+=L"\r\n[Identifiers recorded by Windows]\r\n";for(auto& k:c.codes)s+=k.label+L": "+k.value+L"\r\n";
        s+=L"\r\n[Search text]\r\n";for(auto& q:c.searches)s+=q+L"\r\n";
        s+=L"\r\n"+std::wstring(i18n::text(L"기술 정보는 Windows 기록을 그대로 옮긴 것입니다. 기록에 없는 항목은 표시하지 않습니다."))+L"\r\n";}
    else if(which==1){for(auto& e:c.events){s+=L"[ "+e.provider+L" · "+std::to_wstring(e.id)+L" ]\r\n"+eventFields(e,true)+L"\r\n";}
        s+=std::wstring(i18n::text(L"이벤트 뷰어"))+L": "+std::wstring(i18n::text(L"Windows 로그 > 시스템(또는 응용 프로그램)에서 '현재 로그 필터링'에 원본 이름과 이벤트 ID를 넣으면 같은 기록을 찾을 수 있습니다."))+L"\r\n";}
    else if(which==2){s+=field(L"GPU Model",gpuName.empty()?std::wstring(i18n::text(L"측정 불가")):gpuName)+field(L"GPU Driver Version",gpuDriver.empty()?std::wstring(i18n::text(L"측정 불가")):gpuDriver)+L"\r\n";
        for(auto& e:c.events){Kind k=kindOf(e);
            if(k==Kind::BugCheck){unsigned long b=bugCode(e);s+=L"[BugCheck]\r\n"+field(L"BugCheck Code",hex(b))+field(L"Stop Code Name",stopName(b))+field(L"BugCheck Parameters",e.get(L"param1"))+field(L"Dump File Path",e.get(L"param2"))+field(L"Report ID",e.get(L"param3"))
                +L"Dump analysis: not performed\r\n\r\n";}
            if(k==Kind::GameCrash||k==Kind::BlueAshCrash){s+=L"[Application Error 1000]\r\n"+field(L"Faulting Application Name",e.get(L"AppName"))+field(L"Faulting Application Path",e.get(L"AppPath"))+field(L"Application Version",e.get(L"AppVersion"))
                +field(L"Faulting Module Name",e.get(L"ModuleName"))+field(L"Faulting Module Path",e.get(L"ModulePath"))+field(L"Module Version",e.get(L"ModuleVersion"))+field(L"Exception Code",e.get(L"ExceptionCode").empty()?L"":L"0x"+e.get(L"ExceptionCode"))
                +field(L"Fault Offset",e.get(L"FaultingOffset").empty()?L"":L"0x"+e.get(L"FaultingOffset"))+field(L"Process ID",e.get(L"ProcessId"))+field(L"Report ID",e.get(L"IntegratorReportId"))+L"\r\n";}
            if(k==Kind::GameHang){s+=L"[Application Hang 1002]\r\n"+field(L"Application",e.get(L"AppName"))+field(L"Path",e.get(L"ExeFileName"))+field(L"Version",e.get(L"AppVersion"))+field(L"Hang Type",e.get(L"HangType"))+field(L"Report ID",e.get(L"ReportId"))+L"\r\n";}
            if(k==Kind::GpuTimeout){s+=L"[Display / GPU driver]\r\n"+eventFields(e,true)+L"\r\n";}}
        if(s.find(L"[")==std::wstring::npos)s+=std::wstring(i18n::text(L"이 사고에는 드라이버·모듈 기록이 없습니다."))+L"\r\n";}
    else if(which==3){bool any=false;for(auto& e:c.events)if(kindOf(e)==Kind::Hardware||kindOf(e)==Kind::Disk){any=true;s+=L"[ "+e.provider+L" · "+std::to_wstring(e.id)+L" ]\r\n"+eventFields(e,true)+L"\r\n";}
        if(!any)s+=std::wstring(i18n::text(L"이 사고에는 WHEA·저장 장치 오류 기록이 없습니다."))+L"\r\n\r\n";
        s+=L"[Readings before the error (BlueAsh, every 10 s)]\r\n";bool got=false;for(auto& r:rows)if(r.time<=c.time+minute&&r.time+5*minute>=c.time){got=true;wchar_t b[300];
            auto v=[](int x,const wchar_t* u){return x<0?std::wstring(L"n/a"):std::to_wstring(x)+u;};
            swprintf(b,300,L"%ls  CPU %ls · RAM %ls · GPU %ls · %ls · %ls · %ls · VRAM %ls · %ls\r\n",when(r.time).c_str(),v(r.cpu,L"%").c_str(),v(r.ram,L"%").c_str(),v(r.gpu,L"%").c_str(),v(r.temp,L"°C").c_str(),v(r.watts,L" W (GPU only)").c_str(),v(r.mhz,L" MHz").c_str(),
                r.vram<0?L"n/a":(std::to_wstring((int)(r.vram*10)/10.0).substr(0,4)+L" GB").c_str(),r.exe.c_str());s+=b;}
        if(!got)s+=std::wstring(i18n::text(L"오류 직전 측정 기록 없음"))+L"\r\n";else if(auto r=before(c))s+=field(L"Last reading",when(r->time));}
    else if(which==4){s+=std::wstring(i18n::text(L"문제 종류 확신"))+L": "+i18n::text(levelWord(c.kindSure))+L" · "+i18n::text(L"원인 확신")+L": "+i18n::text(levelWord(c.causeSure))+L"\r\n\r\n";
        for(auto& k:c.causes){s+=std::wstring(i18n::text(L"의심되는 원인"))+L": "+i18n::text(k.title)+L"\r\n";for(auto& x:k.evidence)s+=L"  + "+std::wstring(i18n::text(x))+L"\r\n";for(auto& x:k.against)s+=L"  − "+std::wstring(i18n::text(x))+L"\r\n";for(auto& x:k.checks)s+=L"  → "+std::wstring(i18n::text(x))+L"\r\n";s+=L"\r\n";}
        auto ch=changesBefore(c);s+=std::wstring(i18n::text(L"사고 전 72시간 동안 BlueAsh에서 바꾼 설정"))+L":\r\n";if(ch.empty())s+=L"  "+std::wstring(i18n::text(L"없음"))+L"\r\n";for(auto& x:ch)s+=L"  "+when(x.time)+L"  "+x.label+L"\r\n";
        s+=L"\r\n"+std::wstring(i18n::text(L"+ 근거  − 반대 근거·확인되지 않은 정보  → 추가로 필요한 확인"))+L"\r\n"+std::wstring(i18n::text(L"신뢰도는 근거의 수준을 나타내는 분류이며 확률이 아닙니다."))+L"\r\n";}
    else{for(auto& e:c.events){s+=L"[ "+e.provider+L" · "+std::to_wstring(e.id)+L" · "+when(e.time)+L" ]\r\n"+std::wstring(i18n::text(L"원본 이벤트 메시지"))+L":\r\n"+(e.message.empty()?std::wstring(i18n::text(L"기록 없음")):crlf(e.message))+L"\r\n\r\nEvent XML:\r\n"+(e.xml.empty()?std::wstring(i18n::text(L"기록 없음")):pretty(e.xml))+L"\r\n\r\n";}}
    return s;}
// What leaves the PC (copy, export) never carries the profile path, the account or the PC name.
std::wstring safe(const std::wstring& s){return scrub(s,wintune::env(L"USERPROFILE"),wintune::env(L"USERNAME"),wintune::env(L"COMPUTERNAME"));}
bool copyText(const std::wstring& t){if(t.empty()||!OpenClipboard(page))return false;EmptyClipboard();HGLOBAL g=GlobalAlloc(GMEM_MOVEABLE,(t.size()+1)*sizeof(wchar_t));bool ok=false;
    if(g){memcpy(GlobalLock(g),t.c_str(),(t.size()+1)*sizeof(wchar_t));GlobalUnlock(g);ok=SetClipboardData(CF_UNICODETEXT,g)!=nullptr;if(!ok)GlobalFree(g);}CloseClipboard();return ok;}
std::wstring urlEncode(const std::wstring& w){int n=WideCharToMultiByte(CP_UTF8,0,w.c_str(),(int)w.size(),nullptr,0,nullptr,nullptr);std::string u(n,'\0');WideCharToMultiByte(CP_UTF8,0,w.c_str(),(int)w.size(),&u[0],n,nullptr,nullptr);
    std::wstring o;for(unsigned char ch:u){if(isalnum(ch)||ch=='-'||ch=='_'||ch=='.'||ch=='~')o+=(wchar_t)ch;else if(ch==' ')o+=L'+';else{wchar_t b[4];swprintf(b,4,L"%%%02X",ch);o+=b;}}return o;}
// Microsoft Learn pages checked to exist (2026-11-09); a kind without a matching page gets no link.
const wchar_t* docUrl(const Incident& c){bool gpu=first(c,Kind::GpuTimeout)!=nullptr;switch(c.kind){
    case Kind::BugCheck:return L"https://learn.microsoft.com/en-us/windows-hardware/drivers/debugger/bug-check-code-reference2";
    case Kind::GpuTimeout:return L"https://learn.microsoft.com/en-us/windows-hardware/drivers/display/timeout-detection-and-recovery";
    case Kind::PowerLoss:return gpu?L"https://learn.microsoft.com/en-us/windows-hardware/drivers/display/timeout-detection-and-recovery":L"https://learn.microsoft.com/en-us/troubleshoot/windows-client/performance/event-id-41-restart";
    case Kind::Hardware:return L"https://learn.microsoft.com/en-us/windows-hardware/drivers/whea/";
    case Kind::GameCrash:case Kind::GameHang:case Kind::BlueAshCrash:return L"https://learn.microsoft.com/en-us/windows/win32/wer/windows-error-reporting";
    default:return nullptr;}}

// ---- Layout (design pixels): on the left a month calendar with the days that had a problem lit and that month's problems under it; on the right the verdict, what to try and the context of the chosen one.
int cw=852,ch=622;const int left=36,listW=302;int right(){return cw-36;}int mainL(){return left+listW+12;}
std::vector<std::pair<Kind,int>> tally; // how often each kind happened (tiles over the list)
RECT listRect(){return {left,24,left+listW,ch-80};}RECT listBody(){RECT r=listRect();return {r.left+8,r.top+(tally.size()>1?368:326),r.right-8,r.bottom-8};}
RECT listBox(){RECT r=listRect();return {r.left,r.top+288,r.right,r.bottom};} // only the problems stand in a box; the calendar over it floats on the page
RECT heroRect(){return {mainL(),24,right(),incidents.empty()&&!loading?542:276};}RECT pcRect(){RECT h=heroRect();return incidents.empty()?RECT{h.left+20,h.top+56,h.right-20,h.top+266}:RECT{h.left+6,h.top+16,h.left+170,h.bottom-54};}
RECT stepsRect(){return {mainL(),288,right(),434};}RECT contextRect(){return {mainL(),446,right(),542};}
// The list: a heading per month, then a line per problem - the day in large, what happened, the time and the suspect (or the game).
struct Item {int y,h,index;std::wstring text;}; // index -1: a month heading
std::vector<Item> items;const int rowH=36;int listH=0;
// The filter tiles over the list: everything, then the kinds that happened most (at most three), each with its number.
Kind only=Kind::None;int tileHover=-1;
Kind group(Kind k){return k==Kind::GameHang?Kind::GameCrash:k;} // a game that froze and one that closed are one tile
RECT tileRect(int i){RECT r=listRect();int n=(int)tally.size()+1,w=(r.right-r.left-24-(n-1)*6)/n,x=r.left+12+i*(w+6);return {x,r.top+328,x+w,r.top+360};}
int tileAt(POINT p){if(incidents.empty()||tally.size()<2)return -1;for(int i=0;i<=(int)tally.size();i++){RECT t=tileRect(i);if(PtInRect(&t,p))return i;}return -1;}
wchar_t kindGlyph(Kind k){switch(k){case Kind::PowerLoss:return 0xE7E8;case Kind::BugCheck:return 0xEB90;case Kind::GpuTimeout:return 0xE7F4;case Kind::Hardware:return 0xE950;case Kind::Disk:return 0xEDA2;case Kind::GameCrash:case Kind::GameHang:return 0xE7FC;default:return 0xE7BA;}}
SYSTEMTIME local(Time t){FILETIME f={(DWORD)t,(DWORD)(t>>32)},l;SYSTEMTIME s={};FileTimeToLocalFileTime(&f,&l);FileTimeToSystemTime(&l,&s);return s;}
std::wstring dateText(const SYSTEMTIME& s,DWORD flags,const wchar_t* format){wchar_t b[64]={};GetDateFormatEx(uiLocale(),flags,&s,format,b,64,nullptr);return b;}
std::wstring clockText(const SYSTEMTIME& s){wchar_t b[32]={};GetTimeFormatEx(uiLocale(),TIME_NOSECONDS,&s,nullptr,b,32);return b;}
// ---- The calendar: one month, every day of it; a day with a problem carries its colour and the kinds, the others stay grey.
int ymd(const SYSTEMTIME& s){return s.wYear*10000+s.wMonth*100+s.wDay;}
struct Day {int severity=0;std::vector<Kind> kinds;std::vector<int> list;};std::map<int,Day> days;int month=0,calHover=0; // month: year*12+month-1; calHover: a lit day (yyyymmdd), -1 / -2 the arrows
double calAt0=0;int calDir=0; // the month sliding in (180 ms)
SYSTEMTIME today(){SYSTEMTIME s;GetLocalTime(&s);return s;}
int monthOf(const SYSTEMTIME& s){return s.wYear*12+s.wMonth-1;}int monthNow(){return monthOf(today());}
int monthFirst(){FILETIME f;GetSystemTimeAsFileTime(&f);return monthOf(local((((Time)f.dwHighDateTime<<32)|f.dwLowDateTime)-90*1440*minute));}
SYSTEMTIME dayOf(int m,int d){SYSTEMTIME s={};s.wYear=(WORD)(m/12);s.wMonth=(WORD)(m%12+1);s.wDay=(WORD)d;FILETIME f;if(SystemTimeToFileTime(&s,&f))FileTimeToSystemTime(&f,&s);return s;} // also fills the weekday
int daysIn(int m){int y=m/12,k=m%12+1;return k==2?(y%4==0&&(y%100||y%400==0)?29:28):k==4||k==6||k==9||k==11?30:31;}
int weekStart(){DWORD v=6;GetLocaleInfoEx(uiLocale(),LOCALE_IFIRSTDAYOFWEEK|LOCALE_RETURN_NUMBER,(LPWSTR)&v,2);return ((int)v+1)%7;} // 0 = Sunday
const int calTitle=24,calGrid=72; // middle of the year and month, top of the days (from the list's top)
int calLead(){return ((int)dayOf(month,1).wDayOfWeek-weekStart()+7)%7;}
// The arrows stand over the first and the last column, on the line of the title between them.
RECT calArrow(int side){RECT r=listRect();const double w=(r.right-r.left)/7.0;int x=(int)std::lround(side<0?r.left+w/2:r.right-w/2),y=r.top+calTitle;return {x-15,y-15,x+15,y+15};}
// Five weeks get taller rows than six: the month always fills the same height.
RECT calCell(int i){RECT r=listRect();const double w=(r.right-r.left)/7.0;const int weeks=std::max(5,(calLead()+daysIn(month)+6)/7);const double h=212.0/weeks;int cx=(int)std::lround(r.left+(i%7+.5)*w),cy=(int)std::lround(r.top+calGrid+(i/7+.5)*h),q=(int)std::min(20.0,h/2);return {cx-q,cy-q,cx+q,cy+q};}
int calHit(POINT p){if(incidents.empty())return 0;for(int s:{-1,1}){RECT a=calArrow(s);if(PtInRect(&a,p))return (s<0?month>monthFirst():month<monthNow())?(s<0?-1:-2):0;}
    for(int d=1,lead=calLead();d<=daysIn(month);d++){RECT c=calCell(lead+d-1);if(PtInRect(&c,p)){int k=(month/12)*10000+(month%12+1)*100+d;return days.count(k)?k:0;}}return 0;}
void buildList(){items.clear();days.clear();int y=0;for(int i=0;i<(int)incidents.size();i++){auto& c=incidents[i];if(only!=Kind::None&&group(c.kind)!=only)continue;SYSTEMTIME s=local(c.time);auto& d=days[ymd(s)];d.severity=std::max(d.severity,c.severity);d.list.push_back(i);
        if(std::find(d.kinds.begin(),d.kinds.end(),group(c.kind))==d.kinds.end())d.kinds.push_back(group(c.kind));
        if(monthOf(s)==month){items.push_back({y,rowH,i,L""});y+=rowH;}}listH=y;}
void showMonth(int m){m=std::clamp(m,monthFirst(),monthNow());if(m==month)return;calDir=m>month?1:-1;month=m;calAt0=dlssui::nowMs();buildList();listY=0;if(page)SetTimer(page,21,10,nullptr);}
void countKinds(){tally.clear();only=Kind::None;for(auto& c:incidents){Kind k=group(c.kind);auto f=std::find_if(tally.begin(),tally.end(),[&](auto& t){return t.first==k;});if(f==tally.end())tally.push_back({k,1});else f->second++;}
    std::stable_sort(tally.begin(),tally.end(),[](auto& a,auto& b){return a.second>b.second;});if(tally.size()>3)tally.resize(3);}
int listMax(){RECT b=listBody();return std::max(0,listH-(int)(b.bottom-b.top));}
void showChosen(){if(auto c=current())showMonth(monthOf(local(c->time)));RECT b=listBody();int h=b.bottom-b.top;for(auto& i:items)if(i.index==sel){if(i.y<listY)listY=i.y;if(i.y+rowH>listY+h)listY=i.y+rowH-h;}listY=std::clamp(listY,0,listMax());}
int listAt(POINT p){RECT b=listBody();if(!PtInRect(&b,p)||(listMax()&&p.x>b.right-10))return -1;int y=p.y-b.top+listY;for(auto& i:items)if(i.index>=0&&y>=i.y&&y<i.y+i.h)return i.index;return -1;}
bool listBar(RECT& track,RECT& thumb){if(!listMax())return false;RECT b=listBody();track={b.right-10,b.top,b.right+6,b.bottom};int h=b.bottom-b.top,bar=std::max(36,h*h/listH),y=b.top+(h-bar)*listY/listMax();thumb={b.right-1,y,b.right+3,y+bar};return true;}
// The program in use when it happened: the crashed game itself, a game crash of this list within 10 minutes, else the
// foreground program BlueAsh read last before it. "" when none of these is known.
std::wstring programAt(const Incident& c,const std::vector<stabcollect::Row>& readings){if(!c.process.empty())return c.process;
    for(auto& o:incidents)if((o.kind==Kind::GameCrash||o.kind==Kind::GameHang)&&!o.process.empty()&&o.time+10*minute>=c.time&&o.time<=c.time+10*minute)return o.process;
    const stabcollect::Row* best=nullptr;for(auto& r:readings)if(r.time<=c.time+minute&&r.time+15*minute>=c.time)best=&r;return best?best->exe:L"";}
RECT tabRect(int i){int w=(right()-left-10*5)/6;int x=left+i*(w+10);return {x,36,x+w,72};}
const wchar_t* tabName(int i){const wchar_t* n[]={L"오류 개요",L"Windows 이벤트",L"드라이버 및 모듈",L"하드웨어 기록",L"분석 근거",L"원본 로그"};return n[i];}
RECT statusRect(){if(tech)return {200,ch-122,cw-36,ch-78};RECT r=stepsRect();return {r.left+170,r.top,r.right-2,r.top+22};}
void setStatus(const std::wstring& s){status=s;RECT r=statusRect();InvalidateRect(page,&r,FALSE);}
void showButtons(){
    for(int id:{501,502,509}){ShowWindow(GetDlgItem(page,id),!tech&&!loading?SW_SHOW:SW_HIDE);}ShowWindow(GetDlgItem(page,503),!tech?SW_SHOW:SW_HIDE);
    for(int id:{504,505,506,507,508,510,511}){ShowWindow(GetDlgItem(page,id),tech?SW_SHOW:SW_HIDE);}
    EnableWindow(GetDlgItem(page,501),current()!=nullptr);if(auto c=current())EnableWindow(GetDlgItem(page,507),docUrl(*c)!=nullptr);
    if(tech&&current()){techBody=techText(*current(),tab);techTop=0;techWidth=0;}InvalidateRect(page,nullptr,FALSE);}
void place(){RECT r;GetClientRect(page,&r);cw=std::max(852L,r.right);ch=std::max(622L,r.bottom);int y=ch-66;
    auto mv=[&](int id,int x,int w,int yy){HWND c=GetDlgItem(page,id);if(!c)return;RECT b;GetClientRect(c,&b);SetWindowPos(c,nullptr,x,yy,w,b.bottom,SWP_NOZORDER|SWP_NOACTIVATE);};
    mv(501,36,180,y);mv(502,226,130,y);mv(509,366,170,y);mv(503,cw-156,120,y);mv(511,36,150,ch-122);
    int w=(cw-72-50)/6;const int ids[]={504,505,506,507,510,508};for(int i=0;i<6;i++){mv(ids[i],36+i*(w+10),w,y);}
    techWidth=0;InvalidateRect(page,nullptr,FALSE);}
void scan();
#ifdef BLUEASH_TT
// Test builds: BLUEASH_TT_STAB=1 shows one made-up problem of every kind, 0 none.
void ttEvents(std::vector<Event>& v){wchar_t q[8]={};if(!GetEnvironmentVariableW(L"BLUEASH_TT_STAB",q,8))return;v.clear();if(q[0]==L'0')return;FILETIME f;GetSystemTimeAsFileTime(&f);Time now=((Time)f.dwHighDateTime<<32)|f.dwLowDateTime;
    auto add=[&](int day,const wchar_t* p,int id,std::map<std::wstring,std::wstring> d){Event e;e.provider=p;e.id=id;e.level=2;e.time=now-(Time)day*1440*minute-60*minute;e.data=d;v.push_back(e);};const std::wstring g=L"C:\\Steam\\steamapps\\common\\Game\\";
    add(1,L"Microsoft-Windows-Kernel-Power",41,{});add(6,L"Display",4101,{});add(14,L"Microsoft-Windows-WER-SystemErrorReporting",1001,{{L"param1",L"0x0000001a (0x1)"}});add(22,L"Microsoft-Windows-WHEA-Logger",18,{});add(31,L"disk",7,{});add(31,L"Application Error",1000,{{L"AppName",L"Game.exe"},{L"AppPath",g+L"Game.exe"},{L"ModuleName",L"Game.exe"},{L"ModulePath",g+L"Game.exe"},{L"ExceptionCode",L"c0000005"}});
    add(50,L"Application Error",1000,{{L"AppName",L"Game.exe"},{L"AppPath",g+L"Game.exe"},{L"ModuleName",L"nvwgf2umx.dll"},{L"ModulePath",L"C:\\Windows\\nvwgf2umx.dll"},{L"ExceptionCode",L"c0000005"}});add(77,L"Application Hang",1002,{{L"AppName",L"Game.exe"},{L"ExeFileName",g+L"Game.exe"}});}
#endif
void loaded(stabcollect::Result* r){loading=false;denied=r->denied;collectError=r->error;rows=stabcollect::readings(&gpuName,&gpuDriver);
    if(gpuName.empty()){dlssgpu::Nvml n;auto g=n.read();if(g.ok){gpuName=std::wstring(g.name.begin(),g.name.end());gpuDriver=std::wstring(g.driver.begin(),g.driver.end());}}
#ifdef BLUEASH_TT
    ttEvents(r->events);
#endif
    lastEvents=r->events;power=r->power;incidents=build(r->events,stabcollect::utcOffset(),power);sel=incidents.empty()?-1:0;month=monthNow();calDir=0;
    if(wantTime){long long best=-1;for(int i=0;i<(int)incidents.size();i++){long long d=(long long)incidents[i].time-(long long)wantTime;if(d<0){d=-d;}if(d<=60*(long long)minute&&(best<0||d<best)){best=d;sel=i;}}wantTime=0;}
    countKinds();buildList();listY=0;showChosen();
    if(!incidents.empty())for(auto& c:incidents)if(c.boot){saveString(configPath,L"StabilitySeen",std::to_wstring(c.boot));break;}
    showButtons();}
// Each scan has a number; a result from an older one (the page was left and opened again meanwhile) is dropped.
int scanGen=0;
// The player picked their PSU: saved, and the incidents are analysed again from the same records (the same one stays selected).
void pickPsu(int v){if(!stabcollect::savePsu(v)){setStatus(i18n::text(L"저장하지 못했습니다."));return;}power.psu=v;Time keep=current()?current()->time:0;
    incidents=build(lastEvents,stabcollect::utcOffset(),power);for(int i=0;i<(int)incidents.size();i++)if(incidents[i].time==keep)sel=i;countKinds();buildList();showChosen();InvalidateRect(page,nullptr,FALSE);setStatus(i18n::text(L"파워 용량을 저장했습니다."));}
void scan(){if(loading)return;loading=true;tech=false;status.clear();showButtons();
    struct Job{HWND page;int gen;};auto* j=new Job{page,++scanGen};
    HANDLE t=CreateThread(nullptr,0,[](LPVOID p)->DWORD{auto* j=(Job*)p;auto* r=new stabcollect::Result(stabcollect::collect(90));r->power=stabcollect::power();if(!PostMessageW(j->page,WM_APP+231,(WPARAM)j->gen,(LPARAM)r))delete r;delete j;return 0;},j,0,nullptr);
    if(t)CloseHandle(t);else{delete j;loading=false;showButtons();}}

RECT techBox(){return {36,84,cw-36,ch-132};}const int techLineH=20;
int techVisible(){RECT r=techBox();return (r.bottom-r.top-20)/techLineH;}
void wrapTech(HDC dc,int width){techLines.clear();auto o=SelectObject(dc,mono);size_t a=0;
    while(a<=techBody.size()){size_t e=techBody.find(L'\n',a);if(e==std::wstring::npos)e=techBody.size();std::wstring ln=techBody.substr(a,e-a);if(!ln.empty()&&ln.back()==L'\r')ln.pop_back();a=e+1;
        do{int fit=0;SIZE z{};GetTextExtentExPointW(dc,ln.c_str(),(int)ln.size(),width,&fit,nullptr,&z);if(fit<=0)fit=1;if(fit>=(int)ln.size()){techLines.push_back(ln);break;}techLines.push_back(ln.substr(0,fit));ln=ln.substr(fit);}while(!ln.empty());
        if(e>=techBody.size())break;}
    SelectObject(dc,o);techWidth=width;}
bool techBar(RECT& track,RECT& thumb){RECT r=techBox();int n=(int)techLines.size(),vis=techVisible();if(n<=vis)return false;track={r.right-16,r.top+10,r.right-2,r.bottom-10};int h=track.bottom-track.top,bar=std::max(30,h*vis/n),y=track.top+(h-bar)*techTop/std::max(1,n-vis);thumb={r.right-13,y,r.right-6,y+bar};return true;}
void paintTech(HDC dc){RECT r=techBox();roundBox(dc,r,well,line,14);int w=r.right-r.left-40;if(techWidth!=w)wrapTech(dc,w);
    int n=(int)techLines.size(),vis=techVisible();techTop=std::clamp(techTop,0,std::max(0,n-vis));int saved=SaveDC(dc);IntersectClipRect(dc,r.left+12,r.top+10,r.right-20,r.bottom-10);
    auto o=SelectObject(dc,mono);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,mint);for(int i=0;i<vis&&techTop+i<n;i++){const std::wstring& t=techLines[techTop+i];TextOutW(dc,r.left+16,r.top+10+i*techLineH,t.c_str(),(int)t.size());}
    SelectObject(dc,o);RestoreDC(dc,saved);
    RECT tr,th;if(techBar(tr,th))roundBox(dc,th,drag==2?blue:RGB(64,92,150),drag==2?blue:RGB(64,92,150),6);}
// ---- The picture of the verdict: the part itself, large (source/pc3d/parts.py, resources 488..492), or a sign when it is not a part of the PC.
bool partPicture(HDC dc,Part p,RECT r){static Gdiplus::Bitmap* pics[5]={};static bool asked[5]={};int i=(int)p;if(i<0||i>4||!painting::token)return false;
    if(!asked[i]){asked[i]=true;HMODULE m=GetModuleHandleW(nullptr);HRSRC h=FindResourceW(m,MAKEINTRESOURCEW(488+i),RT_RCDATA);const void* d=h?LockResource(LoadResource(m,h)):nullptr;IStream* st=d?SHCreateMemStream((const BYTE*)d,SizeofResource(m,h)):nullptr;
        if(st){Gdiplus::Bitmap tmp(st);if(tmp.GetLastStatus()==Gdiplus::Ok){int w=tmp.GetWidth(),k=tmp.GetHeight();pics[i]=new Gdiplus::Bitmap(w,k,PixelFormat32bppPARGB);Gdiplus::Graphics c(pics[i]);c.DrawImage(&tmp,0,0,w,k);}st->Release();}} /* copied: a GDI+ image keeps reading its source */
    auto* b=pics[i];if(!b)return false;float w=(float)(r.right-r.left),h=(float)(r.bottom-r.top),k=std::min(w/b->GetWidth(),h/b->GetHeight()),bw=b->GetWidth()*k,bh=b->GetHeight()*k;
    Gdiplus::Graphics g(dc);g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);g.DrawImage(b,Gdiplus::RectF(r.left+(w-bw)/2,r.top+(h-bh)/2,bw,bh));return true;}
void picture(HDC dc,const Incident* c,COLORREF col){RECT r=pcRect();int cx=(r.left+r.right)/2,cy=(r.top+r.bottom)/2;{RECT h=heroRect();int keep=SaveDC(dc);IntersectClipRect(dc,h.left+1,h.top+1,h.right-1,h.bottom-1);painting::glow(dc,{cx-140,cy-104,cx+140,cy+104},col,64);RestoreDC(dc,keep);} /* stays on its card: the calendar beside it has no box to cover the light */
    if(c&&partPicture(dc,suspect(*c).part,{r.left+20,r.top+16,r.right-20,r.bottom-16}))return;
    RECT t={cx-58,cy-58,cx+58,cy+58};roundBox(dc,t,painting::mixColor(rowFill,col,.14),painting::mixColor(rowFill,col,.60),116);RECT in={cx-34,cy-34,cx+34,cy+34};std::wstring n=c?suspect(*c).name:L"";
    if(n==L"BlueAsh"&&painting::drawLogo(dc,in,false))return;
    if(n==L"게임 프로그램"&&painting::gamepad(dc,{cx-36,cy-36,cx+36,cy+36},col,3.2f))return;
    glyph(dc,!c?0xE73E:n==L"안티치트"?0xEA18:n==L"오버레이·모드"?0xE81E:n==L"드라이버"||n==L"그래픽 드라이버"?0xE950:0xE9CE,t,iconBig,col);}
// ---- Painting.
const COLORREF good=RGB(110,220,150);HFONT hugeFont=nullptr;
int pillWidth(HDC dc,const std::wstring& text){auto o=SelectObject(dc,captionFont);SIZE z{};GetTextExtentPoint32W(dc,text.c_str(),(int)text.size(),&z);SelectObject(dc,o);return z.cx+24;}
void choose(int i){if(i<0||i>=(int)incidents.size()||i==sel)return;sel=i;status.clear();showChosen();showButtons();}
// The day and weekday in the order the language writes them.
std::wstring dayText(const SYSTEMTIME& s){std::wstring l=i18n::languageCode();return dateText(s,0,l==L"ko"?L"d'일' ddd":l==L"ja"||l==L"zh-CN"||l==L"zh-TW"?L"d'日' ddd":L"ddd d");}
// A day with a problem is an orb: light from its middle, a thin ring, and round the chosen one four arcs like a sight.
void calOrb(HDC dc,RECT c,COLORREF col,double k,bool on,bool hv){if(!painting::token)return;Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    const float x=(c.left+c.right)/2.f,y=(c.top+c.bottom)/2.f,R=(c.right-c.left)/2.f-(on?3.5f:2.f);auto a=[&](double v){return Gdiplus::Color((BYTE)std::clamp(v*k,0.0,255.0),GetRValue(col),GetGValue(col),GetBValue(col));};
    {Gdiplus::GraphicsPath p;p.AddEllipse(x-R,y-R,2*R,2*R);Gdiplus::PathGradientBrush b(&p);b.SetCenterColor(a(on?215:hv?120:58));Gdiplus::Color edge=a(on?90:hv?50:22);int n=1;b.SetSurroundColors(&edge,&n);g.FillPath(&b,&p);}
    Gdiplus::Pen ring(a(on?255:hv?225:150),1.2f);g.DrawEllipse(&ring,x-R,y-R,2*R,2*R);
    if(on){const float q=R+3.4f;Gdiplus::Pen arc(a(200),1.3f);arc.SetStartCap(Gdiplus::LineCapRound);arc.SetEndCap(Gdiplus::LineCapRound);for(int i=0;i<4;i++)g.DrawArc(&arc,x-q,y-q,2*q,2*q,(float)(i*90+22),46.f);}}
// The calendar has no box and no cells: everything stands on the page itself, on one axis per column. The month is in the middle
// between its arrows over a line of light; a day with a problem is an orb with its number and its kind in it.
void paintCalendar(HDC dc,RECT r){
    double e=calDir?std::min(1.0,(dlssui::nowMs()-calAt0)/180):1;e=1-(1-e)*(1-e)*(1-e);int dx=(int)std::lround((1-e)*18*calDir);auto in=[&](COLORREF c){return painting::mixColor(panel,c,e);}; // a new month slides in
    const int mid=(r.left+r.right)/2,ty=r.top+calTitle;
    // "2026년 12월": the year quieter than the month, in whatever order the language writes them.
    {std::wstring t=dateText(dayOf(month,1),DATE_YEARMONTH,nullptr),year=std::to_wstring(month/12);size_t at=t.find(year),end=at==std::wstring::npos?0:at+year.size();if(at!=std::wstring::npos)while(end<t.size()&&t[end]!=L' '&&t[end]>127)end++; /* 年, 년 belong to the number */
        if(at==std::wstring::npos){at=0;}
        const std::wstring part[3]={t.substr(0,at),t.substr(at,end-at),t.substr(end)};auto of=SelectObject(dc,sectionFont);int w[3],all=0;for(int i=0;i<3;i++){SIZE z={};GetTextExtentPoint32W(dc,part[i].c_str(),(int)part[i].size(),&z);w[i]=z.cx;all+=z.cx;}SelectObject(dc,of);
        int x=mid-all/2+dx;for(int i=0;i<3;i++){if(w[i])textAt(dc,part[i],{x,ty-16,x+w[i]+2,ty+16},sectionFont,in(i==1?RGB(132,152,204):RGB(255,255,255)),DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_NOCLIP);x+=w[i];}}
    for(int s:{-1,1}){RECT a=calArrow(s);bool can=!incidents.empty()&&(s<0?month>monthFirst():month<monthNow()),hv=can&&calHover==(s<0?-1:-2);if(hv)painting::glow(dc,{a.left-8,a.top-8,a.right+8,a.bottom+8},blue,120);
        painting::circle(dc,a,painting::mixColor(panel,blue,hv?.42:can?.12:.03),painting::mixColor(panel,RGB(120,156,255),hv?.95:can?.42:.13),1.2f);inkCenter(dc,std::wstring(1,s<0?0xE76B:0xE76C),a,smallerFont(iconFont,6),hv?RGB(255,255,255):can?RGB(190,206,250):painting::mixColor(panel,muted,.3));}
    if(painting::token){Gdiplus::Graphics g(dc);auto beam=[&](float x0,float x1,int strength){Gdiplus::LinearGradientBrush b(Gdiplus::PointF(x0-1,0),Gdiplus::PointF(x1+1,0),Gdiplus::Color(0,0,0,0),Gdiplus::Color(0,0,0,0));Gdiplus::Color c[3]={Gdiplus::Color(0,96,140,255),Gdiplus::Color((BYTE)strength,120,160,255),Gdiplus::Color(0,96,140,255)};Gdiplus::REAL at[3]={0,.5f,1};b.SetInterpolationColors(c,at,3);g.FillRectangle(&b,x0,(float)(r.top+46),x1-x0,1.f);};beam((float)r.left,(float)r.right,90);beam((float)mid-46,(float)mid+46,255);}
    int first=weekStart(),lead=calLead(),n=daysIn(month),now=ymd(today()),chosenDay=current()?ymd(local(current()->time)):0;
    for(int i=0;i<7;i++){wchar_t w[24]={};GetLocaleInfoEx(uiLocale(),LOCALE_SSHORTESTDAYNAME1+(first+i+6)%7,w,24);RECT c=calCell(i);textAt(dc,w,{c.left-3,r.top+52,c.right+3,r.top+70},captionFont,RGB(98,122,184),DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
    int keep=SaveDC(dc);IntersectClipRect(dc,r.left-4,r.top+calGrid-4,r.right+4,listBox().top);
    for(int d=1;d<=n;d++){RECT c=calCell(lead+d-1);OffsetRect(&c,dx,0);int k=(month/12)*10000+(month%12+1)*100+d,cy=(c.top+c.bottom)/2;auto it=days.find(k);const std::wstring t=std::to_wstring(d);
        if(it==days.end()){if(k==now){RECT q=c;InflateRect(&q,-3,-3);painting::circle(dc,q,in(painting::mixColor(panel,blue,.26)),in(blue),1.3f);}inkCenter(dc,t,c,k==now?smallBold:smallFont,in(k==now?RGB(214,226,255):painting::mixColor(panel,RGB(170,186,226),k>now?.24:.62)));continue;}
        COLORREF col=severityColor(it->second.severity);bool on=k==chosenDay,hv=k==calHover;if(on||hv)painting::glow(dc,{c.left-12,c.top-12,c.right+12,c.bottom+12},col,(BYTE)std::lround((on?120:70)*e));
        calOrb(dc,c,col,e,on,hv);inkCenter(dc,t,{c.left,cy-14,c.right,cy},smallBold,in(on||hv?RGB(255,255,255):painting::mixColor(col,RGB(255,255,255),.72)));
        // What it was, on the same axis under the number; two kinds stand side by side around it.
        COLORREF sign=in(on?RGB(255,255,255):painting::mixColor(col,RGB(255,255,255),.2));const int m=std::min<int>(2,(int)it->second.kinds.size()),x0=(c.left+c.right)/2;for(int i=0;i<m;i++){int x=m==1?x0:x0+(i?7:-7);RECT q={x-7,cy+1,x+7,cy+13};Kind what=it->second.kinds[i];if(what==Kind::GameCrash)painting::gamepad(dc,{x-6,cy+2,x+6,cy+12},sign,1.1f);else inkCenter(dc,std::wstring(1,kindGlyph(what)),q,smallerFont(iconFont,8),sign);}}
    RestoreDC(dc,keep);}
void paintList(HDC dc){RECT r=listRect(),b=listBody();paintCalendar(dc,r);if(incidents.empty())return;
    roundBox(dc,listBox(),rowFill,rowFill,18);r.top=listBox().top-4;
    wchar_t n[96];swprintf(n,96,i18n::text(L"문제 %d건"),(int)incidents.size());textAt(dc,n,{r.left+16,r.top+10,r.right-12,r.top+38},smallBold,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
    int nw=textWidth(dc,smallBold,n);textAt(dc,L"최근 90일",{r.left+26+nw,r.top+10,r.right-14,r.top+38},captionFont,muted,DT_RIGHT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    if(tally.size()>1)for(int i=0;i<=(int)tally.size();i++){RECT t=tileRect(i);bool on=i?only==tally[i-1].first:only==Kind::None;COLORREF back=on?tint:painting::mixColor(rowFill,well,i==tileHover?1:.55),k=on?ink:muted;roundBox(dc,t,back,back,14);
        std::wstring num=std::to_wstring(i?tally[i-1].second:(int)incidents.size());if(!i){textAt(dc,L"전체",{t.left+3,t.top,t.right-3,t.bottom},smallBold,k,DT_CENTER|DT_VCENTER|DT_SINGLELINE);continue;}
        int w=textWidth(dc,smallBold,num.c_str()),x=(t.left+t.right-w-22)/2;glyph(dc,kindGlyph(tally[i-1].first),{x-2,t.top,x+18,t.bottom},iconFont,on?RGB(157,178,255):muted);textAt(dc,num,{x+22,t.top,t.right,t.bottom},smallBold,k,DT_LEFT|DT_VCENTER|DT_SINGLELINE);}
    int keep=SaveDC(dc);IntersectClipRect(dc,b.left,b.top,b.right+6,b.bottom);int R=b.right-(listMax()?8:0);
    for(auto& i:items){int y=b.top+i.y-listY;if(y+i.h<b.top||y>b.bottom)continue;
        // One line a problem: what kind (its icon, in the colour of how bad it was), what happened, the day.
        auto& c=incidents[i.index];bool on=i.index==sel;RECT q={b.left,y+1,R,y+i.h-1};if(on||i.index==hover){COLORREF back=on?tint:painting::mixColor(rowFill,well,.7);roundBox(dc,q,back,back,14);}
        COLORREF col=severityColor(c.severity);int cy=(q.top+q.bottom)/2;painting::circle(dc,{q.left+8,cy-14,q.left+36,cy+14},painting::mixColor(on?tint:rowFill,col,.20),CLR_NONE);
        if(c.kind==Kind::GameCrash||c.kind==Kind::GameHang)painting::gamepad(dc,{q.left+14,cy-6,q.left+30,cy+7},col,1.3f);else glyph(dc,kindGlyph(c.kind),{q.left+8,cy-14,q.left+36,cy+14},smallerFont(iconFont,4),col);
        std::wstring day=dayText(local(c.time));int dw=textWidth(dc,captionFont,day.c_str());textAt(dc,day,{q.right-10-dw,q.top,q.right-6,q.bottom},captionFont,on?RGB(190,204,240):muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
        textAt(dc,happened(c),{q.left+46,q.top,q.right-16-dw,q.bottom},on?smallBold:smallFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
    if(items.empty()&&!incidents.empty())textAt(dc,L"이 달에는 찾은 문제가 없습니다",{b.left+6,b.top,b.right-6,b.top+60},smallFont,muted,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    // the list fades out where it goes on
    if(painting::token){Gdiplus::Graphics g(dc);auto fade=[&](int y0,int y1,bool down){Gdiplus::Color solid(255,GetRValue(rowFill),GetGValue(rowFill),GetBValue(rowFill)),clear(0,GetRValue(rowFill),GetGValue(rowFill),GetBValue(rowFill));Gdiplus::Rect q(b.left,y0,R-b.left,y1-y0);Gdiplus::LinearGradientBrush br(Gdiplus::Point(0,y0-1),Gdiplus::Point(0,y1+1),down?clear:solid,down?solid:clear);g.FillRectangle(&br,q);};
        if(listY<listMax())fade(b.bottom-34,b.bottom,true);
        if(listY>0)fade(b.top,b.top+22,false);}
    RestoreDC(dc,keep);RECT tr,th;if(listBar(tr,th)){COLORREF t=drag==1?RGB(110,136,220):RGB(52,80,147);roundBox(dc,th,t,t,4);}}
// Height of wrapped text in a width (what textAt draws with DT_WORDBREAK).
int textHeight(HDC dc,const std::wstring& t,HFONT f,int width){std::wstring s=i18n::text(t);auto o=SelectObject(dc,f);std::wstring w=wrapWords(dc,s,width);RECT m={0,0,width,0};DrawTextW(dc,w.c_str(),-1,&m,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);SelectObject(dc,o);return m.bottom;}
void paintDetail(HDC dc,const Incident& c){
    RECT h=heroRect();COLORREF sc=severityColor(c.severity);roundBox(dc,h,rowFill,painting::mixColor(line,sc,.45),18);picture(dc,&c,sc);int x=h.left+184,w=h.right-16;
    // Verdict: when and in what, the suspect in large letters, what happened, why.
    std::wstring t=when(c.time),prog=programAt(c,rows);if(!prog.empty())t+=L" · "+prog;
    textAt(dc,t,{x,h.top+16,w,h.top+38},captionFont,muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    {std::wstring sure=std::wstring(i18n::text(L"원인 확신"))+L" · "+i18n::text(levelWord(c.causeSure));COLORREF k=c.causeSure==Level::High?good:c.causeSure==Level::Medium?amber:muted;int pw=std::min(168,pillWidth(dc,sure)),mid=(pcRect().left+pcRect().right)/2;RECT p={mid-pw/2,h.bottom-44,mid-pw/2+pw,h.bottom-18};roundBox(dc,p,painting::mixColor(panel,k,.16),painting::mixColor(panel,k,.55),26);textAt(dc,sure,{p.left+8,p.top,p.right-8,p.bottom},captionFont,k,DT_CENTER|DT_VCENTER|DT_SINGLELINE);} // how sure, under the picture
    textAt(dc,L"가장 의심되는 곳",{x,h.top+44,w,h.top+64},smallFont,muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
    textAt(dc,suspect(c).name,{x-1,h.top+62,w,h.top+112},hugeFont,sc,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
    HFONT tf=textHeight(dc,c.title,sectionFont,w-x)>30?smallBold:sectionFont;int th=std::min(44,textHeight(dc,c.title,tf,w-x));textAt(dc,c.title,{x,h.top+118,w,h.top+120+th},tf,ink,DT_LEFT|DT_WORDBREAK);
    textAt(dc,c.summary,{x,h.top+126+th,w,h.bottom-8},smallFont,mint,DT_LEFT|DT_WORDBREAK|DT_END_ELLIPSIS);
    // What to try, in order.
    RECT st=stepsRect();if(status.empty())textAt(dc,L"먼저 해 볼 것",{st.left+2,st.top,st.right,st.top+22},smallBold,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE);else{textAt(dc,L"먼저 해 볼 것",{st.left+2,st.top,st.left+166,st.top+22},smallBold,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE);textAt(dc,status,statusRect(),captionFont,amber,DT_RIGHT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
    for(int i=0;i<std::min(3,(int)c.steps.size());i++){RECT q={st.left,st.top+28+i*40,st.right,st.top+28+i*40+36};roundBox(dc,q,rowFill,line,12);RECT b={q.left+10,q.top+6,q.left+34,q.top+30};roundBox(dc,b,tint,blue,24);
        textAt(dc,std::to_wstring(i+1),b,captionFont,ink,DT_CENTER|DT_VCENTER|DT_SINGLELINE);textAt(dc,c.steps[i],{q.left+46,q.top,q.right-12,q.bottom},smallFont,mint,DT_LEFT|DT_VCENTER|DT_SINGLELINE);}
    // Context: the readings just before, BlueAsh's own recent change (the graphics or optimization page has the undo).
    const int pad=18;RECT ctx=contextRect();roundBox(dc,ctx,rowFill,line,16);int lx=ctx.left+pad,ly=ctx.top+13;w=ctx.right;psuChips.clear();
    // A power cut: the power card instead (verdict, what this PC needs, the PSU the player picks, the last GPU draw).
    if(c.kind==Kind::PowerLoss&&!c.userPower&&c.fit!=(int)PowerFit::Unknown){PowerFit f=(PowerFit)c.fit;bool said=f==PowerFit::Short;if(said)ly-=12; /* the verdict above already says it is too weak */
        COLORREF vc=f==PowerFit::Short?danger:f==PowerFit::Enough?RGB(110,220,150):ink;
        glyph(dc,said?0xE945:0xE83F,said?RECT{lx-2,ly+25,lx+20,ly+47}:RECT{lx-2,ly-1,lx+20,ly+21},iconFont,vc);
        if(!said)textAt(dc,f==PowerFit::Enough?L"파워 용량은 이 그래픽카드에 충분합니다 · 파워 노후나 전원 케이블을 확인해 보세요":L"파워 용량을 고르면 그래픽카드와 비교해 드립니다",
            {lx+26,ly,w-pad,ly+22},smallBold,vc,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        std::wstring g=power.gpu;for(const wchar_t* cut:{L"NVIDIA GeForce ",L"NVIDIA ",L"AMD Radeon ",L"AMD "})if(g.rfind(cut,0)==0){g=g.substr(wcslen(cut));break;}
        const GpuSpec* spec=gpuSpec(power.gpu);int gw=power.gpuW>0?power.gpuW:(spec?spec->watts:0);wchar_t b[300];swprintf(b,300,i18n::text(L"%ls 최대 %dW · CPU 약 %dW · 권장 파워 %dW 이상"),g.c_str(),gw,power.cpuW,c.need);std::wstring info=b;
        if(auto r=before(c))if(r->watts>=0&&gw>0){swprintf(b,300,i18n::text(L" · 꺼지기 직전 %dW (최대의 %d%%)"),r->watts,r->watts*100/gw);info+=b;}
        textAt(dc,info,{lx+26,ly+26,w-pad,ly+46},said?smallBold:captionFont,said?ink:muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        if(said)ly+=4;
        int cx=lx+26;textAt(dc,L"내 파워",{cx,ly+52,cx+90,ly+76},captionFont,mint,DT_LEFT|DT_VCENTER|DT_SINGLELINE);{auto o=SelectObject(dc,captionFont);SIZE z{};const wchar_t* lab=i18n::text(L"내 파워");GetTextExtentPoint32W(dc,lab,(int)wcslen(lab),&z);SelectObject(dc,o);cx+=z.cx+12;}
        int trim=8;{int all=-5,n=0;for(int v:psuChoices){all+=pillWidth(dc,std::to_wstring(v)+L"W")-8+5;n++;}int over=cx+all-(w-pad);if(over>0&&n)trim+=std::min(10,(over+n-1)/n);} /* a long label: narrower chips, so the last size stays */
        for(int v:psuChoices){std::wstring t=std::to_wstring(v)+L"W";int cwid2=pillWidth(dc,t)-trim;RECT r={cx,ly+51,cx+cwid2,ly+77};if(r.right>w-pad)break;bool on=power.psu==v;bool low=v<c.need;
            roundBox(dc,r,on?(low?painting::mixColor(panel,danger,.35):blue):rowFill,on?(low?danger:blue):(low?painting::mixColor(panel,danger,.45):line),26);
            textAt(dc,t,r,captionFont,on?RGB(255,255,255):low?painting::mixColor(mint,danger,.45):mint,DT_CENTER|DT_VCENTER|DT_SINGLELINE);psuChips.push_back({r,v});cx=r.right+5;}
        return;}
    textAt(dc,std::wstring(i18n::text(L"사용 중이던 프로그램"))+L": "+(prog.empty()?std::wstring(i18n::text(L"기록에서 확인되지 않음")):prog),{lx,ly,w-pad,ly+22},smallBold,prog.empty()?muted:ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    std::wstring s;if(auto r=before(c)){wchar_t b[200];auto v=[](int n,const wchar_t* u){return n<0?std::wstring(i18n::text(L"측정 불가")):std::to_wstring(n)+u;};
        swprintf(b,200,L"%ls %ls · %ls · %ls",i18n::text(L"직전 그래픽카드"),v(r->gpu,L"%").c_str(),v(r->temp,L"°C").c_str(),v(r->watts,L"W").c_str());s=b;s+=L" ("+std::wstring(i18n::text(L"마지막 측정"))+L" "+when(r->time)+L")";}
    else s=i18n::text(L"오류 직전 측정 기록 없음");
    textAt(dc,s,{lx,ly+26,w-pad,ly+46},captionFont,muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    auto chg=changesBefore(c);textAt(dc,chg.empty()?std::wstring(i18n::text(L"최근 BlueAsh에서 바꾼 설정"))+L": "+i18n::text(L"없음"):std::wstring(i18n::text(L"최근 BlueAsh에서 바꾼 설정"))+L": "+chg.front().label+L" ("+when(chg.front().time)+L")",{lx,ly+48,w-pad,ly+68},captionFont,chg.empty()?muted:amber,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
bool listOnly=false; // only the calendar and its list are asked for (a pointer moving over it, a month sliding in)
void paint(HDC dc){
    if(loading){COLORREF hi=RGB(40,62,112);for(RECT r:{listBox(),heroRect(),stepsRect(),contextRect()})painting::skeleton(dc,r,16,left,right(),rowFill,hi);
        textAt(dc,L"Windows 기록을 확인하는 중…",heroRect(),smallFont,muted,DT_CENTER|DT_VCENTER|DT_SINGLELINE);return;}
    if(tech){
        for(int i=0;i<6;i++){RECT r=tabRect(i);bool on=i==tab;roundBox(dc,r,on?blue:rowFill,on?blue:line,12);textAt(dc,tabName(i),r,smallBold,on?RGB(255,255,255):mint,DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
        paintTech(dc);}
    else if(incidents.empty()){RECT h=heroRect();roundBox(dc,h,rowFill,denied?line:painting::mixColor(line,good,.45),18);picture(dc,nullptr,denied?muted:good);int x=h.left+36,w=h.right-36;
        textAt(dc,L"최근 90일",{x,h.top+286,w,h.top+308},smallFont,muted,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        if(!denied)textAt(dc,L"문제 없음",{x,h.top+306,w,h.top+358},hugeFont,good,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        textAt(dc,denied?L"Windows 기록을 읽을 권한이 없습니다":L"최근 90일 동안 Windows 기록에서 찾은 문제가 없습니다",{x,h.top+366,w,h.top+410},smallBold,ink,DT_CENTER|DT_WORDBREAK);
        textAt(dc,L"기록이 없다고 PC에 문제가 전혀 없다는 뜻은 아닙니다. Windows가 기록을 남기기 전에 꺼지면 기록이 남지 않을 수 있습니다.",{x,h.top+418,w,h.bottom-12},smallFont,muted,DT_CENTER|DT_WORDBREAK|DT_END_ELLIPSIS);paintList(dc);}
    else{auto c=current();if(c&&!listOnly)paintDetail(dc,*c);paintList(dc);}
    if(tech&&!status.empty())textAt(dc,status,statusRect(),smallFont,amber,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}

LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE:{page=h;loading=false;tech=false;drag=0;status.clear(); /* fresh state: the last page may have been closed mid-scan */
        pageButton(h,i18n::text(L"기술 정보 보기"),36,556,180,501);pageButton(h,i18n::text(L"다시 검사"),226,556,130,502);pageButton(h,i18n::text(L"측정 기록 지우기"),366,556,170,509);pageButton(h,i18n::text(L"닫기"),696,556,120,503);
        int w=(816-36-5*10)/6;const wchar_t* names[]={L"오류 코드 복사",L"검색어 복사",L"웹에서 검색",L"Microsoft 문서",L"이벤트 뷰어",L"내보내기"};const int ids[]={504,505,506,507,510,508};for(int i=0;i<6;i++)pageButton(h,i18n::text(names[i]),36+i*(w+10),556,w,ids[i]);
        pageButton(h,i18n::text(L"‹ 쉬운 설명"),36,500,150,511);
        if(!hugeFont)hugeFont=CreateFontW(-40,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,i18n::fontFamily());
        hover=-1;calHover=0;month=monthNow();calDir=0;
        if(!mono)mono=CreateFontW(-13,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,FIXED_PITCH,L"Consolas");
        place();scan();return 0;}
    case WM_SIZE:place();return 0;
    case WM_APP+231:{std::unique_ptr<stabcollect::Result> r((stabcollect::Result*)lp);if((int)wp==scanGen)loaded(r.get());return 0;}
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);HDC m=CreateCompatibleDC(dc);HBITMAP b=CreateCompatibleBitmap(dc,std::max(1L,r.right),std::max(1L,r.bottom));auto o=SelectObject(m,b);
        listOnly=ps.rcPaint.right<=mainL();eraseCarbon(h,m);paint(m);listOnly=false;BitBlt(dc,ps.rcPaint.left,ps.rcPaint.top,ps.rcPaint.right-ps.rcPaint.left,ps.rcPaint.bottom-ps.rcPaint.top,m,ps.rcPaint.left,ps.rcPaint.top,SRCCOPY);SelectObject(m,o);DeleteObject(b);DeleteDC(m);EndPaint(h,&ps);return 0;}
    case WM_TIMER:if(wp==21){if(dlssui::nowMs()-calAt0>200){calDir=0;KillTimer(h,21);}RECT r=listRect();InvalidateRect(h,&r,FALSE);}return 0;
    case WM_MOUSEWHEEL:if(tech){techTop=std::max(0,techTop+(GET_WHEEL_DELTA_WPARAM(wp)>0?-3:3));RECT r=techBox();InvalidateRect(h,&r,FALSE);return 0;}{POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};ScreenToClient(h,&p);RECT q=listRect();q.bottom=listBox().top;if(!loading&&!incidents.empty()&&PtInRect(&q,p)){showMonth(month+(GET_WHEEL_DELTA_WPARAM(wp)>0?-1:1));return 0;}} /* over the calendar: the month */
        if(!loading&&listMax()){listY=std::clamp(listY-GET_WHEEL_DELTA_WPARAM(wp)*rowH*2/WHEEL_DELTA,0,listMax());hover=-1;RECT r=listRect();InvalidateRect(h,&r,FALSE);}return 0;
    case WM_SETCURSOR:if((HWND)wp==h){POINT p;GetCursorPos(&p);ScreenToClient(h,&p);bool hand=false;
            if(tech){for(int i=0;i<6;i++){RECT r=tabRect(i);hand|=PtInRect(&r,p)!=FALSE;}}else if(!loading){hand=listAt(p)>=0||tileAt(p)>=0||calHit(p)!=0;for(auto& q:psuChips)hand|=PtInRect(&q.first,p)!=FALSE;}
            {RECT tr,th;if(!loading&&(tech?techBar(tr,th):listBar(tr,th))&&PtInRect(&tr,p))hand=true;}
            if(hand){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}}break;
    // Scroll bars: press the thumb and drag; pressing the track jumps there and keeps dragging.
    case WM_MOUSEMOVE:if(drag){int y=(short)HIWORD(lp);RECT tr,th;
            if(drag==1&&listBar(tr,th)){int span=(tr.bottom-tr.top)-(th.bottom-th.top);listY=std::clamp(dragTop0+(y-dragY0)*listMax()/std::max(1,span),0,listMax());RECT r=listRect();InvalidateRect(h,&r,FALSE);return 0;}
            if(drag==2&&techBar(tr,th)){int n=(int)techLines.size(),vis=techVisible(),span=(tr.bottom-tr.top)-(th.bottom-th.top);techTop=std::clamp(dragTop0+(y-dragY0)*(n-vis)/std::max(1,span),0,n-vis);}InvalidateRect(h,nullptr,FALSE);return 0;}
        if(!tech&&!loading){int d=listAt({(short)LOWORD(lp),(short)HIWORD(lp)}),k=tileAt({(short)LOWORD(lp),(short)HIWORD(lp)}),q=calHit({(short)LOWORD(lp),(short)HIWORD(lp)});if(d!=hover||k!=tileHover||q!=calHover){hover=d;tileHover=k;calHover=q;RECT r=listRect();InvalidateRect(h,&r,FALSE);TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);}}return 0;
    case WM_MOUSELEAVE:if(hover>=0||tileHover>=0||calHover){hover=tileHover=-1;calHover=0;RECT r=listRect();InvalidateRect(h,&r,FALSE);}return 0;
    case WM_LBUTTONUP:if(drag){drag=0;ReleaseCapture();InvalidateRect(h,nullptr,FALSE);}return 0;
    case WM_CAPTURECHANGED:if(drag&&(HWND)lp!=h){drag=0;InvalidateRect(h,nullptr,FALSE);}return 0;
    case WM_LBUTTONDOWN:{POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};
        if(loading)return 0;
        {RECT tr,th;if(!tech&&listBar(tr,th)&&PtInRect(&tr,p)){if(!PtInRect(&th,p)){int span=(tr.bottom-tr.top)-(th.bottom-th.top);listY=std::clamp((int)((p.y-tr.top-(th.bottom-th.top)/2)*listMax()/std::max(1L,(long)span)),0,listMax());}drag=1;dragY0=p.y;dragTop0=listY;SetCapture(h);InvalidateRect(h,nullptr,FALSE);return 0;}
            if(tech&&techBar(tr,th)&&PtInRect(&tr,p)){
            if(!PtInRect(&th,p)){int n=(int)techLines.size(),vis=techVisible(),span=(tr.bottom-tr.top)-(th.bottom-th.top);techTop=std::clamp((int)((p.y-tr.top-(th.bottom-th.top)/2)*(n-vis)/std::max(1L,(long)span)),0,n-vis);}
            drag=2;dragY0=p.y;dragTop0=techTop;SetCapture(h);InvalidateRect(h,nullptr,FALSE);return 0;}}
        if(tech){for(int i=0;i<6;i++){RECT r=tabRect(i);if(PtInRect(&r,p)&&i!=tab){tab=i;showButtons();}}}
        else{for(auto& q:psuChips)if(PtInRect(&q.first,p)){if(q.second!=power.psu)pickPsu(q.second);return 0;}
            if(int k=tileAt(p);k>=0){only=k?tally[k-1].first:Kind::None;buildList();listY=0;if(only!=Kind::None&&current()&&group(current()->kind)!=only)for(int i=0;i<(int)incidents.size();i++)if(group(incidents[i].kind)==only){choose(i);break;}showChosen();RECT r=listRect();InvalidateRect(h,&r,FALSE);return 0;} /* one kind only; its newest is chosen */
            if(int k=calHit(p);k<0){showMonth(month+(k==-1?-1:1));return 0;}else if(k>0){auto& v=days[k].list;auto at=std::find(v.begin(),v.end(),sel);choose(at==v.end()||at+1==v.end()?v[0]:*(at+1));return 0;} /* pressed again: the day's next problem */
            choose(listAt(p));}return 0;}
    case WM_COMMAND:if(HIWORD(wp)==BN_CLICKED){int id=LOWORD(wp);const Incident* c=current();
        if(id==503)DestroyWindow(h);
        else if(id==502)scan();
        else if(id==509){bool gone=true;for(bool prev:{false,true}){std::wstring p=stabcollect::telemetryPath(prev);if(GetFileAttributesW(p.c_str())!=INVALID_FILE_ATTRIBUTES&&!DeleteFileW(p.c_str()))gone=false;}
            {std::lock_guard<std::mutex> k(stabcollect::recorder.lock);stabcollect::recorder.ring.clear();}rows.clear();setStatus(gone?i18n::text(L"BlueAsh가 남긴 측정 기록을 지웠습니다. Windows 기록은 그대로입니다."):i18n::text(L"측정 기록을 지우지 못했습니다."));}
        else if(id==501&&c){tech=true;tab=0;showButtons();}
        else if(id==511){tech=false;showButtons();}
        else if(!c)return 0;
        else if(id==504){std::wstring t;for(auto& k:c->codes)t+=k.label+L": "+k.value+L"\r\n";setStatus(copyText(safe(t))?i18n::text(L"오류 코드를 복사했습니다."):i18n::text(L"복사하지 못했습니다."));}
        else if(id==505){setStatus(copyText(safe(searchText(*c)))?i18n::text(L"검색어를 복사했습니다."):i18n::text(L"복사하지 못했습니다."));}
        else if(id==506){std::wstring q=safe(searchText(*c));if(!q.empty())ShellExecuteW(h,L"open",(L"https://www.google.com/search?q="+urlEncode(q)).c_str(),nullptr,nullptr,SW_SHOWNORMAL);}
        else if(id==507){if(auto u=docUrl(*c))ShellExecuteW(h,L"open",u,nullptr,nullptr,SW_SHOWNORMAL);}
        else if(id==510){ShellExecuteW(h,L"open",L"eventvwr.msc",nullptr,nullptr,SW_SHOWNORMAL);setStatus(i18n::text(L"이벤트 뷰어를 열었습니다. 원본 로그 탭의 원본 이름·이벤트 ID로 찾으세요."));}
        else if(id==508){wchar_t file[MAX_PATH]=L"BlueAsh-stability.txt";OPENFILENAMEW o={};o.lStructSize=sizeof(o);o.hwndOwner=win;o.lpstrFilter=L"Text (*.txt)\0*.txt\0";o.lpstrFile=file;o.nMaxFile=MAX_PATH;o.lpstrDefExt=L"txt";o.Flags=OFN_OVERWRITEPROMPT|OFN_NOCHANGEDIR;
            if(GetSaveFileNameW(&o)){std::wstring t=L"BlueAsh Stability Guard · "+std::wstring(appVersion)+L"\r\n"+std::wstring(i18n::text(c->title))+L"\r\n"+std::wstring(i18n::text(c->summary))+L"\r\n\r\n";
                for(int i=0;i<6;i++){t+=L"===== "+std::wstring(i18n::text(tabName(i)))+L" =====\r\n"+techText(*c,i)+L"\r\n";}t=safe(t);
                int n=WideCharToMultiByte(CP_UTF8,0,t.c_str(),(int)t.size(),nullptr,0,nullptr,nullptr);std::string u(n,'\0');WideCharToMultiByte(CP_UTF8,0,t.c_str(),(int)t.size(),&u[0],n,nullptr,nullptr);
                FILE* f=_wfopen(file,L"wb");bool ok=false;if(f){fwrite("\xEF\xBB\xBF",1,3,f);ok=fwrite(u.data(),1,u.size(),f)==u.size();fclose(f);}setStatus(ok?i18n::text(L"내보냈습니다."):i18n::text(L"설정을 저장하지 못했습니다."));}}
        }return 0;
    case WM_CTLCOLORSTATIC:{wchar_t cls[16]={};GetClassNameW((HWND)lp,cls,16);if(!_wcsicmp(cls,L"Edit")){HDC dc=(HDC)wp;SetTextColor(dc,mint);SetBkColor(dc,panel);return (LRESULT)panelBrush;}return pageStatic(wp,lp);}
    case WM_DRAWITEM:drawButton((DRAWITEMSTRUCT*)lp);return TRUE;
    case WM_CLOSE:DestroyWindow(h);return 0;
    case WM_DESTROY:page=nullptr;loading=false;drag=0;++scanGen;return 0;
    }return DefWindowProcW(h,msg,wp,lp);}
// ---- The warning window: "BlueAsh Stability Guard", red, the mark in red, what was found and its plain explanation,
// with 나중에 and 원인 분석 (opens this page on that incident). Topmost, centred on the screen BlueAsh is on. A full-screen
// game in front holds it back until the game is left (SHQueryUserNotificationState), so it never covers play.
HWND alertWin=nullptr;Incident alertIncident;std::vector<Incident> alertQueue;int alertHover=0;ULONGLONG lastGpuAlert=0;
const COLORREF redInk=RGB(255,140,146),redFill=RGB(214,48,62);
RECT alertLater(){return {300,262,404,304};}RECT alertOpen(){return {414,262,532,304};}RECT alertX(){return {520,16,548,44};}
void paintAlert(HDC dc,RECT rc){
    if(painting::token){Gdiplus::Graphics g(dc);Gdiplus::LinearGradientBrush b(Gdiplus::Point(0,0),Gdiplus::Point(0,rc.bottom),Gdiplus::Color(255,74,14,22),Gdiplus::Color(255,22,8,14));g.FillRectangle(&b,0,0,rc.right,rc.bottom);}
    else{HBRUSH b=CreateSolidBrush(RGB(40,10,16));FillRect(dc,&rc,b);DeleteObject(b);}
    painting::glow(dc,{-20,-30,150,120},RGB(255,50,64),70);
    if(!painting::drawLogo(dc,{28,26,80,78},true))glyph(dc,0xE7BA,{28,26,80,78},iconBig,redInk);
    textAt(dc,L"BlueAsh Stability Guard",{96,26,500,48},smallBold,redInk,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
    textAt(dc,alertIncident.title,{96,50,532,104},sectionFont,ink,DT_LEFT|DT_WORDBREAK);
    textAt(dc,alertIncident.summary,{28,114,532,200},font,RGB(240,214,218),DT_LEFT|DT_WORDBREAK);
    std::wstring meta=when(alertIncident.time);if(!alertIncident.searches.empty())meta+=L" · "+alertIncident.searches.front();{std::wstring prog=programAt(alertIncident,stabcollect::readings());if(!prog.empty())meta+=L" · "+prog;}
    textAt(dc,meta,{28,208,532,230},captionFont,RGB(196,150,156),DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    roundBox(dc,alertLater(),alertHover==1?RGB(78,24,34):RGB(52,16,24),RGB(120,40,52),12);textAt(dc,L"나중에",alertLater(),smallBold,ink,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    roundBox(dc,alertOpen(),alertHover==2?RGB(236,64,78):redFill,alertHover==2?RGB(236,64,78):redFill,12);textAt(dc,L"원인 분석",alertOpen(),smallBold,RGB(255,255,255),DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    glyph(dc,0xE711,alertX(),iconFont,alertHover==3?ink:RGB(196,150,156));}
int alertHit(POINT p){RECT a=alertLater(),b=alertOpen(),x=alertX();return PtInRect(&a,p)?1:PtInRect(&b,p)?2:PtInRect(&x,p)?3:0;}
LRESULT CALLBACK alertProc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);HDC mem=CreateCompatibleDC(dc);HBITMAP b=CreateCompatibleBitmap(dc,r.right,r.bottom);auto o=SelectObject(mem,b);
        paintAlert(mem,r);BitBlt(dc,0,0,r.right,r.bottom,mem,0,0,SRCCOPY);SelectObject(mem,o);DeleteObject(b);DeleteDC(mem);EndPaint(h,&ps);return 0;}
    case WM_NCHITTEST:{LRESULT x=DefWindowProcW(h,m,w,l);if(x!=HTCLIENT)return x;POINT p={(short)LOWORD(l),(short)HIWORD(l)};ScreenToClient(h,&p);return alertHit(p)?HTCLIENT:HTCAPTION;} // drag anywhere else
    case WM_MOUSEMOVE:{POINT p={(short)LOWORD(l),(short)HIWORD(l)};int hv=alertHit(p);if(hv!=alertHover){alertHover=hv;InvalidateRect(h,nullptr,FALSE);TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);}return 0;}
    case WM_MOUSELEAVE:if(alertHover){alertHover=0;InvalidateRect(h,nullptr,FALSE);}return 0;
    case WM_SETCURSOR:if(alertHover){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}break;
    case WM_LBUTTONUP:{POINT p={(short)LOWORD(l),(short)HIWORD(l)};int hv=alertHit(p);
        if(hv==2){Time t=alertIncident.time;DestroyWindow(h);wantTime=t;ShowWindow(win,SW_SHOW);ShowWindow(win,SW_RESTORE);SetForegroundWindow(win);
            if(page){scan();}else{openPage(proc,L"BlueAshStability",17);}}
        else if(hv==1||hv==3){DestroyWindow(h);}
        return 0;}
    case WM_KEYDOWN:if(w==VK_ESCAPE){DestroyWindow(h);}return 0;
    case WM_DESTROY:alertWin=nullptr;alertHover=0;return 0;
    }return DefWindowProcW(h,m,w,l);}
bool fullScreenBusy(){QUERY_USER_NOTIFICATION_STATE q;if(SHQueryUserNotificationState(&q)!=S_OK)return false;return q==QUNS_RUNNING_D3D_FULL_SCREEN||q==QUNS_BUSY||q==QUNS_PRESENTATION_MODE;}
void CALLBACK alertRetry(HWND,UINT,UINT_PTR,DWORD);
void showAlertNow(const Incident& c){
    alertIncident=c;if(alertWin){DestroyWindow(alertWin);}
    static bool reg=false;if(!reg){WNDCLASSW wc={};wc.lpfnWndProc=alertProc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"BlueAshGuard";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&wc);reg=true;}
    HMONITOR mon=MonitorFromWindow(win,MONITOR_DEFAULTTOPRIMARY);MONITORINFO mi={};mi.cbSize=sizeof(mi);GetMonitorInfoW(mon,&mi);RECT wa=mi.rcWork;dpi::down(wa); // design coordinates like every window of ours
    const int W=560,H=328;int x=(wa.left+wa.right-W)/2,y=(wa.top+wa.bottom-H)/2;
#ifdef BLUEASH_TT
    if(GetEnvironmentVariableW(L"BLUEASH_TT_ALERT",nullptr,0)){x=-3000;} /* test builds: off screen, never over the person's work */
#endif
    alertWin=CreateWindowExW(WS_EX_TOPMOST,L"BlueAshGuard",L"BlueAsh Stability Guard",WS_POPUP,x,y,W,H,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);if(!alertWin){return;}
    COLORREF border=RGB(170,44,58);roundCorners(alertWin);DwmSetWindowAttribute(alertWin,34,&border,sizeof(border));
    ShowWindow(alertWin,SW_SHOW);SetForegroundWindow(alertWin);}
// Shows now, or once no full-screen program is in front (checked every 3 s).
void showAlert(const Incident& c){if(fullScreenBusy()){alertQueue.push_back(c);SetTimer(win,0xB1E,3000,alertRetry);return;}showAlertNow(c);}
void CALLBACK alertRetry(HWND,UINT,UINT_PTR,DWORD){if(alertQueue.empty()){KillTimer(win,0xB1E);return;}if(fullScreenBusy()){return;}KillTimer(win,0xB1E);Incident c=alertQueue.back();alertQueue.clear();showAlertNow(c);}
// ---- Live watch: a game crash or hang (Application Error 1000 / Application Hang 1002) and a graphics driver timeout
// (Display 4101, nvlddmkm, amdkmdag) as Windows writes them (EvtSubscribe, future records only). The record goes to the
// main window (WM_APP+232) and becomes one incident; driver records within 3 minutes are one alert.
EVT_HANDLE subApp=nullptr,subSys=nullptr;
DWORD WINAPI onRecord(EVT_SUBSCRIBE_NOTIFY_ACTION a,PVOID,EVT_HANDLE e){if(a!=EvtSubscribeActionDeliver){return 0;}auto* ev=new Event(parse(stabcollect::renderXml(e)));
    Kind k=kindOf(*ev);if((k==Kind::GameCrash||k==Kind::GameHang||k==Kind::GpuTimeout)&&PostMessageW(win,WM_APP+232,0,(LPARAM)ev)){return 0;}delete ev;return 0;}
void watch(){if(subApp||subSys){return;}
    subApp=EvtSubscribe(nullptr,nullptr,L"Application",L"*[System[(Provider[@Name='Application Error'] and EventID=1000) or (Provider[@Name='Application Hang'] and EventID=1002)]]",nullptr,nullptr,onRecord,EvtSubscribeToFutureEvents);
    subSys=EvtSubscribe(nullptr,nullptr,L"System",L"*[System[(Provider[@Name='Display'] and EventID=4101) or Provider[@Name='nvlddmkm'] or Provider[@Name='amdkmdag']]]",nullptr,nullptr,onRecord,EvtSubscribeToFutureEvents);}
void unwatch(){if(subApp){EvtClose(subApp);}if(subSys){EvtClose(subSys);}subApp=subSys=nullptr;}
void recorded(Event* e){std::unique_ptr<Event> held(e);if(kindOf(*e)==Kind::GpuTimeout){if(GetTickCount64()-lastGpuAlert<180000){return;}lastGpuAlert=GetTickCount64();}
    auto v=build({*e},stabcollect::utcOffset());if(!v.empty()){showAlert(v.front());}}
// At start: watch live records, and (on a worker thread) a power loss or blue screen newer than the last one looked at,
// from the last 3 days, opens the warning window (WM_APP+230 carries the incident to the main window).
std::atomic<int> recentProblems{-1}; // problems found in the last 30 days, -1 while reading
void checkAtStart(){watch();CreateThread(nullptr,0,[](LPVOID)->DWORD{
#ifdef BLUEASH_TT
        if(GetEnvironmentVariableW(L"BLUEASH_TT_ALERT",nullptr,0)){Sleep(1500);auto r=stabcollect::collect(30);auto v=build(r.events,stabcollect::utcOffset(),stabcollect::power());if(!v.empty()){auto* c=new Incident(v.front());if(!PostMessageW(win,WM_APP+230,0,(LPARAM)c)){delete c;}}return 0;} /* test builds: the newest incident at once */
#endif
        Sleep(600);auto r=stabcollect::collect(3); /* right after start: the main window exists by now */auto v=build(r.events,stabcollect::utcOffset(),stabcollect::power());const Incident* top=nullptr;for(auto& c:v){if(c.boot&&(!top||c.boot>top->boot))top=&c;}
        std::wstring seen=regString(configPath,L"StabilitySeen");if(top&&_wcstoui64(seen.c_str(),nullptr,10)<top->boot){saveString(configPath,L"StabilitySeen",std::to_wstring(top->boot));auto* c=new Incident(*top);if(!PostMessageW(win,WM_APP+230,0,(LPARAM)c)){delete c;}}
        SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_LOWEST);auto m=stabcollect::collect(30);recentProblems=(int)build(m.events,stabcollect::utcOffset(),stabcollect::power()).size();PostMessageW(win,WM_APP+252,0,0);return 0;},nullptr,0,nullptr);} // the dashboard tile
}
