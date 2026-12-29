// ModeSwitch - GPL-3.0-or-later. See LICENSE.txt and NOTICE.txt.
// NVIDIA private ABI and color curve adapted from nvBrightness:
// Copyright (c) 2025 Pete Batard <pete@akeo.ie>, GPL-3.0-or-later.
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <objidl.h>
#include <gdiplus.h>
#include <commctrl.h>

#include <string>
#include <vector>
#include <cmath>
#include <algorithm>
#include <stdexcept>
#include <map>
#include <tuple>
#include <set>
#include <thread>
#include <deque>
#include <set>
#include <functional>
#include "bench/slow_mark.h"
#include "dpi.h"
#include "data_dir.h"
#include "profiles.h"
#include "i18n.h"
#include "ui_paint.h"
#include "maintenance_state.h"

// Rounded corners everywhere: Windows 11 rounds the frame itself (DWM attribute 33); Windows 10 has no such attribute,
// so the window is cut to a rounded region there (PC cafés run Windows 10: the corners were square). Call again on resize.
inline void roundCorners(HWND h,int radius=8){
    int round=2;if(SUCCEEDED(DwmSetWindowAttribute(h,33,&round,sizeof(round))))return;
    RECT r;GetWindowRect(h,&r);SetWindowRgn(h,CreateRoundRectRgn(0,0,r.right-r.left+1,r.bottom-r.top+1,radius*2,radius*2),TRUE);}

template<class T> struct Com {
    T* p = nullptr;
    ~Com() { if(p) p->Release(); }
    T** out() { return &p; }
    T* operator->() { return p; }
};
std::wstring hrtext(HRESULT h) { wchar_t b[32]; swprintf(b,32,L"0x%08lX",(unsigned long)h); return b; }
void check(HRESULT h) { if(FAILED(h)) throw std::wstring(i18n::text(L"Windows 오디오 오류: "))+hrtext(h); }

struct AudioResult { int count=0; int failed=0; };
using AudioSnapshot=std::map<std::wstring,float>;
AudioResult volume(const std::wstring& process, float level, AudioSnapshot* capture=nullptr, const AudioSnapshot* restore=nullptr, const AudioSnapshot* skip=nullptr) {
    Com<IMMDeviceEnumerator> e;
    check(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,__uuidof(IMMDeviceEnumerator),(void**)e.out()));
    Com<IMMDeviceCollection> devices;
    check(e->EnumAudioEndpoints(eRender,DEVICE_STATE_ACTIVE,devices.out()));
    UINT n=0; check(devices->GetCount(&n)); AudioResult result;
    for(UINT i=0;i<n;i++) {
        Com<IMMDevice> d; if(FAILED(devices->Item(i,d.out()))) { result.failed++; continue; }
        LPWSTR deviceId=nullptr;if(FAILED(d->GetId(&deviceId))){result.failed++;continue;}
        std::wstring deviceName=deviceId;CoTaskMemFree(deviceId);
        Com<IAudioSessionManager2> manager;
        if(FAILED(d->Activate(__uuidof(IAudioSessionManager2),CLSCTX_ALL,nullptr,(void**)manager.out()))) { result.failed++; continue; }
        Com<IAudioSessionEnumerator> sessions;
        if(FAILED(manager->GetSessionEnumerator(sessions.out()))) { result.failed++; continue; }
        int count=0; if(FAILED(sessions->GetCount(&count))) { result.failed++; continue; }
        for(int j=0;j<count;j++) {
            Com<IAudioSessionControl> control;
            if(FAILED(sessions->GetSession(j,control.out()))) continue;
            Com<IAudioSessionControl2> detail;
            if(FAILED(control->QueryInterface(__uuidof(IAudioSessionControl2),(void**)detail.out()))) continue;
            DWORD pid=0; if(FAILED(detail->GetProcessId(&pid)) || !pid) continue;
            HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
            if(!p) continue;
            wchar_t path[32768]; DWORD len=32768;
            BOOL ok=QueryFullProcessImageNameW(p,0,path,&len); CloseHandle(p);
            if(!ok) continue;
            const wchar_t* name=wcsrchr(path,L'\\'); name=name?name+1:path;
            if(_wcsicmp(name,process.c_str())!=0) continue;
            Com<ISimpleAudioVolume> v;
            if(FAILED(control->QueryInterface(__uuidof(ISimpleAudioVolume),(void**)v.out()))) { result.failed++; continue; }
            LPWSTR sid=nullptr;if((capture||restore||skip)&&FAILED(detail->GetSessionInstanceIdentifier(&sid))){result.failed++;continue;}
            std::wstring key=deviceName+L"|"+(sid?sid:L"");if(sid)CoTaskMemFree(sid);if(skip&&skip->count(key))continue;
            GUID context={0x45cdb2e8,0xf215,0x4220,{0x90,0x1b,0x4a,0x72,0x81,0x77,0x91,0x10}};
            float old=0; HRESULT h=v->GetMasterVolume(&old);
            if(SUCCEEDED(h)&&capture)capture->emplace(key,old);
            float target=level;if(restore){auto found=restore->find(key);if(found==restore->end())continue;target=found->second;}
            if(SUCCEEDED(h) && fabs(old-target)>0.0001f) h=v->SetMasterVolume(target,&context);
            float actual=0;
            if(FAILED(h) || FAILED(v->GetMasterVolume(&actual)) || fabs(actual-target)>0.001f) result.failed++;
            else result.count++;
        }
    }
    return result;
}

struct Ramp { unsigned version; float rgb[3072]; unsigned enabled; };
static_assert(sizeof(Ramp)==12296,"NVAPI ABI");
using Query=void* (__cdecl*)(unsigned);
using Init=int (__cdecl*)();
using SetRamp=int (__cdecl*)(unsigned,Ramp*);
using DisplayId=int (__cdecl*)(const char*,unsigned*);
using Luid=int (__cdecl*)(unsigned,unsigned,GUID*);
using Error=int (__cdecl*)(int,char*);
struct Display { std::wstring name,label; };
struct DvcInfo {unsigned version=20|(1u<<16);int current=0,minimum=0,maximum=0,neutral=0;};
struct HueInfo {unsigned version=12|(1u<<16),current=0,neutral=0;};
static_assert(sizeof(DvcInfo)==20 && sizeof(HueInfo)==12,"Color ABI");
using DisplayHandle=int (__cdecl*)(const char*,void**);
using DvcCall=int (__cdecl*)(void*,unsigned,DvcInfo*);
using GetHue=int (__cdecl*)(void*,unsigned,HueInfo*);
using SetHue=int (__cdecl*)(void*,unsigned,unsigned);
class Nvidia {
    HMODULE module=nullptr; SetRamp set=nullptr; DisplayId id=nullptr; Luid luid=nullptr; Error error=nullptr;
    DisplayHandle handle=nullptr;DvcCall getDvc=nullptr,setDvc=nullptr;GetHue getHue=nullptr;SetHue setHue=nullptr;
    void status(int s) {
        if(s==0) return;
        if(s==-6) throw std::wstring(i18n::text(L"모니터가 NVIDIA 그래픽카드에 연결되어 있지 않습니다.")); // NVAPI_NVIDIA_DEVICE_NOT_FOUND: another adapter drives this display
        char b[64]={}; if(error) error(s,b);
        std::string a(b); throw i18n::text(L"NVIDIA 오류 ")+std::to_wstring(s)+(i18n::languageCode()==L"en"&&!a.empty()?L": "+std::wstring(a.begin(),a.end()):std::wstring());
    }
    struct Registry {
        HKEY key=nullptr;
        ~Registry(){if(key) RegCloseKey(key);}
    };
    struct Value { bool exists; DWORD number; };
    Value read(HKEY key,const std::wstring& name) {
        DWORD v=100,t=0,size=4;
        LONG r=RegQueryValueExW(key,name.c_str(),nullptr,&t,(BYTE*)&v,&size);
        if(r==ERROR_FILE_NOT_FOUND) return {false,100};
        if(r!=ERROR_SUCCESS || t!=REG_DWORD || size!=4) throw std::wstring(i18n::text(L"NVIDIA 컬러 설정 형식이 예상과 달라 중단했습니다."));
        return {true,v};
    }
    Ramp ramp(const float (&c)[3][3]) {
        Ramp r={}; r.version=sizeof(Ramp)|(1u<<16); r.enabled=1;
        for(int i=0;i<1024;i++) for(int k=0;k<3;k++) {
            float contrast=(c[1][k]-100.f)/100.f;
            float x=(float)i/1023.f-0.5f;
            x=contrast<=0 ? (contrast+1)*x : x/(1-contrast);
            x=std::clamp((c[0][k]-100.f)/100.f+x+0.5f,0.f,1.f);
            r.rgb[3*i+k]=(float)std::pow((double)x,100.0/c[2][k]);
        }
        return r;
    }
    static HDC screen(const std::wstring& display){HDC dc=CreateDCW(L"DISPLAY",display.c_str(),nullptr,nullptr);if(!dc)throw std::wstring(i18n::text(L"모니터를 찾지 못했습니다."));return dc;}
public:
    // No NVIDIA driver (AMD/Intel, report #12): brightness, contrast and gamma go through the Windows gamma ramp instead;
    // vibrance and hue have no Windows equivalent and are skipped. Without this the whole mode switch (volume too) was blocked.
    bool generic=false;
    struct Snapshot {settings::Profile profile;DvcInfo dvc;unsigned hue=0;bool generic=false;WORD gdi[3][256]={};};
    void initialize(){
#ifdef BLUEASH_TT
        if(getenv("BLUEASH_TT_GENERIC")){generic=true;return;} // tests: the Windows gamma ramp only, the NVIDIA settings stay out of it
#endif
        try{nvapi();}catch(const std::wstring&){generic=true;set=nullptr;handle=nullptr;}}
    void nvapi() {
        wchar_t system[MAX_PATH]; GetSystemDirectoryW(system,MAX_PATH);
        module=LoadLibraryW((std::wstring(system)+L"\\nvapi64.dll").c_str());
        if(!module) throw std::wstring(i18n::text(L"NVIDIA 64비트 드라이버를 찾지 못했습니다."));
        FARPROC address=GetProcAddress(module,"nvapi_QueryInterface");
        Query q=nullptr; static_assert(sizeof(q)==sizeof(address),"function pointer size");
        memcpy(&q,&address,sizeof(q));
        if(!q) throw std::wstring(i18n::text(L"NVAPI를 사용할 수 없습니다."));
        Init init=(Init)q(0x0150E828); set=(SetRamp)q(0x7082A053); id=(DisplayId)q(0xAE457190);
        luid=(Luid)q(0xD4A859F2); error=(Error)q(0x6C2D048C);
        if(!init||!set||!id||!luid) throw std::wstring(i18n::text(L"현재 드라이버는 필요한 NVIDIA 기능을 제공하지 않습니다."));
        status(init());
        handle=(DisplayHandle)q(0x35C29134);getDvc=(DvcCall)q(0x0E45002D);setDvc=(DvcCall)q(0x4A82C2B1);
        getHue=(GetHue)q(0x95B64341);setHue=(SetHue)q(0xF5A0F22C);
    }
    Snapshot capture(const std::wstring& display){
#ifdef BLUEASH_TT
        if(getenv("BLUEASH_TT_NOSCREEN"))status(-6); // tests: a monitor the NVIDIA card does not drive
#endif
        if(generic){Snapshot s;HDC dc=screen(display);BOOL ok=GetDeviceGammaRamp(dc,s.gdi);DeleteDC(dc);
            if(!ok){throw std::wstring(i18n::text(L"현재 화면 감마를 읽지 못했습니다."));}
            s.generic=true;return s;}
        if(!set||!handle||!getDvc||!setDvc||!getHue||!setHue)throw std::wstring(i18n::text(L"현재 디스플레이 컬러 설정을 확인할 수 없습니다."));
        std::string ascii(display.begin(),display.end());unsigned target=0;status(id(ascii.c_str(),&target));GUID guid={};status(luid(target,1,&guid));
        unsigned parts[4];memcpy(parts,&guid,16);unsigned keyId=parts[1]^0xf0000000;
        if(!keyId)throw std::wstring(i18n::text(L"NVIDIA 디스플레이 설정을 찾지 못했습니다."));
        std::wstring path=L"Software\\NVIDIA Corporation\\Global\\NVTweak\\Devices\\"+std::to_wstring(keyId)+L"-0\\Color";Registry reg;
        // No key: nobody has touched the NVIDIA colour settings on this PC yet, so everything is at its neutral 100 (as for a missing value).
        LONG opened=RegOpenKeyExW(HKEY_CURRENT_USER,path.c_str(),0,KEY_QUERY_VALUE,&reg.key);if(opened!=ERROR_SUCCESS)reg.key=nullptr;
        if(opened!=ERROR_SUCCESS&&opened!=ERROR_FILE_NOT_FOUND)throw std::wstring(i18n::text(L"현재 NVIDIA 컬러 설정을 읽지 못했습니다."));
        Snapshot s;for(int i=0;i<9;i++){auto value=reg.key?read(reg.key,std::to_wstring(3538946+i)).number:100;
            if((i<6&&value>199)||(i>=6&&(value<10||value>1000)))throw std::wstring(i18n::text(L"NVIDIA 컬러 값이 예상 범위를 벗어났습니다."));
            if(i<3)s.profile.brightness[i]=value;else if(i<6)s.profile.contrast[i-3]=value;else settings::setGamma(s.profile,i-6,value);}
        void* h=nullptr;HueInfo hue;status(handle(ascii.c_str(),&h));status(getDvc(h,0,&s.dvc));status(getHue(h,0,&hue));s.hue=hue.current;
        if(s.dvc.minimum>=s.dvc.maximum||s.dvc.neutral<=s.dvc.minimum||s.dvc.neutral>=s.dvc.maximum||s.dvc.current<s.dvc.minimum||s.dvc.current>s.dvc.maximum||s.hue>360)throw std::wstring(i18n::text(L"드라이버의 컬러 범위를 확인하지 못했습니다."));
        s.profile.vibrance=(unsigned)std::lround(s.dvc.current<=s.dvc.neutral?50.0*(s.dvc.current-s.dvc.minimum)/(s.dvc.neutral-s.dvc.minimum):50.0+50.0*(s.dvc.current-s.dvc.neutral)/(s.dvc.maximum-s.dvc.neutral));
        s.profile.extended=true;s.profile.hue=s.hue%360;return s;
    }
    void apply(const std::wstring& display, const settings::Profile& profile,const Snapshot* snapshot=nullptr) {
        if(generic){WORD out[3][256];
            if(snapshot&&snapshot->generic)memcpy(out,snapshot->gdi,sizeof out);
            else{float c[3][3];for(int k=0;k<3;k++){c[0][k]=profile.extended?(float)profile.brightness[k]:100.f;c[1][k]=profile.extended?(float)profile.contrast[k]:100.f;
                    c[2][k]=(float)(profile.extended?settings::channelGamma(profile,k):profile.gamma);}
                Ramp r=ramp(c);for(int i=0;i<256;i++)for(int k=0;k<3;k++)out[k][i]=(WORD)std::lround(r.rgb[3*((i*1023+127)/255)+k]*65535.0);}
            HDC dc=screen(display);BOOL ok=SetDeviceGammaRamp(dc,out);DeleteDC(dc);
            // Windows refuses ramps far from neutral (its own safety limit): say so instead of a silent no-op.
            if(!ok)throw std::wstring(i18n::text(L"Windows가 이 값의 화면 감마 변경을 막았습니다. 밝기·대비·감마를 기본값에 더 가깝게 해 주세요."));
            return;}
        if(!set) throw std::wstring(i18n::text(L"NVIDIA 초기화에 실패했습니다."));
        std::string ascii(display.begin(),display.end()); unsigned target=0; status(id(ascii.c_str(),&target));
        GUID guid={}; status(luid(target,1,&guid));
        unsigned parts[4]; memcpy(parts,&guid,16); unsigned keyId=parts[1]^0xf0000000;
        if(!keyId) throw std::wstring(i18n::text(L"NVIDIA 디스플레이 설정을 찾지 못했습니다."));
        std::wstring path=L"Software\\NVIDIA Corporation\\Global\\NVTweak\\Devices\\"+std::to_wstring(keyId)+L"-0\\Color";
        Registry reg;
        if(RegCreateKeyExW(HKEY_CURRENT_USER,path.c_str(),0,nullptr,0,KEY_QUERY_VALUE|KEY_SET_VALUE,nullptr,&reg.key,nullptr)!=ERROR_SUCCESS)
            throw std::wstring(i18n::text(L"NVIDIA 컬러 설정을 찾지 못했습니다. NVIDIA 앱에서 감마를 한 번 변경 후 1로 되돌리고 다시 시도하세요."));
        Value original[10]; float colors[3][3];
        for(int i=0;i<9;i++) {
            original[i]=read(reg.key,std::to_wstring(3538946+i));
            DWORD v=original[i].number;
            if((i<6 && v>199) || (i>=6 && (v<10||v>1000))) throw std::wstring(i18n::text(L"NVIDIA 컬러 값이 예상 범위를 벗어났습니다."));
            colors[i/3][i%3]=(float)v;
        }
        original[9]=read(reg.key,L"NvCplGammaSet");
        Ramp before=ramp(colors);
        void* displayHandle=nullptr;DvcInfo oldDvc,newDvc;HueInfo oldHue;
        if(profile.extended){
            if(!handle||!getDvc||!setDvc||!getHue||!setHue)
                throw std::wstring(i18n::text(L"이 드라이버에서 전체 컬러 제어를 사용할 수 없습니다. 모드 설정에서 추가 컬러 적용을 끄면 감마만 사용할 수 있습니다."));
            status(handle(ascii.c_str(),&displayHandle));status(getDvc(displayHandle,0,&oldDvc));status(getHue(displayHandle,0,&oldHue));
            if(oldDvc.minimum>=oldDvc.maximum||oldDvc.neutral<oldDvc.minimum||oldDvc.neutral>oldDvc.maximum||oldDvc.current<oldDvc.minimum||oldDvc.current>oldDvc.maximum||oldHue.current>360)
                throw std::wstring(i18n::text(L"드라이버의 컬러 범위를 확인하지 못했습니다. 컬러는 변경하지 않았습니다."));
            // 50% maps to the driver's neutral, not an assumed numerical midpoint.
            double fraction=profile.vibrance/50.0;
            newDvc.current=(int)std::lround(profile.vibrance<=50?
                oldDvc.minimum+(oldDvc.neutral-oldDvc.minimum)*fraction:
                oldDvc.neutral+(oldDvc.maximum-oldDvc.neutral)*(fraction-1.0));
            if(snapshot)newDvc.current=snapshot->dvc.current;
        }
        for(int k=0;k<3;k++){
            colors[2][k]=(float)(profile.extended?settings::channelGamma(profile,k):profile.gamma);
            if(profile.extended){colors[0][k]=(float)profile.brightness[k];colors[1][k]=(float)profile.contrast[k];}
        }
        Ramp after=ramp(colors);
        bool rampAttempted=false,dvcAttempted=false,hueAttempted=false,registryAttempted=false;
        try{
            rampAttempted=true;status(set(target,&after));
            if(profile.extended){
                // Putting the player's screen back: after a game the driver can report the new vibrance/hue (0) while the picture still has
                // the game's, and writing the same number again changes nothing. One step beside the value first makes it draw again.
                if(snapshot){dvcAttempted=hueAttempted=true;DvcInfo near1=newDvc;near1.current+=near1.current<oldDvc.maximum?1:-1;setDvc(displayHandle,0,&near1);setHue(displayHandle,0,profile.hue?profile.hue-1:1);}
                dvcAttempted=true;status(setDvc(displayHandle,0,&newDvc));
                hueAttempted=true;status(setHue(displayHandle,0,profile.hue));
                DvcInfo actualDvc;HueInfo actualHue;
                status(getDvc(displayHandle,0,&actualDvc));status(getHue(displayHandle,0,&actualHue));
                if(actualDvc.current!=newDvc.current||actualHue.current%360!=profile.hue)
                    throw std::wstring(i18n::text(L"드라이버가 선명도/색조 요청값을 적용하지 않았습니다."));
            }
            registryAttempted=true;
            for(int i=profile.extended?0:6;i<10;i++){
                std::wstring name=i==9?L"NvCplGammaSet":std::to_wstring(3538946+i);
                DWORD value=i==9?1:(DWORD)colors[i/3][i%3];
                if(RegSetValueExW(reg.key,name.c_str(),0,REG_DWORD,(BYTE*)&value,4)!=ERROR_SUCCESS)
                    throw std::wstring(i18n::text(L"컬러 설정 저장에 실패했습니다."));
                auto actual=read(reg.key,name);
                if(!actual.exists||actual.number!=value)throw std::wstring(i18n::text(L"컬러 저장값 확인에 실패했습니다."));
            }
        }catch(const std::wstring& reason){
            bool restored=true;
            if(hueAttempted&&setHue(displayHandle,0,oldHue.current)!=0)restored=false;
            if(dvcAttempted&&setDvc(displayHandle,0,&oldDvc)!=0)restored=false;
            if(rampAttempted&&set(target,&before)!=0)restored=false;
            if(registryAttempted)for(int i=profile.extended?0:6;i<10;i++){
                std::wstring name=i==9?L"NvCplGammaSet":std::to_wstring(3538946+i);
                LONG r=original[i].exists?RegSetValueExW(reg.key,name.c_str(),0,REG_DWORD,(BYTE*)&original[i].number,4):RegDeleteValueW(reg.key,name.c_str());
                if(r!=ERROR_SUCCESS&&r!=ERROR_FILE_NOT_FOUND)restored=false;
            }
            throw reason+(restored?i18n::text(L" 변경 전 값으로 복원 요청했습니다."):i18n::text(L" 복원에도 실패했습니다. NVIDIA 앱에서 컬러를 확인하세요."));
        }
    }
};

Nvidia nv;
Nvidia::Snapshot normalSnapshot;AudioSnapshot normalAudio;bool normalSnapshotValid=false,normalRestored=false,normalScreenKnown=false; // normalScreenKnown: the snapshot holds the screen too (not read while 화면 조정 is off)
// Browser sessions already given the normal volume since game mode ended. Windows remembers the last volume an app had (the
// game's 10%), so a tab that starts playing after the switch back would open at 10%: each new session gets the normal volume once.
AudioSnapshot normalSeen;
settings::Profiles profiles=settings::defaults();
settings::Profile appliedProfile{100,100};
int appliedProfileIndex=0;bool autoGammaOnly=false; // set by gameswitch::changed around one automatic switch
HWND editor=nullptr;
bool autoGame=false;
// 게임별 프로필 (game_switch.h): saved per install folder; index 4 = gameProfiles[gameProfileId]. runningGame = what the watcher saw last.
std::map<std::wstring,settings::Profile> gameProfiles;std::wstring gameProfileId,runningGame;
unsigned hotkeyVk=VK_SUBTRACT,hotkeyMods=0;
// A key's name for the screen (the mode shortcut, the PUBG map label key).
std::wstring keyName(unsigned hotkeyVk){
    std::wstring s;
    if(hotkeyVk>=VK_NUMPAD0&&hotkeyVk<=VK_NUMPAD9)return s+i18n::text(L"숫자패드 ")+std::to_wstring(hotkeyVk-VK_NUMPAD0);
    if(hotkeyVk==VK_SUBTRACT)return s+i18n::text(L"숫자패드 −");
    if(hotkeyVk==VK_ADD)return s+i18n::text(L"숫자패드 +");
    if(hotkeyVk==VK_MULTIPLY)return s+i18n::text(L"숫자패드 *");
    if(hotkeyVk==VK_DIVIDE)return s+i18n::text(L"숫자패드 /");
    if(hotkeyVk==VK_DECIMAL)return s+i18n::text(L"숫자패드 .");
    // F13~F24 (often mouse side buttons or macro keys) have no name on most keyboards: "F13" rather than "키 124".
    if(hotkeyVk>=VK_F1&&hotkeyVk<=VK_F24)return s+L"F"+std::to_wstring(hotkeyVk-VK_F1+1);
    if(hotkeyVk==VK_PAUSE){return s+L"Pause";} // Windows gives this key no name ("키 19")
    wchar_t name[80]={};LONG scan=(LONG)MapVirtualKeyW(hotkeyVk,MAPVK_VK_TO_VSC)<<16;
    if(hotkeyVk==VK_LEFT||hotkeyVk==VK_RIGHT||hotkeyVk==VK_UP||hotkeyVk==VK_DOWN||hotkeyVk==VK_DELETE||hotkeyVk==VK_INSERT||hotkeyVk==VK_HOME||hotkeyVk==VK_END||hotkeyVk==VK_PRIOR||hotkeyVk==VK_NEXT||hotkeyVk==VK_DIVIDE)scan|=1<<24;
    if(GetKeyNameTextW(scan,name,80))return s+name;
    return s+i18n::text(L"키 ")+std::to_wstring(hotkeyVk);
}
std::wstring hotkeyName(){
    std::wstring s;if(hotkeyMods&MOD_CONTROL)s+=L"Ctrl + ";if(hotkeyMods&MOD_ALT)s+=L"Alt + ";
    if(hotkeyMods&MOD_SHIFT)s+=L"Shift + ";
    if(hotkeyMods&MOD_WIN)s+=L"Win + ";
    return s+keyName(hotkeyVk);
}
int gameId(const wchar_t* name){return _wcsicmp(name,L"TslGame.exe")==0?2:_wcsicmp(name,L"EscapeFromTarkov.exe")==0?3:0;}
int detectedGame(){
    DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    bool pubg=false,tarkov=false;int foreground=0;
    HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(snapshot==INVALID_HANDLE_VALUE)return 1;
    PROCESSENTRY32W entry={};entry.dwSize=sizeof(entry);
    if(Process32FirstW(snapshot,&entry))do{int game=gameId(entry.szExeFile);
        pubg=pubg||game==2;tarkov=tarkov||game==3;if(entry.th32ProcessID==pid)foreground=game;
    }while(Process32NextW(snapshot,&entry));
    CloseHandle(snapshot);return settings::chooseGame(foreground,pubg,tarkov);
}
std::wstring profileText(const settings::Profile& p){return i18n::text(L"감마 ")+settings::gammaText(p.gamma)+i18n::text(L" / 볼륨 ")+std::to_wstring(p.volume)+L"%";}
std::vector<Display> displays;
HWND win,monitorBox,browserBox,modeLabel,gammaLabel,audioLabel,hotkeyLabel;
HFONT font,smallFont,titleFont,cardFont,gearFont,boldFont,iconFont,iconBig,headFont,navFont,navBold,sectionFont,tileFont,footFont,footSmall,smallBold,captionFont;
HBRUSH backgroundBrush,panelBrush,sidebarBrush,rowBrush;
HICON icons[3]={},logoIcon=nullptr,appSmallIcon=nullptr,appLargeIcon=nullptr;
// BlueAsh palette (2026-12-23, the same as the download site): graphite navy in quiet steps (bg, panel, rowFill, well), hairlines instead of
// blue frames, and cobalt only for what is chosen, switched on or the one main action. Shared with the companion theme.
COLORREF bg=RGB(8,16,38),panel=RGB(14,26,58),ink=RGB(238,241,248),muted=RGB(163,173,196),mint=RGB(225,233,250),blue=RGB(52,92,255),tint=RGB(30,50,116),line=RGB(34,54,102),well=RGB(29,47,92),danger=RGB(240,110,122),rowFill=RGB(20,35,74),sideFill=RGB(6,12,30);
bool active=false,fps=false,gammaTouched=false,ready=false,trayPresent=false,hotkeyEnabled=true,hotkeyRegistered=false,startHidden=false,closeToTray=true;
int dashLabelRight=384; // dashboard: where the 디스플레이 / 브라우저 볼륨 labels end (sized to the longest translation)
bool languageRestart=false,languageToSettings=true;HWND languageBox=nullptr; // languageToSettings: reopen on 설정 (its drop-down) or on the dashboard (top-right pill)
MaintenanceState maintenance;HWND maintenanceMenu=nullptr;bool securityNotice=false;ULONGLONG noticeBellAt=0;int bellCount();bool bellUnseen();bool replyNew(); /* maintenance_ui.h */
int mainPage=0,selectedGame=0;bool pubgJoinOn=true,pubgMapOn=true;
// Set by the update check (update_ui.h): a newer version exists; the sidebar and tray show it. balloonUpdateAt = when the "new version" notice went up.
bool updateReady=false;ULONGLONG balloonUpdateAt=0,balloonStabilityAt=0;std::wstring updateVersion;
UINT taskbarCreated=0;
constexpr UINT trayMessage=WM_APP+1;
std::wstring activeDisplay,activeBrowser,lastProblem;
// A non-error note for the dashboard status line (e.g. after the display or browser changed, the mode has to be picked again).
std::wstring statusNotice;
const wchar_t* browsers[]={L"brave.exe",L"chrome.exe",L"msedge.exe",L"firefox.exe"};
const wchar_t* configPath=L"Software\\ModeSwitch";
const wchar_t* runPath=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
std::wstring executable() {wchar_t p[32768];DWORD n=GetModuleFileNameW(nullptr,p,32768);return std::wstring(p,n);}
std::wstring regString(const wchar_t* path,const wchar_t* name) {
    wchar_t value[32768]={};DWORD size=sizeof(value);
    if(RegGetValueW(HKEY_CURRENT_USER,path,name,RRF_RT_REG_SZ,nullptr,value,&size)!=ERROR_SUCCESS)return L"";
    return value;
}
bool saveString(const wchar_t* path,const wchar_t* name,const std::wstring& value) {
    HKEY key=nullptr;
    if(RegCreateKeyExW(HKEY_CURRENT_USER,path,0,nullptr,0,KEY_SET_VALUE,nullptr,&key,nullptr)!=ERROR_SUCCESS)return false;
    LONG r=RegSetValueExW(key,name,0,REG_SZ,(BYTE*)value.c_str(),(DWORD)((value.size()+1)*sizeof(wchar_t)));
    RegCloseKey(key);return r==ERROR_SUCCESS;
}
std::wstring startupCommand(){return L"\""+executable()+L"\" --tray";}
// The Run value (and the name Task Manager's Startup apps shows) is "BlueAsh"; builds before 2.27 wrote "ModeSwitch".
const wchar_t* runName=L"BlueAsh";
bool startupOn(){return regString(runPath,runName)==startupCommand();}
// Old "ModeSwitch" entry -> "BlueAsh", carrying over a switched-off state from Task Manager (Explorer\StartupApproved).
void migrateRunName(){std::wstring old=regString(runPath,L"ModeSwitch");if(old.empty())return;std::wstring l=old;for(auto& c:l)c=(wchar_t)towlower(c);if(l.find(L"blueash.exe")==std::wstring::npos&&l.find(L"modepulse.exe")==std::wstring::npos){return;}
    if(!saveString(runPath,runName,startupCommand())){return;}const wchar_t* approved=L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
    BYTE b[64];DWORD n=sizeof b;if(RegGetValueW(HKEY_CURRENT_USER,approved,L"ModeSwitch",RRF_RT_REG_BINARY,nullptr,b,&n)==ERROR_SUCCESS){HKEY k=nullptr;if(RegCreateKeyExW(HKEY_CURRENT_USER,approved,0,nullptr,0,KEY_SET_VALUE,nullptr,&k,nullptr)==ERROR_SUCCESS){RegSetValueExW(k,runName,0,REG_BINARY,b,n);RegDeleteValueW(k,L"ModeSwitch");RegCloseKey(k);}}
    HKEY k=nullptr;if(RegOpenKeyExW(HKEY_CURRENT_USER,runPath,0,KEY_SET_VALUE,&k)==ERROR_SUCCESS){RegDeleteValueW(k,L"ModeSwitch");RegCloseKey(k);}}
void setText(HWND h,const std::wstring& s){
    int n=GetWindowTextLengthW(h);std::wstring old(n+1,L'\0');GetWindowTextW(h,&old[0],n+1);old.resize(n);
    if(old!=s){SetWindowTextW(h,i18n::text(s).c_str());InvalidateRect(h,nullptr,TRUE);}
}
void updateOnShow();
void showWindow(){
#ifdef BLUEASH_TT
    ShowWindow(win,SW_SHOWNOACTIVATE);updateOnShow();return; // the test build never takes the keyboard from whoever is using the PC
#endif
    if(IsIconic(win))ShowWindow(win,SW_RESTORE);else if(!IsWindowVisible(win))ShowWindow(win,SW_SHOW);SetForegroundWindow(editor?editor:win);updateOnShow();}
#include "tray_icon.h"
void trayUpdate(bool add=false) {
    NOTIFYICONDATAW data={};data.cbSize=sizeof(data);data.hWnd=win;data.uID=1;
    data.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;data.uCallbackMessage=trayMessage;
    bool down=maintenance.current==1;HICON drawn=trayIcon((GetSystemMetrics)(SM_CXSMICON),active&&fps,down);data.hIcon=drawn?drawn:icons[active?(fps?2:1):0];
    std::wstring tip=L"BlueAsh · "+(active?std::wstring(fps?i18n::text(L"게임 | "):i18n::text(L"일반 | "))+profileText(appliedProfile):i18n::text(L"대기 | 단축키로 게임 모드 전환"));
    if(!lastProblem.empty())tip=i18n::text(L"BlueAsh · 오류: 창을 열어 확인하세요");
    if(down)tip=i18n::text(L"타르코프 점검 중")+(L"\n"+tip);
    wcsncpy(data.szTip,tip.c_str(),127);
    // Shell_NotifyIcon can fail while Explorer is busy (a full-screen game, a timeout) even though the icon is still there,
    // and NIM_ADD fails when it already exists: try the other call (and once more) before deciding the icon is gone.
    BOOL ok=Shell_NotifyIconW(add?NIM_ADD:NIM_MODIFY,&data);
    if(!ok)ok=Shell_NotifyIconW(add?NIM_MODIFY:NIM_ADD,&data);
    if(!ok)ok=Shell_NotifyIconW(NIM_MODIFY,&data)||Shell_NotifyIconW(NIM_ADD,&data);
    if(drawn)DestroyIcon(drawn);
    if(ok)trayPresent=true;else if(add)trayPresent=false;
    SendMessageW(win,WM_SETICON,ICON_SMALL,(LPARAM)(appSmallIcon?appSmallIcon:icons[0]));
    SendMessageW(win,WM_SETICON,ICON_BIG,(LPARAM)(appLargeIcon?appLargeIcon:icons[0]));
}
const RECT heroRect={252,122,1120,342}; // the dashboard's mode panel; problems and notes are written in it
void invalidateContent(RECT r){InvalidateRect(win,&r,FALSE);}
// Moves a control to t (in its parent's coordinates); a drop-down keeps its open-list height.
// Compared in physical pixels: a rectangle rounded to design units changes with the place of the window on the screen, and controls that
// were already right were moved (and left unpainted) after the window had been dragged.
void moveChild(HWND k,RECT t,HWND parent){RECT screen;GetWindowRect(k,&screen);RECT r;{dpi::Raw raw;GetWindowRect(k,&r);MapWindowPoints(nullptr,parent,(POINT*)&r,2);}
    bool sized=dpi::up(t.right-t.left)==r.right-r.left&&dpi::up(t.bottom-t.top)==r.bottom-r.top;if(sized&&dpi::up(t.left)==r.left&&dpi::up(t.top)==r.top){return;}int h=t.bottom-t.top;wchar_t cls[16]={};GetClassNameW(k,cls,16);
    if(!_wcsicmp(cls,L"ComboBox")){RECT d={};SendMessageW(k,CB_GETDROPPEDCONTROLRECT,0,(LPARAM)&d);h=std::max<int>(h,d.bottom-screen.top);}
    SetWindowPos(k,nullptr,t.left,t.top,t.right-t.left,h,SWP_NOZORDER|SWP_NOACTIVATE|(sized?SWP_NOSIZE:0));}
void problem(const std::wstring& text){lastProblem=text;setText(gammaLabel,text);trayUpdate();if(win){invalidateContent(heroRect);}}
void refreshStatus(); // after featureOn below
// The monitors in the drop-down, read again when Windows reports a change (a monitor switched on after sign-in, a dock): the
// chosen one stays chosen; while it is away the main screen stands in and the saved choice is kept (displayAway).
bool displayAway=false;
void fillDisplays(){
    std::vector<Display> now;std::wstring saved=fps&&!activeDisplay.empty()?activeDisplay:regString(configPath,L"Display");int selected=0;bool there=false;
    DISPLAY_DEVICEW dd={};dd.cb=sizeof(dd);
    for(DWORD i=0;EnumDisplayDevicesW(nullptr,i,&dd,0);i++){
        if(!(dd.StateFlags&DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)||(dd.StateFlags&DISPLAY_DEVICE_MIRRORING_DRIVER))continue;
        DISPLAY_DEVICEW m={};m.cb=sizeof(m);EnumDisplayDevicesW(dd.DeviceName,0,&m,0);
        std::wstring device=dd.DeviceName,number=device.substr(device.find_last_not_of(L"0123456789")+1);
        std::wstring label=(number.empty()?device:i18n::text(L"모니터 ")+number)+L" · "+m.DeviceString;
        if(dd.StateFlags&DISPLAY_DEVICE_PRIMARY_DEVICE){if(!there)selected=(int)now.size();label+=i18n::text(L" (주 화면)");}
        if(saved==dd.DeviceName){selected=(int)now.size();there=true;}
        now.push_back({dd.DeviceName,label});
    }
    if(now.empty())return; // every screen asleep: keep the list
    displayAway=!saved.empty()&&!there;
    bool same=now.size()==displays.size();for(size_t i=0;same&&i<now.size();i++)same=now[i].name==displays[i].name&&now[i].label==displays[i].label;
    if(same&&(int)SendMessageW(monitorBox,CB_GETCURSEL,0,0)==selected)return;
    displays=now;SendMessageW(monitorBox,CB_RESETCONTENT,0,0);for(auto& x:displays)SendMessageW(monitorBox,CB_ADDSTRING,0,(LPARAM)x.label.c_str());
    SendMessageW(monitorBox,CB_SETCURSEL,selected,0);InvalidateRect(monitorBox,nullptr,FALSE);
}
bool saveSettings(){
    int d=(int)SendMessageW(monitorBox,CB_GETCURSEL,0,0),b=(int)SendMessageW(browserBox,CB_GETCURSEL,0,0);
    bool ok=true;
    if(d>=0 && d<(int)displays.size()&&!displayAway)ok=saveString(configPath,L"Display",displays[d].name)&&ok;
    if(b>=0&&b<4)ok=saveString(configPath,L"Browser",browsers[b])&&ok;
    ok=saveString(configPath,L"Hotkey",hotkeyEnabled?L"1":L"0")&&ok;
    if(!ok)problem(i18n::text(L"설정을 저장하지 못했습니다. 다음 실행에 유지되지 않을 수 있습니다."));
    return ok;
}
// The normal profile's volume starts as this PC's own browser volume: read once from the browser's sessions (nothing is
// changed) the first time one plays outside game mode, unless the player already set a normal volume.
void seedNormalVolume(){if(fps||!regString(configPath,L"NormalVolumeSeeded").empty())return;if(profiles[0].volume!=100){saveString(configPath,L"NormalVolumeSeeded",L"1");return;}
    int b=(int)SendMessageW(browserBox,CB_GETCURSEL,0,0);if(b<0||b>=4)return;AudioSnapshot seen,none;try{volume(browsers[b],0,&seen,&none);}catch(...){return;}if(seen.empty())return;
    float v=0;for(auto& kv:seen)v=std::max(v,kv.second);auto before=profiles[0];profiles[0].volume=(unsigned)std::clamp((int)std::lround(v*100),0,100);
    if(!saveString(configPath,L"ProfilesV2",settings::encodeV2(profiles,autoGame))){profiles[0]=before;return;}saveString(configPath,L"NormalVolumeSeeded",L"1");if(win)InvalidateRect(win,nullptr,FALSE);}
void audioUpdate() {
    if(!active)return;
    if(!fps&&normalRestored){try{AudioSnapshot fresh;volume(activeBrowser,profiles[0].volume/100.f,&fresh,nullptr,&normalSeen);normalSeen.insert(fresh.begin(),fresh.end());}catch(const std::wstring&){}return;}
    try {
        auto r=volume(activeBrowser,appliedProfile.volume/100.f,fps&&normalSnapshotValid?&normalAudio:nullptr);
        if(fps&&normalSnapshotValid&&!normalAudio.empty())normalSnapshot.profile.volume=(unsigned)std::lround(normalAudio.begin()->second*100.f);
        std::wstring s=i18n::text(L"브라우저 볼륨 ")+std::to_wstring(appliedProfile.volume)+L"%  ·  ";
        s+=r.count?i18n::text(L"재생 중인 탭 ")+std::to_wstring(r.count)+i18n::text(L"개에 적용"):i18n::text(L"재생이 시작되면 적용");
        if(r.failed)s+=i18n::text(L" (일부 실패)");
        setText(audioLabel,s);
    } catch(const std::wstring& e){setText(audioLabel,e);}
}
// The dashboard's volume in 일반 모드: the browser only, no screen values (dragging it used to reset the player's NVIDIA colours).
bool normalVolume(){int b=(int)SendMessageW(browserBox,CB_GETCURSEL,0,0);if(b<0||b>=4)return false;
    try{normalSeen.clear();volume(browsers[b],profiles[0].volume/100.f,&normalSeen);}catch(const std::wstring& e){problem(e);return false;}
    // 일반 모드 without screen values of its own: tabs that start playing later get the volume too (audioUpdate)
    if(!active){active=true;normalRestored=true;appliedProfile=profiles[0];appliedProfileIndex=0;}
    appliedProfile.volume=profiles[0].volume;activeBrowser=browsers[b];trayUpdate();return true;}
std::wstring footerHint(); // below registerShortcut
// 야투경 흑백 필터: NumPad * while Tarkov runs turns the screen grayscale (NVIDIA digital vibrance 0, the same driver
// call the profiles use; the game is not touched) and back to exactly what was on screen before. The key is taken only
// while Tarkov runs (on hold: only with registry TarkovMonoKey=1).
namespace mono {
bool on=false,keyed=false;Nvidia::Snapshot before;std::wstring display;
void off(){if(!on)return;on=false;try{nv.apply(display,before.profile,&before);}catch(const std::wstring& e){problem(e);}}
void toggle(){if(on){off();return;}if(!ready)return;int d=(int)SendMessageW(monitorBox,CB_GETCURSEL,0,0);
    display=fps&&!activeDisplay.empty()?activeDisplay:(d>=0&&d<(int)displays.size()?displays[d].name:L"");if(display.empty())return;
    try{before=nv.capture(display);auto p=before.profile;p.vibrance=0;p.extended=true;nv.apply(display,p);on=true;}catch(const std::wstring& e){problem(e);}}
void watch(bool tarkov){bool want=tarkov&&regString(configPath,L"TarkovMonoKey")==L"1"; /* on hold (2026-12-10): off unless TarkovMonoKey=1 */
    if(want&&!keyed)keyed=RegisterHotKey(win,5,MOD_NOREPEAT,VK_MULTIPLY)!=FALSE;else if(!want&&keyed){UnregisterHotKey(win,5);keyed=false;}if(!tarkov)off();}
}
// 프로필 > 추가 옵션 > 모드를 바꿀 때 화면 조정도 하기 (DisplayAdjust, default on): off = the modes change only the browser
// volume and leave the NVIDIA/Windows display settings as the player set them. screenChanged: the screen is BlueAsh's values now.
inline bool screenAdjust(){return regString(configPath,L"DisplayAdjust")!=L"0";}
bool screenChanged=false;
// The player's own screen as it was before game mode, kept on disk while BlueAsh's values are on it: after a crash, a forced
// end or a power cut the NVIDIA values stay (they even survive a restart), and the next game mode would have taken them for
// the player's own. The next start puts the screen back (restoreLeftScreen).
struct ScreenMark {unsigned size=sizeof(ScreenMark);wchar_t display[64]={};Nvidia::Snapshot snapshot;};
std::wstring screenMarkPath(){wchar_t d[MAX_PATH]={};SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,d);
#ifdef BLUEASH_TT
    return std::wstring(d)+dataSub()+L"\\normal-screen-test.bin";
#endif
    return std::wstring(d)+dataSub()+L"\\normal-screen.bin";}
void markScreen(const std::wstring& display){auto p=screenMarkPath();if(!(fps&&screenChanged&&normalSnapshotValid)){DeleteFileW(p.c_str());return;}
    static_assert(std::is_trivially_copyable<ScreenMark>::value,"written as bytes");ScreenMark m;wcsncpy(m.display,display.c_str(),63);m.snapshot=normalSnapshot;
    HANDLE f=CreateFileW((p+L".tmp").c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);if(f==INVALID_HANDLE_VALUE)return;
    DWORD n=0;bool ok=WriteFile(f,&m,sizeof(m),&n,nullptr)&&n==sizeof(m);CloseHandle(f);if(ok)MoveFileExW((p+L".tmp").c_str(),p.c_str(),MOVEFILE_REPLACE_EXISTING);}
void restoreLeftScreen(){auto p=screenMarkPath();HANDLE f=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);if(f==INVALID_HANDLE_VALUE)return;
    ScreenMark m;DWORD n=0;bool ok=ReadFile(f,&m,sizeof(m),&n,nullptr)&&n==sizeof(m)&&m.size==sizeof(m)&&m.snapshot.generic==nv.generic;CloseHandle(f);m.display[63]=0;
    if(ok){try{nv.apply(m.display,m.snapshot.profile,&m.snapshot);}catch(const std::wstring&){return;} /* that monitor is off: kept until it is back or for the next start */}DeleteFileW(p.c_str());}
bool screenOwed=false; // the mark waits for its monitor to come back (displaysChanged)
bool displayAttached(const std::wstring& name){DISPLAY_DEVICEW d={};d.cb=sizeof(d);for(DWORD i=0;EnumDisplayDevicesW(nullptr,i,&d,0);i++)if(name==d.DeviceName)return (d.StateFlags&DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)!=0;return false;}
void displaysChanged(){fillDisplays();if(screenOwed&&!fps&&ready){restoreLeftScreen();screenOwed=GetFileAttributesW(screenMarkPath().c_str())!=INVALID_FILE_ATTRIBUTES;}}
void endPreview();
bool changeMode(bool targetFps,int pinnedProfile=-1) {
    endPreview(); /* a preview on the profile page (shortcut or automatic switch meanwhile): the player's own screen first, or it would be taken for theirs */
    mono::off(); /* never snapshot or restore over the grayscale screen */
    const bool screen=screenAdjust();
    if(!ready&&screen){problem(i18n::text(L"NVIDIA 드라이버 준비 실패. 프로그램을 다시 실행해 주세요."));return false;}
    if(!targetFps&&!fps&&(!active||normalRestored)&&pinnedProfile<0)return true; // Normal selection preserves current/restored values.
    int d=(int)SendMessageW(monitorBox,CB_GETCURSEL,0,0),b=(int)SendMessageW(browserBox,CB_GETCURSEL,0,0);
    if(d<0||d>=(int)displays.size()||b<0||b>=4){problem(i18n::text(L"디스플레이와 브라우저를 선택해 주세요."));return false;}
    // Never change the mode until the native gamma operation commits successfully.
    const bool restoring=!targetFps&&fps&&normalSnapshotValid;
    const std::wstring display=restoring?activeDisplay:displays[d].name;
    // Its monitor was unplugged or switched off during the game: the rest goes back to normal now, the screen when it is there again.
    const bool away=restoring&&screenChanged&&!displayAttached(display);
    Nvidia::Snapshot candidate;
    // Read whenever BlueAsh is about to change the player's own screen. With 화면 조정 off it is not needed: a screen that cannot be
    // read (a monitor not on the NVIDIA card) used to block the volume-only mode too.
    const bool snap=targetFps&&screen&&(!fps||!normalScreenKnown);
    if(snap){try{candidate=nv.capture(display);}catch(const std::wstring& e){problem(e);return false;}}
    int profileIndex=targetFps?(pinnedProfile>=1&&pinnedProfile<=4?pinnedProfile:(autoGame?detectedGame():1)):0;
    if(targetFps&&pinnedProfile<0&&gameProfiles.count(runningGame)){gameProfileId=runningGame;profileIndex=4;} /* the running game's own profile */
    if(profileIndex==4&&!gameProfiles.count(gameProfileId))profileIndex=1;
    auto effective=restoring?(normalScreenKnown?normalSnapshot.profile:profiles[0]):(profileIndex==4?gameProfiles[gameProfileId]:profiles[profileIndex]);
    if(autoGammaOnly&&!restoring)effective.extended=false;
    if(!restoring&&!effective.extended&&active&&fps&&appliedProfile.extended){ /* only from game to game: from normal mode the player's own vibrance/hue are on screen and stay */
        // A gamma-only target must not leave the previous game's vibrance/hue behind.
        auto gamma=effective.gamma;auto vol=effective.volume;
        effective=normalSnapshotValid&&normalScreenKnown?normalSnapshot.profile:profiles[0];effective.extended=true;settings::allGamma(effective,gamma);effective.volume=vol;
    }
    if(!restoring)settings::readable(effective); /* also profiles saved before the limits */
    if(restoring?screenChanged&&!away:screen){try{nv.apply(display,effective,restoring?&normalSnapshot:nullptr);}catch(const std::wstring& e){problem(e);return false;}}
    if(restoring&&screenChanged&&!away&&!nv.generic)SetTimer(win,0xB2E,3000,nullptr); /* once more when the closing game has let go of the screen */
    screenChanged=!restoring&&screen&&(targetFps||screenChanged);
    if(snap)normalSnapshot=candidate;
    if(targetFps&&(!fps||snap))normalScreenKnown=snap;
    if(targetFps&&!fps){normalAudio.clear();normalSeen.clear();normalSnapshotValid=true;normalRestored=false;}
    // A volume that cannot be put back (the browser is closing, an audio device went away) is only reported: refusing the switch
    // left BlueAsh in game mode with the screen already restored, and it could not even be quit.
    std::wstring soundProblem;
    if(restoring){try{normalSeen.clear();auto a=volume(activeBrowser,profiles[0].volume/100.f,&normalSeen);if(a.failed)soundProblem=i18n::text(L"브라우저 볼륨 복원에 실패했습니다.");}catch(const std::wstring& e){soundProblem=e;}effective.volume=profiles[0].volume;} /* the saved normal value: what the player set in normal mode, or the PC's own at first run */
    appliedProfile=effective;appliedProfileIndex=profileIndex;
    if(restoring){normalSnapshotValid=false;normalRestored=true;}else if(!targetFps)normalRestored=false;
    active=true;fps=targetFps;gammaTouched=true;activeDisplay=display;activeBrowser=browsers[b];lastProblem.clear();statusNotice.clear();if(away)screenOwed=true;else markScreen(display);
    EnableWindow(monitorBox,!fps);EnableWindow(browserBox,!fps);
    setText(modeLabel,std::wstring(i18n::text(L"지금: "))+(fps?i18n::text(L"게임 모드"):i18n::text(L"일반 모드"))+(fps&&profileIndex!=1?std::wstring(L" · ")+(profileIndex==4?gameProfileId.substr(gameProfileId.find_last_of(L'\\')+1):std::wstring(i18n::text(settings::profileName(profileIndex))))+i18n::text(L" 프로필"):L""));
    setText(gammaLabel,footerHint());
    for(int id:{1,2,61,62}){InvalidateRect(GetDlgItem(win,id),nullptr,TRUE);}
    audioUpdate();trayUpdate();saveSettings();refreshStatus();if(!soundProblem.empty())problem(soundProblem);return true;
}
// 프로필 미리보기: the values being edited go to the display and the browser at once; leaving the page without 저장
// puts back exactly what was there before the first change (the NVIDIA snapshot and the browser sessions).
bool previewOn=false;Nvidia::Snapshot previewSnap;AudioSnapshot previewAudio;std::wstring previewDisplay,previewBrowser;
bool previewProfile(settings::Profile p){if(!ready||!screenAdjust())return false;mono::off();int d=(int)SendMessageW(monitorBox,CB_GETCURSEL,0,0),b=(int)SendMessageW(browserBox,CB_GETCURSEL,0,0);if(d<0||d>=(int)displays.size()||b<0||b>=4)return false;
    const std::wstring display=displays[d].name;settings::readable(p);
    try{if(!previewOn){previewSnap=nv.capture(display);previewDisplay=display;previewBrowser=browsers[b];previewAudio.clear();}
        if(!p.extended){auto g=p.gamma,gg=p.greenGamma,gb=p.blueGamma,vol=p.volume;p=previewSnap.profile;p.gamma=g;p.greenGamma=gg;p.blueGamma=gb;p.volume=vol;p.extended=true;} /* gamma only: the rest stays as it was */
        nv.apply(display,p);previewOn=true;volume(browsers[b],p.volume/100.f,previewAudio.empty()?&previewAudio:nullptr);return true;}catch(const std::wstring&){return false;}}
// 3 s after the switch back: the same values again, unless something else is on the screen by now (a preview, a mode, the player's own change).
void settleScreen(){if(fps||previewOn||!normalRestored||nv.generic)return;try{auto now=nv.capture(activeDisplay);auto& was=normalSnapshot;
    if(now.dvc.current==was.dvc.current&&now.hue==was.hue&&now.profile.brightness==was.profile.brightness&&now.profile.contrast==was.profile.contrast&&now.profile.gamma==was.profile.gamma&&now.profile.greenGamma==was.profile.greenGamma&&now.profile.blueGamma==was.profile.blueGamma)nv.apply(activeDisplay,was.profile,&was);}catch(const std::wstring&){}}
void endPreview(){if(!previewOn)return;previewOn=false;try{nv.apply(previewDisplay,previewSnap.profile,&previewSnap);}catch(const std::wstring&){}if(!previewAudio.empty()){try{volume(previewBrowser,0,nullptr,&previewAudio);}catch(const std::wstring&){}}previewAudio.clear();}
// The dashboard footer's second line: which key switches modes (the dashboard no longer has its own shortcut row).
std::wstring footerHint(){return hotkeyRegistered?std::wstring(i18n::text(L"모드 전환 단축키 · "))+hotkeyName():std::wstring(i18n::text(L"모드 전환 단축키를 등록하지 못했습니다 · 프로필 > 단축키에서 다른 키를 고르세요"));}
void registerShortcut() {
    if(hotkeyRegistered)UnregisterHotKey(win,1);
    hotkeyRegistered=false;
    if(hotkeyEnabled)hotkeyRegistered=RegisterHotKey(win,1,MOD_NOREPEAT|hotkeyMods,hotkeyVk)!=FALSE;
    // hotkeyLabel is the 컨트롤 센터 shortcut row (button 34); its text is the right-hand value.
    setText(hotkeyLabel,hotkeyRegistered?hotkeyName():i18n::text(L"등록 실패 · 눌러서 다른 키 선택"));
    if(lastProblem.empty())setText(gammaLabel,footerHint());
}
void updateStartupButton(){setText(GetDlgItem(win,20),startupOn()?i18n::text(L"Windows 로그인 시 자동 시작     ON"):i18n::text(L"Windows 로그인 시 자동 시작     OFF"));}
void toggleStartup(){
    bool ok=false;
    if(startupOn()){
        HKEY key=nullptr;
        if(RegOpenKeyExW(HKEY_CURRENT_USER,runPath,0,KEY_SET_VALUE,&key)==ERROR_SUCCESS){LONG r=RegDeleteValueW(key,runName);ok=r==ERROR_SUCCESS||r==ERROR_FILE_NOT_FOUND;RegCloseKey(key);}
    }else{
        auto command=startupCommand();
        if(command.size()>259){problem(i18n::text(L"프로그램 경로가 너무 깁니다. 짧은 폴더로 옮긴 후 다시 켜 주세요."));return;}
        ok=saveString(runPath,runName,command);
    }
    updateStartupButton();if(!ok)problem(i18n::text(L"자동 실행 설정을 변경하지 못했습니다."));
}
void hideToTray(){
    if(!trayPresent)trayUpdate(true);
    const wchar_t* trayFailed=i18n::text(L"트레이 아이콘을 만들지 못해 창을 유지합니다. 잠시 후 다시 시도하세요.");
    if(trayPresent){if(lastProblem==trayFailed){lastProblem.clear();setText(gammaLabel,L"");invalidateContent(heroRect);}ShowWindow(win,SW_HIDE);}
    else problem(trayFailed);
}
void quit(){
    // Only a deliberate Quit exits; ordinary close/minimize never restores gamma.
    mono::off();
    // If the screen cannot be put back (that monitor is off, the driver was just updated) the first try says so; the second quits anyway.
    static ULONGLONG refused=0;
    if(fps&&gammaTouched&&!changeMode(false)&&(!refused||GetTickCount64()-refused>60000)){refused=GetTickCount64();problem(lastProblem+L" "+i18n::text(L"한 번 더 종료하면 그대로 끕니다."));showWindow();return;}
    DestroyWindow(win);
}
bool featureOn(int id);
// One name (and one-line description) per feature, shared by the game page rows and the tray menu.
const wchar_t* featureTitle(int id){
    switch(id){case 33:return i18n::text(L"레이드 시작 알림");case 37:return i18n::text(L"아이템 시세");case 39:return i18n::text(L"인게임 지도");case 46:return i18n::text(L"은신처 진행도");case 45:return i18n::text(L"관련 사이트");case 92:return i18n::text(L"쿠폰 받기");
    case 47:return i18n::text(L"비행기 탑승 알림");case 48:return i18n::text(L"지도 표시");case 79:return i18n::text(L"에임랩");case 93:return i18n::text(L"사운드 부스트");case 20:return i18n::text(L"Windows 시작 시 자동 실행");case 21:return i18n::text(L"창을 닫으면 트레이로");case 34:return i18n::text(L"모드 변경 단축키");case 198:return i18n::text(L"전체창모드 자동 맞춤");case 217:return i18n::text(L"익명 사용 통계 보내기 · 임의 번호·버전·쓴 게임·문제 종류·오류 문구 (사용자 이름 제외)");case 242:return i18n::text(L"진단 정보 같이 보내기");case 218:return i18n::text(L"자동 업데이트 · 게임 중이 아니고 10분 동안 자리를 비웠을 때 설치");}return L"";
}
const wchar_t* featureNote(int id){
    switch(id){case 33:return i18n::text(L"배치 카운트다운 몇 초 전에 소리로 알려 줍니다");case 37:return i18n::text(L"아이템을 조사하면 플리마켓 시세·필요한 퀘스트·은신처 재료를 띄웁니다");
    case 39:return i18n::text(L"게임 중 지도 키로 지도를 열어 탈출구·퀘스트 위치를 봅니다");case 46:return i18n::text(L"지은 시설 레벨을 넣으면 시세 창에 남은 재료만 보여 줍니다");case 45:return i18n::text(L"기본 브라우저로 열립니다");case 92:return i18n::text(L"지금 되는 쿠폰과 주는 아이템을 보고, 받은 쿠폰을 표시해 둡니다");
    case 47:return i18n::text(L"출발 카운트다운이 끝나 비행기에 타면 소리로 알려 줍니다");case 48:return i18n::text(L"M 지도 위에 비밀의 방·고정 차·고정 보트 표시 (톱니바퀴에서 종류·켜고 끄는 키 설정)");case 79:return i18n::text(L"내 감도를 분석하고, 감도를 바꾸기 전후 경기 명중률을 비교합니다");case 93:return i18n::text(L"발소리·차량음과 총성을 취향에 맞게 조절합니다.");}return nullptr;
}
void darkControl(HWND c,const wchar_t* cls); // drop-downs drawn in the app's own style (after glyph below)
HWND control(const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int h,int id=0){
    if(!_wcsicmp(cls,L"COMBOBOX")){style|=CBS_OWNERDRAWFIXED|CBS_HASSTRINGS;} // items drawn in the theme (drawComboItem)
    HWND c=CreateWindowExW(0,cls,i18n::text(text),WS_CHILD|WS_VISIBLE|style,x,y,w,h,win,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);
    SendMessageW(c,WM_SETFONT,(WPARAM)font,TRUE);darkControl(c,cls);return c;
}
// Keep the material assets for a later replacement; the current theme uses a solid black brush.
std::map<std::pair<int,int>,HBRUSH> carbonBrushes;
HBRUSH carbonBrush(int width=940,int height=720){
    auto key=std::make_pair(width,height);auto cached=carbonBrushes.find(key);if(cached!=carbonBrushes.end())return cached->second;
    return carbonBrushes[key]=CreateSolidBrush(bg);
}
HBRUSH carbonFor(HWND h){RECT r={};if(!GetClientRect(h,&r)||r.right<1||r.bottom<1)return backgroundBrush;return carbonBrush(r.right,r.bottom);}
LRESULT staticBackground(HDC dc,HWND child,HBRUSH brush=nullptr){
    POINT origin={};MapWindowPoints(child,GetParent(child),&origin,1);SetBrushOrgEx(dc,-origin.x,-origin.y,nullptr);
    HBRUSH fill=brush?brush:panelBrush;SetBkMode(dc,fill==panelBrush?OPAQUE:TRANSPARENT);if(fill==panelBrush)SetBkColor(dc,panel);return (LRESULT)fill;
}
void roundBox(HDC dc,RECT r,COLORREF fill,COLORREF edge,int radius,HBRUSH texture=nullptr){
    if(!texture&&painting::box(dc,r,fill,edge,radius)){return;}
    HBRUSH b=texture?texture:CreateSolidBrush(fill);HPEN p=CreatePen(PS_SOLID,1,edge);
    auto oldb=SelectObject(dc,b);auto oldp=SelectObject(dc,p);RoundRect(dc,r.left,r.top,r.right,r.bottom,radius,radius);
    SelectObject(dc,oldb);SelectObject(dc,oldp);if(!texture)DeleteObject(b);DeleteObject(p);
}
// The window's backdrop: the canvas, the sidebar and its edge. Painted once and kept; the window paint starts from it, and
// buttons and pages sitting on it copy their own piece.
HBITMAP backdropBitmap=nullptr;int backdropW=0,backdropH=0;
void paintBackdrop(HDC dc,int w,int h){
    RECT all={0,0,w,h};FillRect(dc,&all,backgroundBrush);
    RECT side={0,0,220,h};FillRect(dc,&side,sidebarBrush);
    HBRUSH edge=CreateSolidBrush(line);RECT divider={220,0,221,h};FillRect(dc,&divider,edge);DeleteObject(edge);
}
// Copies the backdrop under r (coordinates in dc) for a child whose (0,0) is at origin in the main window.
// A page (pageWindow) sits on one panel the main window draws from the title's left edge to the content's right edge, so inside it the backdrop is that panel.
extern HWND pageWindow;RECT pagePanel(){return {252,118,1120,740};}
bool copyBackdrop(HDC dc,RECT r,POINT origin){
    {RECT p=pagePanel();InflateRect(&p,2,2); /* at 125/150 % the page's edges can round one unit past the panel, depending on where the window stands */if(pageWindow&&origin.x+r.left>=p.left&&origin.x+r.right<=p.right&&origin.y+r.top>=p.top&&origin.y+r.bottom<=p.bottom){FillRect(dc,&r,panelBrush);return true;}}
    RECT c={};if(!win||!GetClientRect(win,&c)||c.right<1||c.bottom<1)return false;
    if(!backdropBitmap||backdropW!=c.right||backdropH!=c.bottom){if(backdropBitmap){DeleteObject(backdropBitmap);}HDC screen=dpi::getDC(win);backdropBitmap=CreateCompatibleBitmap(screen,c.right,c.bottom);HDC m=CreateCompatibleDC(screen);ReleaseDC(win,screen);
        if(!backdropBitmap){DeleteDC(m);return false;}auto o=SelectObject(m,backdropBitmap);paintBackdrop(m,c.right,c.bottom);SelectObject(m,o);DeleteDC(m);backdropW=c.right;backdropH=c.bottom;}
    HDC m=CreateCompatibleDC(dc);auto o=SelectObject(m,backdropBitmap);BOOL ok=BitBlt(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,m,origin.x+r.left,origin.y+r.top,SRCCOPY);SelectObject(m,o);DeleteDC(m);return ok!=FALSE;
}
LRESULT eraseCarbon(HWND h,HDC target){
    RECT r={};if(!GetClientRect(h,&r))return 0;HDC dc=CreateCompatibleDC(target);HBITMAP bmp=CreateCompatibleBitmap(target,std::max(1L,r.right),std::max(1L,r.bottom));auto oldBmp=SelectObject(dc,bmp);
    if((GetWindowLongW(h,GWL_STYLE)&WS_CHILD)&&GetParent(h)==win){POINT o={};MapWindowPoints(h,win,&o,1);if(!copyBackdrop(dc,r,o)){SetBrushOrgEx(dc,-o.x,-o.y,nullptr);FillRect(dc,&r,carbonFor(win));}}
    else{SetBrushOrgEx(dc,0,0,nullptr);FillRect(dc,&r,carbonFor(h));}
    BitBlt(target,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);SelectObject(dc,oldBmp);DeleteObject(bmp);DeleteDC(dc);
    return 1;
}
// The same font a few steps smaller (kept for the run): text that would not fit its box in a long language is shrunk to fit
// instead of running over the box or being cut, down to 70 %; only then the box's own ellipsis or clipping applies.
HFONT smallerFont(HFONT f,int step){static std::map<std::pair<HFONT,int>,HFONT> made;auto k=std::make_pair(f,step);auto it=made.find(k);if(it!=made.end())return it->second;
    LOGFONTW lf{};if(!GetObjectW(f,sizeof lf,&lf))return f;lf.lfHeight=(LONG)std::lround(lf.lfHeight*(1.0-0.06*step));lf.lfWidth=0;HFONT n=CreateFontIndirectW(&lf);return made[k]=n?n:f;}
// Line breaks at spaces for text that has them: on a Korean Windows GDI treats Cyrillic and Greek like Hangul and breaks
// inside words ("Уб|ежище"); a word wider than the line is still left to GDI. Text without spaces (Japanese, Chinese) as is.
std::wstring wrapWords(HDC dc,const std::wstring& t,int width){if(t.find(L' ')==std::wstring::npos)return t;
    // Japanese and Chinese break anywhere; their few spaces (around numbers, names) are no better places than the rest.
    bool han=false,hangul=false;for(wchar_t c:t){han|=(c>=0x3040&&c<=0x30FF)||(c>=0x4E00&&c<=0x9FFF);hangul|=c>=0xAC00&&c<=0xD7A3;}if(han&&!hangul)return t;
    std::wstring out,line;size_t i=0;
    auto w=[&](const std::wstring& x){SIZE z{};GetTextExtentPoint32W(dc,x.c_str(),(int)x.size(),&z);return (int)z.cx;};
    while(i<=t.size()){size_t j=t.find_first_of(L" \n",i);if(j==std::wstring::npos)j=t.size();std::wstring word=t.substr(i,j-i);
        std::wstring next=line.empty()?word:line+L" "+word;if(!line.empty()&&w(next)>width-1){out+=line+L"\n";line=word;}else line=next;
        if(j<t.size()&&t[j]==L'\n'){out+=line+L"\n";line.clear();}i=j+1;}
    return out+line;}
void textAt(HDC dc,const std::wstring& text,RECT r,HFONT f,COLORREF color,UINT flags=DT_LEFT|DT_VCENTER|DT_SINGLELINE){
    SLOWSUM("text");
    // What fitting found is kept: the same words in the same box are drawn in every frame, and measuring them (up to six sizes, word
    // by word when they wrap) took longer than drawing them.
    struct Fit{HFONT font;std::wstring words;};static std::map<std::tuple<std::wstring,HFONT,int,int,UINT,bool>,Fit> kept;
    auto key=std::make_tuple(text,f,int(r.right-r.left),int(r.bottom-r.top),flags,dpi::scaledDc(dc));auto have=kept.find(key);
    if(have==kept.end()){const std::wstring shown=i18n::text(text);HFONT use=f;
    if(!shown.empty()&&r.right>r.left&&r.bottom>r.top&&!(flags&DT_CALCRECT))for(int step=0;step<=5;step++){HFONT c=step?smallerFont(f,step):f;auto o=SelectObject(dc,c);RECT m=r;
        bool fits;if(flags&DT_WORDBREAK){std::wstring wrapped=wrapWords(dc,shown,r.right-r.left);DrawTextW(dc,wrapped.c_str(),-1,&m,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX|(flags&DT_EDITCONTROL));fits=m.bottom-m.top<=r.bottom-r.top&&m.right-m.left<=r.right-r.left;}
        else{SIZE z{};GetTextExtentPoint32W(dc,shown.c_str(),(int)shown.size(),&z);fits=(flags&DT_SINGLELINE)==0||z.cx<=r.right-r.left;}
        SelectObject(dc,o);use=c;if(fits)break;}
    auto o=SelectObject(dc,use);Fit made{use,(flags&DT_WORDBREAK)?wrapWords(dc,shown,r.right-r.left):shown};SelectObject(dc,o);
    if(kept.size()>3000){kept.clear();} // changing numbers and names come and go
    have=kept.emplace(std::move(key),std::move(made)).first;}
    auto old=SelectObject(dc,have->second.font);SetTextColor(dc,color);SetBkMode(dc,TRANSPARENT);DrawTextW(dc,have->second.words.c_str(),-1,&r,flags|DT_NOPREFIX);SelectObject(dc,old);
}
// Windows draws a letter's shape the first time it is needed in a size: about 0.3 ms each, so the first look at a page full of text
// stood still for 0.1 s. Every letter the interface uses is prepared once after the start, on a thread that gives way to everything.
// The contexts are kept for the run: Windows forgets the shapes of a font nobody holds.
void warmFonts(){std::vector<HFONT> fonts={smallFont,captionFont,smallBold,font,boldFont,sectionFont};const int lang=i18n::language.load();const double k=dpi::s;
    try{std::thread([fonts,lang,k]{SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_LOWEST);Sleep(700);std::set<wchar_t> letters;for(wchar_t c=33;c<127;c++)letters.insert(c);for(auto& e:i18n::catalog)for(const wchar_t* p=e.values[lang];p&&*p;p++)if(*p>126)letters.insert(*p);
        const std::wstring all(letters.begin(),letters.end());for(HFONT f:fonts){HDC dc=(CreateCompatibleDC)(nullptr);if(!dc)return;BITMAPINFO b={};b.bmiHeader={sizeof(BITMAPINFOHEADER),400,-60,1,32,BI_RGB,0,0,0,0,0};void* bits=nullptr;HBITMAP m=CreateDIBSection(dc,&b,DIB_RGB_COLORS,&bits,nullptr,0);if(!m)return;(SelectObject)(dc,m);(SelectObject)(dc,f);
            if(k!=1){SetGraphicsMode(dc,GM_ADVANCED);XFORM x={(FLOAT)k,0,0,(FLOAT)k,0,0};SetWorldTransform(dc,&x);}SetBkMode(dc,TRANSPARENT);for(size_t i=0;i<all.size();i+=8){RECT r={0,0,260,38};DrawTextW(dc,all.c_str()+i,(int)std::min<size_t>(8,all.size()-i),&r,DT_LEFT|DT_SINGLELINE|DT_NOPREFIX);}}}).detach();}catch(...){}}
// Tarkov feature switches (33 raid alert, 37 price, 39 map; defined after the feature headers). Their gear buttons are 133/137/139.
bool featureOn(int id);
// 모드 설정 page tabs (90 컬러 & 사운드 / 91 단축키): which one is open.
int modeTab=0;
// One icon from Segoe Fluent Icons (Windows 11) or Segoe MDL2 Assets (Windows 10), centred in r.
void glyph(HDC dc,wchar_t g,RECT r,HFONT f,COLORREF c){wchar_t s[2]={g,0};textAt(dc,s,r,f,c,DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
// text centred on its ink box: glyph metrics measured on a plain screen DC (design units, no world transform), then
// drawn from the baseline so the letters themselves sit in the middle
void inkCenter(HDC dc,const std::wstring& t,RECT r,HFONT f,COLORREF c){XFORM was{};bool sub=GetWorldTransform(dc,&was)!=0;double k=sub&&was.eM11>0?was.eM11:1;
    /* measured with the font at its real pixel size (hinting differs from the design size), then back to design units */
    static std::map<std::pair<HFONT,int>,HFONT> big;auto key=std::make_pair(f,(int)std::lround(k*100));HFONT mf=big[key];if(!mf){LOGFONTW lf{};GetObjectW(f,sizeof lf,&lf);lf.lfHeight=(LONG)std::lround(lf.lfHeight*k);lf.lfWidth=0;mf=big[key]=CreateFontIndirectW(&lf);}
    struct Ink{double l,r,t,b;};static std::map<std::pair<HFONT,std::wstring>,Ink> kept;auto known=kept.find({mf,t});if(known==kept.end()){
    HDC sd=GetDC(nullptr);auto o=SelectObject(sd,mf);MAT2 m={{0,1},{0,0},{0,0},{0,1}};
    double pen=0,l=1e9,rr=-1e9,top=-1e9,bot=1e9;for(wchar_t ch:t){GLYPHMETRICS gm{};if(GetGlyphOutlineW(sd,ch,GGO_METRICS,&gm,0,nullptr,&m)==GDI_ERROR)continue;
        l=std::min(l,pen+gm.gmptGlyphOrigin.x);rr=std::max(rr,pen+gm.gmptGlyphOrigin.x+(double)gm.gmBlackBoxX);top=std::max(top,(double)gm.gmptGlyphOrigin.y);bot=std::min(bot,(double)gm.gmptGlyphOrigin.y-(double)gm.gmBlackBoxY);pen+=gm.gmCellIncX;}
    SelectObject(sd,o);ReleaseDC(nullptr,sd);if(kept.size()>800){kept.clear();}known=kept.emplace(std::make_pair(mf,t),Ink{l/k,rr/k,top/k,bot/k}).first;}
    const double l=known->second.l,rr=known->second.r,top=known->second.t,bot=known->second.b;if(l>rr){textAt(dc,t,r,f,c,DT_CENTER|DT_VCENTER|DT_SINGLELINE);return;}
    double fx=(r.left+r.right)/2.0-(l+rr)/2,fy=(r.top+r.bottom)/2.0+(top+bot)/2;int x=(int)std::floor(fx),y=(int)std::floor(fy);
    /* the fraction left after the design unit goes into the scale transform dpi.h set, so the ink lands on the physical pixel */
    XFORM xf{};if(sub){xf=was;xf.eDx+=(FLOAT)((fx-x)*was.eM11);xf.eDy+=(FLOAT)((fy-y)*was.eM22);SetWorldTransform(dc,&xf);}
    auto of=SelectObject(dc,f);int bm=SetBkMode(dc,TRANSPARENT);COLORREF tc=SetTextColor(dc,c);UINT al=SetTextAlign(dc,TA_BASELINE|TA_LEFT);TextOutW(dc,x,y,t.c_str(),(int)t.size());SetTextAlign(dc,al);if(sub)SetWorldTransform(dc,&was);SetTextColor(dc,tc);SetBkMode(dc,bm);SelectObject(dc,of);}
// Vector strokes stay antialiased while the bell rotates; the halo fades to transparent at its edge.
void noticeBell(HDC dc,RECT r,COLORREF c,double deg,bool alert,int badge=0,bool gold=false){ /* gold = an answer to this PC's report is waiting */if(!painting::token){glyph(dc,0xEA8F,r,footFont,c);return;}Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);float cx=(r.left+r.right)/2.f,cy=(r.top+r.bottom)/2.f;auto state=g.Save();g.TranslateTransform(cx,cy-7.f);g.RotateTransform((float)deg);Gdiplus::Pen pen(painting::color(c),1.7f);painting::roundCaps(pen);Gdiplus::GraphicsPath bell;bell.AddBezier(-7.f,13.f,-5.8f,11.f,-5.8f,10.f,-5.8f,6.f);bell.AddBezier(-5.8f,6.f,-5.8f,1.8f,-3.4f,0.f,0.f,0.f);bell.AddBezier(0.f,0.f,3.4f,0.f,5.8f,1.8f,5.8f,6.f);bell.AddBezier(5.8f,6.f,5.8f,10.f,5.8f,11.f,7.f,13.f);bell.AddLine(7.f,13.f,-7.f,13.f);g.DrawPath(&pen,&bell);g.DrawArc(&pen,-2.2f,13.f,4.4f,3.f,0.f,180.f);g.Restore(state);if(alert){double p=(1.0+std::sin(GetTickCount64()*6.283185307179586/1250.0))/2.0;float x=r.right-(badge>0?12.f:8.f),y=r.top+(badge>0?11.f:8.f),rad=badge>0?9.5f+(float)p*2.5f:6.5f+(float)p*2.f; /* with a number the light breathes around its circle */Gdiplus::GraphicsPath halo;halo.AddEllipse(x-rad,y-rad,rad*2,rad*2);Gdiplus::PathGradientBrush glow(&halo);glow.SetCenterColor(gold?Gdiplus::Color((BYTE)(150+105*p),255,188,60):Gdiplus::Color((BYTE)(150+105*p),255,45,55));Gdiplus::Color edge=gold?Gdiplus::Color(0,255,188,60):Gdiplus::Color(0,255,45,55);INT count=1;glow.SetSurroundColors(&edge,&count);g.FillPath(&glow,&halo);if(badge>0){Gdiplus::SolidBrush red(gold?Gdiplus::Color(255,255,(BYTE)(190+22*p),(BYTE)(70+30*p)):Gdiplus::Color(255,(BYTE)(226+29*p),(BYTE)(58+34*p),(BYTE)(76+30*p)));float rr=8.3f+0.7f*(float)p;g.FillEllipse(&red,x-rr,y-rr,rr*2,rr*2);Gdiplus::Pen ring(Gdiplus::Color(255,15,25,54),1.6f);g.DrawEllipse(&ring,x-rr,y-rr,rr*2,rr*2);wchar_t num[4];swprintf(num,4,badge>9?L"9+":L"%d",badge);Gdiplus::FontFamily fam(L"Segoe UI");Gdiplus::Font nf(&fam,badge>9?9.f:11.f,Gdiplus::FontStyleBold,Gdiplus::UnitPixel);Gdiplus::StringFormat sf;sf.SetAlignment(Gdiplus::StringAlignmentCenter);sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);Gdiplus::SolidBrush white(gold?Gdiplus::Color(255,46,32,6):Gdiplus::Color(255,255,255,255));g.DrawString(num,-1,&nf,Gdiplus::RectF(x-rr,y-rr+0.5f,rr*2,rr*2),&sf,&white);return;}Gdiplus::SolidBrush core(Gdiplus::Color((BYTE)(170+85*p),255,(BYTE)(45+40*p),(BYTE)(55+35*p)));float size=3.f+(float)p;g.FillEllipse(&core,x-size,y-size,size*2,size*2);}}
// Sidebar icons per menu id: home, sliders, gamepad, bell, download, power.
wchar_t navGlyph(int id){return id==79?0xE7B7:id==89?0xE9D9:id==88?0xE945:id==86?0xE7F4:id==40?0xE80F:id==32?0xE9E9:id==41?0xE7FC:id==44?0xEA8F:id==38?0xE896:id==31?0xE7E8:id==50?0xE713:0;}
HWND tips=nullptr; // one dark tooltip for the footer icons and the icon buttons (iconButton)
void footerTooltips(){
 INITCOMMONCONTROLSEX init={sizeof(init),ICC_WIN95_CLASSES};if(!InitCommonControlsEx(&init))return;
 HWND tip=tips=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,L"",WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,win,nullptr,GetModuleHandleW(nullptr),nullptr);if(!tip)return;
 if(HMODULE ux=LoadLibraryExW(L"uxtheme.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)){using ThemeFn=HRESULT(WINAPI*)(HWND,LPCWSTR,LPCWSTR);FARPROC address=GetProcAddress(ux,"SetWindowTheme");ThemeFn theme=nullptr;memcpy(&theme,&address,sizeof(theme));if(theme)theme(tip,L"",L"");FreeLibrary(ux);}
 SendMessageW(tip,WM_SETFONT,(WPARAM)smallFont,FALSE);SendMessageW(tip,TTM_SETTIPBKCOLOR,panel,0);SendMessageW(tip,TTM_SETTIPTEXTCOLOR,ink,0);SendMessageW(tip,TTM_SETMAXTIPWIDTH,0,320);SendMessageW(tip,TTM_SETDELAYTIME,TTDT_INITIAL,250);
 // This app keeps the existing common-controls version; its tooltip accepts the V2 structure on both v5 and v6.
 for(int id:{81,50,74,31}){TOOLINFOW tool={};tool.cbSize=TTTOOLINFOW_V2_SIZE;tool.uFlags=TTF_IDISHWND|TTF_SUBCLASS;tool.hwnd=win;tool.uId=(UINT_PTR)GetDlgItem(win,id);tool.lpszText=(LPWSTR)i18n::text(id==81?L"커피 한 잔 후원":id==50?L"설정":id==74?L"문제·건의 보내기 (버그 제보)":L"완전 종료");SendMessageW(tip,TTM_ADDTOOLW,0,(LPARAM)&tool);}
}
// A page button whose label may not fit in every language: drawn as an icon, with the label beside it only when it fits;
// the label is always its tooltip (kept in step with SetWindowText in buttonProc).
void iconButton(HWND b,wchar_t icon){if(!b){return;}SetPropW(b,L"BlueAsh.Icon",(HANDLE)(UINT_PTR)icon);if(!tips){return;}
 wchar_t label[256]={};GetWindowTextW(b,label,256);TOOLINFOW tool={};tool.cbSize=TTTOOLINFOW_V2_SIZE;tool.uFlags=TTF_IDISHWND|TTF_SUBCLASS;tool.hwnd=GetParent(b);tool.uId=(UINT_PTR)b;tool.lpszText=label;SendMessageW(tips,TTM_ADDTOOLW,0,(LPARAM)&tool);}
// Drop-downs keep the system list but draw their closed box themselves: a rounded dark field, the choice, a chevron
// (the themed control paints a light frame that no colour message reaches). The open list uses WM_CTLCOLORLISTBOX.
// Parent surface is explicit: dashboard rows and settings switches sit inside panels, profile/game cards sit on the canvas.
// Which mode the dashboard shows as on (BLUEASH_SHOW_GAME: the test build shows game mode without touching the screen).
bool gameModeShown(){
#ifdef BLUEASH_TT
    if(getenv("BLUEASH_SHOW_GAME"))return true;
#endif
    return active&&fps;}
const COLORREF heroTrack=RGB(8,16,38);HBRUSH heroTrackBrush=CreateSolidBrush(heroTrack);
POINT pressedAt={-1,-1}; // where the mouse went down on a button (its own coordinates); -1 after a key
bool onCardGear(HWND card,bool click=false){POINT p=pressedAt;if(!click){GetCursorPos(&p);ScreenToClient(card,&p);}RECT r;GetClientRect(card,&r);return p.x>=r.right-50&&p.x<r.right&&p.y>=0&&p.y<50;} // the gear in a dashboard game card's top right corner
std::wstring featureState(int id,int& tone); // after the features: what a dashboard tile says; tone 1 good, 0 quiet, 2 look at it
HBRUSH buttonSurface(HWND child){
 // A page's button sitting on a lighter inner box (rowFill) says so (BlueAsh.OnRow): painting its corners in the page's
 // panel colour showed as dark squares sticking out around it.
 HWND parent=GetParent(child);if(parent!=win)return GetPropW(child,L"BlueAsh.OnRow")?rowBrush:panelBrush;POINT p={};MapWindowPoints(child,win,&p,1);
 if(p.x<220)return sidebarBrush;
 int cid=GetDlgCtrlID(child);if((cid>=82&&cid<=85)||cid==87||cid==38)return backgroundBrush; // window controls sit on the bare background on every page
 int id=cid;if(mainPage==1&&id!=42&&id!=43&&id!=45&&id!=94)return panelBrush; // feature rows share one panel
 if(mainPage==9||(mainPage==0&&(id==271||id==34||id==75||id==70||id==10||id==11||id==61||id==62))||(id>=95&&id<=97))return panelBrush;
 return backgroundBrush;
}
HWND hoverControl=nullptr;WNDPROC buttonBase=nullptr;
// Switches slide: knob and track colour move over 0.2 s (ease-out) when a switch changes. Each switch remembers its last
// state; the first time one is drawn it starts settled, so opening a page does not animate. Timer 0xB1C repaints the
// moving ones and stops when none moves.
struct SwitchAnim {bool on;double from;ULONGLONG start;};std::map<HWND,SwitchAnim> switchAnims;
double switchAt(const SwitchAnim& a,ULONGLONG now){double t=std::min(1.0,(now-a.start)/200.0),e=1-(1-t)*(1-t)*(1-t);return a.from+((a.on?1.0:0.0)-a.from)*e;}
double switchPos(HWND h,bool on){ULONGLONG now=GetTickCount64();auto it=switchAnims.find(h);if(it==switchAnims.end()){switchAnims[h]={on,on?1.0:0.0,0};return on?1:0;}
    auto& a=it->second;if(a.on!=on){a.from=switchAt(a,now);a.on=on;a.start=now;if(win){SetTimer(win,0xB1C,15,nullptr);}}return switchAt(a,now);}
// Buttons answer the mouse: hover and press ease in and out (hover 160 ms in / 240 ms out, press 70 / 200 ms) instead of
// switching colour at once, and a click leaves a faint light ripple spreading from the pointer (520 ms). Each button
// starts settled the first time it is drawn; timer 0xB1D repaints only the buttons still moving and stops itself.
struct ButtonMotion {double hFrom=0,pFrom=0,hStart=-1e9,pStart=-1e9,ripStart=-1e9;bool hOn=false,pOn=false;POINT rip={};};std::map<HWND,ButtonMotion> buttonMotion;
double motionNow(){return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();}
double motionAt(double from,bool on,double start,double now,double ms){double t=std::clamp((now-start)/ms,0.0,1.0),e=1-(1-t)*(1-t)*(1-t);return from+((on?1.0:0.0)-from)*e;}
double motionHover(const ButtonMotion& m,double now){return motionAt(m.hFrom,m.hOn,m.hStart,now,m.hOn?160:240);}
double motionPress(const ButtonMotion& m,double now){return motionAt(m.pFrom,m.pOn,m.pStart,now,m.pOn?70:200);}
struct Motion {double hover,press,ripple;POINT at;}; // ripple: 0..1 while spreading, -1 when none
bool motionRunning=false;void motionStart(){if(motionRunning||!win)return;motionRunning=true;timeBeginPeriod(1);SetTimer(win,0xB1D,10,nullptr);}
Motion motionOf(HWND h,bool hover,bool pressed){double now=motionNow();auto it=buttonMotion.find(h);
    if(it==buttonMotion.end()){ButtonMotion m;m.hOn=hover;m.pOn=pressed;m.hFrom=hover;m.pFrom=pressed;buttonMotion[h]=m;return {hover?1.0:0.0,pressed?1.0:0.0,-1,{}};}
    auto& m=it->second;bool moved=false;
    if(m.hOn!=hover){m.hFrom=motionHover(m,now);m.hOn=hover;m.hStart=now;moved=true;}
    if(m.pOn!=pressed){m.pFrom=motionPress(m,now);m.pOn=pressed;m.pStart=now;moved=true;}
    if(moved)motionStart();
    double rt=(now-m.ripStart)/520.0;return {motionHover(m,now),motionPress(m,now),rt>=0&&rt<1?rt:-1,m.rip};}
void motionTick(){double now=motionNow();bool moving=false;
    for(auto& [h,m]:buttonMotion){if(now-m.hStart<260||now-m.pStart<220||now-m.ripStart<540){moving=true;InvalidateRect(h,nullptr,FALSE);}}
    if(!moving&&motionRunning){KillTimer(win,0xB1D);timeEndPeriod(1);motionRunning=false;}}
// The ripple: a soft white disc growing from the click point to the far corner, fading as it grows, inside the
// button's rounded shape. Kept faint (at most 25 % white) so it reads as a response, not a decoration.
void drawRipple(HDC dc,RECT r,POINT at,double t,int radius){if(!painting::token||t<0)return;double e=1-(1-t)*(1-t)*(1-t);
    double reach=0;for(POINT c:{POINT{r.left,r.top},POINT{r.right,r.top},POINT{r.left,r.bottom},POINT{r.right,r.bottom}})reach=std::max(reach,std::hypot(c.x-at.x,(double)c.y-at.y));
    float rad=(float)(reach*(.25+.75*e));int alpha=(int)(64*std::pow(1-t,1.6));if(alpha<1)return;
    Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);Gdiplus::GraphicsPath clip;painting::path(clip,r,radius);g.SetClip(&clip);
    Gdiplus::GraphicsPath disc;disc.AddEllipse((float)at.x-rad,(float)at.y-rad,rad*2,rad*2);Gdiplus::PathGradientBrush b(&disc);b.SetCenterColor(Gdiplus::Color((BYTE)alpha,255,255,255));
    Gdiplus::Color edge(0,255,255,255);int n=1;b.SetSurroundColors(&edge,&n);Gdiplus::REAL fac[]={0.f,.75f,1.f},pos[]={0.f,.3f,1.f};b.SetBlend(fac,pos,3);g.FillPath(&b,&disc);} /* the rim fades to nothing: a hard rim read as a drawn circle */
// A fill laid over what is already there at a given strength (hover tiles on the sidebar and the window buttons fade in).
void softBox(HDC dc,RECT r,COLORREF fill,COLORREF edge,double k,int radius){if(k<=.01)return;if(k>=.99||!painting::token){roundBox(dc,r,fill,edge,radius);return;}
    Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);Gdiplus::GraphicsPath p;painting::path(p,r,radius);
    BYTE a=(BYTE)std::lround(255*k);Gdiplus::SolidBrush b(Gdiplus::Color(a,GetRValue(fill),GetGValue(fill),GetBValue(fill)));g.FillPath(&b,&p);if(edge!=fill){Gdiplus::Pen pen(Gdiplus::Color(a,GetRValue(edge),GetGValue(edge),GetBValue(edge)),1.f);g.DrawPath(&pen,&p);}}
void switchTick(){ULONGLONG now=GetTickCount64();bool moving=false;for(auto& [h,a]:switchAnims){if(now-a.start<230){moving=true;InvalidateRect(h,nullptr,FALSE);}}if(!moving){KillTimer(win,0xB1C);}}
// A switch at position pos (0 off .. 1 on): the track fades from grey to cobalt as the knob slides.
void drawSwitch(HDC dc,RECT track,double pos,bool hover){int cy=(track.top+track.bottom)/2;COLORREF fill=painting::mixColor(hover?RGB(80,94,136):RGB(62,75,112),blue,pos); // off: lighter than any row or button it sits on
    roundBox(dc,track,fill,fill,24);int k=(int)std::lround(track.left+3+(track.right-21-(track.left+3))*pos);painting::circle(dc,{k,cy-9,k+18,cy+9},painting::mixColor(RGB(198,206,224),RGB(255,255,255),pos),CLR_NONE);}
HWND drawingButton=nullptr; // the owner-drawn button being painted (drawButtonTo), for drawRow's switch
LRESULT CALLBACK buttonProc(HWND h,UINT m,WPARAM w,LPARAM l){
 // No erase: WM_DRAWITEM paints the whole button off-screen (drawButton). Filling here first showed as a flicker on every
 // click, hover and switch.
 if(m==WM_ERASEBKGND){return 1;}
 if(m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK)pressedAt={(short)LOWORD(l),(short)HIWORD(l)};else if(m==WM_KEYDOWN)pressedAt={-1,-1};
 if(m==WM_LBUTTONDBLCLK)m=WM_LBUTTONDOWN;
 if(m==WM_SETCURSOR&&GetParent(h)==win){int id=GetDlgCtrlID(h);if(id==81||id==82||id==83||id==84||id==85||id==38||id==99||id==94||id==87||id==50||id==74||id==31||id==75){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}}
 if(m==WM_MOUSEMOVE&&IsWindowEnabled(h)&&hoverControl!=h){HWND previous=hoverControl;hoverControl=h;if(previous)InvalidateRect(previous,nullptr,FALSE);TRACKMOUSEEVENT track={sizeof(track),TME_LEAVE,h,0};TrackMouseEvent(&track);InvalidateRect(h,nullptr,FALSE);}
 if(m==WM_MOUSELEAVE&&hoverControl==h){hoverControl=nullptr;InvalidateRect(h,nullptr,FALSE);}
 if(m==WM_NCDESTROY&&hoverControl==h)hoverControl=nullptr;
 if(m==WM_NCDESTROY){switchAnims.erase(h);buttonMotion.erase(h);}
 if(m==WM_LBUTTONDOWN&&IsWindowEnabled(h)){auto& bm=buttonMotion[h];bm.rip={(int)(short)LOWORD(l),(int)(short)HIWORD(l)};bm.ripStart=motionNow();motionStart();}
 if(tips&&GetPropW(h,L"BlueAsh.Icon")&&(m==WM_SETTEXT||m==WM_NCDESTROY)){TOOLINFOW tool={};tool.cbSize=TTTOOLINFOW_V2_SIZE;tool.hwnd=GetParent(h);tool.uId=(UINT_PTR)h;
  if(m==WM_NCDESTROY){SendMessageW(tips,TTM_DELTOOLW,0,(LPARAM)&tool);RemovePropW(h,L"BlueAsh.Icon");}else{LRESULT r=CallWindowProcW(buttonBase,h,m,w,l);tool.lpszText=(LPWSTR)l;SendMessageW(tips,TTM_UPDATETIPTEXTW,0,(LPARAM)&tool);return r;}}
 return CallWindowProcW(buttonBase,h,m,w,l);
}
// Drop-down lists unroll like the language list (lang_menu.h): when a list opens, its window region grows from the top
// to its full height over 180 ms (ease-out), so it rolls down from the box instead of appearing at once.
WNDPROC listBase=nullptr;std::map<HWND,ULONGLONG> unrolling;
void unrollStep(HWND h){
    auto it=unrolling.find(h);if(it==unrolling.end())return;RECT wr;GetWindowRect(h,&wr);int w=wr.right-wr.left,hh=wr.bottom-wr.top;
    double t=std::min(1.0,(GetTickCount64()-it->second)/180.0),k=1-(1-t)*(1-t)*(1-t);
    if(t>=1){unrolling.erase(it);KillTimer(h,0xB1A);SetWindowRgn(h,nullptr,TRUE);return;}
    SetWindowRgn(h,CreateRectRgn(0,0,w,std::max(2,(int)(hh*k))),TRUE);
}
LRESULT CALLBACK listProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_WINDOWPOSCHANGING&&(((WINDOWPOS*)l)->flags&SWP_SHOWWINDOW)){unrolling[h]=GetTickCount64();SetWindowRgn(h,CreateRectRgn(0,0,1,2),FALSE);SetTimer(h,0xB1A,10,nullptr);}
    if(m==WM_TIMER&&w==0xB1A){unrollStep(h);return 0;}
    if((m==WM_WINDOWPOSCHANGED&&(((WINDOWPOS*)l)->flags&SWP_HIDEWINDOW))||m==WM_NCDESTROY){if(unrolling.erase(h)){KillTimer(h,0xB1A);SetWindowRgn(h,nullptr,FALSE);}}
    LRESULT x=CallWindowProcW(listBase,h,m,w,l);
    // The list's frame in the border colour instead of the light system line.
    if(m==WM_NCPAINT){RECT wr;GetWindowRect(h,&wr);OffsetRect(&wr,-wr.left,-wr.top);HDC dc=GetWindowDC(h);HBRUSH b=CreateSolidBrush(line);FrameRect(dc,&wr,b);DeleteObject(b);ReleaseDC(h,dc);}
    return x;
}
// Drop-down items (combo boxes are created owner-drawn, see control/addSetting): navy rows, the highlighted one in a
// cobalt tint, text in the UI font. The closed box itself is painted by comboProc.
void drawComboItem(DRAWITEMSTRUCT* ds){
    HDC dc=ds->hDC;RECT r=ds->rcItem;if(ds->itemState&ODS_COMBOBOXEDIT){InvalidateRect(ds->hwndItem,nullptr,FALSE);return;}
    FillRect(dc,&r,panelBrush);if((int)ds->itemID<0)return;bool on=(ds->itemState&ODS_SELECTED)!=0;
    if(on){RECT b=r;InflateRect(&b,-4,-2);roundBox(dc,b,tint,tint,10);}
    if(SendMessageW(ds->hwndItem,CB_GETITEMDATA,ds->itemID,0)==1){RECT d={r.left+12,r.bottom-1,r.right-12,r.bottom};HBRUSH w=CreateSolidBrush(RGB(226,232,244));FillRect(dc,&d,w);DeleteObject(w);} /* item data 1 = a divider under this item */
    int n=(int)SendMessageW(ds->hwndItem,CB_GETLBTEXTLEN,ds->itemID,0);std::wstring s;if(n>0){s.resize(n+1);SendMessageW(ds->hwndItem,CB_GETLBTEXT,ds->itemID,(LPARAM)&s[0]);s.resize(n);}
    RECT t=r;t.left+=14;t.right-=10;textAt(dc,s,t,font,on?ink:RGB(206,216,236),DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
}
WNDPROC comboBase=nullptr;
LRESULT CALLBACK comboProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_PAINT){PAINTSTRUCT ps;HDC screen=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);
        HDC dc=CreateCompatibleDC(screen);HBITMAP bmp=CreateCompatibleBitmap(screen,std::max(1L,r.right),std::max(1L,r.bottom));auto oldBmp=SelectObject(dc,bmp); /* drawn off-screen and copied once, like the buttons */
        FillRect(dc,&r,buttonSurface(h));roundBox(dc,r,well,GetFocus()==h?blue:line,12);
        int i=(int)SendMessageW(h,CB_GETCURSEL,0,0);std::wstring s;if(i>=0){int n=(int)SendMessageW(h,CB_GETLBTEXTLEN,i,0);if(n>0){s.resize(n+1);SendMessageW(h,CB_GETLBTEXT,i,(LPARAM)&s[0]);s.resize(n);}}
        RECT t=r;t.left+=12;t.right-=38;textAt(dc,s,t,font,IsWindowEnabled(h)?ink:muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);glyph(dc,0xE70D,{r.right-36,r.top,r.right-10,r.bottom},iconFont,muted);
        BitBlt(screen,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);SelectObject(dc,oldBmp);DeleteObject(bmp);DeleteDC(dc);EndPaint(h,&ps);return 0;}
    if(m==WM_ERASEBKGND)return 1;
    // A closed box would change its choice when the wheel only passes over it (#84): the page gets the wheel instead.
    if(m==WM_MOUSEWHEEL&&!SendMessageW(h,CB_GETDROPPEDSTATE,0,0))return DefWindowProcW(h,m,w,l);
    LRESULT x=CallWindowProcW(comboBase,h,m,w,l);
    if(m==WM_SETFOCUS||m==WM_KILLFOCUS||m==CB_SETCURSEL||m==WM_MOUSELEAVE)InvalidateRect(h,nullptr,FALSE);
    return x;
}
// Text boxes keep their system frame but paint it in the border colour (cobalt while typing) instead of light grey
// (themed edits draw that frame inside the client area, so it is painted over after every paint).
WNDPROC editBase=nullptr;
LRESULT CALLBACK editProc(HWND h,UINT m,WPARAM w,LPARAM l){
    // A multi-line box without its scroll bar ignores the wheel: scroll it here (3 lines a notch).
    if(m==WM_MOUSEWHEEL&&(GetWindowLongW(h,GWL_STYLE)&(ES_MULTILINE|WS_VSCROLL))==ES_MULTILINE){SendMessageW(h,EM_LINESCROLL,0,-3*GET_WHEEL_DELTA_WPARAM(w)/WHEEL_DELTA);return 0;}
    LRESULT x=CallWindowProcW(editBase,h,m,w,l);if(GetPropW(h,L"BlueAsh.Plain"))return x; // its page draws the box around it
    // One-line boxes taller than their text: the text sat at the top. Shrink the client area to one line, centred
    // (rects here are in design units; the font is the physical-size copy, so its height is scaled down).
    bool single=!(GetWindowLongW(h,GWL_STYLE)&ES_MULTILINE);
    if(m==WM_NCCALCSIZE&&single){RECT* r=w?&((NCCALCSIZE_PARAMS*)l)->rgrc[0]:(RECT*)l;HDC dc=(GetDC)(h);HGDIOBJ old=SelectObject(dc,(HFONT)SendMessageW(h,WM_GETFONT,0,0));TEXTMETRICW tm={};GetTextMetricsW(dc,&tm);SelectObject(dc,old);(ReleaseDC)(h,dc);
        int line=(int)std::ceil(tm.tmHeight/dpi::s)+6,pad=(int)(r->bottom-r->top-line)/2;if(pad>0){r->top+=pad;r->bottom-=pad;}}
    // WM_PRINT (snapshots, PrintWindow) carries its own DC: the frame and bands go there too, never Windows' default edges.
    bool print=(m==WM_PRINT&&(l&PRF_NONCLIENT));
    RECT wr;if((m==WM_NCPAINT||m==WM_PAINT||m==WM_SETFOCUS||m==WM_KILLFOCUS||m==WM_MOUSEMOVE||print)&&GetWindowRect(h,&wr)){HDC dc=print?(HDC)w:GetWindowDC(h);RECT r=wr;OffsetRect(&r,-r.left,-r.top);
        HBRUSH b=CreateSolidBrush(GetFocus()==h?blue:RGB(52,78,146)),in=CreateSolidBrush(panel);
        // the bands above and below the centred line are non-client now: paint them the box colour
        // (everything around the client: the classic client edge would otherwise leave a thin inner frame on all four sides)
        // the kept-out client rect is taken in physical pixels and rounded inward, so no edge pixel survives the fill
        if(single){RECT c;{dpi::Raw raw;RECT pw,pc;GetWindowRect(h,&pw);GetClientRect(h,&pc);POINT o={0,0};ClientToScreen(h,&o);OffsetRect(&pc,o.x-pw.left,o.y-pw.top);
                c={(LONG)std::ceil(pc.left/dpi::s),(LONG)std::ceil(pc.top/dpi::s),(LONG)std::floor(pc.right/dpi::s),(LONG)std::floor(pc.bottom/dpi::s)};InflateRect(&c,-1,-1);}int saved=SaveDC(dc);ExcludeClipRect(dc,c.left,c.top,c.right,c.bottom);FillRect(dc,&r,in);RestoreDC(dc,saved);}
        FrameRect(dc,&r,b);InflateRect(&r,-1,-1);FrameRect(dc,&r,in);
        DeleteObject(b);DeleteObject(in);if(!print)ReleaseDC(h,dc);}
    return x;
}
void darkControl(HWND c,const wchar_t* cls){if(!c)return;
    if(!_wcsicmp(cls,L"BUTTON")&&(GetWindowLongW(c,GWL_STYLE)&BS_TYPEMASK)==BS_OWNERDRAW){WNDPROC old=(WNDPROC)SetWindowLongPtrW(c,GWLP_WNDPROC,(LONG_PTR)buttonProc);if(!buttonBase)buttonBase=old;}
    if(!_wcsicmp(cls,L"COMBOBOX")){WNDPROC old=(WNDPROC)SetWindowLongPtrW(c,GWLP_WNDPROC,(LONG_PTR)comboProc);if(!comboBase)comboBase=old;
        COMBOBOXINFO ci={};ci.cbSize=sizeof(ci);if(GetComboBoxInfo(c,&ci)&&ci.hwndList){WNDPROC base=(WNDPROC)SetWindowLongPtrW(ci.hwndList,GWLP_WNDPROC,(LONG_PTR)listProc);if(!listBase)listBase=base;
            // No system drop shadow: it is drawn at the list's full size at once and would show ahead of the unrolling rows
            // (the class is this process's own copy of ComboLBox, so only BlueAsh's lists change).
            ULONG_PTR cs=GetClassLongPtrW(ci.hwndList,GCL_STYLE);if(cs&CS_DROPSHADOW)SetClassLongPtrW(ci.hwndList,GCL_STYLE,cs&~(ULONG_PTR)CS_DROPSHADOW);}
        SendMessageW(c,CB_SETITEMHEIGHT,0,32);SendMessageW(c,CB_SETITEMHEIGHT,(WPARAM)-1,28);}
    else if(!_wcsicmp(cls,L"EDIT")){ // the edit class drops WS_BORDER from its style but keeps the frame: hook them all
        WNDPROC old=(WNDPROC)SetWindowLongPtrW(c,GWLP_WNDPROC,(LONG_PTR)editProc);if(!editBase)editBase=old;SendMessageW(c,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELONG(6,6));
        // Multi-line boxes: Windows' dark scroll bar instead of the light one. One-line boxes: no theme at all (the Windows 11
        // theme draws a light inner frame and an accent underline inside the client area, which the centred line made show).
        if(HMODULE ux=LoadLibraryExW(L"uxtheme.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)){using ThemeFn=HRESULT(WINAPI*)(HWND,LPCWSTR,LPCWSTR);FARPROC address=GetProcAddress(ux,"SetWindowTheme");ThemeFn theme=nullptr;memcpy(&theme,&address,sizeof(theme));
            if(theme){if(GetWindowLongW(c,GWL_STYLE)&WS_VSCROLL)theme(c,L"DarkMode_Explorer",nullptr);else if(!(GetWindowLongW(c,GWL_STYLE)&ES_MULTILINE))theme(c,L"",L"");}FreeLibrary(ux);}
        SetWindowPos(c,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);}
}
// Feature rows: a title and, for game tools, a one-line note under it; toggles end in an ON/OFF pill, rows that open something in "value ›".
namespace gameart{Gdiplus::Bitmap* get(int game);extern float anchor[2];void release();} // game_art.h
HWND helpCard=nullptr;int helpFor=0; // help_ui.h: the open "?" card and its button
HWND languageMenu=nullptr; // lang_menu.h: the open language list under button 82
// Aim Lab is new: a NEW pill on its row, on PUBG's game card and on 게임 도우미 in the sidebar until Aim Lab has been opened once (AimLabSeen).
// NEW per feature, by its own registry mark (AimLabSeen, SoundBoostSeen): set only when that feature's own page is opened.
// No mark = not seen yet (NEW). A later update adds a new mark for its new feature and leaves the others as they are.
int aimLabSeen=-1;bool aimLabNew(){if(aimLabSeen<0)aimLabSeen=regString(configPath,L"AimLabSeen")==L"1";return !aimLabSeen;}
int soundSeen=-1;bool soundNew(){if(soundSeen<0)soundSeen=regString(configPath,L"SoundBoostSeen")==L"1";return !soundSeen;}
bool pubgNew(){return aimLabNew()||soundNew();}
namespace soundboost{bool on();} // sound_boost.h comes later (after the PUBG modules it uses)
int textWidth(HDC dc,HFONT f,const wchar_t* s){SIZE z={};HGDIOBJ o=SelectObject(dc,f);GetTextExtentPoint32W(dc,s,lstrlenW(s),&z);SelectObject(dc,o);return z.cx;}
void newBadge(HDC dc,int x,int cy){RECT b={x,cy-9,x+38,cy+9};roundBox(dc,b,RGB(255,86,118),RGB(255,120,146),9);textAt(dc,L"NEW",b,smallerFont(smallBold,2),RGB(255,255,255),DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
// Set by TarkovKeys: why the map key is not in the game's screenshot keys (no "my position"), shown in amber on the 인게임 지도 row.
std::wstring mapShotWarn;
// The picture (painting::feature) and colour of a 게임 도우미 feature, shared with the tray menu; -1 = none.
int featureTile(int id){switch(id){case 33:case 47:return 0;case 37:return 1;case 39:case 48:return 2;case 46:return 3;case 79:return 4;case 93:return 5;case 92:return 6;}return -1;}
COLORREF featureColor(int id){switch(featureTile(id)){case 0:return RGB(255,186,82);case 1:return RGB(70,208,146);case 2:return RGB(92,170,255);case 3:return RGB(172,138,255);case 4:return RGB(255,104,134);case 5:return RGB(64,206,214);case 6:return RGB(255,150,92);}return 0;}
void drawRow(HDC dc,RECT r,int id,const std::wstring& value,int pill){
    const wchar_t* title=featureTitle(id);
    const wchar_t* note=featureNote(id);bool warn=id==39&&!mapShotWarn.empty();if(warn)note=mapShotWarn.c_str();RECT t={r.left+18,r.top,r.right-(pill>=0?84:96),r.bottom};
    int mid=(r.top+r.bottom)/2;
    if(id==34)t.left=r.left+4;
    // 게임 도우미 features: an icon tile per kind of tool - the same picture and colour in every game (alert, price, map, hideout, aim)
    {int kind=featureTile(id);COLORREF col=featureColor(id);
     if(kind>=0&&painting::token){RECT tile={r.left+14,mid-20,r.left+54,mid+20};painting::feature(dc,tile,kind,col,panel);t.left=r.left+70;}}
    // One long "name · what it means" line on a tall row: the name, and the meaning under it.
    std::wstring whole=title?i18n::text(title):L"";size_t dot=whole.find(L" · ");
    if(!note&&dot!=std::wstring::npos&&r.bottom-r.top>=70){textAt(dc,whole.substr(0,dot),{t.left,r.top+11,t.right,r.top+35},boldFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);textAt(dc,whole.substr(dot+3),{t.left,r.top+36,t.right,r.bottom-6},smallFont,muted,DT_LEFT|DT_WORDBREAK);}
    else if(note&&r.bottom-r.top>=50){RECT a=t;a.top+=9;a.bottom=a.top+24;textAt(dc,title,a,boldFont,ink);if(((id==79&&aimLabNew())||(id==93&&soundNew())))newBadge(dc,a.left+std::min(textWidth(dc,boldFont,title),(int)(a.right-a.left)-46)+10,(a.top+a.bottom)/2);a.top=a.bottom+2;a.bottom=r.bottom-8;textAt(dc,note,a,smallFont,warn?RGB(255,186,82):muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
    else textAt(dc,title,t,smallFont,ink);
    int cy=(r.top+r.bottom)/2;
    // Toggles are a switch (cobalt track, knob right when on); rows that open something end in "value  >".
    if(pill>=0){RECT track={r.right-70,cy-12,r.right-20,cy+12};drawSwitch(dc,track,drawingButton?switchPos(drawingButton,pill!=0):pill,false);}
    else{RECT v={r.left+18,r.top,r.right-44,r.bottom};textAt(dc,value,v,smallFont,muted,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);glyph(dc,0xE76C,{r.right-42,r.top,r.right-16,r.bottom},iconFont,muted);}
}
void drawButtonTo(DRAWITEMSTRUCT* ds);void drawTarkovSetup(HDC dc,RECT r,double mh,double mp);
// Every owner-drawn button is drawn into a memory bitmap and copied in one go: drawn straight on screen, its background,
// glow and text appeared one after another, which flickered.
void drawButton(DRAWITEMSTRUCT* ds){RECT r=ds->rcItem;int w=r.right-r.left,hh=r.bottom-r.top;if(w<=0||hh<=0){return;}
    if(ds->CtlType==ODT_COMBOBOX&&(ds->itemState&ODS_COMBOBOXEDIT)){InvalidateRect(ds->hwndItem,nullptr,FALSE);return;} // the closed box: comboProc paints it
    HDC mem=CreateCompatibleDC(ds->hDC);HBITMAP bmp=CreateCompatibleBitmap(ds->hDC,r.right,r.bottom);if(!mem||!bmp){if(bmp)DeleteObject(bmp);if(mem)DeleteDC(mem);drawButtonTo(ds);return;}
    auto old=SelectObject(mem,bmp);DRAWITEMSTRUCT copy=*ds;copy.hDC=mem;drawButtonTo(&copy);
    if(ds->CtlType==ODT_BUTTON){Motion mo=motionOf( /* list rows go through here too: their selection is not a press */ds->hwndItem,hoverControl==ds->hwndItem,(ds->itemState&ODS_SELECTED)!=0);int id=(int)ds->CtlID;
     if(mo.ripple>=0&&IsWindowEnabled(ds->hwndItem))drawRipple(mem,r,mo.at,mo.ripple,(id==1||id==2||id==42||id==43)?28:std::min(28,(int)hh));}
    BitBlt(ds->hDC,r.left,r.top,w,hh,mem,r.left,r.top,SRCCOPY);SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);}
void drawButtonTo(DRAWITEMSTRUCT* ds){
    if(ds->CtlType==ODT_COMBOBOX){drawComboItem(ds);return;}
    HDC dc=ds->hDC;RECT r=ds->rcItem;POINT origin={};MapWindowPoints(ds->hwndItem,GetParent(ds->hwndItem),&origin,1);drawingButton=ds->hwndItem;
    int id=(int)ds->CtlID;bool home=GetParent(ds->hwndItem)==win;
    // Buttons on the bare canvas copy the backdrop under them: the window's own, and the profile tabs (90/91, children of a page).
    {HBRUSH surface=buttonSurface(ds->hwndItem);POINT inWin={};MapWindowPoints(ds->hwndItem,win,&inWin,1);bool canvas=(home&&(surface==backgroundBrush||surface==sidebarBrush))||(!home&&(id==90||id==91));
        if(!home&&(id==90||id==91)){static HBRUSH track=CreateSolidBrush(bg);FillRect(dc,&r,track);}else if(!(canvas&&copyBackdrop(dc,r,inWin))){SetBrushOrgEx(dc,-origin.x,-origin.y,nullptr);FillRect(dc,&r,surface);}}
    bool gameCard=home&&(id==42||id==43||id==45),card=id==1||id==2||gameCard;
    int navPage=id==40?0:id==41?1:id==32?2:id==38?4:id==44?5:id==50?9:id==74?10:id==81?12:id==86?14:id==88?15:id==89?17:-1;bool tab=!home&&(id==90||id==91);
    // GWLP_USERDATA 1 marks a page's main action (저장): filled cobalt; 4 the picked one of a set (tabs, presets): a quieter blue.
    bool nav=(home&&navPage>=0)||tab,primary=!home&&GetWindowLongPtrW(ds->hwndItem,GWLP_USERDATA)==1,chosen=!home&&GetWindowLongPtrW(ds->hwndItem,GWLP_USERDATA)==4;
    bool selected=chosen?true:tab?modeTab==id-90:gameCard?(id==45?mainPage==16:selectedGame==(id==43?1:0)&&mainPage!=16):(nav?(mainPage==navPage||(navPage==1&&((mainPage>=6&&mainPage<=8)||mainPage==11||mainPage==13||mainPage==16||mainPage==18||mainPage==19||mainPage==20))):(card&&(id==2)==gameModeShown()));
    bool pressed=(ds->itemState&ODS_SELECTED)!=0,hover=hoverControl==ds->hwndItem;Motion mo=motionOf(ds->hwndItem,hover,pressed);double mh=mo.hover,mp=mo.press;
    if(home&&id==94){drawTarkovSetup(dc,r,mh,mp);return;}
    if(home&&id==99){ // the dashboard's new-version strip: the whole strip starts the update
        roundBox(dc,r,painting::mixColor(RGB(21,36,79),RGB(32,53,115),mh),painting::mixColor(RGB(48,86,176),RGB(84,132,255),mh),(r.bottom-r.top)/2);
        int cy=(r.top+r.bottom)/2;glyph(dc,0xE896,{r.left+12,cy-14,r.left+40,cy+14},iconFont,RGB(120,166,255));
        std::wstring btn=i18n::text(L"지금 업데이트");SIZE bs={};{HGDIOBJ o=SelectObject(dc,smallBold);GetTextExtentPoint32W(dc,btn.c_str(),(int)btn.size(),&bs);SelectObject(dc,o);}
        RECT pill={r.right-6-(int)bs.cx-28,r.top+6,r.right-6,r.bottom-6};roundBox(dc,pill,painting::mixColor(blue,RGB(78,134,255),std::max(mh,mp)),CLR_NONE,(pill.bottom-pill.top)/2);
        textAt(dc,btn,pill,smallBold,RGB(255,255,255),DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        textAt(dc,i18n::text(L"새 버전 ")+updateVersion,{r.left+46,r.top,pill.left-10,r.bottom},smallBold,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        return;}
    if(home&&id==75){ // "?" help: a thin ring that lights up on hover
        bool on=hover||pressed||(helpCard&&helpFor==id);int cx=(r.left+r.right)/2,cy=(r.top+r.bottom)/2;RECT ring={cx-10,cy-10,cx+10,cy+10};COLORREF c=on?ink:muted;
        // The Windows icon font's circled question mark (as in the preview): thin ring, light "?".
        auto mark=[&](HDC d,RECT q,COLORREF k){(void)q;glyph(d,0xE9CE,{ring.left-4,ring.top-4,ring.right+4,ring.bottom+4},footFont,k);};
        mark(dc,r,c);return;
    }
    if(home&&id==38){bool open=mainPage==4,on=hover||pressed;if(open)roundBox(dc,r,RGB(29,48,106),RGB(63,111,214),12);else if(on)roundBox(dc,r,well,line,12);{COLORREF k=open?RGB(164,199,255):on?ink:updateReady?RGB(196,214,255):muted;if(painting::token){Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);float cx=(r.left+r.right)/2.f,cy=(r.top+r.bottom)/2.f;
            float dy=updateReady?(float)(1.6*std::sin(GetTickCount64()/1000.0*3.14159265*1.25)):0.f;Gdiplus::Pen pen(painting::color(k),1.7f);painting::roundCaps(pen);pen.SetLineJoin(Gdiplus::LineJoinRound);
            g.DrawLine(&pen,cx,cy-7.5f+dy,cx,cy+2.5f+dy);Gdiplus::PointF head[]={{cx-4.2f,cy-1.6f+dy},{cx,cy+2.8f+dy},{cx+4.2f,cy-1.6f+dy}};g.DrawLines(&pen,head,3);
            Gdiplus::GraphicsPath tray;tray.AddLine(cx-8.f,cy+2.f,cx-8.f,cy+5.5f);tray.AddArc(cx-8.f,cy+3.5f,4.f,4.f,180.f,-90.f);tray.AddLine(cx-6.f,cy+7.5f,cx+6.f,cy+7.5f);tray.AddArc(cx+4.f,cy+3.5f,4.f,4.f,90.f,-90.f);tray.AddLine(cx+8.f,cy+5.5f,cx+8.f,cy+2.f);g.DrawPath(&pen,&tray);}
         else glyph(dc,0xE896,r,iconFont,k);}
        if(updateReady){RECT disc={r.right-15,r.top+3,r.right-1,r.top+17};if(!painting::circle(dc,disc,blue,CLR_NONE)||!painting::exclaim(dc,disc,RGB(255,255,255))){textAt(dc,L"!",disc,smallBold,RGB(255,255,255),DT_CENTER|DT_VCENTER|DT_SINGLELINE);}}return;}
    if(home&&id==87){bool on=hover||pressed||maintenanceMenu,alert=bellUnseen();if(maintenanceMenu)roundBox(dc,r,RGB(29,48,106),RGB(63,111,214),12);else if(hover||pressed)roundBox(dc,r,well,line,12);COLORREF color=alert?RGB(164,199,255):on?ink:muted;ULONGLONG elapsed=noticeBellAt?GetTickCount64()-noticeBellAt:9999;double deg=elapsed<1050?28.0*std::sin(elapsed*3.14159265358979/150.0)*std::pow(1.0-elapsed/1050.0,1.35):0;noticeBell(dc,r,color,deg,alert,bellCount(),replyNew());return;}
    if(home&&(id>=82&&id<=85)){
        // Window controls drawn by BlueAsh (no Windows title bar): language pill "KO ⌄", minimize, close.
        bool on=hover||pressed||(id==82&&languageMenu);COLORREF k=on?RGB(242,246,255):RGB(170,178,196);
        // The language pill: white, cobalt while the mouse is on it (or its list is open).
        if(id==82)k=on?RGB(110,150,255):RGB(236,240,250);
        if(id==82){roundBox(dc,r,on?well:panel,line,r.bottom-r.top);std::wstring code=i18n::languageCode();for(auto& c:code)c=towupper(c);
            /* the code and its chevron as one group, centred in the pill */
            SIZE cs={};{auto of=SelectObject(dc,boldFont);GetTextExtentPoint32W(dc,code.c_str(),(int)code.size(),&cs);SelectObject(dc,of);}int gx=r.left+((r.right-r.left)-(int)cs.cx-18)/2;
            textAt(dc,code,{gx,r.top,gx+cs.cx+4,r.bottom},boldFont,k,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
            if(painting::token){Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);Gdiplus::Pen p(painting::color(k),1.6f);p.SetStartCap(Gdiplus::LineCapRound);p.SetEndCap(Gdiplus::LineCapRound);
                float x=(float)(gx+cs.cx+14),y=(float)(r.top+r.bottom)/2;g.DrawLine(&p,x-4,y-2,x,y+2);g.DrawLine(&p,x,y+2,x+4,y-2);}return;}
        softBox(dc,r,id==84?RGB(196,43,52):well,id==84?RGB(196,43,52):line,std::max(mh,mp),12);k=painting::mixColor(RGB(170,178,196),RGB(242,246,255),std::max(mh,mp));
        if(painting::token){Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);Gdiplus::Pen p(painting::color(id==84?painting::mixColor(k,RGB(255,255,255),std::max(mh,mp)):k),1.5f);p.SetStartCap(Gdiplus::LineCapRound);p.SetEndCap(Gdiplus::LineCapRound);
            float cx=(float)(r.left+r.right)/2,cy=(float)(r.top+r.bottom)/2;if(id==83)g.DrawLine(&p,cx-6,cy,cx+6,cy);else if(id==85){if(IsZoomed(win)){g.DrawRectangle(&p,cx-5,cy-3,8.f,8.f);g.DrawLine(&p,cx-2,cy-6,cx+6,cy-6);g.DrawLine(&p,cx+6,cy-6,cx+6,cy+2);}else g.DrawRectangle(&p,cx-5,cy-5,10.f,10.f);}else{g.DrawLine(&p,cx-5,cy-5,cx+5,cy+5);g.DrawLine(&p,cx+5,cy-5,cx-5,cy+5);}}
        return;
    }
    if(home&&(id==81||id==50||id==74||id==31)){
        // Footer icons: one 20 px symbol centred in the 48 px button, all the same quiet grey. Hover brightens it on a
        // quiet tile (완전 종료 turns red, the one action that quits); the open page keeps the tile.
        COLORREF c=id==81?RGB(226,198,166):RGB(150,159,178),lit=id==31?RGB(255,128,138):id==81?RGB(255,226,190):RGB(242,246,255);
        bool on=hover||pressed;
        int cx=(r.left+r.right)/2,cy=(r.top+r.bottom)/2;RECT symbol={cx-12,cy-12,cx+12,cy+12};
        // The bug and the power sign drew larger than the gear and the cup: drawn a little smaller to match them.
        RECT small={symbol.left+1,symbol.top+1,symbol.right-1,symbol.bottom-1};
        auto icon=[&](HDC d,RECT q,COLORREF k){if(id==74)painting::bug(d,small,k);else if(id==81)painting::coffee(d,{symbol.left+1,symbol.top-3,symbol.right+1,symbol.bottom-3}/* the steam is faint, so the cup itself is what lines up with its neighbours */,k,GetTickCount64()/1000.0);else glyph(d,navGlyph(id),q,id==31?footSmall:footFont,k);};
        double lv=selected?1.0:std::max(mh,mp);(void)on;
        RECT tile={cx-20,cy-20,cx+20,cy+20};softBox(dc,tile,well,well,lv,16);
        icon(dc,r,painting::mixColor(c,lit,lv));return;
    }
    if(!home&&(GetWindowLongW(ds->hwndItem,GWL_STYLE)&BS_TYPEMASK)==BS_OWNERDRAW&&(GetWindowLongPtrW(ds->hwndItem,GWLP_USERDATA)==2||GetWindowLongPtrW(ds->hwndItem,GWLP_USERDATA)==3)){
        // A page switch (settings_ui.h pageSwitch): the dashboard's track and knob, then its label.
        bool on=GetWindowLongPtrW(ds->hwndItem,GWLP_USERDATA)==3,hover=hoverControl==ds->hwndItem;int cy=(r.top+r.bottom)/2;bool atEnd=GetPropW(ds->hwndItem,L"BlueAsh.Right")!=nullptr;RECT track=atEnd?RECT{r.right-52,cy-12,r.right-2,cy+12}:RECT{r.left+2,cy-12,r.left+52,cy+12}; // BlueAsh.Right: label first, the switch at the end of the row
        drawSwitch(dc,track,switchPos(ds->hwndItem,on),hover);
        wchar_t label[256];GetWindowTextW(ds->hwndItem,label,256);textAt(dc,label,atEnd?RECT{r.left,r.top,r.right-66,r.bottom}:RECT{r.left+66,r.top,r.right-4,r.bottom},smallFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        if((ds->itemState&ODS_FOCUS)&&!(ds->itemState&ODS_NOFOCUSRECT)){RECT focus=track;InflateRect(&focus,3,3);painting::outline(dc,focus,blue,28);}
        return;
    }
    if(home&&(id==1||id==2)){ // the mode switch: two halves on one dark track, the current one cobalt
        FillRect(dc,&r,heroTrackBrush);double lv=std::max(mh,mp);
        if(selected){COLORREF c=painting::mixColor(blue,RGB(78,114,255),lv);roundBox(dc,r,c,c,14);}else softBox(dc,r,well,well,lv,14);
        const wchar_t* name=i18n::text(id==1?L"일반 모드":L"게임 모드");COLORREF k=selected?RGB(255,255,255):painting::mixColor(muted,ink,lv);
        int tw=std::min(textWidth(dc,boldFont,name),(int)(r.right-r.left)-62),x=(r.left+r.right-tw-34)/2,cy=(r.top+r.bottom)/2;
        if(id==1)painting::headphones(dc,{x,cy-11,x+22,cy+11},k,1.9f);else painting::gamepad(dc,{x-2,cy-9,x+24,cy+9},k,1.9f);
        textAt(dc,name,{x+34,r.top,r.right-8,r.bottom},boldFont,k,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        if((ds->itemState&ODS_FOCUS)&&!(ds->itemState&ODS_NOFOCUSRECT)){RECT focus=r;InflateRect(&focus,-3,-3);painting::outline(dc,focus,ink,12);}
        return;
    }
    if(home&&id==271){ // the shortcut line over the mode name: opens the shortcut tab
        std::wstring sub=hotkeyRegistered?std::wstring(i18n::text(L"모드 변경 단축키"))+L" · "+hotkeyName():std::wstring(i18n::text(L"등록 실패 · 눌러서 다른 키 선택"));COLORREF k=painting::mixColor(hotkeyRegistered?RGB(157,178,255):danger,ink,std::max(mh,mp));
        int w=std::min(textWidth(dc,smallBold,sub.c_str()),(int)(r.right-r.left)-30);textAt(dc,sub,{r.left+6,r.top,r.left+8+w,r.bottom},smallBold,k,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        glyph(dc,0xE76C,{r.left+8+w,r.top,r.left+28+w,r.bottom},smallerFont(iconFont,6),k);
        if((ds->itemState&ODS_FOCUS)&&!(ds->itemState&ODS_NOFOCUSRECT))painting::outline(dc,r,blue,12);
        return;
    }
    if(home&&(id==63||id==64)){ // a game on the dashboard: its cover, the alert it gives and the switch for it; in colour while the alert is on
        int game=id==63?0:1;bool on=game?pubgJoinOn:featureOn(33);auto* image=gameart::get(game);double pos=switchPos(ds->hwndItem,on);
        if(!painting::poster(dc,r,image,gameart::anchor[game],std::min(1.0,.25+.75*pos+.15*mh),false,panel,blue,false,.42))roundBox(dc,r,panel,line,22);
        RECT gear={r.right-46,r.top+12,r.right-12,r.top+46};painting::glass(dc,gear,34,hover&&onCardGear(ds->hwndItem)?230:150);glyph(dc,0xE713,gear,iconFont,ink);
        textAt(dc,i18n::text(game?L"배그":L"타르코프"),{r.left+18,r.bottom-88,r.right-18,r.bottom-58},cardFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        {const wchar_t* t=featureTitle(game?47:33);bool two=textWidth(dc,smallFont,t)>r.right-r.left-96;textAt(dc,t,{r.left+18,r.bottom-54,r.right-74,r.bottom-10},smallFont,RGB(196,204,222),two?DT_LEFT|DT_WORDBREAK:DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
        drawSwitch(dc,{r.right-66,r.bottom-44,r.right-16,r.bottom-20},pos,hover);
        if((ds->itemState&ODS_FOCUS)&&!(ds->itemState&ODS_NOFOCUSRECT)){RECT focus=r;InflateRect(&focus,-5,-5);painting::outline(dc,focus,ink,18);}
        return;
    }
    if(home&&(id==65||(id>=272&&id<=274))){ // a feature with its live state
        double lv=std::max(mh,mp);roundBox(dc,r,painting::mixColor(panel,rowFill,lv),painting::mixColor(line,RGB(52,78,146),lv),22);
        COLORREF col=id==65?RGB(92,170,255):id==272?RGB(118,214,120):id==273?RGB(255,186,82):RGB(172,138,255);
        RECT tile={r.left+16,r.top+16,r.left+56,r.top+56};COLORREF back=painting::mixColor(panel,col,.16);roundBox(dc,tile,back,back,14);glyph(dc,id==65?0xE8EA:navGlyph(id==272?86:id==273?88:89),tile,footFont,col);
        glyph(dc,0xE76C,{r.right-36,r.top+22,r.right-14,r.top+50},iconFont,painting::mixColor(muted,ink,lv));
        wchar_t name[128]={};GetWindowTextW(ds->hwndItem,name,128);textAt(dc,name,{r.left+16,r.top+66,r.right-12,r.top+90},boldFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        int tone=0;std::wstring state=featureState(id,tone);COLORREF dot=tone==1?RGB(70,208,146):tone==2?RGB(255,186,82):RGB(108,120,148);int cy=r.top+103;
        painting::circle(dc,{r.left+17,cy-4,r.left+25,cy+4},dot,CLR_NONE);textAt(dc,state,{r.left+32,cy-11,r.right-12,cy+11},smallFont,tone==2?dot:muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        if((ds->itemState&ODS_FOCUS)&&!(ds->itemState&ODS_NOFOCUSRECT)){RECT focus=r;InflateRect(&focus,-4,-4);painting::outline(dc,focus,blue,18);}
        return;
    }
    if(gameCard){ // the game's own cover fills the card, its name at the bottom
        int game=id==45?-1:id==43?1:0;auto* image=game<0?nullptr:gameart::get(game);bool down=id==42&&maintenance.current==1; /* Tarkov maintenance shows on this card (not the bell) */
        if(!painting::poster(dc,r,image,image?gameart::anchor[game]:.5f,std::max(mh,mp),selected,panel,blue,down))roundBox(dc,r,selected?tint:panel,selected?blue:line,22);
        if(game<0)glyph(dc,0xE8C1,{r.left+20,r.top+18,r.left+56,r.top+54},tileFont,selected?ink:muted);
        const wchar_t* name=i18n::text(id==42?L"타르코프":id==45?L"모드 번역":L"배그");const wchar_t* about=i18n::text(down?L"서버 점검 중입니다. 끝나면 알려 드릴게요. 휴대폰을 연결해 두면 휴대폰으로도 알려 드려요.":id==42?L"레이드 알림 · 시세 · 지도 · 은신처":id==45?L"모드의 영어 메뉴·설명을 번역":L"탑승 알림 · 지도 표시");
        bool two=!down&&textWidth(dc,smallFont,about)>(r.right-r.left-36)*9/8;int y=r.bottom-(down?100:two?82:64); // a long translation takes two lines rather than tiny letters
        textAt(dc,name,{r.left+20,y,r.right-(id==43&&pubgNew()?66:20),y+30},cardFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        if(id==43&&pubgNew())newBadge(dc,r.left+30+textWidth(dc,cardFont,name),y+16);
        textAt(dc,about,{r.left+20,y+30,r.right-16,r.bottom-(down?10:12)},down?captionFont:smallFont,down?RGB(255,206,206):RGB(196,204,222),down||two?DT_LEFT|DT_WORDBREAK:DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        if((ds->itemState&ODS_FOCUS)&&!(ds->itemState&ODS_NOFOCUSRECT)){RECT focus=r;InflateRect(&focus,-5,-5);painting::outline(dc,focus,ink,18);}
        return;
    }
    bool row=home&&!nav&&!card&&!(id>=95&&id<=97)&&id!=49&&id!=72&&id!=73,pageRow=id==198||id==217||id==218||id==242;COLORREF rest=pageRow?rowFill:row?panel:well; // feature rows and gears are panels on the canvas; every other button is a filled one
    COLORREF fill=primary?blue:chosen||(tab&&selected)?RGB(44,62,128):selected?tint:tab?bg:rest;
    if(!selected)fill=painting::mixColor(fill,primary?RGB(78,114,255):row?rowFill:pageRow?well:RGB(39,62,122),mh);
    fill=painting::mixColor(fill,primary?RGB(36,70,214):row?well:tint,mp);
    if(!IsWindowEnabled(ds->hwndItem))fill=painting::mixColor(fill,panel,.55);
    // Sidebar items are plain text with an icon; the open one gets a quiet tile and a cobalt icon.
    // Cards keep a cobalt outline when chosen.
    bool side=home&&origin.x<220;
    bool quiet=(home&&(id==33||id==37||id==39||(id>=46&&id<=48)||id==79||id==93||id==133||id==137||id==139||id==147||id==148||id==70||id==34||id==20||id==21))||(!home&&GetPropW(ds->hwndItem,L"BlueAsh.Quiet")); // a page icon button (BlueAsh.Quiet): no box, a soft hover
    if(side){if(selected)roundBox(dc,r,well,well,16);else{softBox(dc,r,well,well,mh,14);softBox(dc,r,tint,tint,mp,14);}}
    else if(quiet){if(id!=70){softBox(dc,r,well,well,mh,12);softBox(dc,r,tint,tint,mp,12);}} // 세부 설정 is a text link: no box
    else roundBox(dc,r,fill,row?line:fill,pageRow&&r.bottom>=70?24:16);
    if(id==133||id==137||id==139||id==147||id==148){
        glyph(dc,0xE713,r,iconFont,ink);
    }else if(id==20||id==21||id==47||id==48||id==33||id==37||id==39||id==198||id==217||id==218||id==242){
        drawRow(dc,r,id,L"",(id==20?startupOn():id==21?closeToTray:id==47?pubgJoinOn:id==48?pubgMapOn:featureOn(id))?1:0);
    }else if(home&&(id==34||id==46||id==79||id==92||id==93)){
        wchar_t value[128]={};GetWindowTextW(ds->hwndItem,value,128);drawRow(dc,r,id,value,-1);
    }else{
        // Sidebar items read left-aligned like a menu, after their icon; every other button centres its label.
        wchar_t label[256];GetWindowTextW(ds->hwndItem,label,256);RECT t=r;t.left+=16;t.right-=16;
        if(side){COLORREF c=selected?ink:id==31?muted:RGB(196,202,214);int my=(r.top+r.bottom)/2;
            // 게임 도우미 uses the same controller as the game-mode card; the other entries are icon-font glyphs.
            if(id!=41||!painting::gamepad(dc,{r.left+13,my-9,r.left+35,my+9},selected?blue:c,1.7f)){glyph(dc,navGlyph(id),{r.left+10,r.top,r.left+38,r.bottom},iconFont,selected?blue:c);}t.left=r.left+44;t.right=r.right-4;if(id==41&&pubgNew()){t.right=r.right-50;newBadge(dc,r.right-46,my);}textAt(dc,label,t,selected?navBold:navFont,c,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
        else if(home&&id==70){COLORREF k=hover||pressed?RGB(150,184,255):RGB(96,146,255);RECT link=r;link.right-=22;textAt(dc,label,link,smallFont,k,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);glyph(dc,0xE76C,{r.right-22,r.top,r.right-2,r.bottom},iconFont,k);} // 세부 설정: text against the "?" beside it
        else if(!home&&id==66)glyph(dc,0xE713,r,iconFont,painting::mixColor(muted,ink,std::max(mh,mp))); // 프로필: how the automatic switch works
        else if(wchar_t ic=(wchar_t)(UINT_PTR)GetPropW(ds->hwndItem,L"BlueAsh.Icon")){SIZE s={};auto of=SelectObject(dc,smallFont);GetTextExtentPoint32W(dc,label,lstrlenW(label),&s);SelectObject(dc,of);
            int need=20+8+s.cx,mid=(r.left+r.right)/2;bool words=need<=r.right-r.left-16,only=!words&&r.right-r.left>=100&&s.cx*.74<=r.right-r.left-10;if(only){textAt(dc,label,{r.left+4,r.top,r.right-4,r.bottom},smallFont,IsWindowEnabled(ds->hwndItem)?ink:muted,DT_CENTER|DT_VCENTER|DT_SINGLELINE);} /* a long label without its icon beats an icon alone */
            int x=words?mid-need/2:mid-10;COLORREF k=IsWindowEnabled(ds->hwndItem)?ink:muted;
            if(!only)glyph(dc,ic,{x,r.top,x+20,r.bottom},iconFont,k);
            if(words){textAt(dc,label,{x+28,r.top,x+need+4,r.bottom},smallFont,k,DT_LEFT|DT_VCENTER|DT_SINGLELINE);}}
        else textAt(dc,label,t,primary||selected?smallBold:smallFont,!IsWindowEnabled(ds->hwndItem)?muted:primary?RGB(255,255,255):ink,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        // A new version waiting: a "!" badge on 업데이트 (cobalt disc, white mark), seen without opening the page.
        if(home&&id==38&&updateReady){int cy=(r.top+r.bottom)/2;RECT disc={r.right-34,cy-10,r.right-14,cy+10};
            if(!painting::circle(dc,disc,blue,CLR_NONE)||!painting::exclaim(dc,disc,RGB(255,255,255))){textAt(dc,L"!",disc,boldFont,RGB(255,255,255),DT_CENTER|DT_VCENTER|DT_SINGLELINE);}}
    }
    // The focus outline only while the keyboard is in use (Tab): a mouse click or bringing the window back from the taskbar
    // gives a button focus too, and the outline flashed on it.
    if((ds->itemState&ODS_FOCUS)&&!(ds->itemState&ODS_NOFOCUSRECT)&&!(home&&id==70)){RECT focus=r;InflateRect(&focus,-4,-4);painting::outline(dc,focus,blue,12);}
}
std::wstring field(HWND h,int id){wchar_t b[64]={};GetDlgItemTextW(h,id,b,64);return b;}
void sendLastCrash(); // below wWinMain's crash filter: the last crash, sent once the window exists
void reportProblem(const wchar_t* kind,const std::wstring& detail=L""); // update_ui.h: anonymous problem count (+ the error text)
#include "pick_folder.h"
#include "proc_watch.h"
#include "game_switch.h"
#include "settings_ui.h"
#include "level_ui.h"

#include "raid_context.h"
#include "bundle.h"
#include "companion_ui.h"
#include "tray_toast.h"
#include "tarkov_screen.h"
#include "tarkov_keys.h"
#include "server_badge.h"
#include "raid_alert.h"
#include "pubg_alert.h"
#include "pubg_board.h"
#include "pubg_map.h"
#include "price_ui.h"
#include "update_ui.h"
#include "datapack.h"
#include "phone_game.h"
#include "tools_ui.h"
#include "dashboard_ui.h"
#include "support_ui.h"
#include "tarkov_setup.h"
#include "feedback_ui.h"
#include "chat_window.h"
#include "donate_ui.h"
#include "game_art.h"
#include "help_ui.h"
#include "source_ask.h"
#include "uninstall_ask.h"
#include "popup_fade.h"
#include "lang_menu.h"
#include "maintenance_ui.h"
#include "tray_menu.h"
#include "pubg_page.h"
#include "pubg_map_page.h"
#include "dlss_ui.h"
#include "mod_page.h"
#include "stability_ui.h"
#include "gpu_link.h"
#include "gpu_link_card.h"
#include "coupon_page.h"
#include "recoil_capture.h"
#include "recoil_live.h"
#include "aim_ui.h"
#include "sound_boost.h"
#include "game_check.h"
#include "sound_preview.h"
#include "sound_page.h"
bool tarkovMapOn(){return regString(configPath,L"MapEnabled")!=L"0";}
std::wstring featureState(int id,int& tone){tone=0;
    if(id==65){int p=phonegame::paired;if(phoneGame.code.empty()&&phoneGame.stamp.dwLowDateTime)p=0;tone=p==1;return i18n::text(p==1?L"연결됨":p==0?L"연결 안 됨":L"확인하는 중…");}
    if(id==272)return i18n::text(L"게임 화질 향상");
    if(id==273){bool on=regString(configPath,L"OptMode")==L"1";tone=on;return i18n::text(on?L"최적화 모드 켜짐":L"최적화 모드 꺼짐");}
    int n=stabui::recentProblems;if(n<0)return i18n::text(L"확인하는 중…");tone=n?2:1;if(!n)return i18n::text(L"최근 30일 문제 없음");wchar_t b[96];swprintf(b,96,i18n::text(L"최근 30일 문제 %d건"),n);return b;}
bool featureOn(int id){return id==33?raidWatch.enabled:id==37?priceWatch.autoMode:id==39?tarkovMapOn():id==198?tarkovScreen.enabled():id==217?usageStats():id==218?updateAutoOn():id==242?feedbackDiag:false;}
// The dashboard's mode panel: redrawn when what they show changes (checked every second and after
// a mode change or switch).
void refreshStatus(){
    static std::wstring last;std::wstring now=std::to_wstring(active)+std::to_wstring(fps)+L','+std::to_wstring(appliedProfile.gamma)+L','+std::to_wstring(appliedProfile.volume)+L','+std::to_wstring(profiles[0].gamma)+L','+std::to_wstring(profiles[0].volume)+L','+std::to_wstring(raidWatch.enabled)+std::to_wstring(pubgJoinOn)+std::to_wstring(hotkeyRegistered)+L','+std::to_wstring(hotkeyVk)+L','+std::to_wstring(hotkeyMods)+L','+lastProblem+L'|'+statusNotice;
    if(now==last||!win){return;}last=now;for(int id:{1,2,271,273})if(HWND t=GetDlgItem(win,id)){InvalidateRect(t,nullptr,FALSE);} // never InvalidateRect(nullptr): that repaints every window
    invalidateContent(heroRect);
}
// Row click switches the feature; the gear opens its settings. The map switch is read live by the helper (BlueAshHelper.exe).
void toggleFeature(int id){
    if(id==33){raidWatch.enabled=!raidWatch.enabled;raidWatch.reset();if(!raidWatch.save())problem(i18n::text(L"설정을 저장하지 못했습니다."));raidWatch.status=raidWatch.enabled?i18n::text(L"출격 신호 감시 중"):i18n::text(L"알림 꺼짐");raidWatch.nextDiscovery=0;}
    else if(id==37){bool on=!priceWatch.autoMode;priceWatch.setAuto(on);if(!on&&priceWatch.running())priceWatch.stop();}
    else if(id==39){if(!saveString(configPath,L"MapEnabled",tarkovMapOn()?L"0":L"1"))problem(i18n::text(L"설정을 저장하지 못했습니다."));}
    InvalidateRect(GetDlgItem(win,id),nullptr,TRUE);refreshStatus();
}

void closePage();
// mainPage: 0 컨트롤 센터, 1 게임별 기능, 2 모드 설정 (탭: 컬러 & 사운드 / 단축키), 4 업데이트, 5 디스코드 알림,
// 6~8 타르코프 도구 설정 (레이드 시작 알림 / 아이템 시세 / 인게임 지도, opened by the gears; 닫기 returns to 게임별 기능).
// Every page shares the header box drawn by the main window: a title and one line saying what the page is for.
const wchar_t* pageTitle(){const wchar_t* t[]={i18n::text(L"게임에 집중하세요."),i18n::text(L"게임 도우미"),i18n::text(L"프로필"),L"",i18n::text(L"업데이트"),i18n::text(L"휴대폰 알림"),i18n::text(L"레이드 시작 알림"),i18n::text(L"아이템 시세"),i18n::text(L"인게임 지도"),i18n::text(L"설정"),i18n::text(L"문제·건의 보내기"),i18n::text(L"비행기 탑승 알림"),i18n::text(L"커피 한 잔 후원"),i18n::text(L"지도 표시"),i18n::text(L"DLSS 5 적용"),i18n::text(L"윈도우 최적화"),i18n::text(L"모드 번역"),i18n::text(L"PC 안정성"),i18n::text(L"에임랩"),i18n::text(L"사운드 부스트"),i18n::text(L"타르코프 쿠폰")};return t[mainPage];}
const wchar_t* pageNote(){
    switch(mainPage){case 0:return i18n::text(L"화면과 소리, 게임 알림을 한곳에서 관리하세요.");case 1:return i18n::text(L"게임을 고르고, 쓰고 싶은 도구를 켜세요.");
    case 2:return modeTab?i18n::text(L"일반 ↔ 게임 모드를 바꾸는 단축키를 정합니다."):i18n::text(L"모드마다 화면 색감과 브라우저 볼륨을 정합니다.");case 4:return i18n::text(L"새 버전으로 바꿔도 설정은 그대로 남습니다.");
    case 5:return i18n::text(L"게임이 시작될 때 자리에 없으면 휴대폰으로 알려 줍니다.");case 6:return i18n::text(L"타르코프 · 배치 카운트다운 몇 초 전(1~10초)에 소리로 알려 줍니다.");
    case 7:return i18n::text(L"타르코프 · 아이템을 조사하면 시세·필요한 퀘스트·은신처 재료를 띄웁니다.");case 8:return i18n::text(L"타르코프 · 지도 키로 지도를 열어 탈출구와 퀘스트 위치를 봅니다.");case 9:return i18n::text(L"언어와 프로그램 실행 방식을 설정합니다.");case 15:return i18n::text(L"게임하기 전에 PC 상태를 점검하고, 병목과 업그레이드할 곳을 확인합니다.");case 10:return i18n::text(L"버그나 바라는 점을 개발자에게 바로 보냅니다.");case 11:return i18n::text(L"배그 · 탑승 카운트다운이 끝나면 소리로 알려 줍니다.");case 12:return i18n::text(L"BlueAsh가 도움이 됐다면 커피 한 잔으로 응원해 주세요.");case 13:return i18n::text(L"배그 · M 지도에 띄울 표시와 표시를 켜고 끄는 키를 정합니다.");case 20:return i18n::text(L"타르코프 · 쿠폰마다 주는 아이템을 보고 공식 페이지에서 바로 받습니다.");case 19:return i18n::text(L"배그 · 배그 소리만 프리셋으로 조절합니다. 다른 앱 소리는 그대로입니다.");case 14:return i18n::text(L"NVIDIA DLSS 5로 게임 화질을 높입니다. 지원 게임에 적용하고, 프리셋·프레임 제한·성능 분석도 게임별로 합니다.");case 16:return i18n::text(L"설치한 게임의 모드에서 영어 글을 찾아 지금 언어로 번역합니다.");case 17:return i18n::text(L"갑자기 꺼짐·블루스크린·그래픽 오류·게임 충돌 기록을 찾아 원인과 해결 방법을 알려 줍니다.");case 18:return i18n::text(L"배그 · 반동을 분석해 감도를 추천하고, 반응 속도와 프로 설정을 비교합니다.");}return L"";
}
// 게임 도우미: the four feature rows on one panel, parted by hairlines (d: moved down under the setup warning).
void featurePanel(HDC dc,int d,int n=4){roundBox(dc,{252,288+d,1120,302+66*n+d},panel,line,24);HBRUSH b=CreateSolidBrush(line);for(int i=1;i<n;i++)painting::hairline(dc,{274,295+66*i+d,1098,296+66*i+d},b);DeleteObject(b);}
HWND pageWindow=nullptr;bool embedSeen=false;extern HWND embedHost;void placeEmbedHost();
RECT pageBox(){return {260,118,1112,740};}
// While the helper's page (알림 5, 지도 설정 8) is starting: a skeleton of a title and two cards shimmers where it will
// appear (timer 80 repaints this area until the page shows).
RECT skeletonArea(){return {270,126,1104,560};}
void paintSkeleton(HDC dc){const COLORREF base=rowFill,light=RGB(96,128,200);const int L=278,R=1094;
    painting::skeleton(dc,{L,134,L+240,160},10,L,R,base,light);painting::skeleton(dc,{L,172,L+480,188},8,L,R,base,light);
    for(int i=0;i<2;i++){int y=214+i*168;painting::skeleton(dc,{L,y,R,y+148},18,L,R,base,light);roundBox(dc,{L+24,y+28,L+80,y+84},RGB(27,46,100),RGB(27,46,100),28);
        roundBox(dc,{L+100,y+34,L+360,y+52},RGB(27,46,100),RGB(27,46,100),8);roundBox(dc,{L+100,y+64,L+560,y+78},RGB(27,46,100),RGB(27,46,100),8);roundBox(dc,{R-84,y+38,R-34,y+62},RGB(27,46,100),RGB(27,46,100),24);}}
RECT embedBox(int page){RECT b=pageBox();int h=page==8?600:622,x=(b.left+b.right)/2-426,y=b.top+std::max(0,(int)(b.bottom-b.top-h)/2);return {x,y,x+852,y+h};}
// The opened page and the helper's embedded pages to their boxes (the window itself is a fixed 1160 x 780).
void placeContent(){if(!win)return;for(HWND k=GetWindow(win,GW_CHILD);k;k=GetWindow(k,GW_HWNDNEXT)){
    if(k==pageWindow){moveChild(k,pageBox(),win);}else if(k==embedHost){placeEmbedHost();}
    else if(GetPropW(k,L"BlueAsh.Page.Map")||GetPropW(k,L"BlueAsh.Page.Discord")){moveChild(k,embedBox(GetPropW(k,L"BlueAsh.Page.Map")?8:5),win);}}}
void selectMainPage(int page,int game=-1){SLOW("selectMainPage",page);
    if(page<2||page==9){closePage();}mainPage=page;if(game>=0)selectedGame=game;if(page==5)usageFeature(L"page.phone");
    bool redraw=IsWindowVisible(win)!=FALSE;if(redraw)SendMessageW(win,WM_SETREDRAW,FALSE,0);
    for(int id:{1,2,10,11,61,62,63,64,65,70,75,271,272,273,274})ShowWindow(GetDlgItem(win,id),page==0?SW_SHOW:SW_HIDE);
    ShowWindow(GetDlgItem(win,99),page==0&&updateReady?SW_SHOW:SW_HIDE);
    // Game tools stay together on the game page; the dashboard only exposes mode, devices and alerts.
    for(int id:{67,68})ShowWindow(GetDlgItem(win,id),SW_HIDE);
    for(int id:{20,21,60,72})ShowWindow(GetDlgItem(win,id),page==9?SW_SHOW:SW_HIDE);
    ShowWindow(GetDlgItem(win,73),page==9&&!selfElevated()?SW_SHOW:SW_HIDE);
    // The old footer lines (mode, shortcut / problem), the browser status line and the shortcut row stay hidden: the
    // 현재 상태 tiles and the status note (which shows a problem in red) say the same.
    for(HWND c:{modeLabel,gammaLabel,audioLabel,hotkeyLabel})if(c)ShowWindow(c,SW_HIDE);
    for(int id:{42,43,45})ShowWindow(GetDlgItem(win,id),page==1?SW_SHOW:SW_HIDE);
    for(int id:{33,37,39,46,92,95,96,97,133,137,139})ShowWindow(GetDlgItem(win,id),page==1&&selectedGame==0&&(id!=92||couponsOn())?SW_SHOW:SW_HIDE);
    tarkovSetup.poll(true); // the warning card and the rows under it
    for(int id:{47,48,147,148,79,93})ShowWindow(GetDlgItem(win,id),page==1&&selectedGame==1?SW_SHOW:SW_HIDE);
    ShowWindow(GetDlgItem(win,49),(page>=6&&page<=8)||page==11||page==13||page==18||page==19||page==20?SW_SHOW:SW_HIDE);
    // The embedded pages (5, 8) close inside the helper (it only hides its form): watch for that every 100 ms so 닫기 feels instant.
    if(page==5||page==8){SetTimer(win,78,100,nullptr);SetTimer(win,80,30,nullptr);}else{KillTimer(win,78);KillTimer(win,80);}
    placeContent();
    if(redraw){SLOW("mainRedraw");SendMessageW(win,WM_SETREDRAW,TRUE,0);RedrawWindow(win,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);}else InvalidateRect(win,nullptr,FALSE);
}
// Settings pages open inside the main window under the shared header: the settings procs run as a child filling
// the box right of the sidebar. Their 닫기 destroys the child, which returns to 컨트롤 센터 (게임별 기능 for 6~8).
// 디스코드 알림 (5) and 인게임 지도 (8) are the companion's windows, re-parented into ours (they live in the helper process).
// The helper's forms are windows of another process, so dpi.h cannot scale them. They go into a box window made in real
// pixels (dpi::Raw): the helper (BlueAshHelper.exe) is system-DPI aware like BlueAsh and lays its page out at the same
// scale, so it is drawn sharp. The helper fills the box (Embed.Attach) and follows its size.
HWND embedHost=nullptr;
LRESULT CALLBACK embedHostProc(HWND h,UINT m,WPARAM w,LPARAM l){ // runs in real pixels (a raw window)
    if(m==WM_SIZE){if(HWND c=GetWindow(h,GW_CHILD)){(SetWindowPos)(c,nullptr,0,0,LOWORD(l),HIWORD(l),SWP_NOZORDER|SWP_NOACTIVATE);}return 0;}
    if(m==WM_ERASEBKGND){RECT r;(GetClientRect)(h,&r);FillRect((HDC)w,&r,panelBrush);return 1;}
    return (DefWindowProcW)(h,m,w,l);}
HWND ensureEmbedHost(){if(embedHost)return embedHost;
    static bool registered=false;if(!registered){WNDCLASSW wc={};wc.lpfnWndProc=embedHostProc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"BlueAshEmbedHost";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&wc);registered=true;}
    {dpi::Raw raw;embedHost=CreateWindowExW(WS_EX_CONTROLPARENT,L"BlueAshEmbedHost",L"",WS_CHILD|WS_CLIPCHILDREN,0,0,852,622,win,nullptr,GetModuleHandleW(nullptr),nullptr);}
    return embedHost;}
RECT embedBox(int page);
void placeEmbedHost(){if(!embedHost)return;RECT b=embedBox(mainPage==8?8:5);dpi::up(b);(SetWindowPos)(embedHost,HWND_TOP,b.left,b.top,b.right-b.left,b.bottom-b.top,SWP_NOACTIVATE);}
HWND embeddedWindow(int page){const wchar_t* prop=page==8?L"BlueAsh.Page.Map":L"BlueAsh.Page.Discord";
    for(HWND parent:{win,embedHost}){if(!parent)continue;for(HWND c=GetWindow(parent,GW_CHILD);c;c=GetWindow(c,GW_HWNDNEXT))if(GetPropW(c,prop))return c;}return nullptr;}
void closePage(){if(pageWindow){HWND old=pageWindow;pageWindow=nullptr;DestroyWindow(old);}for(int p:{5,8})if(HWND d=embeddedWindow(p))ShowWindow(d,SW_HIDE);if(embedHost)ShowWindow(embedHost,SW_HIDE);embedSeen=false;}
// Older pages were laid out for content x 24~712 while the page (and its rounded panel, eraseCarbon) is 852 wide:
// they sat to the left with a wide empty strip on the right. Stretch them across the panel (x 36 ~ width-36):
// wide controls (text, rows, boxes) take the new width, small ones (buttons, short fields) keep their size and stay
// anchored left, right or proportionally between. Pages already laid out wide (anything past x 720) are left alone.
void fitPage(HWND page){
    RECT pr;GetClientRect(page,&pr);int L=36,R=pr.right-36;if(R-L<700)return;std::vector<std::pair<HWND,RECT>> kids;
    for(HWND c=GetWindow(page,GW_CHILD);c;c=GetWindow(c,GW_HWNDNEXT)){RECT r;GetWindowRect(c,&r);MapWindowPoints(nullptr,page,(POINT*)&r,2);if(r.right>720)return;kids.push_back({c,r});}
    double k=(R-L)/688.0;
    for(auto& [c,r]:kids){int w=r.right-r.left,h=r.bottom-r.top,nl=L+(int)((r.left-24)*k+.5),nr=L+(int)((r.right-24)*k+.5);
        if(w<240){if(r.right>=708)nl=nr-w;else if(r.left>24){int mid=(nl+nr)/2;nl=mid-w/2;}nr=nl+w;}
        SetWindowPos(c,nullptr,nl,r.top,nr-nl,h,SWP_NOZORDER|SWP_NOACTIVATE);}
}
void openPage(WNDPROC callback,const wchar_t* className,int page){
    // The same page is already open (its icon clicked again): keep it as it is (typed text, a loaded QR) instead of rebuilding it.
    if(pageWindow&&mainPage==page){wchar_t open[64]={};GetClassNameW(pageWindow,open,64);if(!wcscmp(open,className)){showWindow();return;}}
    {const wchar_t* f=page==14?L"page.graphics":page==15?L"page.optimize":page==16?L"page.modtr":page==17?L"page.stability":page==18?L"page.aimlab":page==19?L"page.sound":page==2?L"page.profile":page==5?L"page.phone":page==1?(selectedGame==1?L"page.pubg":L"page.tarkov"):page==9?L"page.settings":nullptr;if(f){usageFeature(f);lastFeature(f);}} /* owner stats: which pages people open */
    {SLOW("closePage");closePage();}
    WNDCLASSW wc={};wc.lpfnWndProc=callback;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=className;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=backgroundBrush;RegisterClassW(&wc);
    selectMainPage(page);showWindow();
    {SLOW("createPage");RECT b=pageBox();pageWindow=CreateWindowExW(WS_EX_CONTROLPARENT,className,L"",WS_CHILD|WS_CLIPCHILDREN,b.left,b.top,b.right-b.left,b.bottom-b.top,win,nullptr,wc.hInstance,nullptr);}
    if(!pageWindow){selectMainPage(0);problem(i18n::text(L"설정 화면을 열지 못했습니다."));return;}
    fitPage(pageWindow);placeContent();
    ShowWindow(pageWindow,SW_SHOW);
}
void openEmbeddedPage(int page){
    closePage();selectMainPage(page);showWindow();
    ensureEmbedHost();placeEmbedHost();ShowWindow(embedHost,SW_SHOWNA);
    HWND d=embeddedWindow(page);bool running=companionProcess&&WaitForSingleObject(companionProcess,0)==WAIT_TIMEOUT;
    if(d&&running){ShowWindow(d,SW_SHOW);return;}
    openCompanionPage(((page==8?L"map@":L"discord@")+std::to_wstring((LONG_PTR)embedHost)).c_str());
}
LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    if(taskbarCreated&&msg==taskbarCreated){trayPresent=false;trayUpdate(true);return 0;}
    switch(msg){
    case WM_CREATE:{sendLastCrash();
        win=h;
        dashboard::registerControls();level::registerControl();
        settings::decode(regString(configPath,L"ProfilesV1"),profiles);
        settings::decodeV2(regString(configPath,L"ProfilesV2"),profiles,autoGame);
        std::wstring binding=regString(configPath,L"HotkeyBindingV1");auto comma=binding.find(L',');unsigned mods=0,vk=0;
        if(comma!=std::wstring::npos&&settings::integer(binding.substr(0,comma),mods)&&settings::integer(binding.substr(comma+1),vk)&&mods<=15&&vk>=8&&vk<=254){hotkeyMods=mods;hotkeyVk=vk;}
        dlssui::recoverAll();dlssui::perfRecover();gameswitch::start();serverBadge.load();raidWatch.load();pubgJoin.load();pubgMap.load();priceWatch.load();
        font=CreateFontW(-16,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,(i18n::fontFamily()));
        smallFont=CreateFontW(-14,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,(i18n::fontFamily()));
        titleFont=CreateFontW(-27,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Pretendard"); // the wordmark, in every language
        cardFont=CreateFontW(-22,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,(i18n::fontFamily()));
        gearFont=CreateFontW(-24,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI Symbol");
        boldFont=CreateFontW(-16,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,(i18n::fontFamily()));
        smallBold=CreateFontW(-14,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,(i18n::fontFamily()));
        captionFont=CreateFontW(-13,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,(i18n::fontFamily()));
        sectionFont=CreateFontW(-18,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,(i18n::fontFamily()));
        {LOGFONTW lf={};lf.lfCharSet=DEFAULT_CHARSET;wcscpy(lf.lfFaceName,L"Segoe Fluent Icons");HDC sdc=dpi::getDC(nullptr);bool fluent=false;
            EnumFontFamiliesExW(sdc,&lf,[](const LOGFONTW*,const TEXTMETRICW*,DWORD,LPARAM p)->int{*(bool*)p=true;return 0;},(LPARAM)&fluent,0);ReleaseDC(nullptr,sdc);
            const wchar_t* face=fluent?L"Segoe Fluent Icons":L"Segoe MDL2 Assets";
            iconFont=CreateFontW(-18,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,face);iconBig=CreateFontW(-48,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,face);tileFont=CreateFontW(-26,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,face);footFont=CreateFontW(-20,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,face);footSmall=CreateFontW(-17,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,face);}
        navFont=CreateFontW(-16,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,(i18n::fontFamily()));navBold=CreateFontW(-16,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,(i18n::fontFamily()));
        headFont=CreateFontW(-38,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,(i18n::fontFamily()));
        control(L"BUTTON",i18n::text(L"일반 모드"),BS_OWNERDRAW|WS_TABSTOP,288,276,184,48,1);
        control(L"BUTTON",i18n::text(L"게임 모드"),BS_OWNERDRAW|WS_TABSTOP,476,276,184,48,2);
        modeLabel=control(L"STATIC",i18n::text(L"지금: 일반 모드"),SS_LEFTNOWORDWRAP|SS_ENDELLIPSIS,252,714,520,20);SendMessageW(modeLabel,WM_SETFONT,(WPARAM)smallBold,TRUE);
        gammaLabel=control(L"STATIC",i18n::text(L"게임 모드 카드나 단축키를 누르면 바로 바뀝니다."),0,252,737,868,20);SendMessageW(gammaLabel,WM_SETFONT,(WPARAM)captionFont,TRUE);
        audioLabel=control(L"STATIC",L"",SS_LEFTNOWORDWRAP|SS_ENDELLIPSIS,700,720,398,24);
        // The two labels get the width the longer one needs in this language (100~190 px); the drop-downs take the rest.
        {HDC sdc=dpi::getDC(h);auto of=SelectObject(sdc,font);int need=0;for(const wchar_t* k:{L"디스플레이",L"브라우저 볼륨"}){std::wstring t=i18n::text(k);SIZE ts={};GetTextExtentPoint32W(sdc,t.c_str(),(int)t.size(),&ts);need=std::max(need,(int)ts.cx);}SelectObject(sdc,of);ReleaseDC(h,sdc);
            dashLabelRight=276+std::clamp(need+4,100,190);}
        monitorBox=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,dashLabelRight+6,414,650-dashLabelRight,220,10);
        browserBox=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,dashLabelRight+6,512,650-dashLabelRight,200,11);
        for(HWND c:{monitorBox,browserBox}){SendMessageW(c,CB_SETITEMHEIGHT,(WPARAM)-1,28);} // one row with its icon and label
        fillDisplays();
        int b=0;std::wstring savedBrowser=regString(configPath,L"Browser");
        for(auto name:{L"Brave",L"Chrome",L"Edge",L"Firefox"})SendMessageW(browserBox,CB_ADDSTRING,0,(LPARAM)name);
        for(int i=0;i<4;i++)if(savedBrowser==browsers[i])b=i;
        SendMessageW(browserBox,CB_SETCURSEL,b,0);
        control(L"BUTTON",L"",BS_OWNERDRAW|WS_TABSTOP,278,338,816,54,20);
        control(L"BUTTON",L"",BS_OWNERDRAW|WS_TABSTOP,278,404,816,54,21);
        hotkeyLabel=control(L"BUTTON",L"",BS_OWNERDRAW|WS_TABSTOP,274,642,380,34,34);
        ShowWindow(control(L"BUTTON",i18n::text(L"지금 업데이트"),BS_OWNERDRAW|WS_TABSTOP,800,78,320,40,99),SW_HIDE); // new-version strip (updateBanner)
        control(L"BUTTON",i18n::text(L"대시보드"),BS_OWNERDRAW|WS_TABSTOP,12,112,196,48,40);
        control(L"BUTTON",i18n::text(L"게임 도우미"),BS_OWNERDRAW|WS_TABSTOP,12,168,196,48,41);
        // Alerts are shared by every game, so they sit in the sidebar rather than under one game.
        control(L"BUTTON",i18n::text(L"휴대폰 알림"),BS_OWNERDRAW|WS_TABSTOP,12,224,196,48,44);
        control(L"BUTTON",i18n::text(L"프로필"),BS_OWNERDRAW|WS_TABSTOP,12,280,196,48,32);
        // 업데이트 is an icon at the top right beside the alerts (the sidebar keeps the features only)
        control(L"BUTTON",i18n::text(L"DLSS 5 적용"),BS_OWNERDRAW|WS_TABSTOP,12,336,196,48,86);control(L"BUTTON",i18n::text(L"윈도우 최적화"),BS_OWNERDRAW|WS_TABSTOP,12,392,196,48,88);control(L"BUTTON",i18n::text(L"PC 안정성"),BS_OWNERDRAW|WS_TABSTOP,12,448,196,48,89);
        control(L"BUTTON",i18n::text(L"타르코프"),BS_OWNERDRAW|WS_TABSTOP,252,122,280,150,42);
        control(L"BUTTON",i18n::text(L"배그"),BS_OWNERDRAW|WS_TABSTOP,546,122,280,150,43);
        control(L"BUTTON",i18n::text(L"모드 번역"),BS_OWNERDRAW|WS_TABSTOP,840,122,280,150,45);
        // Tarkov rows: three switches with a gear (settings page), the hideout window, and the site links in one row.
        int rowY[]={296,362,428};int rowId[]={33,37,39};
        for(int i=0;i<3;i++){control(L"BUTTON",featureTitle(rowId[i]),BS_OWNERDRAW|WS_TABSTOP,260,rowY[i],796,64,rowId[i]);control(L"BUTTON",(std::wstring(featureTitle(rowId[i]))+i18n::text(L" 설정")).c_str(),BS_OWNERDRAW|WS_TABSTOP,1060,rowY[i],52,64,100+rowId[i]);}
        control(L"BUTTON",i18n::text(L"열기"),BS_OWNERDRAW|WS_TABSTOP,260,494,852,64,46);
        control(L"BUTTON",i18n::text(L"열기"),BS_OWNERDRAW|WS_TABSTOP,260,560,852,64,92);int linkY=couponsOn()?652:586;
        control(L"BUTTON",i18n::text(L"위키"),BS_OWNERDRAW|WS_TABSTOP,470,linkY,204,40,95); // in one row with their title
        control(L"BUTTON",i18n::text(L"보스 스폰 확률"),BS_OWNERDRAW|WS_TABSTOP,684,linkY,204,40,96);
        control(L"BUTTON",i18n::text(L"플리마켓 시세"),BS_OWNERDRAW|WS_TABSTOP,898,linkY,204,40,97);
        ShowWindow(control(L"BUTTON",L"",BS_OWNERDRAW|WS_TABSTOP,252,286,868,72,94),SW_HIDE); // tarkov_setup.h: the warning card above the rows
        // PUBG rows: the same height, switch column and gear as the Tarkov rows.
        control(L"BUTTON",featureTitle(47),BS_OWNERDRAW|WS_TABSTOP,260,296,796,64,47);
        control(L"BUTTON",(std::wstring(featureTitle(47))+i18n::text(L" 설정")).c_str(),BS_OWNERDRAW|WS_TABSTOP,1060,296,52,64,147);
        control(L"BUTTON",featureTitle(48),BS_OWNERDRAW|WS_TABSTOP,260,362,796,64,48);
        control(L"BUTTON",(std::wstring(featureTitle(48))+i18n::text(L" 설정")).c_str(),BS_OWNERDRAW|WS_TABSTOP,1060,362,52,64,148);
        control(L"BUTTON",i18n::text(L"열기"),BS_OWNERDRAW|WS_TABSTOP,260,494,852,64,79); // 에임랩 (page 18): the last row, like 은신처 진행도 on the Tarkov page
        control(L"BUTTON",i18n::text(L"열기"),BS_OWNERDRAW|WS_TABSTOP,260,428,852,64,93); // 사운드 부스트 (page 19): opens like 에임랩; on/off is the page's 적용 안 함 card
        // Tool settings pages (6~8) lead back to 게임별 기능 from the header.
        control(L"BUTTON",i18n::text(L"‹  게임 도우미"),BS_OWNERDRAW|WS_TABSTOP,960,74,160,36,49);
        // Top right, in place of the Windows title bar: language, minimize, close.
        {std::wstring code=i18n::languageCode();for(auto& c:code)c=towupper(c);HDC sdc=dpi::getDC(h);auto of=SelectObject(sdc,boldFont);SIZE ts={};GetTextExtentPoint32W(sdc,code.c_str(),(int)code.size(),&ts);SelectObject(sdc,of);ReleaseDC(h,sdc);
            int w=std::max(88,(int)ts.cx+56);control(L"BUTTON",i18n::text(L"언어"),BS_OWNERDRAW|WS_TABSTOP,1054-w,12,w,34,82);control(L"BUTTON",i18n::text(L"알림"),BS_OWNERDRAW|WS_TABSTOP,1008-w,12,40,34,87);control(L"BUTTON",i18n::text(L"업데이트"),BS_OWNERDRAW|WS_TABSTOP,962-w,12,40,34,38);} // as wide as its code (ZH-CN, PT-BR), right edge fixed
        control(L"BUTTON",L"",BS_OWNERDRAW,1064,12,40,34,83);control(L"BUTTON",L"",BS_OWNERDRAW,1108,12,40,34,84);SetTimer(h,0xB21,33,nullptr);warmFonts(); /* the cup's steam and the waiting update arrow */
        // Sidebar footer, always the same four: 커피 한 잔 후원 · 설정 · 버그 제보 · 완전 종료. (The coffee icon used to appear a few
        // seconds after start and shift the others, which left half-drawn icons behind.)
        control(L"BUTTON",i18n::text(L"커피 한 잔 후원"),BS_OWNERDRAW|WS_TABSTOP,8,724,48,48,81);
        control(L"BUTTON",i18n::text(L"설정"),BS_OWNERDRAW|WS_TABSTOP,60,724,48,48,50);
        control(L"BUTTON",i18n::text(L"버그 제보"),BS_OWNERDRAW|WS_TABSTOP,112,724,48,48,74);
        control(L"BUTTON",i18n::text(L"완전 종료"),BS_OWNERDRAW|WS_TABSTOP,164,724,48,48,31);
        // (the four icons: 22 px from the sidebar's left, right and bottom edges alike)
        // 설정 > 문제 해결 (support_ui.h): restart as administrator, diagnostics file.
        control(L"BUTTON",i18n::text(L"관리자 권한으로 다시 실행"),BS_OWNERDRAW|WS_TABSTOP,518,606,320,40,73);
        control(L"BUTTON",i18n::text(L"진단 파일 만들기"),BS_OWNERDRAW|WS_TABSTOP,850,606,244,40,72);
        control(L"BUTTON",i18n::text(L"레이드 시작 알림"),BS_OWNERDRAW|WS_TABSTOP,694,358,205,256,63);
        control(L"BUTTON",i18n::text(L"비행기 탑승 알림"),BS_OWNERDRAW|WS_TABSTOP,915,358,205,256,64);
        {const wchar_t* names[]={L"휴대폰 알림",L"DLSS 5 적용",L"윈도우 최적화",L"PC 안정성"};const int ids[]={65,272,273,274};for(int i=0;i<4;i++)control(L"BUTTON",i18n::text(names[i]),BS_OWNERDRAW|WS_TABSTOP,252+i*221,630,205,126,ids[i]);} // feature tiles with their live state
        control(L"BUTTON",i18n::text(L"타르코프 도구"),BS_OWNERDRAW|WS_TABSTOP,714,592,188,44,67);
        control(L"BUTTON",i18n::text(L"배그 도구"),BS_OWNERDRAW|WS_TABSTOP,914,592,188,44,68);
        // 세부 설정 > ends at the panel's right edge and is as wide as its text; the "?" sits right before it (any language).
        {std::wstring more=i18n::text(L"세부 설정");HDC sdc=dpi::getDC(h);auto of=SelectObject(sdc,smallFont);SIZE ts={};GetTextExtentPoint32W(sdc,more.c_str(),(int)more.size(),&ts);SelectObject(sdc,of);ReleaseDC(h,sdc);
            int w=std::min(200,(int)ts.cx+30),x=656-w;control(L"BUTTON",more.c_str(),BS_OWNERDRAW|WS_TABSTOP,x,372,w,34,70);
            control(L"BUTTON",i18n::text(L"화면과 소리 도움말"),BS_OWNERDRAW|WS_TABSTOP,x-38,369,40,40,75);}
        control(L"BlueAshSlider",L"",WS_TABSTOP,274,456,382,40,62);
        control(L"BlueAshSlider",L"",WS_TABSTOP,274,554,382,40,61);
        control(L"BUTTON",i18n::text(L"모드 변경 단축키"),BS_OWNERDRAW|WS_TABSTOP,278,138,376,28,271);
        languageBox=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,278,232,816,520,60);SendMessageW(languageBox,0x1701/*CB_SETMINVISIBLE*/,13,0);
        for(auto name:{L"한국어",L"简体中文",L"日本語",L"English",L"Русский",L"Español",L"Português (Brasil)",L"Deutsch",L"Français",L"Italiano",L"Polski",L"Türkçe",L"繁體中文"})SendMessageW(languageBox,CB_ADDSTRING,0,(LPARAM)name);
        const wchar_t* codes[]={L"ko",L"zh-CN",L"ja",L"en",L"ru",L"es",L"pt-BR",L"de",L"fr",L"it",L"pl",L"tr",L"zh-TW"};int languageIndex=0;for(int i=0;i<13;i++)if(i18n::languageCode()==codes[i])languageIndex=i;SendMessageW(languageBox,CB_SETCURSEL,languageIndex,0);
        footerTooltips();selectMainPage(0);
        migrateRunName();if(!regString(runPath,runName).empty())saveString(runPath,runName,startupCommand());
        hotkeyEnabled=true;closeToTray=regString(configPath,L"CloseToTray")!=L"0";registerShortcut();updateStartupButton();
        // Tray: ash-white symbol (not applied yet / normal), cobalt symbol (FPS). Title bar: the cobalt symbol; Alt+Tab: the tile.
        for(int i=0;i<3;i++)icons[i]=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(i?101+i:102),IMAGE_ICON,32,32,LR_DEFAULTCOLOR);
        logoIcon=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),IMAGE_ICON,48,48,LR_DEFAULTCOLOR);
        appSmallIcon=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(105),IMAGE_ICON,16,16,LR_DEFAULTCOLOR);appLargeIcon=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),IMAGE_ICON,48,48,LR_DEFAULTCOLOR);
        taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");trayUpdate(true);
        try{nv.initialize();ready=true;}catch(const std::wstring& e){problem(e);}
        if(ready){restoreLeftScreen();screenOwed=GetFileAttributesW(screenMarkPath().c_str())!=INVALID_FILE_ATTRIBUTES;}
        if(nv.generic)statusNotice=i18n::text(L"NVIDIA가 아닌 그래픽카드: 밝기·대비·감마는 Windows로 조정합니다 (선명도·색조는 NVIDIA 전용)");
        BOOL dark=TRUE;DwmSetWindowAttribute(h,20,&dark,sizeof(dark));
        // Windows 11: rounded corners, a title bar in the window's own colour and a faint edge, so the frame reads as one
        // smooth piece (older Windows ignores these).
        {COLORREF caption=bg,title=RGB(214,222,238),edge=RGB(32,53,115);roundCorners(h);DwmSetWindowAttribute(h,35,&caption,sizeof(caption));DwmSetWindowAttribute(h,36,&title,sizeof(title));DwmSetWindowAttribute(h,34,&edge,sizeof(edge));}
        // Dark tray and context menus: uxtheme ordinal 135 (SetPreferredAppMode, ForceDark = 2; 1809 reads it as AllowDarkModeForApp)
        // and 136 (FlushMenuThemes), Windows 10 1809+; elsewhere menus stay light.
        if(HMODULE ux=LoadLibraryExW(L"uxtheme.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)){typedef int(WINAPI*AppMode)(int);typedef void(WINAPI*Flush)();
            FARPROC a=GetProcAddress(ux,MAKEINTRESOURCEA(135)),f=GetProcAddress(ux,MAKEINTRESOURCEA(136));AppMode setMode=nullptr;Flush flush=nullptr;memcpy(&setMode,&a,sizeof(a));memcpy(&flush,&f,sizeof(f));
            if(setMode){setMode(2);}if(flush){flush();}}
        SetTimer(h,1,1000,nullptr);std::thread(datapack::fetch).detach();stabcollect::recorder.start();stabui::checkAtStart();SetTimer(h,0xB2D,4000,nullptr); // the data pack (map pictures etc.), once
        if(companionEnabled()){openCompanion(true);}
        return 0;
    }
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);
        HDC mem=CreateCompatibleDC(dc);HBITMAP bitmap=CreateCompatibleBitmap(dc,r.right,r.bottom);auto old=SelectObject(mem,bitmap);
        if(!copyBackdrop(mem,r,{0,0})){FillRect(mem,&r,backgroundBrush);RECT side={0,0,220,r.bottom};FillRect(mem,&side,sidebarBrush);}
        if(!painting::drawLogo(mem,{26,36,76,86}))DrawIconEx(mem,26,36,logoIcon?logoIcon:icons[0],50,50,0,nullptr,DI_NORMAL);
        // The name with the version under it, right-aligned to the name (a new version shows as the ! on 업데이트).
        // Name and version as one block centred on the mark (36..86), the version ending a little past the name's last letter.
        {auto o=SelectObject(mem,titleFont);SIZE z{};GetTextExtentPoint32W(mem,L"BlueAsh",7,&z);SelectObject(mem,o);
        textAt(mem,L"BlueAsh",{90,30,214,66},titleFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE);
        textAt(mem,std::wstring(L"v")+appVersion,{90,64,std::min(214,(int)(90+z.cx+6)),82},captionFont,RGB(118,130,156),DT_RIGHT|DT_VCENTER|DT_SINGLELINE);}
        // The owner's PC runs the beta channel: every build there is a pre-release test, so say so in big amber letters on every page.
        if(betaChannel()&&ownerstat::on()){roundBox(mem,{16,592,204,708},RGB(52,36,8),RGB(255,186,82),16);
            textAt(mem,i18n::text(L"개발자용"),{24,600,196,634},titleFont,RGB(255,196,96),DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            int td=ownerstat::today,nw=ownerstat::unseen();wchar_t a[96],b[96];
            if(td<0)wcscpy(a,i18n::text(L"통계를 불러오는 중…"));else swprintf(a,96,i18n::text(L"오늘 접속 %d명"),td);
            swprintf(b,96,i18n::text(L"새 제보 %d개"),nw);
            textAt(mem,a,{24,638,196,664},captionFont,RGB(240,214,170),DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            textAt(mem,b,{24,668,196,694},captionFont,nw>0?RGB(255,140,130):RGB(200,170,120),DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
        else if(betaChannel()){roundBox(mem,{16,624,204,708},RGB(52,36,8),RGB(255,186,82),16);
            textAt(mem,i18n::text(L"개발자용"),{24,634,196,670},titleFont,RGB(255,196,96),DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            textAt(mem,i18n::text(L"배포 전 시험 빌드"),{24,670,196,698},captionFont,RGB(232,190,120),DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
        textAt(mem,pageTitle(),{252,30,904,78},headFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        textAt(mem,pageNote(),{253,84,mainPage==0&&updateReady?788:IsWindowVisible(GetDlgItem(h,49))?944:1120,112},font,muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        // The helper's pages (5, 8) are filled with the panel colour; this rounded panel frames them on the backdrop.
        if(mainPage==5||mainPage==8){roundBox(mem,pagePanel(),panel,panel,24);if(!embedSeen){paintSkeleton(mem);}}
        if(mainPage>1&&mainPage!=9)roundBox(mem,pagePanel(),panel,panel,24); /* by page, not pageWindow: this paints before the page window exists, and the panel's rim and round corners stayed missing */
        if(mainPage==0){
            // The mode now on leads, over the games it is for; the devices and the alerts sit under it as two plain lists.
            bool game=gameModeShown();if(!painting::hero(mem,heroRect,gameart::anchor[0]<.5f?gameart::get(0):nullptr,gameart::anchor[1]<.5f?gameart::get(1):nullptr,game,panel,line))roundBox(mem,heroRect,panel,line,24);
            textAt(mem,i18n::text(game?L"게임 모드":L"일반 모드"),{283,166,680,216},headFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
            textAt(mem,!lastProblem.empty()?lastProblem:!statusNotice.empty()?statusNotice:std::wstring(i18n::text(game?L"게임 플레이에 최적화된 설정입니다.":L"일상적인 사용에 최적화된 설정입니다.")),{284,218,700,242},font,!lastProblem.empty()?danger:!statusNotice.empty()?RGB(157,178,255):RGB(196,204,222),DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
            {const auto& now=active?appliedProfile:profiles[game?1:0];painting::glass(mem,{838,258,1104,326},20,168); // the numbers in force, on a plate over the picture
                std::wstring value[]={settings::gammaText(now.gamma),std::to_wstring(now.vibrance)+L"%",std::to_wstring(now.volume)+L"%"};const wchar_t* name[]={L"감마",L"선명도",L"볼륨"};
                for(int i=0;i<3;i++){int x=838+i*266/3,e=838+(i+1)*266/3;textAt(mem,value[i],{x+4,264,e-4,296},cardFont,RGB(255,255,255),DT_CENTER|DT_VCENTER|DT_SINGLELINE);textAt(mem,i18n::text(name[i]),{x+6,296,e-6,318},captionFont,RGB(196,204,222),DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}}
            roundBox(mem,{284,272,664,328},heroTrack,heroTrack,20);
            roundBox(mem,{252,358,678,614},panel,line,22);
            {RECT q={476,0,0,0};if(HWND help=GetDlgItem(h,75)){GetWindowRect(help,&q);MapWindowPoints(nullptr,h,(POINT*)&q,2);} // the title stops where the "?" starts
                textAt(mem,i18n::text(L"화면과 소리"),{276,372,std::max(330L,q.left+4),406},sectionFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
            HBRUSH separator=CreateSolidBrush(line);for(RECT divide:std::initializer_list<RECT>{{276,502,654,503}})painting::hairline(mem,divide,separator);DeleteObject(separator);
            textAt(mem,i18n::text(L"디스플레이"),{276,414,dashLabelRight,450},font,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
            textAt(mem,i18n::text(L"브라우저 볼륨"),{276,512,dashLabelRight,548},font,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        }else if(mainPage==1&&selectedGame==0){
            int d=tarkovSetup.issue?TarkovSetup::shift:0;featurePanel(mem,d,couponsOn()?5:4);
            if(!d){int y=couponsOn()?642:576;roundBox(mem,{252,y,1120,y+60},panel,line,24);textAt(mem,featureTitle(45),{278,y+10,460,y+50},boldFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}
        }else if(mainPage==1){
            featurePanel(mem,0);roundBox(mem,{252,582,1120,686},panel,line,24);glyph(mem,0xE946,{276,600,304,628},iconFont,RGB(190,200,222));
            textAt(mem,i18n::text(L"게임 창은 다른 창 뒤에 두세요."),{314,598,1094,630},boldFont,ink);
            textAt(mem,i18n::text(L"탑승 알림은 카운트다운을 읽습니다. 배그를 최소화하면 화면을 읽을 수 없습니다."),{314,634,1094,674},font,muted,DT_LEFT|DT_WORDBREAK);
        }else if(mainPage==9){
            roundBox(mem,{252,122,1120,292},panel,line,18);
            textAt(mem,i18n::text(L"언어"),{278,142,1094,176},boldFont,ink);
            textAt(mem,i18n::text(L"언어를 바꾸면 프로그램이 다시 시작됩니다. 기존 설정은 유지됩니다."),{278,180,1094,220},smallFont,muted,DT_LEFT|DT_WORDBREAK);
            roundBox(mem,{252,312,1120,486},panel,line,18);
            {HBRUSH separator=CreateSolidBrush(line);painting::hairline(mem,{278,398,1094,399},separator);DeleteObject(separator);}
            roundBox(mem,{252,508,1120,662},panel,line,18);
            textAt(mem,i18n::text(L"문제 해결"),{278,522,1094,552},sectionFont,ink);
            bool admin=adminMismatch();textAt(mem,admin?i18n::text(L"타르코프가 관리자 권한으로 실행 중이라 지도 키와 시세 클릭을 못 읽습니다. 관리자 권한으로 다시 실행하세요."):i18n::text(L"지도나 시세가 동작하지 않으면 왼쪽 아래 벌레 아이콘으로 알려 주세요."),{278,558,1094,600},smallFont,admin?danger:muted,DT_LEFT|DT_WORDBREAK);
        }
        BitBlt(dc,0,0,r.right,r.bottom,mem,0,0,SRCCOPY);
        SelectObject(mem,old);DeleteObject(bitmap);DeleteDC(mem);EndPaint(h,&ps);return 0;
    }
    case WM_ERASEBKGND:return 1;
    // Activated by the mouse or the taskbar: hide the keyboard focus outline until Tab or an arrow key is used.
    case WM_ACTIVATE:{LRESULT r=DefWindowProcW(h,msg,wp,lp);if(LOWORD(wp)!=WA_INACTIVE)SendMessageW(h,WM_CHANGEUISTATE,MAKEWPARAM(UIS_SET,UISF_HIDEFOCUS),0);return r;}
    case WM_CTLCOLORSTATIC:{
        HDC dc=(HDC)wp;SetTextColor(dc,(HWND)lp==modeLabel?ink:muted);
        bool footer=(HWND)lp==modeLabel||(HWND)lp==gammaLabel||(HWND)lp==audioLabel;SetBkColor(dc,footer?bg:panel);return staticBackground(dc,(HWND)lp,footer?backgroundBrush:panelBrush);
    }
    case WM_CTLCOLORLISTBOX:case WM_CTLCOLOREDIT:{HDC dc=(HDC)wp;SetTextColor(dc,ink);SetBkColor(dc,panel);return (LRESULT)panelBrush;}
    case WM_ENTERIDLE:if(wp==MSGF_MENU){trayMenuWindow((HWND)lp);}break;
    case WM_MEASUREITEM:if(((MEASUREITEMSTRUCT*)lp)->CtlType==ODT_MENU){trayMeasure((MEASUREITEMSTRUCT*)lp);return TRUE;}break;
    case WM_DRAWITEM:if(((DRAWITEMSTRUCT*)lp)->CtlType==ODT_MENU){trayDraw((DRAWITEMSTRUCT*)lp);return TRUE;}drawButton((DRAWITEMSTRUCT*)lp);return TRUE;
    case WM_COMMAND:{
        int id=LOWORD(wp);
        if(id==60&&HIWORD(wp)==CBN_SELCHANGE){
            const wchar_t* codes[]={L"ko",L"zh-CN",L"ja",L"en",L"ru",L"es",L"pt-BR",L"de",L"fr",L"it",L"pl",L"tr",L"zh-TW"};int choice=(int)SendMessageW(languageBox,CB_GETCURSEL,0,0);if(choice<0||choice>=13)return 0;
            std::wstring previous=i18n::languageCode();if(previous==codes[choice])return 0;
            auto resetChoice=[&](){for(int i=0;i<13;i++)if(previous==codes[i])SendMessageW(languageBox,CB_SETCURSEL,i,0);InvalidateRect(languageBox,nullptr,FALSE);};
            if(!saveString(configPath,L"Language",codes[choice])){resetChoice();problem(i18n::text(L"언어 설정을 저장하지 못했습니다."));return 0;}
            // Quit after the drop-down has finished its own notification (destroying it inside CBN_SELCHANGE could crash first).
            PostMessageW(h,WM_APP+179,0,(LPARAM)new std::wstring(previous));return 0;
        }
        if((id==10||id==11)&&HIWORD(wp)==CBN_SELCHANGE){
            // Changing target is allowed only outside FPS mode.
            if(active&&!fps){active=false;gammaTouched=false;setText(modeLabel,i18n::text(L"대상 변경 · 모드를 선택하세요"));setText(gammaLabel,i18n::text(L"선택한 대상에 적용하려면 모드 버튼을 누르세요."));setText(audioLabel,i18n::text(L"볼륨 자동 적용 대기"));statusNotice=i18n::text(L"선택한 대상에 적용하려면 모드 버튼을 누르세요.");trayUpdate();InvalidateRect(GetDlgItem(h,1),nullptr,TRUE);refreshStatus();}
            if(id==10){displayAway=false;}saveSettings();return 0;
        }
        if(HIWORD(wp)==BN_CLICKED){
            if(id==1||id==2){if(!changeMode(id==2))showWindow();}
            else if(id==50){selectMainPage(9);showWindow();}
            else if(id==72)writeDiagnostics();else if(id==73)restartAsAdmin();else if(id==74)openPage(feedbackProc,L"BlueAshFeedback",10);else if(id==81)openPage(donateProc,L"BlueAshDonate",12);else if(id==86)openPage(dlssui::proc,L"BlueAshDlss",14);else if(id==88)openPage(dlssui::proc,L"BlueAshOpt",15);else if(id==89)openPage(stabui::proc,L"BlueAshStability",17);else if(id==79){selectedGame=1;if(aimLabNew()){saveString(configPath,L"AimLabSeen",L"1");aimLabSeen=1;for(int b:{41,43,79})InvalidateRect(GetDlgItem(h,b),nullptr,FALSE);}openPage(aimui::proc,L"BlueAshAimLab",18);}
            else if(id==83)ShowWindow(h,SW_MINIMIZE);else if(id==85)ShowWindow(h,IsZoomed(h)?SW_RESTORE:SW_MAXIMIZE);else if(id==84)PostMessageW(h,WM_CLOSE,0,0);
            else if(id==82)showLanguageMenu();else if(id==87){noticeBellAt=GetTickCount64();SetTimer(h,0xB1E,16,nullptr);InvalidateRect(GetDlgItem(h,87),nullptr,FALSE);showMaintenanceMenu();}
            else if((id==63||id==64)&&onCardGear(GetDlgItem(win,id),true))SendMessageW(h,WM_COMMAND,id==63?133:147,0); // the gear on the card: its settings page
            else if(id==63){toggleFeature(33);InvalidateRect(GetDlgItem(win,63),nullptr,TRUE);}
            else if(id==64){pubgJoin.toggle();InvalidateRect(GetDlgItem(win,64),nullptr,TRUE);}
            else if(id==65)openEmbeddedPage(5);
            else if(id==147){selectedGame=1;openPage(pubgPageProc,L"BlueAshPubg",11);}
            else if(id==148){selectedGame=1;openPage(pubgMapPageProc,L"BlueAshPubgMap",13);}
            else if(id==45){openPage(modui::proc,L"BlueAshMods",16);}
            else if(id==92){selectedGame=0;openPage(couponui::proc,L"BlueAshCoupons",20);}
            else if(id==75){showHelp(id);InvalidateRect(GetDlgItem(win,75),nullptr,TRUE);}
            else if(id==67||id==68){selectMainPage(1,id==68?1:0);}
            else if(id==70){modeTab=0;openPage(editorProc,L"ModeSwitchProfiles",2);}
            else if(id==20)toggleStartup();
            else if(id==21){closeToTray=!closeToTray;if(!saveString(configPath,L"CloseToTray",closeToTray?L"1":L"0"))problem(i18n::text(L"설정을 저장하지 못했습니다."));InvalidateRect(GetDlgItem(h,21),nullptr,TRUE);InvalidateRect(h,nullptr,FALSE);}
            else if(id==40||id==41){selectMainPage(id==41?1:0);showWindow();}
            else if(id>=271&&id<=274)SendMessageW(h,WM_COMMAND,id==271?34:id==272?86:id==273?88:89,0); // the shortcut line and the feature tiles
            else if(id==42||id==43)selectMainPage(1,id==43?1:0);
            else if(id==30)showWindow();else if(id==31){if(lp&&(HWND)lp==GetDlgItem(win,31))confirmQuit();else quit();}else if(id==32){modeTab=0;openPage(editorProc,L"ModeSwitchProfiles",2);}else if(id==33||id==37||id==39)toggleFeature(id);else if(id==133){raidWatch.discoverMissing();openPage(raidProc,L"ModeSwitchRaid",6);}else if(id==137)openPage(priceProc,L"ModeSwitchPrice",7);else if(id==139)openEmbeddedPage(8);else if(id==49)selectMainPage(1);else if(id>=95&&id<=97)openSite(id-95);else if(id==34){modeTab=1;openPage(shortcutProc,L"ModeSwitchHotkey",2);}else if(id==47){pubgJoin.toggle();InvalidateRect(GetDlgItem(win,47),nullptr,TRUE);}
            else if(id==93){selectedGame=1;if(soundNew()){saveString(configPath,L"SoundBoostSeen",L"1");soundSeen=1;for(int b:{41,43,93})InvalidateRect(GetDlgItem(h,b),nullptr,FALSE);}openPage(soundPageProc,L"BlueAshSound",19);}else if(id==94)tarkovSetup.fix();else if(id==99){openPage(updateProc,L"ModeSwitchUpdate",4);if(updateWatch.page)PostMessageW(updateWatch.page,WM_COMMAND,212,0);}else if(id==48){pubgMap.toggleSetting();InvalidateRect(GetDlgItem(win,48),nullptr,TRUE);}else if(id==38)openPage(updateProc,L"ModeSwitchUpdate",4);else if(id==44)openEmbeddedPage(5);else if(id==46)openCompanionPage(L"hideout");else if(id==98)openCompanionPage(L"mapview");
        }return 0;
    }
    case WM_APP+178:updateWatch.done((UpdateInfo*)lp);updateVersion=updateWatch.info.version;ShowWindow(GetDlgItem(h,99),mainPage==0&&updateReady?SW_SHOW:SW_HIDE);InvalidateRect(h,nullptr,FALSE);return 0;
    case WM_APP+206:updateWatch.historyDone((std::vector<PatchEntry>*)lp);return 0;
    case WM_APP+207:localai::fetchForHelper();return 0;
    case WM_APP+208:tarkovScreen.setEnabled(true);return 0; /* the map's fullscreen banner: switch Tarkov to borderless once it closes */
    case WM_APP+179:{std::unique_ptr<std::wstring> held((std::wstring*)lp);languageToSettings=wp==0;/* wp 1: picked in the top-right language list */std::wstring previous=*held;const wchar_t* codes[]={L"ko",L"zh-CN",L"ja",L"en",L"ru",L"es",L"pt-BR",L"de",L"fr",L"it",L"pl",L"tr",L"zh-TW"};
        auto resetChoice=[&](){for(int i=0;i<13;i++)if(previous==codes[i])SendMessageW(languageBox,CB_SETCURSEL,i,0);InvalidateRect(languageBox,nullptr,FALSE);};
        languageRestart=true;quit();if(IsWindow(h)){languageRestart=false;bool restored=saveString(configPath,L"Language",previous);if(restored)resetChoice();problem(i18n::text(restored?L"프로그램을 종료하지 못해 언어 변경을 취소했습니다.":L"이전 언어 설정을 복원하지 못했습니다. 다음 실행에서는 새로 선택한 언어가 적용됩니다."));}return 0;
        return 0;}
    case WM_APP+250:soundboost::rec::toastFor(wp,lp);return 0; // 녹음 (Home): started / saved / failed
    case WM_APP+177:if(editor)DestroyWindow(editor); /* the updater or a newer copy takes over: close even if the screen cannot be put back (quit() stayed open and the update stopped) */
        mono::off();if(fps&&gammaTouched)changeMode(false);DestroyWindow(win);return 0;
    case WM_HOTKEY:if(wp==5){mono::toggle();return 0;}if(wp==4){recoilcap::toggle();return 0;}if(wp==2){if(GetTickCount64()>=priceWatch.ignoreUntil)priceWatch.toggle();return 0;}if(wp==1&&!editor){if(recoilcap::takes()||aimui::takeHotkey())return 0;if(!changeMode(!fps))showWindow();}return 0;
    case trayMessage:
        if(lp==WM_LBUTTONDBLCLK)showWindow();
        else if(lp==NIN_BALLOONUSERCLICK&&balloonAdminAt&&GetTickCount64()-balloonAdminAt<60000){balloonAdminAt=0;elevateWithPrompt(true);}
        else if(lp==NIN_BALLOONUSERCLICK&&priceWatch.balloonOcrAt&&GetTickCount64()-priceWatch.balloonOcrAt<60000){priceWatch.balloonOcrAt=0;priceWatch.installOcr();}
        else if(lp==NIN_BALLOONUSERCLICK&&balloonUpdateAt&&GetTickCount64()-balloonUpdateAt<60000){balloonUpdateAt=0;openPage(updateProc,L"ModeSwitchUpdate",4);}
        else if(lp==NIN_BALLOONUSERCLICK&&balloonReplyAt&&GetTickCount64()-balloonReplyAt<120000){balloonReplyAt=0;openChat();}
        else if(lp==NIN_BALLOONUSERCLICK&&balloonStabilityAt&&GetTickCount64()-balloonStabilityAt<120000){balloonStabilityAt=0;ShowWindow(win,SW_SHOW);SetForegroundWindow(win);openPage(stabui::proc,L"BlueAshStability",17);}
        else if(lp==WM_RBUTTONUP||lp==WM_CONTEXTMENU)trayMenu();
        return 0;
    case WM_PARENTNOTIFY:if(LOWORD(wp)==WM_DESTROY&&pageWindow&&(HWND)lp==pageWindow){pageWindow=nullptr;selectMainPage(mainPage==10?9:mainPage==12||mainPage==14||mainPage==15||mainPage==17||mainPage==18?0:mainPage>=6?1:0);}return 0;
    // Stability Guard: a power loss / blue screen found at start (230) or a crash Windows just recorded (232) -> the warning window.
    case WM_APP+230:{std::unique_ptr<stability::Incident> c((stability::Incident*)lp);stabui::showAlert(*c);return 0;}
    case WM_APP+233:gameart::arrived((int)wp);return 0; // a game cover finished downloading
    case WM_APP+254:if(wp)problem(i18n::text(L"최적화 모드가 바꾼 설정을 되돌리지 못했습니다."));else if(lp>0)problem(i18n::text(L"최적화 모드의 일부 설정을 바꾸지 못했습니다."));return 0; // dlssui::optStart
    case WM_APP+253:{std::unique_ptr<gpulink::Link> l((gpulink::Link*)lp);gpucard::answer(*l);return 0;}
    case WM_APP+252:for(int id:{65,274})InvalidateRect(GetDlgItem(h,id),nullptr,FALSE);return 0; // phone link / 30-day problems known: their tiles
    case WM_APP+251:phoneGame.afkResult(wp!=0);return 0; // Tarkov closed while the PC was idle: crash or idle disconnect (phone_game.h)
    case WM_APP+240:ownerstat::arrived();return 0; // the owner PC's user count / report number arrived
    case WM_LBUTTONDOWN:if(betaChannel()&&ownerstat::on()){POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};RECT card={16,592,204,708};if(PtInRect(&card,p)){ownerstat::open();return 0;}}break;
    case WM_APP+232:stabui::recorded((stability::Event*)lp);return 0;
    case WM_APP+182:raidWatch.deployed((unsigned)wp,(int)lp);return 0;
    case WM_APP+183:donateWatch.remember(wp);return 0;
    case WM_APP+184:maintenanceDone((int)(wp&255)-1,(int)lp,(int)(wp>>8)-1);return 0;
    case WM_APP+187:{std::unique_ptr<std::wstring> t((std::wstring*)lp);replyArrived(*t);return 0;}
    case WM_APP+185:{std::unique_ptr<std::vector<gameswitch::Row>> r((std::vector<gameswitch::Row>*)lp);gameswitch::rows=*r;std::atomic_store(&gameswitch::published,std::make_shared<const std::vector<gameswitch::Row>>(*r));gameswitch::scanned=true;gameswitch::scanning=false;gameswitch::setDirs();
        if(IsWindow(gameswitch::notify)&&GetDlgItem(gameswitch::notify,60)){addGameRows(gameswitch::notify);}return 0;}
    case WM_APP+186:{std::unique_ptr<std::wstring> id((std::wstring*)lp);gameswitch::changed(*id);return 0;}
    case WM_TIMER:if(wp==0xB2D){KillTimer(h,wp);displaysChanged();gpucard::look();return 0;}if(wp==0xB2E){KillTimer(h,wp);settleScreen();return 0;}if(wp==0xB1F){if(IsWindowVisible(h)&&!IsIconic(h))InvalidateRect(GetDlgItem(h,87),nullptr,FALSE);return 0;}if(wp==0xB21){if(IsWindowVisible(h)&&!IsIconic(h)&&!pubggame::foreground(pubggame::gamePid())&&!(tarkovPid&&pubggame::foreground(tarkovPid))){ /* no steam behind a game */InvalidateRect(GetDlgItem(h,81),nullptr,FALSE);if(updateReady)InvalidateRect(GetDlgItem(h,38),nullptr,FALSE);}return 0;}if(wp==0xB1E){if(GetTickCount64()-noticeBellAt>=1050){KillTimer(h,0xB1E);noticeBellAt=0;}InvalidateRect(GetDlgItem(h,87),nullptr,FALSE);return 0;}if(wp==0xB22){KillTimer(h,0xB22);if(nv.generic&&fps&&screenChanged){try{nv.apply(activeDisplay,appliedProfile);}catch(const std::wstring& e){problem(e);}}return 0;}if(wp==77){pubgMap.fast();return 0;}if(wp==76){if(raidWatch.context.phase=="loading")raidWatch.poll();else KillTimer(h,76);return 0;}if(wp==0xB1C){switchTick();return 0;}if(wp==0xB1D){motionTick();return 0;}if(wp==80){if(embedSeen||(mainPage!=5&&mainPage!=8)){KillTimer(h,80);}else{RECT sk=skeletonArea();InvalidateRect(h,&sk,FALSE);}return 0;}if(wp==79){updateWatch.tick();return 0;}if(wp==78){if(mainPage==5||mainPage==8){HWND d=embeddedWindow(mainPage);if(d&&IsWindowVisible(d)){embedSeen=true;if(GetParent(d)==embedHost){RECT hc;(GetClientRect)(embedHost,&hc);(SetWindowPos)(d,nullptr,0,0,hc.right,hc.bottom,SWP_NOZORDER|SWP_NOACTIVATE);}else{moveChild(d,embedBox(mainPage),win);}}else if(embedSeen)selectMainPage(mainPage==8?1:0);}return 0;}pollCompanion();recoilcap::poll(h);livecap::poll();updateWatch.poll();ownerstat::poll();srcask::poll();maintenancePoll();tarkovScreen.poll();tarkovKeys.poll();priceWatch.poll();pollAdmin();tarkovSetup.poll();pubgJoin.poll();boardWatch.poll();phoneGame.poll();reportGames();donateWatch.poll();pubgMap.poll();soundboost::poll();raidWatch.poll();if(raidWatch.context.phase=="loading")SetTimer(h,76,150,nullptr); /* raid loading: read the log every 0.15 s so GameStarted (and the exit-list read it starts) is not up to 1 s late */serverBadge.poll(raidWatch.context);gameCheck.poll();refreshStatus();{static unsigned tick=0;if(++tick%3==0&&!aiStarted()){seedNormalVolume();audioUpdate();} /* a test build or an AI-started copy reads another registry: it must not touch the user's browser volume */}if(!trayPresent)trayUpdate(true);return 0;
    case WM_CLOSE:if(closeToTray)hideToTray();else quit();return 0;
    // Minimize goes to the taskbar like any window; only X (WM_CLOSE) hides to the tray.
    case WM_MOVE:chatFollow(false);break;
    case WM_SHOWWINDOW:if(!wp)chatFollow(true);break;
    case WM_SIZE:if(wp!=SIZE_MINIMIZED){roundCorners(h);placeContent();if(HWND m=GetDlgItem(h,85))InvalidateRect(m,nullptr,FALSE);}return 0;
    case WM_GETMINMAXINFO:((MINMAXINFO*)lp)->ptMinTrackSize={1160,780};((MINMAXINFO*)lp)->ptMaxTrackSize={1160,780};return 0; // fixed design size (resizing and maximize removed: more bugs than use)
    // No Windows title bar: the client covers the whole window (the frame style stays for the taskbar, Snap and the shadow).
    // Maximized, Windows puts the frame past the screen edge: keep the client on the screen.
    case WM_NCCALCSIZE:if(wp){if(IsZoomed(h)){auto* n=(NCCALCSIZE_PARAMS*)lp;int fx=GetSystemMetrics(SM_CXFRAME)+GetSystemMetrics(SM_CXPADDEDBORDER),fy=GetSystemMetrics(SM_CYFRAME)+GetSystemMetrics(SM_CXPADDEDBORDER);InflateRect(&n->rgrc[0],-fx,-fy);}return 0;}break;
    case WM_NCACTIVATE:return DefWindowProcW(h,msg,wp,-1); // no title bar repaint on (de)activation
    // Drag the window by the top strip and the logo (controls there take their own clicks).
    case WM_NCHITTEST:{POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};ScreenToClient(h,&p);
        if(p.y>=0&&(p.y<50||(p.x<220&&p.y<104))){return HTCAPTION;}return HTCLIENT;}
    // Without an NVIDIA driver the values live only in the Windows gamma ramp, which Windows resets when the display changes
    // or wakes up: put game mode's values on again once it has settled.
    case WM_DISPLAYCHANGE:case WM_POWERBROADCAST:if(msg==WM_DISPLAYCHANGE)SetTimer(h,0xB2D,3000,nullptr); /* a cable was moved */ if(nv.generic&&fps&&screenChanged&&(msg==WM_DISPLAYCHANGE||wp==PBT_APMRESUMEAUTOMATIC))SetTimer(h,0xB22,1500,nullptr);break;
    case WM_QUERYENDSESSION:
        if(fps&&gammaTouched)changeMode(false);
        return TRUE;
    // Windows is shutting down: no WM_DESTROY comes. PUBG's own volume back now, or Windows keeps the ducked one for its next start.
    case WM_ENDSESSION:if(wp)soundboost::shutdown();return 0;
    case WM_DESTROY:{soundboost::shutdown(); /* fade out, PUBG unmuted */stabui::unwatch();stabcollect::recorder.stop();dlssui::optQuit(); /* 최적화 모드: every changed Windows setting goes back when BlueAsh closes */
        if(recoilcap::state==recoilcap::Recording){recoilcap::finish();}livecap::stop();raidWatch.capture.stop();stopCompanion();priceWatch.stop();UnregisterHotKey(h,2);boardWatch.capture.stop();pubgMap.close();pubgMap.overlay.destroy();KillTimer(h,77);KillTimer(h,78);KillTimer(h,79);PlaySoundW(nullptr,nullptr,0);KillTimer(h,1);UnregisterHotKey(h,1);NOTIFYICONDATAW data={};data.cbSize=sizeof(data);data.hWnd=h;data.uID=1;Shell_NotifyIconW(NIM_DELETE,&data);
        if(updaterProcess){CloseHandle(updaterProcess);updaterProcess=nullptr;}PostQuitMessage(0);return 0;
    }
    }return DefWindowProcW(h,msg,wp,lp);
}
std::wstring crashPath(){wchar_t d[MAX_PATH]={};SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,d);return std::wstring(d)+dataSub()+L"\\crash.log";}
// A crash leaves one line (code, module+offset, version) in crash.log; the next start sends it as an anonymous problem
// report (only with 익명 사용 통계 on, like every report) so real crashes can be found and fixed.
LONG WINAPI crashFilter(EXCEPTION_POINTERS* e){
    wchar_t mod[MAX_PATH]=L"?";HMODULE m=nullptr;void* at=e&&e->ExceptionRecord?e->ExceptionRecord->ExceptionAddress:nullptr;
    if(at&&GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)at,&m))GetModuleFileNameW(m,mod,MAX_PATH);
    const wchar_t* name=wcsrchr(mod,L'\\');name=name?name+1:mod;
    wchar_t line[400];swprintf(line,400,L"%ls 0x%08lX %ls+0x%llX",appVersion,e&&e->ExceptionRecord?e->ExceptionRecord->ExceptionCode:0,name,(unsigned long long)((char*)at-(char*)m));
    // The filter runs on the crashing thread: the first frames inside BlueAsh.exe show where it came from (a C++ throw
    // 0x20474343 is raised in KERNELBASE, so the address above alone says nothing). Builds keep symbols: nm decodes these.
    {void* frames[48];USHORT n=RtlCaptureStackBackTrace(0,48,frames,nullptr);HMODULE self=GetModuleHandleW(nullptr);int shown=0;
     for(USHORT i=0;i<n&&shown<6;i++){HMODULE fm=nullptr;if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)frames[i],&fm)&&fm==self&&(void*)crashFilter!=frames[i]){
        size_t len=wcslen(line);if(len>360)break;swprintf(line+len,400-len,L"%ls+0x%llX",shown?L" ":L" @ ",(unsigned long long)((char*)frames[i]-(char*)self));shown++;}}}
    HANDLE f=CreateFileW(crashPath().c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f!=INVALID_HANDLE_VALUE){DWORD n=0;WriteFile(f,line,(DWORD)(wcslen(line)*sizeof(wchar_t)),&n,nullptr);CloseHandle(f);}
    return EXCEPTION_CONTINUE_SEARCH;}
void sendLastCrash(){std::wstring p=crashPath();HANDLE f=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);if(f==INVALID_HANDLE_VALUE)return;
    wchar_t b[401]={};DWORD n=0;ReadFile(f,b,400*sizeof(wchar_t),&n,nullptr);CloseHandle(f);MoveFileExW(p.c_str(),(p+L".sent").c_str(),MOVEFILE_REPLACE_EXISTING);if(b[0])reportProblem(L"app-crash",b);}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR command,int show){dpi::init();SetUnhandledExceptionFilter(crashFilter);
    // Release check (support_ui.h selfTest): no window, no mutex, the running copy is left alone.
    if(const wchar_t* t=wcsstr(command,L"--selftest ")){i18n::setLanguage(regString(configPath,L"Language"));return selfTest(t+11);}
    // Uninstall (installer/BlueAsh.iss): put back every game file BlueAsh changed for DLSS 5. No window.
    if(wcsstr(command,L"--dlss-restore-all"))return dlssui::restoreAll();
    if(wcsstr(command,L"--sound-restore")){CoInitializeEx(nullptr,COINIT_MULTITHREADED);soundboost::restoreMark();return 0;} // the uninstaller: PUBG unmuted if a crash left it muted
    // The uninstaller: one anonymous "removed" count with the last thing used (phone_game.h lastFeature), only with usage stats on.
#ifdef BLUEASH_TT
    if(wcsstr(command,L"--ask-test")){if(auto e=getenv("BLUEASH_TT_PICK"))unask::pick=atoi(e);painting::initialize();panelBrush=CreateSolidBrush(panel);return unask::ask().size();} /* test copy: the uninstall card alone, nothing sent */
#endif
    if(wcsstr(command,L"--report-uninstall")){if(usageStats()&&regString(configPath,L"InstallId").size()==32){auto l=regString(configPath,L"LastFeature");size_t bar=l.find(L'|');
        std::wstring f=l.substr(0,bar),d=bar==std::wstring::npos?L"":l.substr(bar+1);
        // the uninstaller's optional question: reason=ban|broken|antivirus|unneeded|other (the relay checks the word)
        std::wstring why;if(const wchar_t* r=wcsstr(command,L"reason=")){for(r+=7;*r>=L'a'&&*r<=L'z'&&why.size()<16;++r)why+=*r;}
        else if(!wcsstr(command,L"--silent")){ /* the card needs the app's font, GDI+ and panel colour, set up further down for a normal start */
            HMODULE self=GetModuleHandleW(nullptr);int loaded=0;for(int id:{401,402}){HRSRC res=FindResourceW(self,MAKEINTRESOURCEW(id),RT_RCDATA);if(!res)continue;DWORD size=SizeofResource(self,res);void* data=LockResource(LoadResource(self,res));DWORD count=0;if(data&&size&&AddFontMemResourceEx(data,size,nullptr,&count)&&count)loaded++;}i18n::customFont=loaded==2;
            painting::initialize();panelBrush=CreateSolidBrush(panel);why=unask::ask();}
        relayRequest(L"GET",L"/usage/uninstall?id="+installId()+L"&v="+appVersion+L"&last="+urlPart(f)+L"&d="+urlPart(d)+(why.empty()?L"":L"&r="+why),std::string(),nullptr,6000);}return 0;}
    startHidden=wcsstr(command,L"--tray")!=nullptr;
    // Restarted as administrator (support_ui.h): let the old copy close first.
    if(const wchar_t* r=wcsstr(command,L"--replace ")){if(HANDLE old=OpenProcess(SYNCHRONIZE,FALSE,wcstoul(r+10,nullptr,10))){WaitForSingleObject(old,15000);CloseHandle(old);}}
    // Started elevated to follow Tarkov (support_ui.h): close the running copy, then take its place.
    bool takeover=wcsstr(command,L"--takeover")!=nullptr;
    if(takeover){HWND old=FindWindowW(L"ModeSwitch",nullptr);DWORD pid=0;
        if(old&&GetWindowThreadProcessId(old,&pid)&&pid!=GetCurrentProcessId()){PostMessageW(old,WM_APP+177,0,0);if(HANDLE p=OpenProcess(SYNCHRONIZE,FALSE,pid)){WaitForSingleObject(p,15000);CloseHandle(p);}}}
    // No language saved yet: a new install starts in English (the language pill switches it); a PC that already had
    // BlueAsh (settings there, no choice saved) keeps Korean as before. Either way the choice is saved now.
    {std::wstring lang=regString(configPath,L"Language");if(lang.empty()){bool earlier=false;for(const wchar_t* k:{L"InstallId",L"ProfilesV2",L"ProfilesV1",L"Display",L"Browser"})if(!regString(configPath,k).empty())earlier=true;
        lang=earlier?L"ko":L"en";saveString(configPath,L"Language",lang);}i18n::setLanguage(lang);}
    // 2.9.0 renamed ModePulse to BlueAsh. An install a 2.8.x updater refreshed still starts as ModePulse.exe:
    // rename the file to BlueAsh.exe and start that (it rewrites the autostart entry with its own path).
    {std::wstring self=executable();size_t cut=self.find_last_of(L"\\/");std::wstring dir=self.substr(0,cut+1),target=dir+L"BlueAsh.exe";
        if(_wcsicmp(self.substr(cut+1).c_str(),L"ModePulse.exe")==0&&GetFileAttributesW(target.c_str())==INVALID_FILE_ATTRIBUTES&&MoveFileW(self.c_str(),target.c_str())){
            STARTUPINFOW si={};si.cb=sizeof(si);PROCESS_INFORMATION pi={};std::wstring line=L"\""+target+L"\" "+command;
            if(CreateProcessW(target.c_str(),&line[0],nullptr,nullptr,FALSE,0,nullptr,dir.c_str(),&si,&pi)){CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return 0;}}}
    HANDLE mutex=CreateMutexW(nullptr,TRUE,L"Local\\ModeSwitch-DisplayAudio-v1");
    // Held by a BlueAsh running as administrator: this normal copy may only wait on it, not own it (it exited with code 1
    // here, and the updater took that for "the new version does not start").
    if(!mutex&&GetLastError()==ERROR_ACCESS_DENIED){mutex=OpenMutexW(SYNCHRONIZE,FALSE,L"Local\\ModeSwitch-DisplayAudio-v1");if(mutex)SetLastError(ERROR_ALREADY_EXISTS);}
    if(!mutex)return 1;
    // An older copy still running (another install folder, or an older version left in the tray) used to stop the new one
    // with a message box: the updater then saw no new window and rolled the update back. Ask it to close, then take over.
    if(GetLastError()==ERROR_ALREADY_EXISTS){HWND older=FindWindowW(L"ModeSwitch",nullptr);wchar_t t[128]={};if(older)GetWindowTextW(older,t,128);
        auto ver=[](const wchar_t* x){unsigned a=0,b=0,c=0;swscanf(x,L"BlueAsh %u.%u.%u",&a,&b,&c);return (a<<20)|(b<<10)|c;};
        if(older&&ver(t)&&ver(t)<ver(L"BlueAsh 2.38.4")){DWORD pid=0;GetWindowThreadProcessId(older,&pid);PostMessageW(older,WM_APP+177,0,0);
            if(HANDLE p=pid?OpenProcess(SYNCHRONIZE,FALSE,pid):nullptr){WaitForSingleObject(p,15000);CloseHandle(p);}
            DWORD w=WaitForSingleObject(mutex,5000);if(w==WAIT_OBJECT_0||w==WAIT_ABANDONED)SetLastError(0);else SetLastError(ERROR_ALREADY_EXISTS);}}
    if(GetLastError()==ERROR_ALREADY_EXISTS){
        HWND existing=FindWindowW(L"ModeSwitch",nullptr);
        if(existing&&!startHidden){
            wchar_t title[128]={};GetWindowTextW(existing,title,128);
            if(std::wstring(title)!=L"BlueAsh 2.38.4")MessageBoxW(nullptr,i18n::text(L"이전 버전이 트레이에서 실행 중입니다. 이전 프로그램을 완전 종료한 뒤 BlueAsh.exe를 다시 실행하세요."),i18n::text(L"BlueAsh · 이전 버전 실행 중"),MB_OK|MB_ICONINFORMATION);
            else{ShowWindow(existing,SW_RESTORE);SetForegroundWindow(existing);}
        }
        CloseHandle(mutex);return 0;
    }
    datadir::relocate(); // the only BlueAsh now: the old ModeSwitch data folder becomes BlueAsh (see data_dir.h)
    HRESULT co=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(co)){CloseHandle(mutex);return 1;}
    // The UI font (resources 401/402, Pretendard): private to this process, so nothing is installed on the PC.
    {HMODULE self=GetModuleHandleW(nullptr);int loaded=0;for(int id:{401,402}){HRSRC res=FindResourceW(self,MAKEINTRESOURCEW(id),RT_RCDATA);if(!res)continue;DWORD size=SizeofResource(self,res);void* data=LockResource(LoadResource(self,res));DWORD count=0;if(data&&size&&AddFontMemResourceEx(data,size,nullptr,&count)&&count)loaded++;}i18n::customFont=loaded==2;}
    painting::initialize();backgroundBrush=carbonBrush();sidebarBrush=CreateSolidBrush(sideFill);panelBrush=CreateSolidBrush(panel);rowBrush=CreateSolidBrush(rowFill);
    WNDCLASSW wc={};wc.lpfnWndProc=proc;wc.hInstance=instance;wc.lpszClassName=L"ModeSwitch";
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));wc.hbrBackground=nullptr; /* no fill: Windows painted the resized window with it (a navy flash) before the first paint; WM_PAINT draws everything */
    RegisterClassW(&wc);
    DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_THICKFRAME|WS_CLIPCHILDREN;
    RECT bounds={0,0,1160,780}; // the client is the whole window (WM_NCCALCSIZE)
    HWND h=CreateWindowW(wc.lpszClassName,L"BlueAsh 2.38.4",style,CW_USEDEFAULT,CW_USEDEFAULT,bounds.right-bounds.left,bounds.bottom-bounds.top,nullptr,nullptr,instance,nullptr);
    if(!h){painting::shutdown();CoUninitialize();CloseHandle(mutex);return 1;}
    ChangeWindowMessageFilterEx(h,WM_APP+177,MSGFLT_ALLOW,nullptr); // the updater runs as the normal user even when BlueAsh is elevated: let its "please close" through
    {MARGINS shadow={0,0,0,1};DwmExtendFrameIntoClientArea(h,&shadow);SetWindowPos(h,nullptr,0,0,0,0,SWP_FRAMECHANGED|SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);} // keep the shadow without a frame
    if(wcsstr(command,L"--settings")){startHidden=false;selectMainPage(9);} // back from a language change
    std::thread(removeElevatedTask).detach(); // an administrator task left by 2.23.0 or older
    if(selfElevated()){
        if(takeover){balloon::show(i18n::text(L"관리자 권한으로 전환했습니다"),i18n::text(L"타르코프가 관리자 권한으로 실행 중이라 BlueAsh도 관리자 권한으로 바꿨습니다. 지도와 시세를 그대로 쓰면 됩니다."),L"");}}
    if(!startHidden||!trayPresent||!ready)ShowWindow(h,show);
    MSG m;while(GetMessageW(&m,nullptr,0,0)>0){SLOW("msg",m.message,(unsigned)m.wParam);if(capturePriceKey(m))continue;
        // Esc and Enter on the main window itself must not reach IsDialogMessage: it turns them into IDCANCEL (2) and
        // IDOK (1), which are the 게임 모드 / 일반 모드 cards, so Esc switched to game mode. Enter presses the focused button;
        // both keys still reach drop-downs and other controls normally. (Pages handle their own Esc/Enter first.)
        if((m.message==WM_KEYDOWN||m.message==WM_CHAR)&&(m.wParam==VK_ESCAPE||m.wParam==VK_RETURN)&&(m.hwnd==h||(GetParent(m.hwnd)==h&&m.hwnd!=pageWindow))){
            wchar_t cls[16]={};GetClassNameW(m.hwnd,cls,16);
            if(m.message==WM_KEYDOWN&&m.wParam==VK_RETURN&&!_wcsicmp(cls,L"Button")&&IsWindowEnabled(m.hwnd)){SendMessageW(h,WM_COMMAND,MAKEWPARAM(GetDlgCtrlID(m.hwnd),BN_CLICKED),(LPARAM)m.hwnd);continue;}
            if(m.hwnd==h||!_wcsicmp(cls,L"Button")){continue;}TranslateMessage(&m);DispatchMessageW(&m);continue;}
        if(!(editor&&IsDialogMessageW(editor,&m))&&!(pageWindow&&IsChild(pageWindow,m.hwnd)&&IsDialogMessageW(pageWindow,&m))&&!IsDialogMessageW(h,&m)){TranslateMessage(&m);DispatchMessageW(&m);}}
    for(HICON icon:icons)if(icon)DestroyIcon(icon);
    for(HICON icon:{logoIcon,appSmallIcon,appLargeIcon})if(icon)DestroyIcon(icon);
    DeleteObject(font);DeleteObject(smallFont);DeleteObject(titleFont);DeleteObject(cardFont);DeleteObject(sectionFont);DeleteObject(tileFont);DeleteObject(footFont);DeleteObject(footSmall);DeleteObject(smallBold);DeleteObject(captionFont);for(auto& item:carbonBrushes)DeleteObject(item.second);DeleteObject(sidebarBrush);DeleteObject(panelBrush);
    gameart::release();painting::shutdown();CoUninitialize();CloseHandle(mutex);
    // The new copy waits for this process to end (--replace) and opens on 설정, where the language was picked.
    if(languageRestart){STARTUPINFOW si={};si.cb=sizeof(si);PROCESS_INFORMATION pi={};std::wstring path=executable(),restart=L"\""+path+L"\""+(languageToSettings?L" --settings":L"")+L" --replace "+std::to_wstring(GetCurrentProcessId());if(CreateProcessW(path.c_str(),&restart[0],nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)){CloseHandle(pi.hThread);CloseHandle(pi.hProcess);}else MessageBoxW(nullptr,i18n::text(L"프로그램을 다시 실행해 주세요."),L"BlueAsh",MB_OK|MB_ICONERROR);}
    return 0;
}
