#include "coupon_core.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <sstream>
int main(){using namespace coupon;
    List l=parse(L"updated=2026-12-26\r\n\r\ncode=ABC1\r\nstate=ok\r\ndate=2026-11-06\r\nitem=5448ba0b4bdc2d02308b456c|3|Key|열쇠\r\nitem=../x|0|Odd|\r\nitem=broken\r\n\r\ncode=bad code\r\nstate=ok\r\nitem=5448ba0b4bdc2d02308b456c|1|Lost|x\r\n\r\ncode=XYZ\r\nstate=check\r\ntag=limit\r\n");
    assert(l.codes.size()==2&&l.codes[0].sure&&l.codes[0].items.size()==2&&l.codes[0].items[0].count==3&&l.codes[0].items[0].ko==L"열쇠");
    assert(l.codes[0].items[1].id.empty()&&l.codes[0].items[1].count==1&&l.codes[0].items[1].ko==L"Odd"); // a path is never an id
    assert(!l.codes[1].sure&&l.codes[1].limit&&parse(L"code=ABC\nstate=ok\n").codes.empty());
    auto u=parseUses(L"ABC1\tgot\nXYZ\tbad\nno tab\n");assert(u.size()==2&&u[L"XYZ"]==Use::Bad&&parseUses(writeUses(u))==u);
    assert(left(l,{}).size()==2&&left(l,{{L"ABC1",Use::Got}})==std::vector<std::wstring>{L"XYZ"});
    std::ifstream f("../companion/coupons.txt",std::ios::binary);if(!f)f.open("companion/coupons.txt",std::ios::binary);std::stringstream s;s<<f.rdbuf();std::string b=s.str();std::wstring w;for(unsigned char c:b)w+=c<128?(wchar_t)c:L'?';
    List real=parse(w);assert(real.codes.size()>=15);for(auto& c:real.codes)for(auto& i:c.items)assert(!i.id.empty());
    puts("coupon core PASS");}
