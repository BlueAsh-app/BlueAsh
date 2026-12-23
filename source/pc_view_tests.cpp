// The live 3D PC (source/assets/pc3d-model.bin): the model loads, stays inside the picture at every angle, every part can be pointed at, and a damaged file is refused.
#include "pc_view.h"
#include <cstdio>
static int bad=0;static void check(bool ok,const char* what){if(!ok){printf("FAIL %s\n",what);bad++;}}
int main(){
    std::vector<BYTE> f;FILE* q=fopen("assets/pc3d-model.bin","rb");check(q,"model file");if(!q)return 1;fseek(q,0,SEEK_END);f.resize(ftell(q));rewind(q);check(fread(f.data(),1,f.size(),q)==f.size(),"read");fclose(q);
    {pcview::View v;check(!v.make(f.data(),(DWORD)f.size()-1),"cut file refused");auto g=f;g[4]=g[5]=g[6]=g[7]=255;check(!v.make(g.data(),(DWORD)g.size()),"damaged header refused");}
    pcview::View v;if(!v.make(f.data(),(DWORD)f.size())){printf("FAIL no Direct3D\n");return 1;}v.stage=2;const int W=400,H=320;const COLORREF back=RGB(22,30,50);
    for(double pitch:{-.15,.34,.8})for(int open=0;open<2;open++)for(int yaw=0;yaw<360;yaw+=30){pcview::State s;s.open=open;s.pitch=pitch;s.yaw=yaw;check(v.draw(s,back,W,H),"draw");int edge=0,body=0;for(int y=0;y<H;y++)for(int x=0;x<W;x++){BYTE* p=&v.pixels[(y*W+x)*4];bool on=abs(p[0]-50)+abs(p[1]-30)+abs(p[2]-22)>12;body+=on;if(on&&(!x||!y||x==W-1||y==H-1))edge++;}
        if(edge||body<8000){printf("FAIL pitch %.2f open %d yaw %d: %d points on the edge, %d drawn\n",pitch,open,yaw,edge,body);bad++;}}
    for(int ram:{1,2,4}){pcview::State s;s.open=1;s.ram=ram;v.draw(s,back,W,H);int seen[pcview::Parts]={};for(int y=0;y<H;y+=5)for(int x=0;x<W;x+=5){int k=v.at(s,x,y);if(k>=0&&k<pcview::Parts)seen[k]++;}for(int k=0;k<pcview::Parts;k++)if(seen[k]<(k==pcview::Disk?1:3)){printf("FAIL part %d: %d points with %d sticks\n",k,seen[k],ram);bad++;}}
    printf(bad?"%d failed\n":"PASS\n",bad);return bad!=0;}
