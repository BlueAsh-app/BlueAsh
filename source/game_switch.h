#pragma once
// 게임별 프로필 (profile page, below 게임 모드): PC games found from store records (dlsslib::scan, without the DLSS search)
// can each get their own colour profile, saved in HKCU GameProfiles keyed by the install folder (game_profile_state.h).
// A thread checks every 3 s which of those games runs (and PUBG / Tarkov by exe name); when one with its own settings
// starts, BlueAsh switches to 게임 모드 with that profile, and back to 일반 모드 when it closes (unless the person
// changed the mode since). A game whose settings were never changed (PUBG / Tarkov: still the defaults) switches nothing.
#include <mutex>
#include <memory>
#include "dlss_library.h"
#include "game_profile_state.h"
namespace gameswitch {
inline bool same(const settings::Profile& a,const settings::Profile& b){settings::Profiles x={a,a,a,a},y={b,b,b,b};return settings::encodeV2(x,false)==settings::encodeV2(y,false);}
inline bool touched(int i){return !same(profiles[i],settings::defaults()[i]);}
struct Row {std::wstring dir,name;std::string platform,id;};
std::vector<Row> rows;bool scanned=false,scanning=false;HWND notify=nullptr; // the list, scanned once per run on a thread
// The same list for other threads (owner stats, the phone's game): the vector above is replaced on the window's thread.
std::shared_ptr<const std::vector<Row>> published=std::make_shared<const std::vector<Row>>();
inline std::shared_ptr<const std::vector<Row>> shared(){return std::atomic_load(&published);}
std::mutex lock;std::vector<std::wstring> dirs;  // saved games the watcher looks for
std::wstring autoFor;int autoIdx=-1;             // the game that switched BlueAsh into 게임 모드, and the profile it got
// 프로필 > 추가 옵션 > 톱니바퀴: ② AutoSetOnly (default on) = only games whose profile was set switch by themselves;
// off = any game BlueAsh knows (PUBG, Tarkov, the PC games of the profile list), an unset one with 게임 모드's profile.
inline bool setOnly(){return regString(configPath,L"AutoSetOnly")!=L"0";}
inline std::wstring leaf(const std::wstring& d){auto s=d.find_last_of(L'\\');return s==std::wstring::npos?d:d.substr(s+1);}
inline void setDirs(){std::lock_guard<std::mutex> g(lock);dirs.clear();for(auto& [d,p]:gameProfiles)dirs.push_back(d);
    if(!setOnly())for(auto& r:rows)if(std::find(dirs.begin(),dirs.end(),r.dir)==dirs.end())dirs.push_back(r.dir);}
// PC games for the profile list, PUBG and Tarkov left out (they have their fixed profiles 2 and 3). WM_APP+185 to notify.
inline void scan(HWND to){notify=to;if(scanned||scanning)return;scanning=true;std::wstring* folders=new std::wstring(regString(configPath,L"DlssFolders"));
    HANDLE t=CreateThread(nullptr,0,[](LPVOID p)->DWORD{SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);std::unique_ptr<std::wstring> f((std::wstring*)p);
        auto* out=new std::vector<Row>;for(auto& g:dlsslib::scan(*f,false)){if(g.v.reason==dlss::blocked()[0].reason||g.v.reason==dlss::blocked()[1].reason)continue;out->push_back({g.e.dir,g.e.name.empty()?leaf(g.e.dir):g.e.name,g.e.platform,g.e.id});}
        std::sort(out->begin(),out->end(),[](const Row& a,const Row& b){return _wcsicmp(a.name.c_str(),b.name.c_str())<0;});
        if(!PostMessageW(win,WM_APP+185,0,(LPARAM)out)){delete out;}return 0;},folders,0,nullptr);
    if(t)CloseHandle(t);else{delete folders;scanning=false;}}
// What runs now: a saved game's folder, "#2" PUBG, "#3" Tarkov, or "" — the foreground one first (choose).
inline DWORD WINAPI watch(LPVOID){std::wstring last=L"?";for(;;){std::vector<std::wstring> d;{std::lock_guard<std::mutex> g(lock);d=dirs;}
    DWORD fg=0;GetWindowThreadProcessId(GetForegroundWindow(),&fg);std::vector<std::wstring> running;std::wstring front;
    HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(s!=INVALID_HANDLE_VALUE){PROCESSENTRY32W e={};e.dwSize=sizeof(e);for(BOOL ok=Process32FirstW(s,&e);ok;ok=Process32NextW(s,&e)){int gid=gameId(e.szExeFile);std::wstring id;
            if(gid>=2)id=L"#"+std::to_wstring(gid);
            else if(!d.empty()){HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,e.th32ProcessID);if(p){wchar_t path[MAX_PATH]={};DWORD n=MAX_PATH;
                if(QueryFullProcessImageNameW(p,0,path,&n)){for(auto& x:d){if(gameprofiles::within(path,x)){id=x;break;}}}CloseHandle(p);}}
            if(id.empty()){continue;}if(std::find(running.begin(),running.end(),id)==running.end())running.push_back(id);if(e.th32ProcessID==fg)front=id;}
        CloseHandle(s);}
    auto pick=gameprofiles::choose(running,front,last);if(pick!=last){auto* m=new std::wstring(pick);if(PostMessageW(win,WM_APP+186,0,(LPARAM)m))last=pick;else delete m;}
    Sleep(3000);}}
inline void start(){std::map<std::wstring,settings::Profile> saved;if(gameprofiles::decodeProfiles(regString(configPath,L"GameProfiles"),saved))gameProfiles=saved;setDirs();if(!setOnly())scan(nullptr);
    HANDLE t=CreateThread(nullptr,0,watch,nullptr,0,nullptr);if(t){SetThreadPriority(t,THREAD_PRIORITY_BELOW_NORMAL);CloseHandle(t);}}
inline void changed(const std::wstring& id){runningGame=id;int idx=id==L"#2"?2:id==L"#3"?3:4;bool own=!id.empty()&&(idx<4?touched(idx):gameProfiles.count(id)>0);
    bool trigger=!id.empty()&&(own||!setOnly());int want=idx==4&&!own?1:idx; // an unset PC game gets 게임 모드's profile (changeMode falls back to 1)
    // the game that switched BlueAsh in has closed: back to 일반 모드 when nothing with its own settings runs now
    if(!autoFor.empty()&&autoFor!=id){bool ours=active&&fps&&appliedProfileIndex==autoIdx&&(autoIdx!=4||gameProfileId==autoFor);autoFor.clear();if(ours&&!trigger)changeMode(false);}
    // 프로필 > 게임을 켜면 자동으로 게임 모드로 바꾸기 (AutoGameMode, default on): off = never switch in by itself
    if(!trigger||regString(configPath,L"AutoGameMode")==L"0"||(active&&fps&&appliedProfileIndex==want&&(want!=4||gameProfileId==id)))return;
    // ① AutoGammaOnly: this switch changes the gamma only (brightness/contrast neutral, vibrance and hue untouched)
    if(idx==4){gameProfileId=id;}autoGammaOnly=regString(configPath,L"AutoGammaOnly")==L"1";bool ok=changeMode(true,idx);autoGammaOnly=false;
    if(ok){autoFor=id;autoIdx=appliedProfileIndex;}}
}
