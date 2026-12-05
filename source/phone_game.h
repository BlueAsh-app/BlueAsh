#pragma once
#include <wincrypt.h>
// Phone page per game: the game running on this PC (Tarkov / PUBG / none; the first started of several) goes to the
// relay (/phone/game) when it changes, so the phone shows that game's options. And PUBG away alerts to the phone
// (/phone/notify pubg.match.away / pubg.board.away) when the PC has had no input for the helper's "자리 비움 기준".
// The pairing code is the helper's (companion-settings.json phoneCode, DPAPI for this Windows user); no phone
// paired = nothing is sent. Only the game name and its start time leave the PC.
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
inline void post(const std::wstring& path,const std::string& body){auto* job=new std::pair<std::wstring,std::string>(path,body);
    HANDLE t=CreateThread(nullptr,0,[](LPVOID p)->DWORD{auto* j=(std::pair<std::wstring,std::string>*)p;relayRequest(L"POST",j->first,j->second);delete j;return 0;},job,0,nullptr);if(t)CloseHandle(t);else delete job;}
struct Watch {
    std::string code;int idle=20;ULONGLONG readAt=0,checkAt=0,sentAt=0;FILETIME stamp={};std::string sent="?";
    // The helper's settings: re-read when the file changes (pairing made, "자리 비움 기준" changed), looked at every 10 s.
    void settings(ULONGLONG now){if(now<readAt){return;}readAt=now+10000;WIN32_FILE_ATTRIBUTE_DATA a;if(!GetFileAttributesExW(settingsPath().c_str(),GetFileExInfoStandard,&a)){code.clear();return;}
        if(CompareFileTime(&a.ftLastWriteTime,&stamp)==0){return;}stamp=a.ftLastWriteTime;std::string s;FILE* f=_wfopen(settingsPath().c_str(),L"rb");if(f){char b[8192];size_t n;while((n=fread(b,1,sizeof b,f))>0)s.append(b,n);fclose(f);}
        code=unprotect(jsonString(s,"phoneCode"));idle=std::max(10,jsonInt(s,"idle",20));}
    // Every 3 s: the game in play; sent when it changes (and again every 12 h, the relay keeps it a day).
    void poll(){ULONGLONG now=GetTickCount64();settings(now);if(code.empty()||now<checkAt){return;}checkAt=now+3000;
        if(!gameswitch::scanned&&!gameswitch::scanning)gameswitch::scan(nullptr);
        unsigned long long tk,pg;running(tk,pg);std::string game="none",name,steam;unsigned long long since=0;
        OtherGame other;if(gameswitch::scanned)other=otherGame();
        if(!other.name.empty()&&(other.foreground||(!tk&&!pg))){game="other";name=jsonText(other.name);steam=other.steam;since=other.since;}
        else if(tk&&(!pg||tk<=pg)){game="tarkov";since=tk;}else if(pg){game="pubg";since=pg;}
        std::string identity=game+"|"+name+"|"+steam;if(identity==sent&&now-sentAt<12ULL*3600*1000){return;}sent=identity;sentAt=now;
        post(L"/phone/game","{\"c\":\""+code+"\",\"game\":\""+game+"\",\"name\":\""+name+"\",\"steam\":\""+steam+"\",\"since\":"+std::to_string(since)+"}");}
    static unsigned idleMs(){LASTINPUTINFO i={sizeof(i),0};return GetLastInputInfo(&i)?GetTickCount()-i.dwTime:0;}
    void alert(const char* kind){settings(GetTickCount64());if(code.empty()||idleMs()<unsigned(idle)*1000){return;}std::string lang;for(wchar_t c:i18n::languageCode())lang+=(char)c;
        pubgNote(L"phone alert "+std::wstring(kind,kind+strlen(kind))+L" (idle "+std::to_wstring(idleMs()/1000)+L" s)");
        post(L"/phone/notify","{\"c\":\""+code+"\",\"kind\":\""+kind+"\",\"language\":\""+lang+"\"}");}
};
}
phonegame::Watch phoneGame;
// Owner's stats: which game BlueAsh is used with. Every 30 s looks at running games; each of tarkov / pubg / other
// (a game from the PC's game list) is sent once per UTC day, as a fixed name only, and only when usage stats are on.
void reportGames(){static ULONGLONG at=0;static int day=0;static std::atomic<unsigned> sent{0};static std::atomic<bool> busy{false};ULONGLONG now=GetTickCount64();if(now<at||busy)return;at=now+30000;if(!usageStats())return;auto id=installId();if(id.empty())return;SYSTEMTIME st;GetSystemTime(&st);int d=st.wYear*10000+st.wMonth*100+st.wDay;if(d!=day){day=d;sent=0;}if(sent==7u)return;busy=true;std::thread([id]{unsigned long long tk,pg;phonegame::running(tk,pg);unsigned have=(tk?1u:0u)|(pg?2u:0u);{if(!(sent&4u)&&gameswitch::scanned&&!phonegame::otherGame().name.empty())have|=4u;}{ /* process scan off the UI thread */
        unsigned fresh=have&~sent.fetch_or(have);for(int i=0;i<3;i++)if(fresh&(1u<<i)&&relayRequest(L"GET",std::wstring(L"/usage/game?id=")+id+L"&g="+(i==0?L"tarkov":i==1?L"pubg":L"other"))!=200)sent.fetch_and(~(1u<<i)); /* offline: try again in 30 s */busy=false;}}).detach();}
void phoneAlert(const char* kind){phoneGame.alert(kind);}
