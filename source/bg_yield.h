#pragma once
// 백그라운드 양보 (part of 최적화 모드): while a game runs, programs that only sit in the background (browsers, launcher web pages,
// cloud sync, updaters, Adobe helpers) run after the game: a lower priority, and for those that show nothing also Windows' own
// efficiency mode (EcoQoS, the leaf in Task Manager). Measured with every core taken by a background program: 10 frames of
// work a second -> 107 with the lower priority -> 146 with both (191 with nothing running).
// Never touched: the game, anti-cheats, voice / recording / overlay / audio programs, mouse and keyboard software, Windows.
// Only a fixed list of names; the program in front gets its normal speed back at once; everything goes back when the game ends.
#include <windows.h>
#include <tlhelp32.h>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <cwctype>
namespace bgyield {
// 0 leave alone, 1 lower priority (may be playing a video), 2 also efficiency mode
inline int kind(const std::wstring& exe){std::wstring n=exe;for(auto& c:n)c=(wchar_t)towlower(c);auto is=[&](std::initializer_list<const wchar_t*> l){for(auto* k:l)if(n==k)return true;return false;};
    if(is({L"chrome.exe",L"msedge.exe",L"firefox.exe",L"brave.exe",L"opera.exe",L"whale.exe",L"vivaldi.exe",L"wallpaper64.exe",L"wallpaper32.exe",L"notion.exe",L"slack.exe"}))return 1;
    if(is({L"steamwebhelper.exe",L"epicgameslauncher.exe",L"epicwebhelper.exe",L"battle.net.exe",L"eadesktop.exe",L"ubisoftconnect.exe",L"galaxyclient.exe",L"galaxyclient helper.exe",L"bsglauncher.exe",L"riotclientux.exe",L"riotclientuxrender.exe",
        L"onedrive.exe",L"filecoauth.exe",L"dropbox.exe",L"googledrivefs.exe",L"megasync.exe",L"iclouddrive.exe",L"icloudservices.exe",L"icloudphotos.exe",
        L"creative cloud.exe",L"creative cloud helper.exe",L"ccxprocess.exe",L"coresync.exe",L"adobe desktop service.exe",L"adobecollabsync.exe",L"adobeipcbroker.exe",L"acrocef.exe",
        L"googleupdater.exe",L"googleupdate.exe",L"microsoftedgeupdate.exe",L"braveupdate.exe",L"widgets.exe",L"widgetservice.exe",L"phoneexperiencehost.exe",L"copilot.exe",L"olk.exe",L"outlook.exe"}))return 2;
    return 0;}
// PROCESS_POWER_THROTTLING_STATE and its two calls, declared here: the build targets an older Windows header level.
struct Throttle {ULONG version=1,control=0,state=0;};const int throttleClass=4;const ULONG slow=1; // ProcessPowerThrottling, PROCESS_POWER_THROTTLING_EXECUTION_SPEED
inline bool throttle(HANDLE h,Throttle& t,bool set){using F=BOOL(WINAPI*)(HANDLE,int,void*,DWORD);static HMODULE k=GetModuleHandleW(L"kernel32.dll");static F get=(F)(void*)GetProcAddress(k,"GetProcessInformation"),put=(F)(void*)GetProcAddress(k,"SetProcessInformation");F f=set?put:get;return f&&f(h,throttleClass,&t,sizeof(t));}
struct Held {HANDLE h=nullptr;DWORD pid=0,prio=0;Throttle was;bool eco=false,lowered=false;std::wstring name;};
inline bool hold(DWORD pid,const std::wstring& name,int k,std::vector<Held>& out){HANDLE h=OpenProcess(PROCESS_SET_INFORMATION|PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid);if(!h)return false;Held x;x.h=h;x.pid=pid;x.name=name;
    x.prio=GetPriorityClass(h);x.lowered=x.prio==NORMAL_PRIORITY_CLASS&&SetPriorityClass(h,BELOW_NORMAL_PRIORITY_CLASS); // a program with its own priority keeps it
    if(k==2){if(!throttle(h,x.was,false))x.was=Throttle();Throttle s;s.control=s.state=slow;x.eco=throttle(h,s,true);}
    if(!x.lowered&&!x.eco){CloseHandle(h);return false;}out.push_back(x);return true;}
inline void release(Held& x){if(x.lowered&&GetPriorityClass(x.h)==BELOW_NORMAL_PRIORITY_CLASS)SetPriorityClass(x.h,x.prio);if(x.eco)throttle(x.h,x.was,true);CloseHandle(x.h);x.h=nullptr;}
inline std::atomic<bool> on{false},quit{false};inline std::atomic<int> count{0};
inline std::mutex& guard(){static std::mutex* m=new std::mutex;return *m;}inline std::vector<Held>& held(){static auto* v=new std::vector<Held>;return *v;}
inline void releaseAll(){std::lock_guard<std::mutex> g(guard());for(auto& x:held())release(x);held().clear();count=0;}
// Every process of this session on the list and not held yet. front: the program being used now (all its processes) stays free.
inline void sweep(const std::wstring& front){DWORD mine=0,s=0;ProcessIdToSessionId(GetCurrentProcessId(),&mine);HANDLE t=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(t==INVALID_HANDLE_VALUE)return;PROCESSENTRY32W e={};e.dwSize=sizeof(e);std::lock_guard<std::mutex> g(guard());auto& v=held();
    for(size_t i=0;i<v.size();){if(WaitForSingleObject(v[i].h,0)==WAIT_OBJECT_0){CloseHandle(v[i].h);v.erase(v.begin()+i);}else i++;}
    if(on&&!quit)for(BOOL ok=Process32FirstW(t,&e);ok;ok=Process32NextW(t,&e)){int k=kind(e.szExeFile);if(!k||!_wcsicmp(e.szExeFile,front.c_str())||!ProcessIdToSessionId(e.th32ProcessID,&s)||s!=mine)continue;bool have=false;for(auto& x:v)have|=x.pid==e.th32ProcessID;if(!have)hold(e.th32ProcessID,e.szExeFile,k,v);}
    CloseHandle(t);count=(int)v.size();}
inline std::wstring frontName(){DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);HANDLE h=pid?OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid):nullptr;if(!h)return L"";wchar_t b[MAX_PATH*2]={};DWORD n=MAX_PATH*2;std::wstring r;if(QueryFullProcessImageNameW(h,0,b,&n)){r=b;size_t c=r.rfind(L'\\');if(c!=std::wstring::npos)r=r.substr(c+1);}CloseHandle(h);return r;}
// running(): is a game on? Asked every 8 s (it may look at every process); the program in front once a second.
inline void start(bool (*running)()){static std::once_flag once;std::call_once(once,[running]{std::thread([running]{SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);bool game=false;int tick=0;std::wstring front;
    for(;;){Sleep(1000);if(quit)return;if(!on){if(count)releaseAll();tick=0;game=false;continue;}
        bool look=tick++%8==0;if(look)game=running();if(!game){if(count)releaseAll();continue;}
        std::wstring f=frontName();if(f!=front){front=f;std::lock_guard<std::mutex> g(guard());auto& v=held();for(size_t i=0;i<v.size();){if(!_wcsicmp(v[i].name.c_str(),f.c_str())){release(v[i]);v.erase(v.begin()+i);}else i++;}look=true;}
        if(look)sweep(front);}}).detach();});}
}
