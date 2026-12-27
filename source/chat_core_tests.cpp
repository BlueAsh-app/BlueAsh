#include "chat_core.h"
#include <cstdio>
#include <cstdlib>
static void check(bool ok,const char* what){if(!ok){printf("FAIL %s\n",what);exit(1);}}
int main(){
 auto m=chatcore::parse(L"who=user\nn=6\nat=2026-12-24T01:00:00.000Z\npics=1\ntext=a=b\\nsecond\n\nwho=owner\nn=6\nat=2026-12-24T05:00:00.000Z\npics=0\ntext=answer\n\nwho=user\nn=9\nat=2026-12-25T01:00:00.000Z\npics=9\ntext=\n");
 check(m.size()==3,"three messages");
 check(m[0].mine&&m[0].n==6&&m[0].pics==1&&m[0].text==L"a=b\nsecond","text keeps = and gets its line break back");
 check(!m[1].mine&&m[1].text==L"answer","the developer's side");
 check(m[2].pics==3,"pictures capped");
 check(chatcore::lastAnswer(m)==L"2026-12-24T05:00:00.000Z","last answer");
 check(chatcore::parse(L"").empty()&&chatcore::parse(L"{\"error\":\"x\"}").empty()&&chatcore::parse(L"who=user\nat=\ntext=x\n").empty(),"nothing from an error or a broken block");
 check(chatcore::lastAnswer({}).empty(),"no answer");
 auto p=chatcore::parse(L"who=user\nn=1\nat=2026-12-24T01:00:00.000Z\npics=0\ntext=C:\\\\new\\nx\n");check(p.size()==1&&p[0].text==L"C:\\new\nx","a folder name is not a line break");
 // while a message is on its way
 auto msg=[](int n,const wchar_t* t,bool pending){chatcore::Msg x;x.mine=true;x.n=n;x.at=L"2026-12-26T01:00:00.000Z";x.text=t;x.pending=pending;return x;};
 std::vector<chatcore::Msg> old={msg(5,L"hello",false),msg(0,L" hello\r\nagain\r\n",true)},before={msg(5,L"hello",false)},after={msg(5,L"hello",false),msg(8,L"hello\nagain",false)};
 check(chatcore::merge(old,before).size()==2&&chatcore::merge(old,before)[1].pending,"still being sent: stays");
 check(chatcore::merge(old,after).size()==2&&!chatcore::merge(old,after)[1].pending,"arrived there already: shown once");
 old[1].pending=false;old[1].n=8;check(chatcore::merge(old,before).size()==2,"just sent, older answer: does not vanish");check(chatcore::merge(old,after).size()==2,"just sent, newer answer: once");
 check(chatcore::merge({msg(5,L"ok",false),msg(0,L"ok",true)},{msg(5,L"ok",false)}).size()==2,"the same words again are a new message");
 puts("PASS");return 0;}
