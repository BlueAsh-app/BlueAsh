#pragma once
// What runs, looked up on one background thread instead of on the window's thread. Every feature used to list all processes by
// itself (5 lists every 3 s) and the raid watch walked the whole Tarkov Logs folder (hundreds of old sessions) every 10 s: measured
// 5-30 ms and up to 100 ms on the thread that draws, a small hitch in every animation about once a second.
#include <tlhelp32.h>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "raid_files.h"
namespace procs {
inline std::atomic<DWORD> tarkov{0},launcher{0};               // EscapeFromTarkov.exe, BsgLauncher.exe
inline std::atomic<unsigned long long> tarkovAt{0},pubgAt{0};  // when the earliest running one started (Unix ms), 0 = not running
struct State {std::mutex m;std::vector<DWORD> pubg;std::wstring ask,done,newest;}; // pubg: every TslGame.exe; ask/done: Logs folder, newest: its newest session folder
inline State& state(){static State* s=new State;return *s;}    // never destroyed: the thread still runs while the program ends
inline unsigned long long startedAt(DWORD pid){unsigned long long t=1;HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);if(!p){return t;}FILETIME c,x,k,u;
    if(GetProcessTimes(p,&c,&x,&k,&u)){t=((((unsigned long long)c.dwHighDateTime<<32)|c.dwLowDateTime)/10000ULL)-11644473600000ULL;}CloseHandle(p);return t;}
inline void look(){HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(s==INVALID_HANDLE_VALUE){return;}
    DWORD tk=0,bsg=0;unsigned long long tkAt=0,pgAt=0;std::vector<DWORD> pg;PROCESSENTRY32W e={};e.dwSize=sizeof(e);
    for(BOOL ok=Process32FirstW(s,&e);ok;ok=Process32NextW(s,&e)){
        if(!_wcsicmp(e.szExeFile,L"EscapeFromTarkov.exe")){auto t=startedAt(e.th32ProcessID);tk=e.th32ProcessID;if(!tkAt||t<tkAt)tkAt=t;}
        else if(!_wcsicmp(e.szExeFile,L"TslGame.exe")){auto t=startedAt(e.th32ProcessID);pg.push_back(e.th32ProcessID);if(!pgAt||t<pgAt)pgAt=t;}
        else if(!_wcsicmp(e.szExeFile,L"BsgLauncher.exe"))bsg=e.th32ProcessID;}
    CloseHandle(s);{std::lock_guard<std::mutex> g(state().m);state().pubg=pg;}tarkov=tk;launcher=bsg;tarkovAt=tkAt;pubgAt=pgAt;}
// The session folder holding the newest game log (created last), "" when there is none.
inline void walk(const std::wstring& dir,int depth,std::wstring& best,ULONGLONG& at){WIN32_FIND_DATAW d;HANDLE h=FindFirstFileW((dir+L"\\*").c_str(),&d);if(h==INVALID_HANDLE_VALUE)return;
    do{std::wstring name=d.cFileName;if(name==L"."||name==L".."||(d.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))continue;
        if(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){if(depth>0)walk(dir+L"\\"+name,depth-1,best,at);continue;}
        if(!raid::logName(name)){continue;}ULONGLONG t=((ULONGLONG)d.ftCreationTime.dwHighDateTime<<32)|d.ftCreationTime.dwLowDateTime;if(best.empty()||t>at||(t==at&&dir>best)){best=dir;at=t;}
    }while(FindNextFileW(h,&d));FindClose(h);}
inline void ensure(){static std::once_flag once;std::call_once(once,[]{look();std::thread([]{SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);ULONGLONG nextWalk=0;
    for(;;){Sleep(1000);look();std::wstring ask,done;{std::lock_guard<std::mutex> g(state().m);ask=state().ask;done=state().done;}
        if(ask.empty()||(ask==done&&GetTickCount64()<nextWalk))continue;
        std::wstring best;ULONGLONG at=0;walk(ask,2,best,at);nextWalk=GetTickCount64()+10000;std::lock_guard<std::mutex> g(state().m);state().done=ask;state().newest=best;}}).detach();});}
// False until the folder has been walked once; then session = its newest session (looked for again every 10 s).
inline bool newestSession(const std::wstring& logs,std::wstring& session){ensure();std::lock_guard<std::mutex> g(state().m);state().ask=logs;if(state().done!=logs)return false;session=state().newest;return true;}
inline std::vector<DWORD> pubgPids(){ensure();std::lock_guard<std::mutex> g(state().m);return state().pubg;}
}
