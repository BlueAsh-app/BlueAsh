// Only processes this test starts itself are changed.
#include "bg_yield.h"
#include <cassert>
#include <cstdio>
using namespace bgyield;
static bool eco(HANDLE h){Throttle s;throttle(h,s,false);return (s.state&slow)!=0;}
int main(int c,char**){if(c>1){Sleep(20000);return 0;}
    assert(kind(L"Chrome.exe")==1&&kind(L"OneDrive.exe")==2);
    for(const wchar_t* n:{L"TslGame.exe",L"EscapeFromTarkov.exe",L"BEService.exe",L"Discord.exe",L"obs64.exe",L"steam.exe",L"lghub_agent.exe",L"BlueAsh.exe",L"audiodg.exe",L"explorer.exe",L"KakaoTalk.exe",L"voicemeeter.exe"})assert(kind(n)==0);
    wchar_t me[MAX_PATH],cmd[MAX_PATH+8];GetModuleFileNameW(nullptr,me,MAX_PATH);swprintf(cmd,MAX_PATH+8,L"\"%ls\" child",me);STARTUPINFOW si={};si.cb=sizeof si;PROCESS_INFORMATION p={};assert(CreateProcessW(nullptr,cmd,nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&p));
    std::vector<Held> v;assert(hold(p.dwProcessId,L"x",2,v)&&GetPriorityClass(p.hProcess)==BELOW_NORMAL_PRIORITY_CLASS&&eco(p.hProcess));release(v[0]);assert(GetPriorityClass(p.hProcess)==NORMAL_PRIORITY_CLASS&&!eco(p.hProcess));v.clear();
    assert(hold(p.dwProcessId,L"x",1,v)&&GetPriorityClass(p.hProcess)==BELOW_NORMAL_PRIORITY_CLASS&&!eco(p.hProcess));release(v[0]);v.clear();
    SetPriorityClass(p.hProcess,HIGH_PRIORITY_CLASS);assert(!hold(p.dwProcessId,L"x",1,v)&&GetPriorityClass(p.hProcess)==HIGH_PRIORITY_CLASS); // its own priority is left alone
    TerminateProcess(p.hProcess,0);CloseHandle(p.hProcess);CloseHandle(p.hThread);puts("background yield tests passed");}
