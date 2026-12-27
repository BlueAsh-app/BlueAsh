// gpu_link.h: which names are cards or integrated graphics, and when the monitor is reported as plugged in the wrong place.
#undef NDEBUG
#include "gpu_link.h"
#include <cassert>
#include <cstdio>
using namespace gpulink;
int main(){
    Gpu rtx{Nvidia,L"NVIDIA GeForce RTX 4070"},uhd{Intel,L"Intel(R) UHD Graphics 770"},ryzen{Amd,L"AMD Radeon(TM) Graphics"},rx{Amd,L"AMD Radeon RX 7800 XT"},arc{Intel,L"Intel(R) Arc(TM) A770 Graphics"};
    assert(kind(rtx)==1&&kind(rx)==1&&kind(arc)==1&&kind({Intel,L"Intel(R) Arc(TM) B580 Graphics"})==1&&kind({Amd,L"Radeon RX Vega"})==1);
    assert(kind(uhd)==0&&kind(ryzen)==0&&kind({Amd,L"AMD Radeon RX Vega 11 Graphics"})==0&&kind({Amd,L"AMD Radeon 780M Graphics"})==0&&kind({Intel,L"Intel(R) Arc(TM) Graphics"})==0&&kind({Intel,L"Intel(R) Arc(TM) 140V GPU (16GB)"})==0);
    assert(kind({0,L"Parsec Virtual Display Adapter"})==-1&&kind({0x1414,L"Microsoft Basic Render Driver"})==-1);
    auto l=judge(uhd,{rtx,uhd},true);assert(l.wrong&&l.now==uhd.name&&l.card==rtx.name);
    assert(judge(ryzen,{ryzen,rx},true).wrong&&judge(ryzen,{ryzen,arc},true).wrong);
    assert(!judge(uhd,{rtx,uhd},false).wrong);          // a laptop
    assert(!judge(rtx,{rtx,uhd},true).wrong);           // plugged into the card
    assert(!judge(uhd,{uhd},true).wrong);               // no card in the PC
    assert(!judge({0,L"Virtual"},{rtx,uhd},true).wrong);
    assert(vendorOf(L"PCI\\VEN_10DE&DEV_2C02&SUBSYS_1")==Nvidia&&vendorOf(L"ROOT\\X")==0);
    auto here=check();printf("this PC: %s\n",here.wrong?"wrong port":"fine");printf("gpu_link: ok\n");return 0;}
