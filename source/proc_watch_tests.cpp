// The process watch: the newest Tarkov session folder is found off the window's thread, and again when a newer one appears.
#include <windows.h>
#include <cassert>
#include <cstdio>
#include "proc_watch.h"
static void put(const std::wstring& p){FILE* f=_wfopen(p.c_str(),L"wb");assert(f);fputs("x",f);fclose(f);}
static bool wait(const std::wstring& logs,const std::wstring& want,int seconds){for(int i=0;i<seconds*10;i++){std::wstring s;if(procs::newestSession(logs,s)&&s==want)return true;Sleep(100);}return false;}
int main(){
    wchar_t t[MAX_PATH];GetTempPathW(MAX_PATH,t);std::wstring root=std::wstring(t)+L"blueash-watch-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()),empty=root+L"\\empty",logs=root+L"\\Logs";
    for(auto& d:{root,empty,logs,logs+L"\\log_2-10-43",logs+L"\\log_13-27-50"})CreateDirectoryW(d.c_str(),nullptr);
    put(logs+L"\\log_13-27-50\\2026 application_000.log");Sleep(30);put(logs+L"\\log_2-10-43\\2026 application_000.log"); // created last, though its name sorts first
    std::wstring s;assert(!procs::newestSession(logs,s)); // not walked yet: the caller waits instead of blocking
    assert(wait(logs,logs+L"\\log_2-10-43",5));
    assert(wait(empty,L"",5));                            // another folder without logs: answered, nothing found
    assert(wait(logs,logs+L"\\log_2-10-43",5));
    CreateDirectoryW((logs+L"\\log_14-00-00").c_str(),nullptr);put(logs+L"\\log_14-00-00\\2026 application_000.log");
    assert(wait(logs,logs+L"\\log_14-00-00",14));         // the game was started again
    puts("process watch tests passed");
}
