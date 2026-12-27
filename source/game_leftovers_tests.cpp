// Works in its own folder under %TEMP% only; the last part looks at this PC without changing anything.
#include "game_leftovers.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
namespace fs=std::filesystem;using namespace leftovers;
static int bad=0;static void ok(bool c,const char* n){if(!c){bad++;printf("FAIL %s\n",n);}}
static void put(const fs::path& p,size_t n=200000){fs::create_directories(p.parent_path());std::ofstream(p,std::ios::binary)<<std::string(n,'x');}
static const Left* named(const std::vector<Left>& v,const wchar_t* n){for(auto& x:v)if(x.name==n)return &x;return nullptr;}
int main(int c,char**){
    ok(saveName(L"SaveGames",false)&&saveName(L"slot1.sav",true)&&saveName(L"Config",false)&&saveName(L"user.cfg",true)&&!saveName(L"mods",false)&&!saveName(L"data.pak",true)&&!saveName(L"config.dll",true),"what counts as a save");
    fs::path t=fs::temp_directory_path()/(L"blueash-left-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));std::wstring lib=(t/L"Lib").wstring();fs::path s=t/L"Lib"/L"steamapps";
    put(s/L"common"/L"Here"/L"game.exe",400000);put(s/L"common"/L"Gone"/L"mods"/L"big.pak");put(s/L"common"/L"Gone"/L"saves"/L"slot1.dat",1000);put(s/L"common"/L"Gone"/L"bin"/L"a.dll");put(s/L"common"/L"Gone"/L"bin"/L"user.cfg",10);
    put(s/L"common"/L"ByHand"/L"bin"/L"play.exe",400000);put(s/L"common"/L"Added"/L"x.pak");put(s/L"shadercache"/L"10"/L"c");put(s/L"shadercache"/L"99"/L"c");put(s/L"workshop"/L"content"/L"99"/L"m");
    std::ofstream(s/L"appmanifest_10.acf")<<"\"AppState\"{\n\"appid\" \"10\"\n\"name\" \"Here\"\n\"installdir\" \"here\"\n}";
    std::vector<Left> v;steam({lib},{(s/L"common"/L"Added").wstring()},v);for(auto& x:v)for(auto& p:x.paths)measure(p,x.size);
    ok(!named(v,L"Here")&&!named(v,L"Added")&&named(v,L"Gone")&&named(v,L"ByHand"),"installed (another letter case) and hand-added games are not leftovers");
    ok(named(v,L"ByHand")->size.program&&!named(v,L"Gone")->size.program,"a folder that still has its program is marked");
    const Left* k=nullptr;for(auto& x:v)if(x.kind==L"cache")k=&x;ok(k&&k->paths.size()==2,"caches of the uninstalled app only");
    auto keep=targets(*named(v,L"Gone"),true);ok(keep.size()==2&&named(v,L"Gone")->size.saveBytes==1010,"with saves kept: mods and the dll go");
    {std::vector<Left> w;std::ofstream(s/L"appmanifest_11.acf")<<"half";steam({lib},{},w);ok(w.empty(),"an unreadable manifest: nothing is judged");fs::remove(s/L"appmanifest_11.acf");}
    ok(recycle(keep)==2&&fs::exists(s/L"common"/L"Gone"/L"saves"/L"slot1.dat")&&fs::exists(s/L"common"/L"Gone"/L"bin"/L"user.cfg")&&!fs::exists(s/L"common"/L"Gone"/L"mods"),"saves and settings are still there afterwards");
    fs::path l=t/L"Local";put(l/L"OldGame"/L"Saved"/L"Logs"/L"a.log");put(l/L"OldGame"/L"Saved"/L"Config"/L"x.ini",10);put(l/L"OldGame"/L"Saved"/L"SaveGames"/L"a.sav",500);put(l/L"MyGame"/L"Saved"/L"Config"/L"x.ini");put(l/L"Program"/L"data"/L"x");
    FILETIME n;GetSystemTimeAsFileTime(&n);ULONGLONG now=((ULONGLONG)n.dwHighDateTime<<32)|n.dwLowDateTime,later=now+40ULL*864000000000ULL;std::vector<Left> u;unreal(l.wstring(),{L"mygame"},now,u);ok(u.empty(),"used lately: not a leftover");
    unreal(l.wstring(),{L"mygame"},later,u);ok(u.size()==1&&u[0].name==L"OldGame"&&targets(u[0],true).size()==1&&u[0].size.saveBytes==510,"an Unreal game that is gone: only its logs go");
    // Shader caches are junk even inside "Saved" or with a save-like ending; the saves beside them stay.
    fs::path q=t/L"Q";put(q/L"Game"/L"Saved"/L"PSOCache"/L"a"/L"x.cfg");put(q/L"Game"/L"Saved"/L"SaveGames"/L"logs"/L"s.dat",700);put(q/L"Game"/L"Saved"/L"other.pak",300);put(q/L"ShaderCache"/L"VkPipelineCache.bak");put(q/L"Game"/L"Saved"/L"G_SM6.upipelinecache");
    {Size z;measure(q.wstring(),z);std::vector<std::wstring> p;bool all=pieces(q.wstring(),p);ok(!all&&z.saveBytes==1000&&z.bytes==601000&&p.size()==3,"caches in Saved go, saves stay");recycle(p);Size a;measure(q.wstring(),a);ok(a.bytes==1000&&a.saveBytes==1000,"exactly the counted saves are left");}
    std::error_code e;fs::remove_all(t,e);
    if(c>1){for(auto& x:find(L"")){printf("%ls %ls %.1f MB (saves %.1f MB)%s %d\n",x.kind.c_str(),x.name.c_str(),x.size.bytes/1e6,x.size.saveBytes/1e6,x.size.program?" program":"",(int)x.paths.size());}}
    puts(bad?"FAILED":"PASS");return bad;}
