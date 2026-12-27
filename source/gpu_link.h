#pragma once
// Is the main monitor plugged into the motherboard (integrated graphics) although the PC has a graphics card? A common
// mistake on desktops: games lose speed and the NVIDIA colour controls answer -6. Laptops are built that way and are
// never reported (a battery = a laptop), nor is a PC whose main monitor is on the card and only a second one is not.
#include <windows.h>
#include <dxgi.h>
#include <string>
#include <vector>
#include <cwctype>
namespace gpulink {
struct Gpu {unsigned vendor=0;std::wstring name;};
struct Link {bool wrong=false;std::wstring now,card;}; // now = what drives the main monitor, card = the graphics card it belongs on
enum : unsigned {Nvidia=0x10DE,Amd=0x1002,Intel=0x8086};
inline bool has(const std::wstring& s,const wchar_t* part){return s.find(part)!=std::wstring::npos;}
// 1 a graphics card, 0 integrated, -1 neither can be said (virtual displays, unknown makers): then nothing is reported.
inline int kind(const Gpu& g){
    if(g.vendor==Nvidia){return 1;}
    if(g.vendor==Intel){size_t a=g.name.find(L"Arc"); // Arc A770 / B580 are cards; "Arc(TM) Graphics" and "Arc 140V" sit in the processor
        for(size_t i=a;a!=std::wstring::npos&&i+3<g.name.size();i++){if((g.name[i]==L'A'||g.name[i]==L'B')&&iswdigit(g.name[i+1])&&iswdigit(g.name[i+2])&&iswdigit(g.name[i+3])){return 1;}}
        return 0;}
    if(g.vendor==Amd){if(has(g.name,L"Graphics")){return 0;} // "Radeon(TM) Graphics", "RX Vega 11 Graphics": the processor's own
        return has(g.name,L" RX ")||has(g.name,L" VII")||has(g.name,L" Pro ")||has(g.name,L" PRO ")?1:-1;}
    return -1;}
inline Link judge(const Gpu& mainMonitor,const std::vector<Gpu>& all,bool desktop){
    Link l;if(!desktop||kind(mainMonitor)!=0){return l;}
    for(auto& g:all){if(kind(g)==1){l.wrong=true;l.now=mainMonitor.name;l.card=g.name;return l;}}return l;}
inline unsigned vendorOf(const std::wstring& id){size_t p=id.find(L"VEN_");return p==std::wstring::npos?0:(unsigned)wcstoul(id.substr(p+4,4).c_str(),nullptr,16);}
// Which card drives the monitor comes from the display devices (DXGI may show outputs under another card on hybrid PCs);
// the list of cards comes from DXGI, which also knows a card with nothing plugged in. Not for the UI thread.
inline Link check(){
    SYSTEM_POWER_STATUS ps={};bool desktop=GetSystemPowerStatus(&ps)&&ps.BatteryFlag==128; // 128 = no battery; unknown = say nothing
    Gpu mainMonitor;DISPLAY_DEVICEW d={};d.cb=sizeof(d);
    for(DWORD i=0;EnumDisplayDevicesW(nullptr,i,&d,0);i++){if(d.StateFlags&DISPLAY_DEVICE_PRIMARY_DEVICE){mainMonitor={vendorOf(d.DeviceID),d.DeviceString};break;}d={};d.cb=sizeof(d);}
    std::vector<Gpu> all;IDXGIFactory1* f=nullptr;if(FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1),(void**)&f))){return {};}
    IDXGIAdapter1* a=nullptr;for(UINT i=0;f->EnumAdapters1(i,&a)==S_OK;i++){DXGI_ADAPTER_DESC1 x={};if(SUCCEEDED(a->GetDesc1(&x))&&!(x.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)){all.push_back({x.VendorId,x.Description});}a->Release();}
    f->Release();return judge(mainMonitor,all,desktop);}
}
