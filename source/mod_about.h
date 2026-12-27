#pragma once
// What a mod is, for the mod pages (모드 번역: press a mod): its description, maker and picture, and what its files change.
//   1. the mod's own files: manifest / info / mod-meta with a description, a FOMOD info.xml, else the first lines of its readme
//   2. Nexus Mods, for a mod installed with Vortex (its record keeps the Nexus number): name, summary, author, picture, through
//      Nexus' public GraphQL (no key, no account). Asked once per mod when the person presses it: the game's name and the mod's
//      number, nothing else; kept in store\about.
// Text in another language than BlueAsh's goes through the AI translator on this PC when it is already there (mod_page.h).
#include "mod_translate.h"
#include <winhttp.h>
namespace modabout {
using modtr::Mod;
// "Igni Blade 14066 3 2026-10-12T22-27Z 4acEvLd3a" -> 14066, "More Robes-2144-1-10a-1554850485" -> 2144; "" when it names none.
inline std::wstring nexusId(const std::wstring& src){auto digits=[](const std::wstring& w){return !w.empty()&&w.find_first_not_of(L"0123456789")==std::wstring::npos;};
    std::vector<std::wstring> w;size_t p=0;for(size_t q;(q=src.find(L' ',p))!=std::wstring::npos;p=q+1)w.push_back(src.substr(p,q-p));w.push_back(src.substr(p));
    for(size_t i=2;i<w.size();i++){auto& d=w[i];if(d.size()>=15&&d.size()<=20&&d[4]==L'-'&&d[7]==L'-'&&d[10]==L'T'&&digits(d.substr(0,4))){for(size_t k=i-1;k-->1;)if(digits(w[k])&&w[k].size()>=1&&w[k].size()<=8)return w[k];return L"";}}
    std::vector<std::wstring> d;p=0;for(size_t q;(q=src.find(L'-',p))!=std::wstring::npos;p=q+1)d.push_back(src.substr(p,q-p));d.push_back(src.substr(p));
    std::wstring last=d.back().substr(0,d.back().find(L'.'));if(d.size()<3||last.size()!=10||!digits(last))return L"";size_t at=d.size();for(size_t k=d.size()-1;k-->1;){bool version=d[k].size()<=8&&!d[k].empty()&&iswdigit(d[k][0]);if(!version)break;if(digits(d[k]))at=k;}return at<d.size()?d[at]:L"";}
// Vortex' game id -> the name in Nexus' addresses (the same for most games).
inline std::wstring domain(const std::wstring& id){static const std::map<std::wstring,const wchar_t*> m={{L"skyrimse",L"skyrimspecialedition"},{L"skyrimvr",L"skyrimspecialedition"},{L"falloutnv",L"newvegas"},{L"fallout4vr",L"fallout4"},{L"enderalspecialedition",L"enderalspecialedition"}};auto i=m.find(modtr::lower(id));return i==m.end()?modtr::lower(id):i->second;}
inline std::wstring link(const std::wstring& dom,const std::wstring& id){return dom.empty()||id.empty()?L"":L"https://www.nexusmods.com/"+dom+L"/mods/"+id;}
// Markup and line breaks of a description turned into plain lines.
inline std::wstring plain(std::wstring s){std::wstring o;for(size_t i=0;i<s.size();i++){if(s[i]==L'<'){size_t e=s.find(L'>',i);if(e!=std::wstring::npos&&e-i<200){std::wstring t=modtr::lower(s.substr(i+1,2));if(t==L"br"||t==L"/p"||t==L"/l")o+=L'\n';i=e;continue;}}
        if(s[i]==L'['){size_t e=s.find(L']',i);if(e!=std::wstring::npos&&e-i<120){i=e;continue;}}o+=s[i]==L'\r'||s[i]==L'\t'?L' ':s[i];}
    o=modtr::xmlUnescape(o);std::wstring r;for(wchar_t c:o){if(c==L' '&&(r.empty()||r.back()==L' '||r.back()==L'\n'))continue;if(c==L'\n'){while(!r.empty()&&r.back()==L' ')r.pop_back();if(r.empty()||r.back()==L'\n')continue;}r+=c;}while(!r.empty()&&iswspace(r.back()))r.pop_back();return r;}
inline std::wstring shorten(const std::wstring& s,size_t n){if(s.size()<=n)return s;size_t c=s.find_last_of(L" \n",n);return s.substr(0,c==std::wstring::npos||c<n/2?n:c)+L"…";}
// A description in the mod's own files, "" when there is none.
inline std::wstring ownText(const Mod& m){auto leaf=[](const std::wstring& f){return modtr::lower(f.substr(f.find_last_of(L'\\')+1));};auto read=[](const std::wstring& f){std::string b;std::wstring t;int e;return modtr::readBytes(f,b,1u<<20)&&modtr::decodeText(b,t,e)?t:std::wstring();};
    for(auto& f:m.files){std::wstring n=leaf(f);if(n==L"manifest.json"||n==L"info.json"||n==L"mod.json"||n==L"modinfo.json"||n==L"package.json"){std::wstring t=read(f);for(const wchar_t* k:{L"Description",L"description",L"summary"}){auto d=plain(modtr::jsonField(t,0,k));if(d.size()>12)return shorten(d,600);}}
        if(n==L"info.xml"||n==L"about.xml"||n==L"modinfo.xml"){std::wstring t=read(f);for(const wchar_t* k:{L"Description",L"description"}){size_t a=t.find(std::wstring(L"<")+k+L">"),b=t.find(std::wstring(L"</")+k+L">");if(a!=std::wstring::npos&&b!=std::wstring::npos&&b>a){auto d=plain(t.substr(a+wcslen(k)+2,b-a-wcslen(k)-2));if(d.size()>12)return shorten(d,600);}}}
        if(n==L"mod-meta.yaml"){std::wstring t=read(f);size_t a=t.find(L"Description:");if(a!=std::wstring::npos){auto d=plain(t.substr(a+12,t.find(L'\n',a)-a-12));if(d.size()>12)return shorten(d,600);}}}
    for(auto& f:m.files){std::wstring n=leaf(f);if(n.find(L"readme")==0&&(n.size()<5||n.substr(n.size()-4)==L".txt"||n.substr(n.size()-3)==L".md")){auto d=plain(read(f));if(d.size()>30)return shorten(d,420);}}return L"";}
// What the files change: [kind] = how many. Kinds in the order of kindName.
enum Kind {Look,Model,Behaviour,Sound,Text,Settings,Pack,Kinds};
inline std::vector<int> changes(const Mod& m){std::vector<int> c(Kinds,0);for(auto& f:m.files){size_t d=f.find_last_of(L'.');std::wstring e=d==std::wstring::npos?L"":modtr::lower(f.substr(d+1));auto is=[&](std::initializer_list<const wchar_t*> l){for(auto* k:l)if(e==k)return true;return false;};
        if(is({L"dds",L"tga",L"png",L"jpg",L"jpeg",L"xbm",L"tex",L"ktx"}))c[Look]++;else if(is({L"w2mesh",L"mesh",L"nif",L"fbx",L"gmd",L"w2ent"}))c[Model]++;else if(is({L"ws",L"lua",L"reds",L"py",L"dll",L"asi",L"js",L"pex"}))c[Behaviour]++;
        else if(is({L"wem",L"bnk",L"wav",L"ogg",L"mp3",L"w3speech",L"acb",L"awb"}))c[Sound]++;else if(is({L"w3strings",L"lang",L"po",L"strings",L"locres"}))c[Text]++;else if(is({L"ini",L"json",L"xml",L"yaml",L"yml",L"cfg",L"toml",L"csv"}))c[Settings]++;
        else if(is({L"bundle",L"pak",L"par",L"archive",L"utoc",L"ucas",L"cache",L"esp",L"esm",L"esl",L"bsa",L"ba2",L"psarc",L"big",L"forge",L"rpf"}))c[Pack]++;}return c;}
struct Info {std::wstring title,summary,author,picture;bool ok=false;};
inline Info parse(const std::wstring& json){Info i;size_t at=json.find(L"\"nodes\"");if(at==std::wstring::npos)return i;i.title=plain(modtr::jsonField(json,at,L"name"));i.summary=shorten(plain(modtr::jsonField(json,at,L"summary")),700);i.author=plain(modtr::jsonField(json,at,L"author"));i.picture=modtr::jsonField(json,at,L"pictureUrl");
    if(i.picture.rfind(L"https://staticdelivery.nexusmods.com/",0)!=0){i.picture.clear();}i.ok=!i.summary.empty()||!i.title.empty();return i;}
// The answer as text; "" offline or refused.
inline std::string ask(const std::wstring& dom,const std::wstring& id,const wchar_t* version){for(wchar_t c:dom)if(!(c<128&&(iswalnum(c)||c==L'-')))return "";if(id.empty()||id.size()>9||id.find_first_not_of(L"0123456789")!=std::wstring::npos)return "";
    std::string body="{\"query\":\"query($ids:[CompositeDomainWithIdInput!]!){legacyModsByDomain(ids:$ids){nodes{name summary author pictureUrl}}}\",\"variables\":{\"ids\":[{\"gameDomain\":\""+modtr::utf8(dom)+"\",\"modId\":"+modtr::utf8(id)+"}]}}",out;
    HINTERNET s=WinHttpOpen((std::wstring(L"BlueAsh/")+version).c_str(),WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0),c=nullptr,r=nullptr;DWORD st=0,n=sizeof(st);if(s){WinHttpSetTimeouts(s,5000,5000,8000,8000);c=WinHttpConnect(s,L"api.nexusmods.com",INTERNET_DEFAULT_HTTPS_PORT,0);}
    if(c){r=WinHttpOpenRequest(c,L"POST",L"/v2/graphql",nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE);}std::wstring h=std::wstring(L"Content-Type: application/json\r\nApplication-Name: BlueAsh\r\nApplication-Version: ")+version;
    if(r&&WinHttpSendRequest(r,h.c_str(),(DWORD)-1L,(LPVOID)body.data(),(DWORD)body.size(),(DWORD)body.size(),0)&&WinHttpReceiveResponse(r,nullptr)){WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&st,&n,nullptr);char b[8192];DWORD g=0;while(st==200&&WinHttpReadData(r,b,sizeof(b),&g)&&g&&out.size()<(1u<<20))out.append(b,g);}
    for(HINTERNET x:{r,c,s}){if(x)WinHttpCloseHandle(x);}return out;}
}
