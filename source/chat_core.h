#pragma once
// The conversation of one install with the developer, as the relay sends it (relay/chat.js GET /feedback/thread):
// key=value lines per message, messages split by a blank line, line breaks inside a text written as \n and a backslash as \\. No Win32 here
// (chat_core_tests.cpp).
#include <cwchar>
#include <string>
#include <vector>
namespace chatcore {
struct Msg{bool mine=false;int n=0,pics=0;std::wstring at,text;bool pending=false;};
inline std::vector<Msg> parse(const std::wstring& t){
 std::vector<Msg> out;Msg cur;std::wstring who;
 auto flush=[&]{if((who==L"user"||who==L"owner")&&cur.at.size()>=16&&(!cur.text.empty()||cur.pics)){cur.mine=who==L"user";out.push_back(cur);}cur=Msg{};who.clear();};
 for(size_t at=0;at<=t.size();){size_t e=t.find(L'\n',at);if(e==std::wstring::npos)e=t.size();std::wstring l=t.substr(at,e-at);at=e+1;if(!l.empty()&&l.back()==L'\r')l.pop_back();
  if(l.empty()){flush();continue;}size_t q=l.find(L'=');if(q==std::wstring::npos)continue;std::wstring k=l.substr(0,q),v=l.substr(q+1);
  if(k==L"who")who=v;else if(k==L"at")cur.at=v;else if(k==L"n")cur.n=(int)wcstol(v.c_str(),nullptr,10);else if(k==L"pics"){long p=wcstol(v.c_str(),nullptr,10);cur.pics=p<0?0:p>3?3:(int)p;}
  else if(k==L"text"){cur.text.clear();for(size_t p=0;p<v.size();p++){if(v[p]==L'\\'&&p+1<v.size()&&(v[p+1]==L'n'||v[p+1]==L'\\')){cur.text+=v[++p]==L'n'?L'\n':L'\\';}else cur.text+=v[p];}}}
 flush();return out;}
// The relay's thread put over the one shown, while a message is on its way: a message still being sent stays unless the relay
// has it already, and one just sent stays although this answer was written a moment before it arrived there.
inline std::vector<Msg> merge(const std::vector<Msg>& old,std::vector<Msg> got){
 auto bare=[](const std::wstring& t){std::wstring s;for(wchar_t c:t)if(c!=L'\r')s+=c;size_t a=s.find_first_not_of(L" \n\t");return a==std::wstring::npos?std::wstring():s.substr(a,s.find_last_not_of(L" \n\t")-a+1);};
 int had=0,top=0;for(auto& m:old)if(m.mine&&!m.pending&&m.n>had)had=m.n;for(auto& m:got)if(m.mine&&m.n>top)top=m.n;const size_t given=got.size();
 for(auto& m:old){if(!m.mine)continue;bool there=false;if(m.pending)for(size_t i=0;i<given;i++)there=there||(got[i].mine&&got[i].n>had&&bare(got[i].text)==bare(m.text));if(m.pending?!there:m.n>top)got.push_back(m);}
 return got;}
// When the developer last wrote ("" = never): what the bell counts as read once the page has shown it.
inline std::wstring lastAnswer(const std::vector<Msg>& m){std::wstring at;for(auto& x:m)if(!x.mine&&x.at>at)at=x.at;return at;}
}
