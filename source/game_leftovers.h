#pragma once
// 삭제한 게임의 찌꺼기 (윈도우 최적화 > 정리): what uninstalled games left on the drives, found from the stores' own records:
//   folder    steamapps\common\<name> with no appmanifest in that library naming it; an Epic folder (.egstore) with no manifest
//   cache     Steam shader cache, workshop items and half-finished downloads of an app that is not installed anywhere
//   logs      %LOCALAPPDATA%\<Project>\Saved of an Unreal Engine game that is not installed and unused for 30 days
// Saves and settings (isSave) are counted apart and stay unless the person says otherwise. Nothing is chosen for the person when a
// program is still in the folder (whole): it may be a copy they start by hand. Links are never followed. Everything goes to the
// recycle bin, and only what a fresh look finds again.
#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include <set>
#include <string>
#include <vector>
#include <cwctype>
#include "dlss_library.h"
namespace leftovers {
inline std::wstring low(std::wstring s){for(auto& c:s)c=(wchar_t)towlower(c);return s;}
inline bool dirAt(const std::wstring& p){DWORD a=GetFileAttributesW(p.c_str());return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY)&&!(a&FILE_ATTRIBUTE_REPARSE_POINT);}
// One folder or file name that says "the player's own data".
inline bool saveName(const std::wstring& name,bool file){std::wstring n=low(name);
    if(n.rfind(L"save",0)==0||n.find(L"savegame")!=std::wstring::npos||n.find(L"savedata")!=std::wstring::npos)return true;
    if(!file)for(const wchar_t* k:{L"config",L"configs",L"settings",L"cfg",L"profile",L"profiles",L"userdata",L"user",L"users",L"player",L"characters",L"worlds",L"screenshots",L"replays",L"demos"})if(n==k)return true;
    if(file)for(const wchar_t* e:{L".sav",L".save",L".sl2",L".ess",L".rpgsave",L".rmmzsave",L".profile",L".bak",L".ini",L".cfg"})if(n.size()>wcslen(e)&&n.compare(n.size()-wcslen(e),std::wstring::npos,e)==0)return true;
    return false;}
// What the game makes again by itself: logs, crash reports, shader and pipeline caches - junk even inside "Saved".
inline bool cacheName(const std::wstring& name,bool file){std::wstring n=low(name);auto ends=[&](const wchar_t* e){size_t k=wcslen(e);return n.size()>k&&n.compare(n.size()-k,k,e)==0;};
    if(file)return n.find(L"pipelinecache")!=std::wstring::npos||ends(L".ushaderprecache")||ends(L".dmp");
    if(n.rfind(L"webcache",0)==0)return true;
    for(const wchar_t* k:{L"logs",L"crashes",L"deriveddatacache",L"shaders",L"shadercache",L"psocache",L"dxcache",L"d3dscache",L"collectedpsos"})if(n==k)return true;
    return false;}
// How a file or folder is seen: Free (goes), Saved (an Unreal "Saved" folder: stays, but the caches in it go), Save (stays), Junk (goes, whatever is in it).
enum Seen {Free,Saved,Save,Junk};
inline Seen see(const std::wstring& name,bool file,Seen parent){if(parent==Save||parent==Junk)return parent;if(cacheName(name,file))return Junk;if(!file&&low(name)==L"saved")return Saved;return saveName(name,file)?Save:parent;}
struct Size {unsigned long long bytes=0,saveBytes=0;int files=0;bool program=false;ULONGLONG newest=0;};
inline void measure(const std::wstring& dir,Size& s,Seen as=Free,int depth=0){if(depth>24)return;WIN32_FIND_DATAW f;HANDLE h=FindFirstFileExW((dir+L"\\*").c_str(),FindExInfoBasic,&f,FindExSearchNameMatch,nullptr,FIND_FIRST_EX_LARGE_FETCH);if(h==INVALID_HANDLE_VALUE)return;
    do{std::wstring n=f.cFileName;if(n==L"."||n==L".."||(f.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))continue;bool d=(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0;Seen sv=see(n,!d,as);if(d){measure(dir+L"\\"+n,s,sv,depth+1);continue;}
        unsigned long long b=((unsigned long long)f.nFileSizeHigh<<32)|f.nFileSizeLow;s.bytes+=b;s.files++;if(sv==Saved||sv==Save)s.saveBytes+=b;s.newest=std::max(s.newest,((ULONGLONG)f.ftLastWriteTime.dwHighDateTime<<32)|f.ftLastWriteTime.dwLowDateTime);
        std::wstring l=low(n);if(depth<=4&&b>300000&&l.size()>4&&l.compare(l.size()-4,4,L".exe")==0&&l.find(L"crash")==std::wstring::npos&&l.find(L"redist")==std::wstring::npos&&l.find(L"setup")==std::wstring::npos&&l.find(L"unins")==std::wstring::npos&&l.find(L"dotnet")==std::wstring::npos)s.program=true;}while(FindNextFileW(h,&f));FindClose(h);}
// What to remove from a folder when saves stay: the largest pieces with no save in them.
inline bool pieces(const std::wstring& dir,std::vector<std::wstring>& out,Seen as=Free,int depth=0){std::vector<std::wstring> mine;bool clean=true;WIN32_FIND_DATAW f;HANDLE h=FindFirstFileW((dir+L"\\*").c_str(),&f);if(h==INVALID_HANDLE_VALUE||depth>24){if(h!=INVALID_HANDLE_VALUE)FindClose(h);return false;}
    do{std::wstring n=f.cFileName;if(n==L"."||n==L"..")continue;bool d=(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0;std::wstring p=dir+L"\\"+n;
        Seen sv=see(n,!d,as);if((f.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)||sv==Save||(sv==Saved&&!d)){clean=false;continue;}
        if(d){std::vector<std::wstring> in;if(pieces(p,in,sv,depth+1)&&sv!=Saved)mine.push_back(p);else{clean=false;mine.insert(mine.end(),in.begin(),in.end());}}else mine.push_back(p);}while(FindNextFileW(h,&f));FindClose(h);
    out.insert(out.end(),mine.begin(),mine.end());return clean;} // true: the whole folder may go
struct Left {std::wstring kind,name;std::vector<std::wstring> paths;Size size;std::vector<std::wstring> junk;}; // kind: folder | cache | logs; junk: what goes when saves stay (logs: the known junk only)
inline std::vector<std::wstring> children(const std::wstring& dir){std::vector<std::wstring> v;WIN32_FIND_DATAW f;HANDLE h=FindFirstFileW((dir+L"\\*").c_str(),&f);if(h==INVALID_HANDLE_VALUE)return v;
    do{if((f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&!(f.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&f.cFileName[0]!=L'.')v.push_back(f.cFileName);}while(FindNextFileW(h,&f));FindClose(h);return v;}
struct Library {std::wstring dir;std::set<std::wstring> dirs;bool readable=true;}; // dirs: installdir of every manifest, lower case
inline Library readLibrary(const std::wstring& lib,std::set<std::wstring>& ids){Library l;l.dir=lib;WIN32_FIND_DATAW f;HANDLE h=FindFirstFileW((lib+L"\\steamapps\\appmanifest_*.acf").c_str(),&f);if(h==INVALID_HANDLE_VALUE){l.readable=GetLastError()==ERROR_FILE_NOT_FOUND;return l;}
    do{auto acf=dlsslib::readUtf8(lib+L"\\steamapps\\"+f.cFileName);auto id=dlsslib::field(acf,L"appid"),dir=dlsslib::field(acf,L"installdir");if(id.empty()||dir.empty()){l.readable=false;continue;} /* a manifest that cannot be read: nothing in this library is judged */
        ids.insert(id);l.dirs.insert(low(dir));}while(FindNextFileW(h,&f));FindClose(h);return l;}
inline bool inside(const std::wstring& path,const std::wstring& dir){std::wstring a=low(path),b=low(dir);while(!b.empty()&&b.back()==L'\\')b.pop_back();return a==b||(a.size()>b.size()&&a.compare(0,b.size(),b)==0&&a[b.size()]==L'\\');}
inline void steam(const std::vector<std::wstring>& libs,const std::vector<std::wstring>& installed,std::vector<Left>& out){std::set<std::wstring> ids;std::vector<Library> all;bool sure=true;for(auto& l:libs){all.push_back(readLibrary(l,ids));sure=sure&&all.back().readable;}
    for(auto& l:all){if(!l.readable)continue;std::wstring base=l.dir+L"\\steamapps\\";
        for(auto& n:children(base+L"common")){if(l.dirs.count(low(n))||low(n)==L"steam controller configs"||low(n)==L"steamworks shared")continue;std::wstring p=base+L"common\\"+n;bool used=false;for(auto& i:installed)used|=inside(i,p)||inside(p,i);if(used)continue;
            Left x;x.kind=L"folder";x.name=n;x.paths={p};out.push_back(x);}
        if(!sure){continue;}
        Left c;c.kind=L"cache";c.name=l.dir.substr(0,2);
        for(const wchar_t* k:{L"shadercache",L"workshop\\content",L"downloading"})for(auto& n:children(base+k)){if(n.find_first_not_of(L"0123456789")!=std::wstring::npos||n==L"0"||n==L"228980"||ids.count(n))continue;c.paths.push_back(base+k+L"\\"+n);}
        if(!c.paths.empty())out.push_back(c);}}
inline void epic(const std::vector<std::wstring>& roots,const std::vector<std::wstring>& installed,std::vector<Left>& out){std::set<std::wstring> seen;for(auto& r:roots){if(!seen.insert(low(r)).second)continue;for(auto& n:children(r)){std::wstring p=r+L"\\"+n;if(!dirAt(p+L"\\.egstore"))continue;bool used=false;for(auto& i:installed)used|=inside(i,p)||inside(p,i);if(used)continue;
        Left x;x.kind=L"folder";x.name=n;x.paths={p};out.push_back(x);}}}
// Letters and digits only: "My Game" and "MyGame" are the same project.
inline std::wstring plain(const std::wstring& s){std::wstring o;for(wchar_t c:s)if(iswalnum(c))o+=(wchar_t)towlower(c);return o;}
// known: every name an installed game or program goes by (folders inside installed games, uninstall entries).
inline void unreal(const std::wstring& local,const std::set<std::wstring>& known,ULONGLONG now,std::vector<Left>& out){for(auto& n:children(local)){std::wstring p=local+L"\\"+n,s=p+L"\\Saved";if(!dirAt(s)||!(dirAt(s+L"\\Config")||dirAt(s+L"\\SaveGames"))||!(dirAt(s+L"\\Logs")||dirAt(s+L"\\Crashes")||dirAt(s+L"\\Config")))continue;
        std::wstring k=plain(n);if(k.size()<3||k==L"tslgame"||k.find(L"unrealengine")!=std::wstring::npos||k.find(L"epicgames")!=std::wstring::npos||k.find(L"launcher")!=std::wstring::npos||k.find(L"fortnite")!=std::wstring::npos)continue;
        bool used=false;for(auto& i:known)used|=i==k||(k.size()>=5&&i.find(k)!=std::wstring::npos)||(i.size()>=5&&k.find(i)!=std::wstring::npos);if(used)continue;
        Left x;x.kind=L"logs";x.name=n;x.paths={p};measure(p,x.size,Saved);if(now-x.size.newest<30ULL*864000000000ULL)continue; // written lately: the game is somewhere we do not look
        x.size.program=false;pieces(p,x.junk,Saved);out.push_back(x);}}
inline void uninstallNames(HKEY root,REGSAM view,std::set<std::wstring>& known){HKEY k=nullptr;if(RegOpenKeyExW(root,L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall",0,KEY_READ|view,&k)!=ERROR_SUCCESS)return;wchar_t sub[256];
    for(DWORD i=0;;i++){DWORD n=256;if(RegEnumKeyExW(k,i,sub,&n,nullptr,nullptr,nullptr,nullptr)!=ERROR_SUCCESS)break;for(const wchar_t* v:{L"DisplayName",L"InstallLocation"}){wchar_t b[512]={};DWORD bn=sizeof(b);if(RegGetValueW(k,sub,v,RRF_RT_REG_SZ,nullptr,b,&bn)!=ERROR_SUCCESS||!*b)continue;std::wstring t=b;while(!t.empty()&&t.back()==L'\\')t.pop_back();size_t c=t.rfind(L'\\');if(c!=std::wstring::npos)t=t.substr(c+1);t=plain(t);if(t.size()>=3)known.insert(t);}}RegCloseKey(k);}
// Everything on this PC, sizes included. Slow on big drives: always on a thread.
#ifdef BLUEASH_TT
// The videos: BLUEASH_TT_LEFT=<folder> is looked at instead of this PC (steamapps\\common with made-up leftovers), and only what is in there can be removed.
inline std::wstring demoRoot(){wchar_t q[MAX_PATH]={};return GetEnvironmentVariableW(L"BLUEASH_TT_LEFT",q,MAX_PATH)?std::wstring(q):L"";}
#endif
inline std::vector<Left> find(const std::wstring& userFolders){std::vector<Left> out;
#ifdef BLUEASH_TT
    if(auto d=demoRoot();!d.empty()){steam({d},{},out);for(auto& x:out)for(auto& p:x.paths)measure(p,x.size);
        FILETIME t;GetSystemTimeAsFileTime(&t);unreal(d+L"\\local",{},((ULONGLONG)t.dwHighDateTime<<32)|t.dwLowDateTime,out);
        for(auto& x:out)if(x.kind==L"cache"){x.size.program=false;x.size.saveBytes=0;}
        std::sort(out.begin(),out.end(),[](const Left& a,const Left& b){return a.size.bytes>b.size.bytes;});return out;}
#endif
    std::vector<std::wstring> installed,epicRoots;std::set<std::wstring> known;
    for(auto& g:dlsslib::scan(userFolders,false)){installed.push_back(g.e.dir);known.insert(plain(g.e.name));size_t c=g.e.dir.rfind(L'\\');if(c!=std::wstring::npos){known.insert(plain(g.e.dir.substr(c+1)));if(g.e.platform=="epic")epicRoots.push_back(g.e.dir.substr(0,c));}for(auto& a:children(g.e.dir)){known.insert(plain(a));for(auto& b:children(g.e.dir+L"\\"+a))known.insert(plain(b));}}
    known.erase(L"");for(auto it=known.begin();it!=known.end();)it=it->size()<3||*it==L"saved"||*it==L"content"||*it==L"engine"||*it==L"binaries"||*it==L"plugins"?known.erase(it):std::next(it);
    uninstallNames(HKEY_CURRENT_USER,0,known);uninstallNames(HKEY_LOCAL_MACHINE,KEY_WOW64_64KEY,known);uninstallNames(HKEY_LOCAL_MACHINE,KEY_WOW64_32KEY,known);
    std::wstring root=dlsslib::regValue(HKEY_CURRENT_USER,L"Software\\Valve\\Steam",L"SteamPath");for(auto& c:root)if(c==L'/')c=L'\\';
    if(!root.empty()){std::vector<std::wstring> libs={root};std::wstring vdf=dlsslib::readUtf8(root+L"\\steamapps\\libraryfolders.vdf");size_t at=0;while((at=vdf.find(L"\"path\"",at))!=std::wstring::npos){auto p=dlsslib::field(vdf,L"path",at);at+=6;if(p.empty())continue;bool have=false;for(auto& l:libs)have|=low(l)==low(p);if(!have)libs.push_back(p);}
        steam(libs,installed,out);}
    wchar_t e[MAX_PATH]={};if(GetEnvironmentVariableW(L"ProgramFiles",e,MAX_PATH))epicRoots.push_back(std::wstring(e)+L"\\Epic Games");epic(epicRoots,installed,out);
    for(auto& x:out)for(auto& p:x.paths)measure(p,x.size);
    for(auto& x:out)if(x.kind==L"cache"){x.size.program=false;x.size.saveBytes=0;}
    wchar_t la[MAX_PATH]={};FILETIME t;GetSystemTimeAsFileTime(&t);if(GetEnvironmentVariableW(L"LOCALAPPDATA",la,MAX_PATH))unreal(la,known,((ULONGLONG)t.dwHighDateTime<<32)|t.dwLowDateTime,out);
    out.erase(std::remove_if(out.begin(),out.end(),[](const Left& x){return x.size.bytes<100000;}),out.end());std::sort(out.begin(),out.end(),[](const Left& a,const Left& b){return a.size.bytes>b.size.bytes;});return out;}
inline unsigned long long gain(const Left& x,bool keep){return keep?x.size.bytes-x.size.saveBytes:x.size.bytes;}
// The files and folders to send to the recycle bin for one entry.
inline std::vector<std::wstring> targets(const Left& x,bool keep){if(!keep||x.kind==L"cache")return x.paths;if(x.kind==L"logs")return x.junk;std::vector<std::wstring> v;for(auto& p:x.paths){std::vector<std::wstring> in;if(pieces(p,in))v.push_back(p);else v.insert(v.end(),in.begin(),in.end());}return v;}
// Recycle bin, no questions of its own (BlueAsh asked). Returns how many are gone.
inline int recycle(const std::vector<std::wstring>& v){int gone=0;for(auto& p:v){if(p.size()<8||p.size()>=MAX_PATH-1)continue;std::wstring z=p;z.push_back(0);SHFILEOPSTRUCTW op={};op.wFunc=FO_DELETE;op.pFrom=z.c_str();op.fFlags=FOF_ALLOWUNDO|FOF_NOCONFIRMATION|FOF_SILENT|FOF_NOERRORUI;
#ifdef BLUEASH_TT
    if(auto d=demoRoot();!d.empty()){if(!inside(p,d))continue;op.fFlags&=~FOF_ALLOWUNDO;} // made-up files: not into the person's recycle bin
#endif
    SHFileOperationW(&op);if(GetFileAttributesW(p.c_str())==INVALID_FILE_ATTRIBUTES)gone++;}return gone;}
}
