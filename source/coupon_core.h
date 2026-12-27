#pragma once
// Tarkov promo codes: the list as plain text (companion/coupons.txt, built by build-coupons.mjs; the relay can serve a newer one)
// and what this PC did with each code (coupons-used.txt). Pure parsing: coupon_core_tests.cpp.
#include <map>
#include <string>
#include <vector>
namespace coupon {
struct Item {std::string id;int count=1;std::wstring en,ko;};
struct Code {std::wstring code;bool sure=false,limit=false;std::string date;std::vector<Item> items;};
struct List {std::string updated;std::vector<Code> codes;};
enum class Use {None,Got,Bad};
inline bool codeOk(const std::wstring& s){if(s.size()<3||s.size()>30)return false;for(wchar_t c:s)if(!((c>=L'0'&&c<=L'9')||(c>=L'A'&&c<=L'Z')||(c>=L'a'&&c<=L'z')))return false;return true;}
inline bool dateOk(const std::string& s){if(s.size()!=10||s[4]!='-'||s[7]!='-')return false;for(int i:{0,1,2,3,5,6,8,9})if(s[i]<'0'||s[i]>'9')return false;return true;}
inline std::string narrow(const std::wstring& s){std::string r;for(wchar_t c:s)r+=c<128?(char)c:'?';return r;}
// Anything malformed is left out; a list without a date is no list at all.
inline List parse(const std::wstring& text){List out;Code* now=nullptr;size_t a=0;
    while(a<text.size()){size_t b=text.find(L'\n',a);if(b==std::wstring::npos)b=text.size();std::wstring l=text.substr(a,b-a);a=b+1;while(!l.empty()&&(l.back()==L'\r'||l.back()==L' '))l.pop_back();
        size_t e=l.find(L'=');if(e==std::wstring::npos)continue;std::wstring k=l.substr(0,e),v=l.substr(e+1);
        if(k==L"updated"){std::string d=narrow(v);if(dateOk(d)){out.updated=d;}}
        else if(k==L"code"){now=nullptr;if(codeOk(v)&&out.codes.size()<200){out.codes.push_back({});now=&out.codes.back();now->code=v;}}
        else if(!now){continue;}
        else if(k==L"state"){now->sure=v==L"ok";}else if(k==L"tag"){now->limit=v==L"limit";}else if(k==L"date"){std::string d=narrow(v);if(dateOk(d)){now->date=d;}}
        else if(k==L"item"&&now->items.size()<40){std::vector<std::wstring> p;size_t q=0;for(;;){size_t w=v.find(L'|',q);p.push_back(v.substr(q,w==std::wstring::npos?w:w-q));if(w==std::wstring::npos)break;q=w+1;}
            if(p.size()!=4||p[2].empty()){continue;}Item i;for(wchar_t c:p[0]){if(!((c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'f'))){i.id.clear();break;}i.id+=(char)c;}if(i.id.size()!=24){i.id.clear();}
            i.count=1;try{i.count=std::stoi(p[1]);}catch(...){}if(i.count<1){i.count=1;}i.en=p[2];i.ko=p[3].empty()?p[2]:p[3];now->items.push_back(i);}}
    if(out.updated.empty()){out.codes.clear();}
    return out;}
inline std::map<std::wstring,Use> parseUses(const std::wstring& text){std::map<std::wstring,Use> m;size_t a=0;while(a<text.size()){size_t b=text.find(L'\n',a);if(b==std::wstring::npos)b=text.size();std::wstring l=text.substr(a,b-a);a=b+1;if(!l.empty()&&l.back()==L'\r')l.pop_back();
        size_t e=l.find(L'\t');if(e==std::wstring::npos||!codeOk(l.substr(0,e)))continue;std::wstring v=l.substr(e+1);if(v==L"got")m[l.substr(0,e)]=Use::Got;else if(v==L"bad")m[l.substr(0,e)]=Use::Bad;}return m;}
inline std::wstring writeUses(const std::map<std::wstring,Use>& m){std::wstring s;for(auto& [c,u]:m)if(u!=Use::None)s+=c+(u==Use::Got?L"\tgot\n":L"\tbad\n");return s;}
// Still to receive: sure ones first, then the ones the lists disagree on; within each, the order of the list.
inline std::vector<std::wstring> left(const List& l,const std::map<std::wstring,Use>& m){std::vector<std::wstring> r;for(bool sure:{true,false})for(auto& c:l.codes)if(c.sure==sure&&!m.count(c.code))r.push_back(c.code);return r;}
}
