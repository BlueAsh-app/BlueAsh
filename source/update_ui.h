#pragma once
#include "i18n.h"
#include <winhttp.h>
#include <thread>
// Updates come from the BlueAsh relay (relay/worker.js): /update/check answers in plain text (version, date, size,
// one "note=" line per change) and counts installs by a random id; the updater (updater/Update.ps1) downloads
// /update/manifest.json's ZIP, checks its SHA-256 and swaps the files.
const wchar_t* appVersion=L"2.38.4";
const wchar_t* updateHost=L"modepulse-relay.modepulse.workers.dev";
HANDLE updaterProcess=nullptr;
struct UpdateInfo{std::wstring version,date,error;std::vector<std::wstring> notes;long long size=0;};
// "1.2.3" -> comparable number; anything malformed is 0 (never newer).
long long versionNumber(const std::wstring& v){long long n=0;int parts=0;size_t i=0;
 while(parts<3){size_t j=i;while(j<v.size()&&iswdigit(v[j]))j++;if(j==i||j-i>4)return 0;n=n*10000+std::stoll(v.substr(i,j-i));parts++;if(parts<3){if(j>=v.size()||v[j]!=L'.')return 0;j++;}i=j;}
 return i==v.size()?n:0;}
std::wstring installId(){
 // Random, made on this PC, never tied to a name or account: lets the relay count users without knowing who they are.
 auto id=regString(configPath,L"InstallId");if(id.size()==32)return id;
 GUID g;if(FAILED(CoCreateGuid(&g)))return L"";wchar_t b[33];swprintf(b,33,L"%08lx%04x%04x%02x%02x%02x%02x%02x%02x%02x%02x",g.Data1,g.Data2,g.Data3,g.Data4[0],g.Data4[1],g.Data4[2],g.Data4[3],g.Data4[4],g.Data4[5],g.Data4[6],g.Data4[7]);
 saveString(configPath,L"InstallId",b);return b;}
// Release channel: "beta" (registry UpdateChannel, the developer's PC) gets a build first through /update/beta.json;
// everyone else follows /update/manifest.json once source/release.ps1 -Promote moves the build there.
bool betaChannel(){return regString(configPath,L"UpdateChannel")==L"beta";}
// Coupons are a Korean-only trial: the row shows on the developer's PC until the other languages are in.
bool couponsOn(){static const bool on=betaChannel();return on;}
// Not counted: test builds, and a BlueAsh started by an AI coding session (Claude Code sets CLAUDECODE, Codex sets CODEX_*):
// those run with their own copy of the registry, so every session would look like a new install.
inline bool aiStarted(){static int v=-1;if(v<0){v=0;
#ifdef BLUEASH_TT
    v=1;
#endif
    if(!v&&GetEnvironmentVariableW(L"CLAUDECODE",nullptr,0))v=1;
    if(!v){wchar_t* env=GetEnvironmentStringsW();if(env){for(wchar_t* p=env;*p;p+=wcslen(p)+1)if(!_wcsnicmp(p,L"CODEX_",6)){v=1;break;}FreeEnvironmentStringsW(env);}}}return v==1;}
bool usageStats(){return !aiStarted()&&regString(configPath,L"UsageStats")!=L"0";}
// One request to the relay (blocking: call it on a worker thread). Returns the HTTP status, 0 when unreachable.
// reply: the answer's body (up to 4 MB); wait: how long the answer may take (an AI translation takes seconds).
DWORD relayRequest(const wchar_t* verb,const std::wstring& path,const std::string& body=std::string(),std::string* reply=nullptr,int wait=10000){
 HINTERNET s=WinHttpOpen(L"BlueAsh",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0),c=nullptr,r=nullptr;DWORD status=0,size=sizeof(status);
 if(s){WinHttpSetTimeouts(s,5000,5000,wait,wait);c=WinHttpConnect(s,updateHost,INTERNET_DEFAULT_HTTPS_PORT,0);}
 if(c)r=WinHttpOpenRequest(c,verb,path.c_str(),nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH);
 const wchar_t* type=body.empty()?nullptr:L"Content-Type: application/json; charset=utf-8";
 if(r&&WinHttpSendRequest(r,type,type?(DWORD)-1L:0,body.empty()?nullptr:(LPVOID)body.data(),(DWORD)body.size(),(DWORD)body.size(),0)&&WinHttpReceiveResponse(r,nullptr))
  {WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&size,nullptr);
   if(reply){char buf[16384];DWORD n=0;while(WinHttpReadData(r,buf,sizeof(buf),&n)&&n&&reply->size()<(4u<<20))reply->append(buf,n);}}
 for(HINTERNET h:{r,c,s}){if(h)WinHttpCloseHandle(h);}return status;
}
// Anonymous problem count (relay/feedback.js PROBLEMS): only the kind, version and the random install id, once per kind
// per run, and only with 익명 사용 통계 on. It tells the developer that something breaks before anyone writes in.
// The error the user saw goes with the problem (detail): one line, 300 characters, the user's folder hidden first.
std::wstring problemText(std::wstring s){wchar_t home[MAX_PATH]={};DWORD n=GetEnvironmentVariableW(L"USERPROFILE",home,MAX_PATH);
 if(n&&n<MAX_PATH){std::wstring h=home,low=s,lh=h;for(auto& c:low)c=towlower(c);for(auto& c:lh)c=towlower(c);for(size_t at;(at=low.find(lh))!=std::wstring::npos;){s.replace(at,h.size(),L"%USERPROFILE%");low.replace(at,h.size(),L"%userprofile%");}}
 for(auto& c:s){if(c<32)c=L' ';}if(s.size()>300)s.resize(300);return s;}
std::wstring urlPart(const std::wstring& s){std::string u;int n=WideCharToMultiByte(CP_UTF8,0,s.c_str(),(int)s.size(),nullptr,0,nullptr,nullptr);u.resize(n);WideCharToMultiByte(CP_UTF8,0,s.c_str(),(int)s.size(),&u[0],n,nullptr,nullptr);
 std::wstring out;const char* hex="0123456789ABCDEF";for(unsigned char c:u){if(isalnum(c)||c=='-'||c=='_'||c=='.'||c=='~')out+=(wchar_t)c;else{out+=L'%';out+=(wchar_t)hex[c>>4];out+=(wchar_t)hex[c&15];}}return out;}
void reportProblem(const wchar_t* kind,const std::wstring& detail){
 static std::set<std::wstring> sent;if(!usageStats()||!sent.insert(kind).second)return;
 auto id=installId();if(id.empty())return;std::wstring d=problemText(detail);auto* path=new std::wstring(std::wstring(L"/problem?id=")+id+L"&v="+appVersion+L"&k="+kind+(d.empty()?L"":L"&d="+urlPart(d)));
 HANDLE t=CreateThread(nullptr,0,[](LPVOID p)->DWORD{auto* s=(std::wstring*)p;relayRequest(L"GET",*s);delete s;return 0;},path,0,nullptr);if(t)CloseHandle(t);else delete path;
}
// Runs on a worker thread: everything it needs is copied in, the result goes back to the main window (WM_APP+178).
// Set once the relay is unreachable but blueash.app/mirror answers (mainland China blocks *.workers.dev): the update
// feed then goes through the mirror too (the updater fetches the parts next to the feed's manifest).
std::atomic<bool> updateMirror{false};
UpdateInfo fetchUpdate(std::wstring path){
 UpdateInfo u;std::string body;DWORD status=0;
 auto get=[&](const wchar_t* host,const std::wstring& p){HINTERNET s=WinHttpOpen(L"BlueAsh",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0),c=nullptr,r=nullptr;DWORD size=sizeof(status);status=0;body.clear();
  if(s){WinHttpSetTimeouts(s,5000,5000,8000,8000);c=WinHttpConnect(s,host,INTERNET_DEFAULT_HTTPS_PORT,0);}
  if(c)r=WinHttpOpenRequest(c,L"GET",p.c_str(),nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH);
  if(r&&WinHttpSendRequest(r,nullptr,0,nullptr,0,0,0)&&WinHttpReceiveResponse(r,nullptr)&&WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&size,nullptr)&&status==200){
   char buf[4096];DWORD n=0;while(WinHttpReadData(r,buf,sizeof(buf),&n)&&n&&body.size()<65536)body.append(buf,n);}
  for(HINTERNET h:{r,c,s})if(h)WinHttpCloseHandle(h);};
 get(updateHost,path);
 if(!status&&path.rfind(L"/update/",0)==0){get(L"blueash.app",L"/mirror"+path);if(status==200)updateMirror=true;}
 if(status!=200)u.error=status?i18n::text(L"업데이트 서버 응답 ")+std::to_wstring(status)+i18n::text(L" · 잠시 뒤 다시 확인해 주세요"):i18n::text(L"업데이트 서버에 연결하지 못했습니다 · 인터넷 연결을 확인하세요");
 int wn=MultiByteToWideChar(CP_UTF8,0,body.data(),(int)body.size(),nullptr,0);std::wstring text(wn,0);if(wn)MultiByteToWideChar(CP_UTF8,0,body.data(),(int)body.size(),&text[0],wn);
 size_t at=0;while(at<text.size()){size_t e=text.find(L'\n',at);if(e==std::wstring::npos)e=text.size();std::wstring line=text.substr(at,e-at);at=e+1;
  if(!line.empty()&&line.back()==L'\r'){line.pop_back();}auto eq=line.find(L'=');if(eq==std::wstring::npos){continue;}auto k=line.substr(0,eq),v=line.substr(eq+1);
  if(k==L"version")u.version=v;else if(k==L"date")u.date=v;else if(k==L"size")u.size=wcstoll(v.c_str(),nullptr,10);else if(k==L"note"&&u.notes.size()<12)u.notes.push_back(v.substr(0,200));}
 if(u.error.empty()&&!versionNumber(u.version))u.error=i18n::text(L"업데이트 정보를 읽지 못했습니다");
 return u;
}
// The updater (updater/Update.ps1) has no window: it writes update-progress.txt (state, step, part, detail, version)
// and the 업데이트 page draws it. state: working | done | latest | error | cancel (cancel is ours).
struct UpdateRun{std::wstring state,step,detail,version;double part=-1;std::wstring stage;};
// The updater's step when it failed (stage=) names the problem, so the owner's list says where updates break.
std::wstring failKind(const UpdateRun& r){for(const wchar_t* s:{L"start",L"download",L"hash",L"extract",L"antivirus",L"write",L"close",L"apply",L"launch"})if(r.stage==s)return L"update-fail-"+r.stage;return L"update-fail";}
// "Run as administrator" ticked in this exe's properties (AppCompatFlags Layers RUNASADMIN, per user or for all users).
bool runAsAdminSet(){std::wstring exe=executable();for(HKEY hive:{HKEY_CURRENT_USER,HKEY_LOCAL_MACHINE}){wchar_t v[512]={};DWORD n=sizeof(v),type=0;
    if(RegGetValueW(hive,L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers",exe.c_str(),RRF_RT_REG_SZ,&type,v,&n)==ERROR_SUCCESS&&wcsstr(v,L"RUNASADMIN"))return true;}return false;}
bool selfElevated(); // support_ui.h
// What the owner needs to tell failures apart: the error text plus how this BlueAsh runs.
std::wstring failDetail(const UpdateRun& r){std::wstring d=r.step;if(runAsAdminSet())d+=L" · runas";if(selfElevated())d+=L" · admin";return d;}
std::wstring progressPath(){wchar_t local[MAX_PATH]={};if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,local)))return L"";return std::wstring(local)+dataSub()+L"\\update-progress.txt";}
bool readRun(UpdateRun& r,std::wstring* locale=nullptr,ULONGLONG since=0){
 HANDLE f=CreateFileW(progressPath().c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);if(f==INVALID_HANDLE_VALUE)return false;
 FILETIME written={};if(since&&(!GetFileTime(f,nullptr,nullptr,&written)||(((ULONGLONG)written.dwHighDateTime<<32)|written.dwLowDateTime)<since)){CloseHandle(f);return false;}
 char data[4096];DWORD n=0;BOOL ok=ReadFile(f,data,sizeof(data),&n,nullptr);CloseHandle(f);if(!ok||!n)return false;
 int wn=MultiByteToWideChar(CP_UTF8,0,data,(int)n,nullptr,0);std::wstring text(wn,0);MultiByteToWideChar(CP_UTF8,0,data,(int)n,&text[0],wn);
 UpdateRun next;size_t at=0;while(at<text.size()){size_t e=text.find(L'\n',at);if(e==std::wstring::npos){e=text.size();}auto line=text.substr(at,e-at);at=e+1;auto eq=line.find(L'=');if(eq==std::wstring::npos){continue;}
  auto k=line.substr(0,eq),v=line.substr(eq+1);if(k==L"state")next.state=v;else if(k==L"step")next.step=v;else if(k==L"detail")next.detail=v;else if(k==L"version")next.version=v;else if(k==L"stage")next.stage=v;else if(k==L"part")next.part=wcstod(v.c_str(),nullptr);else if(k==L"language"&&locale)*locale=v;}
 if(next.state.empty()){return false;}r=next;return true;
}
// Patch history: every stable release with its changes, newest first (relay/public/update/history.txt, which
// source/release.ps1 grows by one block per release: version=, date=, note= lines, blocks split by a blank line).
void historyKeyReset();
struct PatchEntry{std::wstring version,date;std::vector<std::wstring> notes;};
std::vector<PatchEntry> parseHistory(const std::string& body){
 int wn=MultiByteToWideChar(CP_UTF8,0,body.data(),(int)body.size(),nullptr,0);std::wstring text(wn,0);if(wn)MultiByteToWideChar(CP_UTF8,0,body.data(),(int)body.size(),&text[0],wn);
 std::vector<PatchEntry> out;size_t at=0;while(at<text.size()&&out.size()<400){size_t e=text.find(L'\n',at);if(e==std::wstring::npos)e=text.size();std::wstring line=text.substr(at,e-at);at=e+1;
  if(!line.empty()&&line.back()==L'\r'){line.pop_back();}auto eq=line.find(L'=');if(eq==std::wstring::npos){continue;}auto k=line.substr(0,eq),v=line.substr(eq+1);
  if(k==L"version"){if(versionNumber(v))out.push_back({v,L"",{}});}else if(out.empty()){continue;}else if(k==L"date")out.back().date=v.substr(0,20);else if(k==L"note"&&out.back().notes.size()<20)out.back().notes.push_back(v.substr(0,300));}
 return out;}
void launchUpdater();
// Automatic install (user, 2026-12-11): on unless turned off on the update page (UpdateAutoInstall=0).
bool updateAutoOn(){return regString(configPath,L"UpdateAutoInstall")!=L"0";}
struct UpdateWatch {
 // info = the last answer that worked (a failed check keeps it, so a short outage does not hide a known update).
 UpdateInfo info;std::wstring error;bool checking=false,checked=false,started=false;SYSTEMTIME checkedAt={};ULONGLONG next=0;HWND page=nullptr;
 std::vector<PatchEntry> history;bool historyLoading=false;ULONGLONG historyAt=0;
 // Read when the 업데이트 page opens (a static file, so no worker run), at most every 10 minutes; the answer comes back
 // to the main window (WM_APP+206) so a page closed meanwhile does not lose it.
 void loadHistory(){if(historyLoading||(historyAt&&GetTickCount64()-historyAt<600000))return;historyLoading=true;historyAt=GetTickCount64();HWND target=win;
  std::thread([target]{std::string body;auto* h=new std::vector<PatchEntry>();
#ifdef BLUEASH_TT
   if(const char* t=getenv("BLUEASH_HISTORY")){std::ifstream in(t,std::ios::binary);body.assign(std::istreambuf_iterator<char>(in),{});*h=parseHistory(body);}else
#endif
   {if(relayRequest(L"GET",L"/update/history.txt",std::string(),&body)==200)*h=parseHistory(body);}
   if(!PostMessageW(target,WM_APP+206,0,(LPARAM)h))delete h;}).detach();}
 void historyDone(std::vector<PatchEntry>* h){historyLoading=false;if(!h->empty())history=std::move(*h);else historyAt=0;delete h;historyKeyReset();if(page)InvalidateRect(page,nullptr,FALSE);}
 UpdateRun run;ULONGLONG statusSince=0;
 bool available(){return versionNumber(info.version)>versionNumber(appVersion);}
 bool running(){
#ifdef BLUEASH_TT
  if(const char* r=getenv("BLUEASH_FAKE_RUN"))return *r=='w'; // pictures of a running update
#endif
  return updaterProcess&&WaitForSingleObject(updaterProcess,0)==WAIT_TIMEOUT;}
 bool showingRun(){return running()||run.state==L"error"||run.state==L"cancel";}
 void check(){
    if(busy()){return;}checking=true;next=GetTickCount64()+30*60*1000ULL;lastCheck=GetTickCount64();repaint();
  // The relay's free plan runs the worker 100,000 times a day: at 48 checks a day per install that is about 2,000 users.
  // So the regular check reads a static file (served without the worker, unlimited); the worker's /update/check, which
  // counts the install, only once per UTC day (and when usage stats are on).
  SYSTEMTIME st;GetSystemTime(&st);int day=st.wYear*10000+st.wMonth*100+st.wDay;std::wstring path=betaChannel()?L"/update/check-beta.txt":L"/update/check.txt";
  if(usageStats()&&countedDay!=day){auto id=installId();if(!id.empty()){path=std::wstring(L"/update/check?v=")+appVersion+(betaChannel()?L"&channel=beta":L"")+L"&id="+id+L"&lang="+i18n::languageCode();countedDay=day;}} /* lang: the owner's stats show which UI languages are used */
  HWND target=win;std::thread([path,target]{auto* u=new UpdateInfo(fetchUpdate(path));if(!PostMessageW(target,WM_APP+178,0,(LPARAM)u))delete u;}).detach();
 }
 // First check 20 s after start (the network may not be up yet at login), then every 30 minutes while auto check is on,
 // and again when the window is opened (at most once a minute): a release shows up as the "!" on 업데이트 without a button.
 ULONGLONG lastCheck=0;int countedDay=0;
 void soon(){if(started&&!busy()&&GetTickCount64()-lastCheck>60000)check();}
 // Checking, and not stuck: a check whose answer never came back (no WM_APP+178) must not block every later one.
 bool busy(){return checking&&GetTickCount64()-lastCheck<60000;}
 // Never during a game or anything full screen, never in game mode: only after 10 minutes without mouse or keyboard input,
 // then a 15 s notice; any input (or a game starting) cancels it until the next idle stretch. One try per version per run.
 ULONGLONG autoAt=0;DWORD autoInput=0;std::wstring autoTried;
 void autoInstall(ULONGLONG now){LASTINPUTINFO li={sizeof(li),0};GetLastInputInfo(&li);
  if(autoAt){if(li.dwTime!=autoInput||gameBusy()||(active&&fps)||running()){autoAt=0;return;}if(now>=autoAt){autoAt=0;autoTried=info.version;launchUpdater();}return;}
  // Set to "Run as administrator" in its properties: the new version would open a Windows prompt nobody is there to answer,
  // and the updater rolls back after 30 s. Those PCs update when the user presses the button.
  if(!updateAutoOn()||aiStarted()||!available()||running()||autoTried==info.version||(active&&fps)||runAsAdminSet())return;
  if(GetTickCount()-li.dwTime<10*60*1000u||gameBusy())return;
  autoAt=now+15000;autoInput=li.dwTime;notifyNow(i18n::text(L"BlueAsh를 곧 업데이트합니다"),i18n::text(L"15초 뒤 새 버전을 설치하고 다시 켭니다. 마우스나 키보드를 움직이면 취소됩니다."));}
 void poll(){ULONGLONG now=GetTickCount64();
#ifndef BLUEASH_TT
  autoInstall(now);
#endif
  if(!pendTitle.empty()&&now>=pendNext){pendNext=now+5000;if(!gameBusy()){auto t=pendTitle,x=pendText;pendTitle.clear();pendText.clear();notifyNow(t.c_str(),x.c_str());}}
  if(!started){started=true;next=now+20000;
   // Right after an update the new version says so once; an update that failed after closing BlueAsh says why
   // (not when that very version is what runs now: installed again with the setup file after the failure).
   if(regString(configPath,L"LastVersion")!=appVersion){if(!regString(configPath,L"LastVersion").empty())notify((std::wstring(L"BlueAsh ")+appVersion+i18n::text(L"로 업데이트했습니다")).c_str(),i18n::text(L"바뀐 점은 업데이트 화면에서 볼 수 있습니다."));saveString(configPath,L"LastVersion",appVersion);}
   UpdateRun last;std::wstring locale;WIN32_FILE_ATTRIBUTE_DATA a={};auto p=progressPath();
   if(readRun(last,&locale)&&locale==i18n::languageCode()&&last.state==L"error"&&last.version!=appVersion&&GetFileAttributesExW(p.c_str(),GetFileExInfoStandard,&a)){FILETIME t;GetSystemTimeAsFileTime(&t);ULONGLONG age=((((ULONGLONG)t.dwHighDateTime<<32)|t.dwLowDateTime)-(((ULONGLONG)a.ftLastWriteTime.dwHighDateTime<<32)|a.ftLastWriteTime.dwLowDateTime))/10000000ULL;
    if(age<600){run=last;reportProblem(failKind(last).c_str(),failDetail(last));notify(i18n::text(L"업데이트하지 못했습니다"),last.step.c_str());}}
   }
  if(now>=next)check();}
 // While the updater runs: re-read its progress every 100 ms (timer 79 on the main window).
 void tick(){UpdateRun r;if(statusSince&&readRun(r,nullptr,statusSince)){bool changed=r.state!=run.state||r.step!=run.step||r.detail!=run.detail||r.part!=run.part;run=r;if(changed)repaint();}
  if(!running()){KillTimer(win,79);
   // The updater writes its last state, then exits: read once more so an exit between the read above and here isn't a "stall".
   if(statusSince&&readRun(r,nullptr,statusSince))run=r;
   if(run.state==L"working"){bool mid=run.stage==L"extract"||run.stage==L"write"||run.stage==L"apply";run.state=L"error";if(run.stage.empty())run.stage=L"start";
    // Gone without a word in the middle of unpacking or copying: almost always an antivirus closing it (BlueAsh is unsigned).
    run.step=i18n::text(mid?L"업데이트 도우미가 갑자기 꺼졌습니다. 백신 프로그램이 막았을 수 있습니다.":L"업데이트가 중간에 멈췄습니다.");
    run.detail=i18n::text(mid?L"기존 프로그램과 설정은 그대로입니다. '설치 파일로 받기'로 새 버전을 설치해 주세요.":L"기존 프로그램과 설정은 그대로입니다.");}
   else if(run.state==L"latest"){run={};checked=false;check();}
   if(run.state==L"error"){reportProblem(failKind(run).c_str(),failDetail(run));}repaint();}}
 // Never over a game (user, 2026-12-11): while Tarkov, PUBG or any full-screen app runs, the alert waits and shows when it closes.
 std::wstring pendTitle,pendText;ULONGLONG pendNext=0;
 static bool gameBusy(){QUERY_USER_NOTIFICATION_STATE q;bool full=SHQueryUserNotificationState(&q)==S_OK&&(q==QUNS_RUNNING_D3D_FULL_SCREEN||q==QUNS_BUSY||q==QUNS_PRESENTATION_MODE);return full||tarkovProcess()||pubggame::gamePid()!=0;}
 void notify(const wchar_t* title,const wchar_t* text){if(gameBusy()){pendTitle=title;pendText=text;pendNext=GetTickCount64()+5000;return;}notifyNow(title,text);}
 void notifyNow(const wchar_t* title,const wchar_t* text){
  toast::show(title,text);balloonUpdateAt=GetTickCount64();
 }
 void done(UpdateInfo* u){
#ifdef BLUEASH_TT
  if(const char* v=getenv("BLUEASH_FAKE_UPDATE")){u->error.clear();u->version=std::wstring(v,v+strlen(v));} // test builds: pretend a newer version exists
#endif
  bool was=available();if(u->error.empty())info=*u;error=u->error;delete u;
  checking=false;checked=true;GetLocalTime(&checkedAt);
  // Tell once per new version (not on every 6-hour check).
  if(available()&&!was&&regString(configPath,L"UpdateNotified")!=info.version){saveString(configPath,L"UpdateNotified",info.version);notify((i18n::text(L"새 버전 ")+info.version+i18n::text(L"이 나왔습니다")).c_str(),i18n::text(L"눌러서 바뀐 점을 보고 바로 업데이트하세요."));}
  updateReady=available();repaint();
 }
 // Only what shows the update: the sidebar entry (its ! badge) and the page, drawn without erasing first (no flicker
 // while the progress bar moves every 100 ms).
 void repaint(){InvalidateRect(GetDlgItem(win,38),nullptr,FALSE);if(page){layout();InvalidateRect(page,nullptr,FALSE);}}
 // 지금 업데이트 (or, after a failed update, 설치 파일로 받기) sits in the version card; the bottom row is 닫기, or 취소 (219) while updating.
 // Checking runs every 30 minutes, when the window opens and when this page opens; the refresh icon on the card checks now.
 bool offers(){return available()&&!running()&&run.state!=L"cancel";} // the card carries a button
 int laidOut=-1; // buttons are moved only when what they show changes, not on every progress tick
 void layout(){if(!page)return;bool a=available()&&!showingRun(),busy=running(),fb=!busy&&run.state==L"error"&&available();int key=(a?1:0)|(busy?2:0)|(fb?4:0);if(key==laidOut)return;laidOut=key;auto show=[&](int id,bool on){ShowWindow(GetDlgItem(page,id),on?SW_SHOW:SW_HIDE);};
  // After a failed update the installer is the way round it (the site's setup replaces the files the same way a fresh install does).
  show(212,a);show(215,fb);show(214,!busy);show(219,busy);}
} updateWatch;
// Starts app with the token of the desktop shell (Explorer: the signed-in user, not elevated). An elevated BlueAsh holds
// the impersonation right this needs. The new process gets that user's own environment.
bool startAsShellUser(const std::wstring& app,std::wstring& args,const std::wstring& dir,PROCESS_INFORMATION& p){
 HWND shell=GetShellWindow();DWORD pid=0;if(!shell||!GetWindowThreadProcessId(shell,&pid)){return false;}
 HANDLE proc=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);if(!proc){return false;}HANDLE token=nullptr,user=nullptr;bool ok=false;
 if(OpenProcessToken(proc,TOKEN_DUPLICATE,&token)&&DuplicateTokenEx(token,TOKEN_QUERY|TOKEN_DUPLICATE|TOKEN_ASSIGN_PRIMARY|TOKEN_ADJUST_DEFAULT|TOKEN_ADJUST_SESSIONID,nullptr,SecurityImpersonation,TokenPrimary,&user)){
  STARTUPINFOW si={};si.cb=sizeof(si);ok=CreateProcessWithTokenW(user,0,app.c_str(),&args[0],CREATE_NO_WINDOW,nullptr,dir.c_str(),&si,&p)!=FALSE;}
 if(user){CloseHandle(user);}if(token){CloseHandle(token);}CloseHandle(proc);return ok;
}
void launchUpdater(){
 if(updateWatch.running())return;
 if(updaterProcess){CloseHandle(updaterProcess);updaterProcess=nullptr;}
 auto fail=[](const wchar_t* why){updateWatch.run={L"error",why,i18n::text(L"기존 프로그램과 설정은 그대로입니다."),L"",-1,L""};updateWatch.repaint();};
 wchar_t exe[32768]={},temp[MAX_PATH]={},system[MAX_PATH]={};GetModuleFileNameW(nullptr,exe,32768);GetTempPathW(MAX_PATH,temp);GetSystemDirectoryW(system,MAX_PATH);
 std::wstring root=exe;root=root.substr(0,root.find_last_of(L"\\/"));auto bundle=bundleRoot();if(bundle.empty()){fail(i18n::text(L"내장 업데이트 파일을 풀지 못했습니다."));return;}
 std::wstring folder=std::wstring(temp)+L"BlueAsh-updater-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64());
 if(!CreateDirectoryW(folder.c_str(),nullptr)){fail(i18n::text(L"업데이트 작업 폴더를 만들지 못했습니다."));return;}
 for(auto name:{L"Update.ps1",L"UpdateCore.ps1",L"UpdateLanguage.ps1"}){auto from=bundle+L"\\updater\\"+name,to=folder+L"\\"+name;if(!CopyFileW(from.c_str(),to.c_str(),TRUE)){fail(i18n::text(L"내장 업데이트 파일을 찾지 못했습니다."));return;}}
 std::wstring shell=std::wstring(system)+L"\\WindowsPowerShell\\v1.0\\powershell.exe";
 std::wstring args=L"\""+shell+L"\" -NoProfile -ExecutionPolicy Bypass -File \""+folder+L"\\Update.ps1\" -ParentId "+std::to_wstring(GetCurrentProcessId())+L" -Window "+std::to_wstring((LONG_PTR)win)+L" -Install \""+root+L"\" -CurrentVersion "+appVersion+L" -Mode online -Feed \"https://"+(updateMirror?std::wstring(L"blueash.app/mirror"):std::wstring(updateHost))+(betaChannel()?L"/update/beta.json\"":L"/update/manifest.json\"");
 FILETIME started={};GetSystemTimeAsFileTime(&started);updateWatch.statusSince=((ULONGLONG)started.dwHighDateTime<<32)|started.dwLowDateTime;updateWatch.run={L"working",i18n::text(L"업데이트를 준비하는 중…"),L"",L"",-1,L""};
 STARTUPINFOW startup={};startup.cb=sizeof(startup);PROCESS_INFORMATION p={};
 // Elevated (Tarkov runs as administrator): the updater runs with the desktop shell's normal user token, since it works in
 // the user's folders and starts the new BlueAsh, which must not inherit administrator rights from it.
 bool launched=runningElevated()?startAsShellUser(shell,args,folder,p):CreateProcessW(shell.c_str(),&args[0],nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,folder.c_str(),&startup,&p)!=FALSE;
 if(!launched){fail(i18n::text(L"업데이트 도우미를 실행하지 못했습니다."));return;}
 CloseHandle(p.hThread);updaterProcess=p.hProcess;SetTimer(win,79,100,nullptr);updateWatch.repaint();
}
// 취소 is offered while downloading; once BlueAsh is asked to close, the updater no longer listens to it anyway.
void cancelUpdater(){if(!updateWatch.running())return;TerminateProcess(updaterProcess,1);updateWatch.run={L"cancel",i18n::text(L"업데이트를 취소했습니다."),i18n::text(L"기존 프로그램과 설정은 그대로입니다."),L"",-1,L""};updateWatch.repaint();}
std::wstring megabytes(long long b){wchar_t s[32];swprintf(s,32,L"%.1f MB",b/1048576.0);return s;}
// The page paints its version card and, below it, either the change list or the running update; controls are only the toggles and buttons.
RECT refreshButton(){return updateWatch.offers()?RECT{588,81,626,119}:RECT{764,81,802,119};}
bool refreshHover=false;ULONGLONG refreshSpinAt=0; // set by a click: the icon turns once (and keeps turning while the check runs)
// Angle of the refresh icon: one eased turn in 0.7 s; if the check is still running after that, steady turns until it ends.
// The refresh spin: speeds up gently, turns steadily while the check runs, then eases to rest exactly on a whole turn
// (the slowing keeps the speed it had, so there is no jump). One turn at least, so a quick check still reads as a spin.
double spinStopAt=-1,spinStopA=0,spinStopV=0,spinStopD=0;
double refreshAngle(){if(!refreshSpinAt){spinStopAt=-1;return 0;}const double cruise=420,ramp=0.22;double t=std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count()-refreshSpinAt/1000.0;
 auto run=[&](double u){return u<ramp?cruise*u*u/(2*ramp):cruise*ramp/2+cruise*(u-ramp);};auto speed=[&](double u){return u<ramp?cruise*u/ramp:cruise;};
 if(spinStopAt<0&&!updateWatch.checking&&run(t)>=300){double a=run(t),v=speed(t),target=std::ceil((a+v*0.35)/360)*360;spinStopAt=t;spinStopA=a;spinStopV=v;spinStopD=target-a;}
 if(spinStopAt<0){return std::fmod(run(t),360);}double u=t-spinStopAt,T=2*spinStopD/spinStopV;if(u>=T){refreshSpinAt=0;spinStopAt=-1;return 0;}
 return std::fmod(spinStopA+spinStopV*u-spinStopV*spinStopV/(4*spinStopD)*u*u,360);}
// The refresh mark drawn as vectors (an open ring with an arrowhead), so it stays smooth at any angle.
void refreshMark(HDC dc,RECT b,COLORREF c,double deg){if(!painting::token){glyph(dc,0xE72C,b,iconFont,c);return;}Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
 float cx=(b.left+b.right)/2.f,cy=(b.top+b.bottom)/2.f,rr=7.5f;g.TranslateTransform(cx,cy);g.RotateTransform((float)deg);Gdiplus::Pen pen(painting::color(c),1.9f);pen.SetStartCap(Gdiplus::LineCapRound);pen.SetEndCap(Gdiplus::LineCapRound);
 g.DrawArc(&pen,-rr,-rr,rr*2,rr*2,-60.f,290.f);float e=(float)((-60.0+290.0)*3.14159265358979/180),ex=rr*std::cos(e),ey=rr*std::sin(e);
 // arrowhead at the arc's end, along its direction of travel
 float tx=-std::sin(e),ty=std::cos(e),nx=std::cos(e),ny=std::sin(e),L=4.6f,W=3.2f;Gdiplus::PointF tri[3]={{ex+tx*L*0.55f,ey+ty*L*0.55f},{ex-tx*L*0.45f+nx*W,ey-ty*L*0.45f+ny*W},{ex-tx*L*0.45f-nx*W,ey-ty*L*0.45f-ny*W}};
 Gdiplus::SolidBrush head(painting::color(c));g.FillPolygon(&head,tri,3);}
// 패치 내역: a scrolling list in the lower card — each release's version, date and changes, newest first; a newer
// version than this one (not yet installed) leads with a 새 버전 tag, this install's own version carries 지금 버전.
// The wheel moves a target and timer 8 eases the list toward it; rows are laid out once per width and data, and only
// the visible ones are drawn.
RECT historyBox(){return {28,226,824,446};}
struct HistoryRow{int y,h,kind;std::wstring text,date,tag;}; // kind 0 version line, 1 change, 2 divider
std::vector<HistoryRow> historyRows;int historyKey=-1,historyHeight=0,historyView=300; // historyView: the card height last drawn
double historyY=0;int historyGoal=0;
// 패치 내역 opens from the link at the right of the card's title (패치 내역 ›) and goes back the same way; the update guide
// (or a newer version's changes) is the default. Hit areas are kept in client pixels from the last paint.
bool showHistory=false,linkHover=false,barHover=false,barDrag=false;RECT historyLink={},historyThumb={};int trackTop=0,trackLen=0,barLen=0,barGrab=0;
POINT cursorIn(HWND h){POINT p;GetCursorPos(&p);ScreenToClient(h,&p);return p;}
// The card's title with the switch link on its right.
void titleRow(HDC dc,const std::wstring& title,const std::wstring& link){textAt(dc,title,{32,190,600,216},boldFont,ink);if(link.empty())return;
 auto of=SelectObject(dc,smallBold);SIZE ts={};GetTextExtentPoint32W(dc,link.c_str(),(int)link.size(),&ts);SelectObject(dc,of);RECT lr={824-ts.cx-24,188,824,216};
 historyLink=lr;if(linkHover)roundBox(dc,lr,tint,tint,14);textAt(dc,link,{lr.left+12,lr.top,lr.right-12,lr.bottom},smallBold,linkHover?ink:RGB(140,176,255),DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
void historyKeyReset(){historyKey=-1;}
void layoutHistory(HDC dc,int width){
 auto& w=updateWatch;std::vector<const PatchEntry*> list;PatchEntry fresh;
 if(w.available()&&std::none_of(w.history.begin(),w.history.end(),[&](const PatchEntry& e){return e.version==w.info.version;})){fresh={w.info.version,w.info.date,w.info.notes};list.push_back(&fresh);}
 for(auto& e:w.history)list.push_back(&e);
 int key=width*7919+(int)list.size()*31+(int)w.available();if(key==historyKey)return;historyKey=key;historyRows.clear();
 std::wstring newTag=i18n::text(L"새 버전 ");while(!newTag.empty()&&newTag.back()==L' ')newTag.pop_back();
 int y=18;auto old=SelectObject(dc,smallFont);
 for(size_t i=0;i<list.size();i++){auto& e=*list[i];
  if(i){historyRows.push_back({y+2,1,2,L"",L"",L""});y+=17;}
  std::wstring tag=e.version==appVersion?i18n::text(L"지금 버전"):versionNumber(e.version)>versionNumber(appVersion)?newTag:L"";
  historyRows.push_back({y,28,0,e.version,e.date,tag});y+=34;
  auto notes=e.notes;if(notes.empty()&&&e==&fresh)notes.push_back(i18n::text(L"이번 버전의 바뀐 점 설명이 없습니다."));
  for(auto& n:notes){auto t=wrapWords(dc,n,width-64);RECT m={0,0,width-64,0};DrawTextW(dc,t.c_str(),-1,&m,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);int h=std::max(20,(int)(m.bottom-m.top));historyRows.push_back({y,h,1,t,L"",L""});y+=h+8;}}
 SelectObject(dc,old);historyHeight=y+14;}
// The scrolling list is what the page shows below the version card.
bool listShown(){auto& w=updateWatch;return w.running()||(!w.showingRun()&&(showHistory||w.available()));}
int historyMax(){return std::max(0,historyHeight-historyView);}
void paintHistory(HDC dc){
 auto& w=updateWatch;titleRow(dc,i18n::text(w.available()?L"바뀐 점":L"패치 내역"),w.available()?L"":i18n::text(L"‹ 돌아가기"));roundBox(dc,historyBox(),rowFill,rowFill,24);
 RECT b=historyBox();historyView=b.bottom-b.top;
 historyThumb={};if(w.history.empty()&&!w.available()){for(int i=0;i<4;i++){int y=b.top+18+i*48;painting::skeleton(dc,{b.left+22,y,b.left+22+(i%2?170:120),y+16},8,b.left,b.right,RGB(26,43,94),RGB(40,60,104));painting::skeleton(dc,{b.left+40,y+24,b.right-(i%2?200:120),y+36},6,b.left,b.right,RGB(26,43,94),RGB(40,60,104));}return;}
 layoutHistory(dc,b.right-b.left);historyGoal=std::clamp(historyGoal,0,historyMax());historyY=std::clamp(historyY,0.0,(double)historyMax());
 int saved=SaveDC(dc);IntersectClipRect(dc,b.left+1,b.top+1,b.right-1,b.bottom-1);int top=b.top-(int)std::lround(historyY);
 HBRUSH divider=CreateSolidBrush(line);
 for(auto& r:historyRows){int y=top+r.y;if(y+r.h<b.top||y>b.bottom)continue;
  if(r.kind==2){RECT d={b.left+22,y,b.right-22,y+1};FillRect(dc,&d,divider);continue;}
  if(r.kind==1){painting::circle(dc,{b.left+25,y+7,b.left+31,y+13},blue,CLR_NONE);
   // drawn as it came: textAt would translate the words it knows inside a Korean note
   RECT n={b.left+42,y,b.right-22,y+r.h+4};auto nf=SelectObject(dc,smallFont);SetTextColor(dc,ink);SetBkMode(dc,TRANSPARENT);DrawTextW(dc,r.text.c_str(),-1,&n,DT_LEFT|DT_WORDBREAK|DT_NOPREFIX);SelectObject(dc,nf);continue;}
  std::wstring ver=L"v"+r.text;auto of=SelectObject(dc,boldFont);SIZE vs={},ds={};GetTextExtentPoint32W(dc,ver.c_str(),(int)ver.size(),&vs);SelectObject(dc,smallFont);GetTextExtentPoint32W(dc,r.date.c_str(),(int)r.date.size(),&ds);SelectObject(dc,of);
  int x=b.left+22;textAt(dc,ver,{x,y,x+vs.cx+20,y+r.h},boldFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE);x+=vs.cx+14;
  if(!r.tag.empty()){auto tf=SelectObject(dc,smallFont);SIZE ts={};GetTextExtentPoint32W(dc,r.tag.c_str(),(int)r.tag.size(),&ts);SelectObject(dc,tf);bool now=r.text==appVersion;
   RECT pill={x,y+3,x+ts.cx+22,y+r.h-3};roundBox(dc,pill,now?RGB(14,48,38):tint,now?RGB(64,170,112):blue,12);textAt(dc,r.tag,pill,smallFont,ink,DT_CENTER|DT_VCENTER|DT_SINGLELINE);x=pill.right+12;}
  textAt(dc,r.date,{b.right-22-ds.cx-4,y,b.right-22,y+r.h},smallFont,muted,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);}
 DeleteObject(divider);
 // Soft edges: rows fade into the card at its top and bottom instead of being cut off.
 if(painting::token){Gdiplus::Graphics g(dc);auto solid=painting::color(rowFill),clear=Gdiplus::Color(0,GetRValue(rowFill),GetGValue(rowFill),GetBValue(rowFill));
  Gdiplus::LinearGradientBrush t(Gdiplus::Point(0,b.top),Gdiplus::Point(0,b.top+16),solid,clear),u(Gdiplus::Point(0,b.bottom-17),Gdiplus::Point(0,b.bottom),clear,solid);
  if(historyY>0.5){g.FillRectangle(&t,b.left+1,b.top+1,b.right-b.left-2,15);}if(historyY<historyMax()-1.5){g.FillRectangle(&u,b.left+1,b.bottom-17,b.right-b.left-2,16);}}
 RestoreDC(dc,saved);
 // The bar on the right edge shows where in the list the view is; it can be dragged (wider while the mouse is on it).
 int view=b.bottom-b.top-12,total=historyHeight;if(total>view+12){int bar=std::max(36,view*view/total),y=b.top+6+(int)((view-bar)*historyY/std::max(1,historyMax()));bool on=barHover||barDrag;
  trackTop=b.top+6;trackLen=view;barLen=bar;historyThumb={b.right-16,y,b.right-2,y+bar};RECT t={b.right-(on?11:8),y,b.right-4,y+bar};roundBox(dc,t,on?RGB(96,124,186):RGB(60,80,124),on?RGB(96,124,186):RGB(60,80,124),6);}}
// The version card: one large mark (a ring that fills while updating), what is true now in large letters, the details under it.
void paintUpdateCard(HDC dc){auto& w=updateWatch;bool a=w.available(),busy=w.running(),bad=!busy&&(w.run.state==L"error"||w.run.state==L"cancel");
 RECT card={28,28,824,172},mark={52,64,124,136};roundBox(dc,card,rowFill,a&&!bad?blue:rowFill,24);
 const COLORREF soft=RGB(157,178,255),green=RGB(95,211,141);wchar_t icon=0xE73E;COLORREF in=RGB(14,48,46),on=green;std::wstring head,sub;
 auto add=[&](const std::wstring& s){if(!s.empty())sub+=(sub.empty()?L"":L"  ·  ")+s;};
 std::wstring mine=std::wstring(i18n::text(L"지금 버전"))+L" "+appVersion;
 if(busy){icon=0xE896;in=tint;on=soft;head=i18n::text(L"업데이트 중");add(w.run.step);add(w.run.detail);sub+=std::wstring(L"\n")+i18n::text(L"다 받으면 BlueAsh가 잠깐 꺼졌다가 새 버전으로 다시 켜집니다.");}
 else if(bad){icon=0xE7BA;in=RGB(58,30,48);on=danger;head=w.run.state==L"cancel"?i18n::text(L"업데이트 취소됨"):i18n::text(L"업데이트하지 못했습니다");add(mine);}
 else if(a){icon=0xE896;in=blue;on=RGB(255,255,255);head=i18n::text(L"새 버전 ")+w.info.version;add(mine);if(!w.info.date.empty())add(w.info.date+i18n::text(L" 출시"));if(w.info.size>0)add(megabytes(w.info.size));}
 else if(w.checking&&!w.checked){icon=0xE895;in=tint;on=soft;head=i18n::text(L"새 버전을 확인하는 중…");add(mine);}
 else if(!w.error.empty()){icon=0xE7BA;in=RGB(60,46,40);on=RGB(255,186,82);head=i18n::text(L"확인하지 못했습니다");sub=w.error;}
 else if(w.checked){head=i18n::text(L"최신 버전입니다");add(mine);wchar_t when[64]=L"";auto& t=w.checkedAt;swprintf(when,64,i18n::text(L"마지막 확인  %ls %d:%02d"),t.wHour<12?i18n::text(L"오전"):i18n::text(L"오후"),t.wHour%12?t.wHour%12:12,t.wMinute);add(when);}
 else{icon=0xE895;in=tint;on=soft;head=i18n::text(L"아직 확인하지 않았습니다");add(mine);}
 bool ring=busy&&w.run.part>=0&&painting::token;
 if(ring){double p=std::min(1.0,w.run.part);{Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);Gdiplus::Pen track(painting::color(well),6.f),arc(painting::color(blue),6.f);arc.SetStartCap(Gdiplus::LineCapRound);arc.SetEndCap(Gdiplus::LineCapRound);
   Gdiplus::RectF r(mark.left+3.f,mark.top+3.f,66.f,66.f);g.DrawEllipse(&track,r);if(p>0)g.DrawArc(&arc,r,-90.f,(float)(360*p));}
  textAt(dc,std::to_wstring((int)(p*100+.5))+L"%",mark,boldFont,ink,DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
 else{painting::circle(dc,mark,in,CLR_NONE);glyph(dc,icon,mark,tileFont,on);}
 int right=w.offers()?576:busy?804:750;textAt(dc,head,{148,60,right,100},cardFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);textAt(dc,sub,{148,102,right,142},smallFont,RGB(184,194,216),DT_LEFT|DT_WORDBREAK);
 // Check now: the refresh mark (blue while a check runs).
 if(!busy){RECT b=refreshButton();painting::circle(dc,b,refreshHover&&!w.checking?RGB(39,62,122):well,CLR_NONE);double deg=refreshAngle();refreshMark(dc,b,(w.checking||refreshSpinAt)?RGB(120,150,255):refreshHover?ink:muted,deg);}
}
void paintUpdate(HDC dc){historyLink=historyThumb={};auto& w=updateWatch;paintUpdateCard(dc);
 if(w.showingRun()&&!w.running()){ // failed or cancelled: what happened and what now, centred in the card
  RECT card={28,190,824,446},r={64,206,788,430},a=r,b=r;roundBox(dc,card,rowFill,rowFill,24);auto old=SelectObject(dc,boldFont);std::wstring s=wrapWords(dc,w.run.step,r.right-r.left);DrawTextW(dc,s.c_str(),-1,&a,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);
  SelectObject(dc,smallFont);s=wrapWords(dc,w.run.detail,r.right-r.left);DrawTextW(dc,s.c_str(),-1,&b,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);SelectObject(dc,old);
  int one=a.bottom-a.top,two=b.bottom-b.top,y=std::max((int)r.top,(int)(r.top+r.bottom-one-two-12)/2);textAt(dc,w.run.step,{r.left,y,r.right,y+one+4},boldFont,ink,DT_CENTER|DT_WORDBREAK);textAt(dc,w.run.detail,{r.left,y+one+12,r.right,r.bottom},smallFont,muted,DT_CENTER|DT_WORDBREAK);return;}
 if(listShown()){paintHistory(dc);return;} // while updating too: something to read meanwhile
 // Up to date: how updating works, one card a point.
 titleRow(dc,i18n::text(L"업데이트는 이렇게 됩니다"),i18n::text(L"패치 내역 ›"));
 const struct{wchar_t icon;const wchar_t* text;}how[]={{0xE823,L"30분마다 새 버전을 확인하고, 새 버전이 나오면 알림과 함께 오른쪽 위 업데이트 아이콘에 ! 가 표시됩니다."},{0xE896,L"지금 업데이트를 누르면 이 화면에서 받고 확인한 뒤, 잠깐 꺼졌다가 새 버전으로 다시 켜집니다."},
  {0xEA18,L"설정은 그대로 남고, 바꾸다 실패하면 이전 파일로 되돌립니다."},{0xE708,L"자동 업데이트를 켜 두면 게임이 꺼져 있고 10분 동안 입력이 없을 때 알아서 설치합니다. 15초 전에 알리고, 마우스를 움직이면 취소됩니다."}};
 for(int i=0;i<4;i++){int x=i%2?432:28,y=226+(i/2)*114;roundBox(dc,{x,y,x+392,y+106},rowFill,rowFill,24);RECT tile={x+20,y+31,x+64,y+75};roundBox(dc,tile,tint,tint,14);glyph(dc,how[i].icon,tile,iconFont,RGB(157,178,255));
  // centred beside its icon: measured first, as DT_VCENTER works for one line only
  RECT r={x+82,y+12,x+374,y+94},m=r;auto old=SelectObject(dc,smallFont);std::wstring s=wrapWords(dc,i18n::text(how[i].text),r.right-r.left);DrawTextW(dc,s.c_str(),-1,&m,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);SelectObject(dc,old);
  if(m.bottom<r.bottom)r.top+=(r.bottom-m.bottom)/2;
  textAt(dc,how[i].text,r,smallFont,RGB(196,204,222),DT_LEFT|DT_WORDBREAK);}
}
LRESULT CALLBACK updateProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_CREATE:
  updateWatch.page=h;
  addSetting(h,L"BUTTON",L"",BS_OWNERDRAW|WS_TABSTOP,432,458,392,82,217);
  addSetting(h,L"BUTTON",L"",BS_OWNERDRAW|WS_TABSTOP,28,458,392,82,218);
  pageButton(h,i18n::text(L"닫기"),704,556,120,214);
  for(int id:{212,215})SetPropW(pageButton(h,i18n::text(id==212?L"지금 업데이트":L"설치 파일로 받기"),638,80,164,id,true),L"BlueAsh.OnRow",(HANDLE)1);
  ShowWindow(GetDlgItem(h,215),SW_HIDE);
  pageButton(h,i18n::text(L"취소"),704,556,120,219);
  // A failed or cancelled update is retried from 지금 업데이트 when the page opens again.
  if(!updateWatch.running()&&(updateWatch.run.state==L"error"||updateWatch.run.state==L"cancel"))updateWatch.run={};
  historyY=0;historyGoal=0;historyKey=-1;showHistory=false;linkHover=barHover=barDrag=false;
#ifdef BLUEASH_TT
  showHistory=getenv("BLUEASH_SHOW_HISTORY")!=nullptr;
  if(const char* r=getenv("BLUEASH_FAKE_RUN")){if(*r=='w')updateWatch.run={L"working",i18n::text(L"업데이트를 준비하는 중…"),L"3.1 / 7.4 MB  ·  1.9 MB/s",L"",.42,L""};else updateWatch.run={L"error",i18n::text(L"업데이트 도우미가 갑자기 꺼졌습니다. 백신 프로그램이 막았을 수 있습니다."),i18n::text(L"기존 프로그램과 설정은 그대로입니다. '설치 파일로 받기'로 새 버전을 설치해 주세요."),L"",-1,L""};}
#endif
  historyLink=historyThumb={};barLen=0;updateWatch.loadHistory();
  updateWatch.layout();if(!updateWatch.checked&&!updateWatch.checking)updateWatch.check();else updateWatch.soon();return 0;
 // Drawn off screen (background + card + progress) and copied in one go.
 case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT rc;GetClientRect(h,&rc);HDC mem=CreateCompatibleDC(dc);HBITMAP bmp=CreateCompatibleBitmap(dc,rc.right,rc.bottom);auto old=SelectObject(mem,bmp);
  // Only the invalid part is drawn and copied: the list scrolling every 15 ms repaints just its card.
  IntersectClipRect(mem,ps.rcPaint.left,ps.rcPaint.top,ps.rcPaint.right,ps.rcPaint.bottom);eraseCarbon(h,mem);paintUpdate(mem);BitBlt(dc,ps.rcPaint.left,ps.rcPaint.top,ps.rcPaint.right-ps.rcPaint.left,ps.rcPaint.bottom-ps.rcPaint.top,mem,ps.rcPaint.left,ps.rcPaint.top,SRCCOPY);SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);EndPaint(h,&ps);return 0;}
 case WM_COMMAND:if(HIWORD(wp)==BN_CLICKED){int id=LOWORD(wp);
  if(id==215){std::wstring tag=i18n::languageCode();tag.erase(std::remove(tag.begin(),tag.end(),L'-'),tag.end());for(auto& c:tag)c=towlower(c);
   std::wstring url=L"https://blueash.pages.dev/download/BlueAsh-Setup-"+updateWatch.info.version+L".exe?lang="+tag;ShellExecuteW(nullptr,L"open",url.c_str(),nullptr,nullptr,SW_SHOWNORMAL);}
  else if(id==212)launchUpdater();else if(id==219)cancelUpdater();else if(id==214)DestroyWindow(h);
  else if(id==217){saveString(configPath,L"UsageStats",featureOn(id)?L"0":L"1");InvalidateRect(GetDlgItem(h,id),nullptr,TRUE);}
  else if(id==218){saveString(configPath,L"UpdateAutoInstall",updateAutoOn()?L"0":L"1");updateWatch.autoAt=0;InvalidateRect(GetDlgItem(h,id),nullptr,TRUE);}
 }return 0;
 case WM_MOUSEMOVE:{POINT c={(short)LOWORD(lp),(short)HIWORD(lp)};RECT box=historyBox();
  if(barDrag){historyY=historyGoal=(int)std::lround(std::clamp((c.y-barGrab-trackTop)/(double)std::max(1,trackLen-barLen),0.0,1.0)*historyMax());InvalidateRect(h,&box,FALSE);return 0;}
  bool lh=PtInRect(&historyLink,c)!=FALSE,bh=PtInRect(&historyThumb,c)!=FALSE;if(lh!=linkHover){linkHover=lh;InvalidateRect(h,&historyLink,FALSE);}if(bh!=barHover){barHover=bh;InvalidateRect(h,&box,FALSE);}
  if(lh||bh){TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);}
  POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};RECT b=refreshButton();bool on=PtInRect(&b,p)!=FALSE;if(on!=refreshHover){refreshHover=on;InvalidateRect(h,&b,FALSE);}
  if(on){TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);}return 0;}
 case WM_MOUSELEAVE:if(linkHover||barHover){linkHover=barHover=false;InvalidateRect(h,nullptr,FALSE);}if(refreshHover){refreshHover=false;RECT b=refreshButton();InvalidateRect(h,&b,FALSE);}return 0;
 case WM_SETCURSOR:if((HWND)wp==h){POINT c=cursorIn(h);if(PtInRect(&historyLink,c)&&!updateWatch.showingRun()){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}POINT p;GetCursorPos(&p);ScreenToClient(h,&p);RECT b=refreshButton();if(PtInRect(&b,p)&&!updateWatch.running()){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}}break;
 case WM_LBUTTONUP:{if(barDrag){ReleaseCapture();return 0;}POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};RECT b=refreshButton();if(PtInRect(&b,p)&&!updateWatch.running()&&!updateWatch.busy()){refreshSpinAt=(ULONGLONG)(std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count()*1000);spinStopAt=-1;SetTimer(h,7,10,nullptr);updateWatch.check();}return 0;}
 case WM_LBUTTONDOWN:{if(updateWatch.showingRun()&&!updateWatch.running())return 0;POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};
  if(PtInRect(&historyLink,p)){showHistory=!showHistory;historyY=0;historyGoal=0;linkHover=false;if(showHistory)updateWatch.loadHistory();InvalidateRect(h,nullptr,FALSE);return 0;}
  if(barLen&&!IsRectEmpty(&historyThumb)&&p.x>=historyThumb.left&&p.x<historyThumb.right&&p.y>=trackTop&&p.y<trackTop+trackLen){
   // On the bar: drag it. Beside it on the track: the bar's middle jumps there (eased), and the drag continues from there.
   if(p.y<historyThumb.top||p.y>=historyThumb.bottom){double k=std::clamp((p.y-barLen/2.0-trackTop)/std::max(1,trackLen-barLen),0.0,1.0);historyY=historyGoal=(int)std::lround(k*historyMax());}
   barDrag=true;barGrab=p.y-(trackTop+(int)((trackLen-barLen)*historyY/std::max(1,historyMax())));SetCapture(h);RECT b=historyBox();InvalidateRect(h,&b,FALSE);}return 0;}
 case WM_CAPTURECHANGED:if(barDrag){barDrag=false;RECT b=historyBox();InvalidateRect(h,&b,FALSE);}return 0;
 case WM_MOUSEWHEEL:if(listShown()&&historyMax()>0){historyGoal=std::clamp(historyGoal-GET_WHEEL_DELTA_WPARAM(wp)*96/WHEEL_DELTA,0,historyMax());SetTimer(h,8,15,nullptr);}return 0;
 case WM_TIMER:if(wp==8){ // eased by elapsed time (about 90% of the way in 160 ms), so a slow frame does not slow the scroll
   static ULONGLONG last=0;ULONGLONG now=GetTickCount64();double dt=last&&now-last<100?(double)(now-last):15.0;last=now;double d=historyGoal-historyY;historyY=std::abs(d)<0.6?historyGoal:historyY+d*(1-std::exp(-dt/70.0));RECT b=historyBox();InvalidateRect(h,&b,FALSE);if(historyY==historyGoal)KillTimer(h,8);return 0;}
  if(wp==7){RECT b=refreshButton();refreshAngle();if(!refreshSpinAt)KillTimer(h,7);InvalidateRect(h,&b,FALSE);}return 0;
 case WM_ERASEBKGND:return 1; // the background is part of WM_PAINT's off-screen frame
 case WM_CTLCOLORSTATIC:return pageStatic(wp,lp);
 case WM_DRAWITEM:drawButton((DRAWITEMSTRUCT*)lp);return TRUE;
 case WM_CLOSE:DestroyWindow(h);return 0;
 case WM_DESTROY:refreshSpinAt=0;KillTimer(h,7);KillTimer(h,8);updateWatch.page=nullptr;updateWatch.laidOut=-1;editor=nullptr;if(IsWindow(win)){EnableWindow(win,TRUE);SetForegroundWindow(win);}return 0;
 }return DefWindowProcW(h,msg,wp,lp);
}
void updateOnShow(){updateWatch.soon();}
// The developer PC's own numbers in the sidebar (beta channel + %LOCALAPPDATA%\BlueAsh\owner-key.txt, which only that PC has):
// today's users and new bug reports / questions, from the relay's /owner/summary every 5 minutes, so the dashboard need not be opened.
// A new report also shows a tray notice once. owner-seen.txt keeps the last report number already looked at; a report answered or
// finished on the dashboard (from any device) stops counting too: the relay's "waiting" lists the ones still open.
namespace ownerstat {
inline std::atomic<int> today{-1},lastReport{0};inline std::atomic<bool> busy{false};inline ULONGLONG nextAt=3000;inline int notified=0;inline std::mutex openLock;inline std::vector<int> openReports;inline bool listed=false;
inline std::wstring file(const wchar_t* name){wchar_t local[MAX_PATH]={};if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,local)))return L"";return std::wstring(local)+dataSub()+L"\\"+name;}
inline std::string readSmall(const std::wstring& p){std::string s;if(FILE* f=_wfopen(p.c_str(),L"rb")){char b[256];size_t n=fread(b,1,sizeof b,f);fclose(f);s.assign(b,n);}while(!s.empty()&&(unsigned char)s.back()<=' ')s.pop_back();while(!s.empty()&&(unsigned char)s.front()<=' ')s.erase(0,1);return s;}
inline std::string key(){std::string k=readSmall(file(L"owner-key.txt"));for(char c:k)if(!isalnum((unsigned char)c)&&c!='-'&&c!='_')return "";return k;}
inline bool on(){return betaChannel()&&!key().empty();}
inline int seen(){return atoi(readSmall(file(L"owner-seen.txt")).c_str());}
inline int unseen(){int s=seen();std::lock_guard<std::mutex> g(openLock);if(listed){int c=0;for(int n:openReports)c+=n>s;return c;}int n=lastReport-s;return n>0?n:0;}
inline int num(const std::string& j,const char* name){auto at=j.find(std::string("\"")+name+"\":");return at==std::string::npos?-1:atoi(j.c_str()+at+strlen(name)+3);}
inline void poll(){if(GetTickCount64()<nextAt||busy||!on())return;nextAt=GetTickCount64()+300000;busy=true;std::string k=key();
    std::thread([k]{std::string body;DWORD st=relayRequest(L"GET",L"/owner/summary?key="+std::wstring(k.begin(),k.end()),std::string(),&body);
        if(st==200){int t=num(body,"today"),r=num(body,"lastReport");if(t>=0)today=t;if(r>=0)lastReport=r;auto at=body.find("\"waiting\":[");if(at!=std::string::npos){std::vector<int> v;const char* p=body.c_str()+at+11;while(*p>='0'&&*p<='9'){char* e=nullptr;v.push_back((int)strtol(p,&e,10));p=*e==','?e+1:e;}std::lock_guard<std::mutex> g(openLock);openReports=v;listed=true;}}busy=false;if(st==200&&IsWindow(win))PostMessageW(win,WM_APP+240,0,0);}).detach();}
// The numbers arrived: redraw the card, and tell once about a report that came in since the last look.
inline void arrived(){RECT card={16,592,204,708};InvalidateRect(win,&card,FALSE);int r=lastReport;if(notified==0){notified=r;if(unseen()==0)return;}
    if(r>notified){notified=r;balloon::show(i18n::text(L"새 버그·문의가 왔습니다"),i18n::text(L"사이드바의 개발자용 카드를 누르면 운영 화면이 열립니다."),L"");}}
// The card was clicked: open the dashboard and count the reports as seen.
inline void open(){std::string k=key();if(k.empty())return;std::wstring url=std::wstring(L"https://")+updateHost+L"/stats?key="+std::wstring(k.begin(),k.end());ShellExecuteW(nullptr,L"open",url.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
    if(FILE* f=_wfopen(file(L"owner-seen.txt").c_str(),L"wb")){fprintf(f,"%d",(int)lastReport);fclose(f);}RECT card={16,592,204,708};InvalidateRect(win,&card,FALSE);}
}
