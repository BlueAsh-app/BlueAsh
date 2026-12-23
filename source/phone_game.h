#pragma once
#include <wincrypt.h>
#include <winevt.h>
// Phone page per game: the game running on this PC (Tarkov / PUBG / none; the first started of several) goes to the
// relay (/phone/game) when it changes, so the phone shows that game's options. And PUBG away alerts to the phone
// (/phone/notify pubg.match.away / pubg.board.away) when the PC has had no input for the helper's "자리 비움 기준".
// The pairing code is the helper's (companion-settings.json phoneCode, DPAPI for this Windows user); no phone
// paired = nothing is sent. Only the game name and its start time leave the PC.
void phoneLinked();
namespace phonegame {
inline std::wstring settingsPath(){wchar_t dir[MAX_PATH]={};SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,dir);return std::wstring(dir)+dataSub()+L"\\companion-settings.json";}
// "phoneCode": ConvertFrom-SecureString output = hex of a DPAPI blob of the UTF-16 text.
inline std::string jsonString(const std::string& s,const char* key){auto at=s.find(std::string("\"")+key+"\"");if(at==std::string::npos)return "";at=s.find(':',at);if(at==std::string::npos)return "";at=s.find('"',at);if(at==std::string::npos)return "";auto end=s.find('"',at+1);return end==std::string::npos?"":s.substr(at+1,end-at-1);}
inline int jsonInt(const std::string& s,const char* key,int fallback){auto at=s.find(std::string("\"")+key+"\"");if(at==std::string::npos)return fallback;at=s.find(':',at);if(at==std::string::npos)return fallback;return atoi(s.c_str()+at+1);}
inline std::string unprotect(const std::string& hex){
    if(hex.empty()||hex.size()%2){return "";}std::vector<BYTE> blob(hex.size()/2);for(size_t i=0;i<blob.size();i++){unsigned v=0;if(sscanf(hex.c_str()+i*2,"%2x",&v)!=1)return "";blob[i]=(BYTE)v;}
    DATA_BLOB in={(DWORD)blob.size(),blob.data()},out={};if(!CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,0,&out))return "";
    std::wstring w((const wchar_t*)out.pbData,out.cbData/sizeof(wchar_t));LocalFree(out.pbData);std::string a;
    for(wchar_t c:w){if((c>='0'&&c<='9')||(c>='a'&&c<='f'))a+=(char)c;else return "";}return a.size()==32?a:""; // the relay's code: 32 hex
}
inline unsigned long long fileTimeMs(const FILETIME& f){return ((((unsigned long long)f.dwHighDateTime<<32)|f.dwLowDateTime)/10000ULL)-11644473600000ULL;}
inline std::string jsonText(const std::wstring& w){if(w.empty())return "";int n=WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),nullptr,0,nullptr,nullptr);std::string s(n,'\0'),o;WideCharToMultiByte(CP_UTF8,0,w.data(),(int)w.size(),&s[0],n,nullptr,nullptr);for(unsigned char c:s){if(c=='"'||c=='\\'){o+='\\';o+=(char)c;}else if(c>=32)o+=(char)c;}return o;}
struct OtherGame {std::wstring name;std::string steam;unsigned long long since=0;bool foreground=false;};
inline OtherGame otherGame(){OtherGame best;DWORD foreground=0;GetWindowThreadProcessId(GetForegroundWindow(),&foreground);bool bestForeground=false;
    HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(snap==INVALID_HANDLE_VALUE)return best;PROCESSENTRY32W e={};e.dwSize=sizeof(e);
    for(BOOL ok=Process32FirstW(snap,&e);ok;ok=Process32NextW(snap,&e)){HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,e.th32ProcessID);if(!p)continue;
        wchar_t path[32768];DWORD len=32768;bool got=QueryFullProcessImageNameW(p,0,path,&len)!=FALSE;FILETIME c,x,k,u;unsigned long long since=GetProcessTimes(p,&c,&x,&k,&u)?fileTimeMs(c):1;CloseHandle(p);if(!got)continue;
        bool fg=e.th32ProcessID==foreground;for(const auto& row:gameswitch::rows){if(!gameprofiles::within(path,row.dir))continue;
            if(best.name.empty()||(fg&&!bestForeground)||(fg==bestForeground&&since<best.since)){best.name=row.name.substr(0,150);best.steam=row.platform=="steam"?row.id:"";if(best.steam.size()>12||best.steam.find_first_not_of("0123456789")!=std::string::npos)best.steam.clear();best.since=since;best.foreground=fg;bestForeground=fg;}break;}}
    CloseHandle(snap);return best;}
// Earliest-started running instance of each game (Unix ms), 0 = not running.
inline void running(unsigned long long& tarkov,unsigned long long& pubg){tarkov=pubg=0;HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(snap==INVALID_HANDLE_VALUE){return;}
    PROCESSENTRY32W e={};e.dwSize=sizeof(e);
    for(BOOL ok=Process32FirstW(snap,&e);ok;ok=Process32NextW(snap,&e)){unsigned long long* slot=!_wcsicmp(e.szExeFile,L"EscapeFromTarkov.exe")?&tarkov:!_wcsicmp(e.szExeFile,L"TslGame.exe")?&pubg:nullptr;if(!slot){continue;}
        HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,e.th32ProcessID);unsigned long long t=1;FILETIME c,x,k,u;if(p){if(GetProcessTimes(p,&c,&x,&k,&u))t=fileTimeMs(c);CloseHandle(p);}
        if(!*slot||t<*slot)*slot=t;}
    CloseHandle(snap);}
inline std::atomic<bool> gameSendFailed{false}; // a /phone/game post that did not reach the relay (offline): resent within a minute, not after 12 h
inline std::atomic<int> paired{-1}; // the relay knows a phone for this PC: 1 yes, 0 no, -1 not asked yet (dashboard tile)
inline void post(const std::wstring& path,const std::string& body){auto* job=new std::pair<std::wstring,std::string>(path,body);
    HANDLE t=CreateThread(nullptr,0,[](LPVOID p)->DWORD{auto* j=(std::pair<std::wstring,std::string>*)p;DWORD st=relayRequest(L"POST",j->first,j->second);if(j->first==L"/phone/game"&&(st==200||st==400)){paired=st==200;if(win)PostMessageW(win,WM_APP+252,0,0);}if(st==200&&j->first==L"/phone/game")phoneLinked();if(j->first==L"/phone/game"&&st!=200&&st!=400)gameSendFailed=true; /* the relay takes it only from a paired code: owner stats count phone users by install id */delete j;return 0;},job,0,nullptr);if(t)CloseHandle(t);else delete job;}
struct Watch {
    std::string code;int idle=20;ULONGLONG readAt=0,checkAt=0,sentAt=0,retryAt=0;FILETIME stamp={};std::string sent="?";
    // The helper's settings: re-read when the file changes (pairing made, "자리 비움 기준" changed), looked at every 10 s.
    void settings(ULONGLONG now){if(now<readAt){return;}readAt=now+10000;WIN32_FILE_ATTRIBUTE_DATA a;if(!GetFileAttributesExW(settingsPath().c_str(),GetFileExInfoStandard,&a)){code.clear();return;}
        if(CompareFileTime(&a.ftLastWriteTime,&stamp)==0){return;}stamp=a.ftLastWriteTime;std::string s;FILE* f=_wfopen(settingsPath().c_str(),L"rb");if(f){char b[8192];size_t n;while((n=fread(b,1,sizeof b,f))>0)s.append(b,n);fclose(f);}
        code=unprotect(jsonString(s,"phoneCode"));idle=std::max(10,jsonInt(s,"idle",20));}
    // Every 3 s: the game in play; sent when it changes (and again every 12 h, the relay keeps it a day).
    void poll(){ULONGLONG now=GetTickCount64();settings(now);if(now<checkAt){return;}checkAt=now+3000;
        unsigned long long tk,pg;running(tk,pg);afk(tk);if(code.empty()){return;}
        if(!gameswitch::scanned&&!gameswitch::scanning)gameswitch::scan(nullptr);
        std::string game="none",name,steam;unsigned long long since=0;
        OtherGame other;bool front=(pg&&pubggame::foreground(pubggame::gamePid()))||(tk&&pubggame::foreground(tarkovPid)); // another game counts only when it is in front
        if(gameswitch::scanned&&!front)other=otherGame();
        if(!other.name.empty()&&(other.foreground||(!tk&&!pg))){game="other";name=jsonText(other.name);steam=other.steam;since=other.since;}
        else if(tk&&(!pg||tk<=pg)){game="tarkov";since=tk;}else if(pg){game="pubg";since=pg;}
        if(gameSendFailed&&now>=retryAt){gameSendFailed=false;retryAt=now+60000;sent="?";}
        std::string identity=game+"|"+name+"|"+steam;if(identity==sent&&now-sentAt<12ULL*3600*1000){return;}sent=identity;sentAt=now;
        post(L"/phone/game","{\"c\":\""+code+"\",\"game\":\""+game+"\",\"name\":\""+name+"\",\"steam\":\""+steam+"\",\"since\":"+std::to_string(since)+"}");}
    static unsigned idleMs(){LASTINPUTINFO i={sizeof(i),0};return GetLastInputInfo(&i)?GetTickCount()-i.dwTime:0;}
    // Tarkov closes itself after a long time without input (and says nothing in its logs). Tarkov gone while the PC has had
    // no input for 2 min = that disconnect (closing the game yourself needs a click a moment before): shown on the PC and,
    // with a phone paired, sent to it (the player is away by then). A crash at that moment is told apart (crashed()): checked
    // off the UI thread 8 s later, when Windows has written its report; the answer comes back as WM_APP+251 (wParam 1 = crash).
    unsigned long long tarkovWas=0;
    void afk(unsigned long long tk){mono::watch(tk!=0);if(tarkovWas&&!tk&&idleMs()>=120000)CreateThread(nullptr,0,[](LPVOID)->DWORD{Sleep(8000);PostMessageW(win,WM_APP+251,crashed()?1:0,0);return 0;},nullptr,0,nullptr);
        if(tarkovWas&&!tk){fleaSummary();}tarkovWas=tk;}
    // Tarkov closed: the flea earnings of the day (flea-today.json, kept by the map helper) go to the phone as a silent
    // notification, once per new total (playing twice a day sends the day's running total again only if it grew).
    std::string fleaSentDay;int fleaSentCount=0;
    void fleaSummary(){settings(GetTickCount64());if(code.empty())return;auto path=settingsPath();path=path.substr(0,path.find_last_of(L"\\/"))+L"\\flea-today.json";
        std::string s;FILE* f=_wfopen(path.c_str(),L"rb");if(!f)return;char b[4096];size_t n;while((n=fread(b,1,sizeof b,f))>0)s.append(b,n);fclose(f);
        SYSTEMTIME t;GetLocalTime(&t);char day[16];snprintf(day,sizeof day,"%04d-%02d-%02d",t.wYear,t.wMonth,t.wDay);
        std::string total=jsonString(s,"total");int count=jsonInt(s,"count",0);if(jsonString(s,"day")!=day||count<=0||total.empty()||(fleaSentDay==day&&fleaSentCount==count))return;
        fleaSentDay=day;fleaSentCount=count;total.erase(std::remove_if(total.begin(),total.end(),[](char c){return c=='"'||c=='\\'||(unsigned char)c<32;}),total.end());
        std::string lang;for(wchar_t c:i18n::languageCode())lang+=(char)c;
        post(L"/phone/notify","{\"c\":\""+code+"\",\"kind\":\"tarkov.flea.today\",\"values\":[\""+total+"\",\""+std::to_string(count)+"\"],\"language\":\""+lang+"\"}");}
    void afkResult(bool crash){balloon::show(crash?L"타르코프 꺼짐":L"타르코프 연결 끊김",crash?L"타르코프가 오류로 꺼졌습니다. 다시 접속해 주세요.":L"오랫동안 움직임이 없어 타르코프에서 연결을 끊었습니다.",L"EscapeFromTarkov.exe");
        settings(GetTickCount64());if(code.empty())return;std::string lang;for(wchar_t c:i18n::languageCode())lang+=(char)c;
        post(L"/phone/notify","{\"c\":\""+code+"\",\"kind\":\""+(crash?"tarkov.crash":"tarkov.afk.kick")+"\",\"language\":\""+lang+"\"}");}
    // Signs that Tarkov crashed in the last 3 min: Windows' crash records naming EscapeFromTarkov.exe (Application Error 1000,
    // or a Windows Error Reporting 1001 crash/hang report — not its other reports such as RADAR_PRE_LEAK, a memory-use note
    // this PC's Tarkov writes on a normal exit), or a fresh dump in the game's Crashes folder. (UnityCrashHandler64.exe is no sign:
    // it runs beside the game the whole time.)
    static bool crashed(){
        wchar_t tmp[MAX_PATH];if(GetTempPathW(MAX_PATH,tmp)){WIN32_FIND_DATAW d;HANDLE f=FindFirstFileW((std::wstring(tmp)+L"Battlestate Games\\EscapeFromTarkov\\Crashes\\*").c_str(),&d);
            if(f!=INVALID_HANDLE_VALUE){FILETIME n;GetSystemTimeAsFileTime(&n);bool fresh=false;do{if(d.cFileName[0]!=L'.'&&fileTimeMs(n)-fileTimeMs(d.ftLastWriteTime)<180000ULL)fresh=true;}while(FindNextFileW(f,&d));FindClose(f);if(fresh)return true;}}
        EVT_HANDLE q=EvtQuery(nullptr,L"Application",L"*[System[((Provider[@Name='Application Error'] and EventID=1000) or (Provider[@Name='Windows Error Reporting'] and EventID=1001)) and TimeCreated[timediff(@SystemTime) <= 180000]]]",EvtQueryChannelPath);
        if(!q){return false;}bool hit=false;EVT_HANDLE batch[32];DWORD got=0;
        while(!hit&&EvtNext(q,32,batch,2000,0,&got)){for(DWORD i=0;i<got;i++){DWORD used=0,props=0;EvtRender(nullptr,batch[i],EvtRenderEventXml,0,nullptr,&used,&props);std::wstring x(used/sizeof(wchar_t)+1,L'\0');
                if(used&&EvtRender(nullptr,batch[i],EvtRenderEventXml,(DWORD)(x.size()*sizeof(wchar_t)),&x[0],&used,&props)&&x.find(L"EscapeFromTarkov.exe")!=std::wstring::npos){
                    bool wer=x.find(L"Windows Error Reporting")!=std::wstring::npos;if(!wer||x.find(L"APPCRASH")!=std::wstring::npos||x.find(L"BEX")!=std::wstring::npos||x.find(L"AppHang")!=std::wstring::npos)hit=true;}
                EvtClose(batch[i]);}}
        EvtClose(q);return hit;}
    void alert(const char* kind){settings(GetTickCount64());if(code.empty()||idleMs()<unsigned(idle)*1000){return;}std::string lang;for(wchar_t c:i18n::languageCode())lang+=(char)c;
        pubgNote(L"phone alert "+std::wstring(kind,kind+strlen(kind))+L" (idle "+std::to_wstring(idleMs()/1000)+L" s)");
        post(L"/phone/notify","{\"c\":\""+code+"\",\"kind\":\""+kind+"\",\"language\":\""+lang+"\"}");}
};
}
phonegame::Watch phoneGame;
// Owner's stats: which game BlueAsh is used with, and for how long. Every 30 s (off the UI thread) looks at running games;
// each of tarkov / pubg / other (a game from the PC's game list) is sent once per UTC day as a fixed name, and the day's
// minutes (BlueAsh running, each game running while it runs) every hour; only with usage stats on. With them off: a bare
// "off" once a day, no install id (the owner sees how many turned stats off). Never from a test or AI-started copy.
void reportFeatures(bool tk,bool pg);void lastFeature(const wchar_t* f);
namespace usagetime {
inline std::wstring today(){SYSTEMTIME st;GetSystemTime(&st);wchar_t b[16];swprintf(b,16,L"%04d-%02d-%02d",st.wYear,st.wMonth,st.wDay);return b;}
inline bool send(const std::wstring& id,const std::wstring& day,const unsigned s[4]){wchar_t q[160];swprintf(q,160,L"&day=%ls&app=%u&tarkov=%u&pubg=%u&other=%u",day.c_str(),s[0]/60,s[1]/60,s[2]/60,s[3]/60);return relayRequest(L"GET",L"/usage/time?id="+id+q)==200;}
// Seconds of one UTC day in the registry (UsageTime "YYYY-MM-DD,app,tarkov,pubg,other"): a restart the same day adds on,
// and the last day's total goes out on the first tick of a new day.
inline void tick(const std::wstring& id,unsigned add,bool tk,bool pg,bool other,bool flush){std::wstring t=today(),kept=regString(configPath,L"UsageTime");wchar_t d[16]={};unsigned s[4]={};
    if(swscanf(kept.c_str(),L"%10l[0-9-],%u,%u,%u,%u" /* %l[: a wide scanset (plain %[ writes narrow chars here, so the day never matched and the total reset every tick) */,d,&s[0],&s[1],&s[2],&s[3])!=5){d[0]=0;s[0]=s[1]=s[2]=s[3]=0;}
    if(t!=d){if(d[0]&&s[0]>=60&&!send(id,d,s))return; /* offline: keep yesterday's total, try again next tick */for(auto& x:s)x=0;flush=true;}
    s[0]+=add;if(tk)s[1]+=add;if(pg)s[2]+=add;if(other)s[3]+=add;for(int i=1;i<4;i++)s[i]=std::min(s[i],s[0]);
    wchar_t v[96];swprintf(v,96,L"%ls,%u,%u,%u,%u",t.c_str(),s[0],s[1],s[2],s[3]);saveString(configPath,L"UsageTime",v);if(flush&&s[0]>=60)send(id,t,s);}
}
void reportGames(){static ULONGLONG at=0,last=0,flushAt=0;static int day=0;static std::atomic<int> offDay{0};static std::atomic<unsigned> sent{0};static std::atomic<bool> busy{false};
    ULONGLONG now=GetTickCount64();if(now<at||busy)return;at=now+30000;if(aiStarted())return;SYSTEMTIME st;GetSystemTime(&st);int d=st.wYear*10000+st.wMonth*100+st.wDay;
    if(!usageStats()){last=0;if(offDay!=d){offDay=d;std::thread([]{if(relayRequest(L"GET",L"/usage/off")!=200)offDay=0;}).detach();}return;}
    auto id=installId();if(id.empty())return;if(!gameswitch::scanned&&!gameswitch::scanning)gameswitch::scan(nullptr);
    unsigned add=last?(unsigned)std::min<ULONGLONG>((now-last+500)/1000,90):0;last=now; /* a sleep or a stall counts at most 90 s */
    bool flush=now>=flushAt;if(flush)flushAt=now+60*60000; /* hourly (was 15 min): worker requests on the free plan */if(d!=day){day=d;sent=0;}busy=true;
    std::thread([id,add,flush]{unsigned long long tk,pg;phonegame::running(tk,pg);reportFeatures(tk!=0,pg!=0);if(tk)lastFeature(L"tarkov");else if(pg)lastFeature(L"pubg");bool other=gameswitch::scanned&&!phonegame::otherGame().name.empty();
        unsigned have=(tk?1u:0u)|(pg?2u:0u)|(other?4u:0u),fresh=have&~sent.fetch_or(have);
        for(int i=0;i<3;i++)if(fresh&(1u<<i)&&relayRequest(L"GET",std::wstring(L"/usage/game?id=")+id+L"&g="+(i==0?L"tarkov":i==1?L"pubg":L"other"))!=200)sent.fetch_and(~(1u<<i)); /* offline: try again in 30 s */
        usagetime::tick(id,add,tk!=0,pg!=0,other,flush);busy=false;}).detach();}
// Which features are in use (owner stats: where to put work next): a fixed name, once per UTC day each, only with usage stats on.
void usageFeature(const wchar_t* f){static std::mutex m;static std::set<std::wstring> done;static int day=0;if(!usageStats())return;auto id=installId();if(id.empty())return;std::wstring name=f;
    {SYSTEMTIME st;GetSystemTime(&st);int d=st.wYear*10000+st.wMonth*100+st.wDay;std::lock_guard<std::mutex> l(m);if(d!=day){day=d;done.clear();}if(!done.insert(name).second)return;}
    std::thread([id,name]{if(relayRequest(L"GET",L"/usage/game?id="+id+L"&g="+name)!=200){std::lock_guard<std::mutex> l(m);done.erase(name);} /* offline: the next call tries again */}).detach();}
void phoneLinked(){usageFeature(L"phone");}
// The last thing used (a page opened or a game played), kept on this PC only; the uninstaller sends it once with
// --report-uninstall, so the owner can see what people used last before removing BlueAsh. Written only when it changes.
void lastFeature(const wchar_t* f){static std::mutex m;static std::wstring saved;{std::lock_guard<std::mutex> l(m);if(saved==f)return;saved=f;}
    SYSTEMTIME st;GetSystemTime(&st);wchar_t d[16];swprintf(d,16,L"%04d-%02d-%02d",st.wYear,st.wMonth,st.wDay);saveString(configPath,L"LastFeature",std::wstring(f)+L"|"+d);}
// Today's price inspect outcomes (price/PriceApp.cs Outcome: price-day.txt "date shown nowindow unread"): one flag per kind,
// so the owner sees how many players got a price and how many inspected without one (no window found / name not read).
void reportPriceDay(){wchar_t local[MAX_PATH]={};if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,local)))return;
    FILE* f=_wfopen((std::wstring(local)+dataSub()+L"\\price-day.txt").c_str(),L"rb");if(!f)return;char d[16]={};int n[3]={};int got=fscanf(f,"%15s %d %d %d",d,&n[0],&n[1],&n[2]);fclose(f);if(got!=4)return;
    SYSTEMTIME st;GetSystemTime(&st);char today[16];snprintf(today,16,"%04d-%02d-%02d",st.wYear,st.wMonth,st.wDay);if(strcmp(d,today))return;
    const wchar_t* kinds[3]={L"priceok",L"pricenowin",L"priceunread"};for(int i=0;i<3;i++)if(n[i])usageFeature(kinds[i]);}
// Features switched on while their game runs, DLSS 5 set up for a game, optimization mode: checked with the game report.
void reportFeatures(bool tk,bool pg){auto on=[](const wchar_t* k,bool def){auto v=regString(configPath,k);return def?v!=L"0":v==L"1";};if(tk)reportPriceDay();
    if(tk){if(on(L"MapEnabled",true))usageFeature(L"tarkovmap");if(on(L"PriceAuto",true))usageFeature(L"price");if(on(L"RaidEnabled",false))usageFeature(L"raidalert");}
    if(pg){if(on(L"PubgJoinEnabled",true))usageFeature(L"pubgboard");if(on(L"PubgMapLabels",true))usageFeature(L"pubgmap");if(on(L"SoundBoost",false))usageFeature(L"soundboost");}
    if(on(L"OptMode",false))usageFeature(L"optimize");
    wchar_t d[MAX_PATH]={};SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,d);std::wstring root=std::wstring(d)+dataSub()+L"\\dlss\\";WIN32_FIND_DATAW f;HANDLE fh=FindFirstFileW((root+L"*").c_str(),&f);
    if(fh!=INVALID_HANDLE_VALUE){do{if(!(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||f.cFileName[0]==L'.')continue;std::wstring g=root+f.cFileName;
        if(GetFileAttributesW((g+L"\\applied.txt").c_str())!=INVALID_FILE_ATTRIBUTES||GetFileAttributesW((g+L"\\written.txt").c_str())!=INVALID_FILE_ATTRIBUTES){usageFeature(L"dlss5");break;}}while(FindNextFileW(fh,&f));FindClose(fh);}}
void phoneAlert(const char* kind){phoneGame.alert(kind);}
