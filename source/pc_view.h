#pragma once
// The 3D PC of 내 PC 성능 체크, drawn live with Direct3D 11: our own model (source/pc3d/model.py, resource 480) under six studio
// lights that stay put while the PC turns. Drawn at twice the size with 4x edge smoothing, shrunk and copied into a bitmap for the page.
// Made on a worker thread (start); afterwards only the page's thread uses it. Without a graphics card Windows draws it on the CPU.
#include <windows.h>
#include <d3d11.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <memory>
#include <thread>
#include <vector>
#include "pc_shaders.h"
namespace pcview {
enum {Gpu,Cpu,Ram,Disk,Board,Parts};
struct State {double open=0,yaw=0,pitch=.34,lights=1,fans=0,grip=0,hot[Parts]={};int ram=2;}; // yaw in degrees from the front corner, pitch = how far from above, fans = turned so far (radians), grip = the turning ring lights up
inline double smooth(double v){v=std::clamp(v,0.0,1.0);return v*v*v*(v*(v*6-15)+10);}
inline double lag(double open,int step){return smooth(open*1.55-step*.11);} // the card leaves first, the board last
struct V3 {float x,y,z;};
inline V3 operator+(V3 a,V3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}inline V3 operator-(V3 a,V3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}inline V3 operator*(V3 a,float k){return {a.x*k,a.y*k,a.z*k};}
inline float dot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}inline V3 cross(V3 a,V3 b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}inline V3 unit(V3 a){return a*(1/std::sqrt(std::max(1e-12f,dot(a,a))));}
struct M4 {float m[4][4];};
inline M4 one(){return {{{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}}};}
inline M4 mul(const M4& a,const M4& b){M4 r{};for(int i=0;i<4;i++)for(int j=0;j<4;j++)for(int k=0;k<4;k++)r.m[i][j]+=a.m[i][k]*b.m[k][j];return r;}
inline M4 move(V3 t){M4 r=one();r.m[3][0]=t.x;r.m[3][1]=t.y;r.m[3][2]=t.z;return r;}
inline M4 turn(int axis,double a){float c=(float)std::cos(a),s=(float)std::sin(a);M4 r=one();int i=(axis+1)%3,j=(axis+2)%3;r.m[i][i]=c;r.m[i][j]=s;r.m[j][i]=-s;r.m[j][j]=c;return r;} // axis 0 x, 1 y, 2 z; row vectors
inline M4 about(int axis,double a,V3 p){return mul(mul(move(p*-1),turn(axis,a)),move(p));}
template<class T> struct Com {T* p=nullptr;Com()=default;~Com(){reset();}Com(const Com&)=delete;Com& operator=(const Com&)=delete;void reset(){if(p)p->Release();p=nullptr;}T** put(){reset();return &p;}T* operator->()const{return p;}operator T*()const{return p;}};
struct GroupInfo {int first,count,parent,part,axis;float flip,px,py,pz;};
struct FrameData {M4 vp;float eye[4],back[4],look[4],lamp[18][4];};
struct ColourData {float lamp[6][4],sky[4],mats[96][4];};
struct GroupData {M4 world;float part[4];};
struct View {
    Com<ID3D11Device> dev;Com<ID3D11DeviceContext> ctx;Com<ID3D11Buffer> vb,ib,cf,cc,cg;Com<ID3D11VertexShader> vs,full,ringv;Com<ID3D11PixelShader> ps,glass,ring,ident,shrink;Com<ID3D11InputLayout> layout;Com<ID3D11ShaderResourceView> tex;Com<ID3D11SamplerState> samp;
    Com<ID3D11RasterizerState> raster;Com<ID3D11BlendState> blend;Com<ID3D11DepthStencilState> depthRead;
    Com<ID3D11Texture2D> big,flat,small,read;Com<ID3D11RenderTargetView> bigV,smallV;Com<ID3D11DepthStencilView> depthV;Com<ID3D11ShaderResourceView> flatS;Com<ID3D11Texture2D> idT,idR;Com<ID3D11RenderTargetView> idV;Com<ID3D11DepthStencilView> idD;
    std::vector<GroupInfo> groups;std::atomic<int> stage{0};int w=0,h=0;FrameData frame{};M4 worlds[24];float D[2][3]={},T[2][3]={};double mid=0;bool software=false; // stage: 0 not started, 1 being made, 2 ready, -1 failed
    std::vector<BYTE> pixels; // w x h, BGRX
    static const BYTE* resource(DWORD& size){HRSRC r=FindResourceW(nullptr,MAKEINTRESOURCEW(480),(LPCWSTR)RT_RCDATA);HGLOBAL g=r?LoadResource(nullptr,r):nullptr;size=r?SizeofResource(nullptr,r):0;return g?(const BYTE*)LockResource(g):nullptr;}
    // Six panels round the PC, seen from the view the model was lit for (the camera at 36 degrees): centre, width, height, light.
    struct Panel {V3 at;float w,h,power;V3 col;};
    static const Panel* panels(){static const Panel p[6]={{{20,60,150},120,90,2.8f,{1,.97f,.93f}},{{150,130,95},60,110,4.3f,{1,.96f,.90f}},{{-120,120,50},40,130,4.4f,{.80f,.88f,1}},{{-60,-90,110},120,40,6.6f,{.66f,.78f,1}},{{40,190,-30},120,40,1.8f,{.75f,.82f,1}},{{-30,230,80},150,90,2.7f,{.93f,.96f,1}}};return p;}
    bool make(const BYTE* b,DWORD size){
        if(!b||size<24||memcmp(b,"BPM1",4))return false;
        int n[5];memcpy(n,b+4,20);
        if(n[0]<3||n[0]>2000000||n[1]<3||n[1]>9000000||n[2]<1||n[2]>24||n[3]<1||n[3]>32||n[4]<1||n[4]>4096)return false;
        size_t at=24;if(size!=at+n[2]*sizeof(GroupInfo)+n[3]*40ull+n[0]*16ull+n[1]*4ull+(size_t)n[4]*n[4])return false;
        groups.resize(n[2]);memcpy(groups.data(),b+at,n[2]*sizeof(GroupInfo));at+=n[2]*sizeof(GroupInfo);for(auto& g:groups)if(g.first<0||g.count<0||g.first+g.count>n[1]||g.parent>=n[2])return false;
        ColourData c{};for(int i=0;i<n[3];i++){float f[10];memcpy(f,b+at+i*40,40);float* q=c.mats[i*3];memcpy(q,f,16);q[4]=f[4];q[5]=f[5];q[6]=f[9];q[8]=f[6];q[9]=f[7];q[10]=f[8];}at+=n[3]*40;
        for(int i=0;i<6;i++){auto& p=panels()[i];c.lamp[i][0]=p.col.x*p.power;c.lamp[i][1]=p.col.y*p.power;c.lamp[i][2]=p.col.z*p.power;}c.sky[0]=.126f;c.sky[1]=.160f;c.sky[2]=.260f;
        D3D_FEATURE_LEVEL want[]={D3D_FEATURE_LEVEL_11_0,D3D_FEATURE_LEVEL_10_1,D3D_FEATURE_LEVEL_10_0},got;HMODULE d=LoadLibraryW(L"d3d11.dll");auto create=d?(PFN_D3D11_CREATE_DEVICE)(void*)GetProcAddress(d,"D3D11CreateDevice"):nullptr;if(!create)return false;
        for(auto t:{D3D_DRIVER_TYPE_HARDWARE,D3D_DRIVER_TYPE_WARP}){if(SUCCEEDED(create(nullptr,t,nullptr,0,want,3,D3D11_SDK_VERSION,dev.put(),&got,ctx.put()))){software=t==D3D_DRIVER_TYPE_WARP;break;}}if(!dev.p)return false;
        auto buffer=[&](Com<ID3D11Buffer>& o,UINT bytes,UINT bind,const void* data,bool dynamic){D3D11_BUFFER_DESC q={bytes,dynamic?D3D11_USAGE_DYNAMIC:D3D11_USAGE_IMMUTABLE,bind,dynamic?(UINT)D3D11_CPU_ACCESS_WRITE:0u,0,0};D3D11_SUBRESOURCE_DATA s={data,0,0};return SUCCEEDED(dev->CreateBuffer(&q,data?&s:nullptr,o.put()));};
        bool ok=buffer(vb,n[0]*16,D3D11_BIND_VERTEX_BUFFER,b+at,false);at+=n[0]*16ull;ok=ok&&buffer(ib,n[1]*4,D3D11_BIND_INDEX_BUFFER,b+at,false);at+=n[1]*4ull;
        ok=ok&&buffer(cf,sizeof(FrameData),D3D11_BIND_CONSTANT_BUFFER,nullptr,true)&&buffer(cc,sizeof(ColourData),D3D11_BIND_CONSTANT_BUFFER,&c,false)&&buffer(cg,sizeof(GroupData),D3D11_BIND_CONSTANT_BUFFER,nullptr,true);
        {D3D11_TEXTURE2D_DESC q={(UINT)n[4],(UINT)n[4],0,1,DXGI_FORMAT_R8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET,0,D3D11_RESOURCE_MISC_GENERATE_MIPS};Com<ID3D11Texture2D> t;ok=ok&&SUCCEEDED(dev->CreateTexture2D(&q,nullptr,t.put()))&&SUCCEEDED(dev->CreateShaderResourceView(t,nullptr,tex.put()));if(ok){ctx->UpdateSubresource(t,0,nullptr,b+at,n[4],0);ctx->GenerateMips(tex);}}
        using namespace pcshader;const auto& vsb=pcshader::vs;ok=ok&&SUCCEEDED(dev->CreateVertexShader(vsb,sizeof(vsb),nullptr,this->vs.put()))&&SUCCEEDED(dev->CreateVertexShader(pcshader::full,sizeof(pcshader::full),nullptr,this->full.put()))&&SUCCEEDED(dev->CreatePixelShader(pcshader::ps,sizeof(pcshader::ps),nullptr,this->ps.put()))
            &&SUCCEEDED(dev->CreateVertexShader(pcshader::ringv,sizeof(pcshader::ringv),nullptr,this->ringv.put()))&&SUCCEEDED(dev->CreatePixelShader(pcshader::ring,sizeof(pcshader::ring),nullptr,this->ring.put()))
            &&SUCCEEDED(dev->CreatePixelShader(pcshader::glass,sizeof(pcshader::glass),nullptr,this->glass.put()))&&SUCCEEDED(dev->CreatePixelShader(pcshader::id,sizeof(pcshader::id),nullptr,ident.put()))&&SUCCEEDED(dev->CreatePixelShader(pcshader::shrink,sizeof(pcshader::shrink),nullptr,this->shrink.put()));
        D3D11_INPUT_ELEMENT_DESC e[]={{"POSITION",0,DXGI_FORMAT_R16G16B16A16_SINT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},{"NORMAL",0,DXGI_FORMAT_R8G8B8A8_SNORM,0,8,D3D11_INPUT_PER_VERTEX_DATA,0},{"COLOR",0,DXGI_FORMAT_R8G8B8A8_UNORM,0,12,D3D11_INPUT_PER_VERTEX_DATA,0}};ok=ok&&SUCCEEDED(dev->CreateInputLayout(e,3,vsb,sizeof(vsb),layout.put()));
        {D3D11_SAMPLER_DESC q={};q.Filter=D3D11_FILTER_ANISOTROPIC;q.AddressU=q.AddressV=q.AddressW=D3D11_TEXTURE_ADDRESS_WRAP;q.MaxAnisotropy=8;q.ComparisonFunc=D3D11_COMPARISON_NEVER;q.MaxLOD=99;ok=ok&&SUCCEEDED(dev->CreateSamplerState(&q,samp.put()));}
        {D3D11_RASTERIZER_DESC q={};q.FillMode=D3D11_FILL_SOLID;q.CullMode=D3D11_CULL_NONE;q.DepthClipEnable=TRUE;q.MultisampleEnable=TRUE;ok=ok&&SUCCEEDED(dev->CreateRasterizerState(&q,raster.put()));}
        {D3D11_BLEND_DESC q={};auto& t=q.RenderTarget[0];t.BlendEnable=TRUE;t.SrcBlend=D3D11_BLEND_ONE;t.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;t.BlendOp=D3D11_BLEND_OP_ADD;t.SrcBlendAlpha=D3D11_BLEND_ONE;t.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;t.BlendOpAlpha=D3D11_BLEND_OP_ADD;t.RenderTargetWriteMask=15;ok=ok&&SUCCEEDED(dev->CreateBlendState(&q,blend.put()));}
        {D3D11_DEPTH_STENCIL_DESC q={};q.DepthEnable=TRUE;q.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;q.DepthFunc=D3D11_COMPARISON_LESS;ok=ok&&SUCCEEDED(dev->CreateDepthStencilState(&q,depthRead.put()));}
        return ok;}
    void start(HWND tell,UINT msg){int none=0;if(!stage.compare_exchange_strong(none,1))return;std::thread([this,tell,msg]{DWORD size=0;auto* b=resource(size);stage=make(b,size)?2:-1;PostMessageW(tell,msg,0,0);}).detach();}
    bool resize(int W,int H){if(W==w&&H==h&&read.p)return true;w=h=0;ctx->ClearState();for(auto* v:{&bigV,&smallV,&idV})v->reset();depthV.reset();idD.reset();flatS.reset();
        auto t=[&](Com<ID3D11Texture2D>& o,int x,int y,DXGI_FORMAT f,int samples,UINT bind,bool staging=false){D3D11_TEXTURE2D_DESC q={(UINT)x,(UINT)y,1,1,f,{(UINT)samples,0},staging?D3D11_USAGE_STAGING:D3D11_USAGE_DEFAULT,bind,staging?(UINT)D3D11_CPU_ACCESS_READ:0u,0};return SUCCEEDED(dev->CreateTexture2D(&q,nullptr,o.put()));};
        UINT levels=0;int s=software?1:4;if(s>1&&(FAILED(dev->CheckMultisampleQualityLevels(DXGI_FORMAT_B8G8R8A8_UNORM,4,&levels))||!levels))s=1;
        Com<ID3D11Texture2D> z,iz;if(!t(big,W*2,H*2,DXGI_FORMAT_B8G8R8A8_UNORM,s,D3D11_BIND_RENDER_TARGET)||!t(z,W*2,H*2,DXGI_FORMAT_D24_UNORM_S8_UINT,s,D3D11_BIND_DEPTH_STENCIL)||!t(flat,W*2,H*2,DXGI_FORMAT_B8G8R8A8_UNORM,1,D3D11_BIND_SHADER_RESOURCE)||!t(small,W,H,DXGI_FORMAT_B8G8R8A8_UNORM,1,D3D11_BIND_RENDER_TARGET)||!t(read,W,H,DXGI_FORMAT_B8G8R8A8_UNORM,1,0,true)
            ||!t(idT,W,H,DXGI_FORMAT_R8_UNORM,1,D3D11_BIND_RENDER_TARGET)||!t(iz,W,H,DXGI_FORMAT_D24_UNORM_S8_UINT,1,D3D11_BIND_DEPTH_STENCIL)||!t(idR,1,1,DXGI_FORMAT_R8_UNORM,1,0,true))return false;
        if(FAILED(dev->CreateRenderTargetView(big,nullptr,bigV.put()))||FAILED(dev->CreateDepthStencilView(z,nullptr,depthV.put()))||FAILED(dev->CreateShaderResourceView(flat,nullptr,flatS.put()))||FAILED(dev->CreateRenderTargetView(small,nullptr,smallV.put()))||FAILED(dev->CreateRenderTargetView(idT,nullptr,idV.put()))||FAILED(dev->CreateDepthStencilView(iz,nullptr,idD.put())))return false;
        w=W;h=H;pixels.assign((size_t)w*h*4,0);fit();return true;}
    static V3 toward(double yaw,double pitch){double a=(36+yaw)*3.14159265358979/180,e=std::sqrt(1-pitch*pitch);return {(float)(e*std::sin(a)),(float)(e*std::cos(a)),(float)pitch};}
    static constexpr float ringR[2]={31,42}; // round the closed PC and round the opened one
    static constexpr float lens=5.83f; // a long lens (105 mm): little distortion
    // How far back the camera must stand so that nothing leaves the picture at any angle, closed and open, for three tilts (tipped further, the ring needs more room).
    void fit(){const float centre[2][3]={{21.5f,10.5f,22},{20,29,21}};for(int o=0;o<2;o++){V3 c={centre[o][0],centre[o][1],centre[o][2]};memcpy(T[o],centre[o],12);std::vector<V3> p;for(float x:{0.f,43.f})for(float y:{0.f,21.f})for(float z:{-1.7f,46.f})p.push_back({x,y,z});if(o)for(float x:{3.6f,34.8f})for(float y:{42.f,58.f})for(float z:{11.f,24.f})p.push_back({x,y,z});
            for(int k=0;k<24;k++)p.push_back({c.x+ringR[o]*1.09f*std::cos(k*.2618f),c.y+ringR[o]*1.09f*std::sin(k*.2618f),-1.7f});
            for(int tip=0;tip<3;tip++){float d=300;for(int r=0;r<12;r++){float top=0;for(int yaw=0;yaw<360;yaw+=10){V3 f=toward(yaw,.34+tip*.24),right=unit(cross({0,0,1},f)),up=cross(f,right);for(auto& q:p){V3 v=q-(c+f*d);float z=-dot(v,f);top=std::max({top,lens*std::fabs(dot(v,right))/z,lens*w/h*std::fabs(dot(v,up))/z});}}d*=top/.97f;}D[o][tip]=tip?std::max(d,D[o][tip-1]):d;}}}
    void pose(const State& s){static const float far_[]={0,46,41,27,27,27,14};auto out=[&](int st){return (float)(far_[st]*lag(s.open,st));};const V3 gp={19,7.5f,17};
        const M4 m[]={one(),move({0,(float)(30*smooth(s.open*1.6)),0}),move({0,out(6),0}),move({0,out(5),0}),move({0,out(4),0}),move({0,out(2),0}),move({0,out(3),0}),move({0,out(3),0}),move({0,out(3),0}),move({0,out(3),0}),mul(about(0,lag(s.open,1)*3.14159265/2,gp),move({0,out(1),0}))};
        for(size_t i=0;i<groups.size();i++){auto& g=groups[i];worlds[i]=g.parent<0?m[std::min<size_t>(i,10)]:mul(about(g.axis-1,s.fans*g.flip,{g.px,g.py,g.pz}),m[std::min(g.parent,10)]);}
        double t=smooth(s.open*1.1);mid=t;V3 c={(float)(T[0][0]+(T[1][0]-T[0][0])*t),(float)(T[0][1]+(T[1][1]-T[0][1])*t),(float)(T[0][2]+(T[1][2]-T[0][2])*t)};double tip=std::clamp((s.pitch-.34)/.24,0.0,2.0);int ti=std::min((int)tip,1);auto away=[&](int o){return D[o][ti]+(D[o][ti+1]-D[o][ti])*(tip-ti);};float d=(float)(away(0)*1.06*(1-t)+away(1)*t);V3 f=toward(s.yaw,s.pitch),right=unit(cross({0,0,1},f)),up=cross(f,right),eye=c+f*d;
        float zn=d-120,zf=d+160;M4 v={{{right.x,up.x,-f.x,0},{right.y,up.y,-f.y,0},{right.z,up.z,-f.z,0},{-dot(right,eye),-dot(up,eye),dot(f,eye),1}}},p={{{lens,0,0,0},{0,lens*w/h,0,0},{0,0,zf/(zf-zn),1},{0,0,-zn*zf/(zf-zn),0}}};
        frame.vp=mul(v,p);frame.eye[0]=eye.x;frame.eye[1]=eye.y;frame.eye[2]=eye.z;
        // the studio follows the camera round, so the PC turns under still lights
        double a=-s.yaw*3.14159265358979/180;float cs=(float)std::cos(a),sn=(float)std::sin(a);const V3 set={18,35,22};auto swing=[&](V3 q){return V3{q.x*cs-q.y*sn,q.x*sn+q.y*cs,q.z};};
        for(int i=0;i<6;i++){auto& l=panels()[i];V3 at=c+swing(l.at-set),n=unit(swing(set-l.at)),u=unit(cross(n,{0,0,1})),q=cross(u,n);float* o=frame.lamp[i*3];o[0]=at.x;o[1]=at.y;o[2]=at.z;o[3]=l.w/2;o[4]=u.x;o[5]=u.y;o[6]=u.z;o[7]=l.h/2;o[8]=q.x;o[9]=q.y;o[10]=q.z;}
        frame.look[0]=(float)smooth(s.open*1.2);frame.look[1]=(float)s.lights;}
    template<class T> void put(ID3D11Buffer* b,const T& v){D3D11_MAPPED_SUBRESOURCE m;if(SUCCEEDED(ctx->Map(b,0,D3D11_MAP_WRITE_DISCARD,0,&m))){memcpy(m.pData,&v,sizeof(v));ctx->Unmap(b,0);}}
    void bind(ID3D11PixelShader* p){UINT st=16,of=0;ID3D11Buffer* v=vb;ctx->IASetVertexBuffers(0,1,&v,&st,&of);ctx->IASetIndexBuffer(ib,DXGI_FORMAT_R32_UINT,0);ctx->IASetInputLayout(layout);ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);ID3D11Buffer* c[]={cf,cc,cg};ctx->VSSetConstantBuffers(0,3,c);ctx->PSSetConstantBuffers(0,3,c);
        ctx->VSSetShader(vs,nullptr,0);ctx->PSSetShader(p,nullptr,0);ID3D11ShaderResourceView* t=tex;ctx->PSSetShaderResources(0,1,&t);ID3D11SamplerState* s=samp;ctx->PSSetSamplers(0,1,&s);ctx->RSSetState(raster);}
    static bool fitted(int group,int ram){if(group<6||group>9)return true;int k=group-6;return ram>=3?true:ram==1?k==1:k==1||k==3;}
    void pieces(const State& s,bool ids,bool clear){double top=0;for(double v:s.hot)top=std::max(top,v);
        for(size_t i=0;i<groups.size();i++){auto& g=groups[i];if((i==1)!=clear||!fitted((int)i,s.ram))continue;double lit=g.part>=0?s.hot[g.part]:0;GroupData d{};d.world=worlds[i];d.part[0]=(float)lit;d.part[1]=(float)std::max(0.0,.62*(top-lit));d.part[2]=(float)(1-smooth(s.open*2.4));d.part[3]=ids?(g.part+1)/255.f:0;put(cg,d);ctx->DrawIndexed(g.count,g.first,0);}}
    bool draw(const State& s,COLORREF back,int W,int H){if(stage!=2||W<8||H<8)return false;if(!resize(W,H)){lost();return false;}
        frame.back[0]=GetRValue(back)/255.f;frame.back[1]=GetGValue(back)/255.f;frame.back[2]=GetBValue(back)/255.f;frame.back[3]=1;pose(s);put(cf,frame);
        D3D11_VIEWPORT v={0,0,(float)w*2,(float)h*2,0,1};ctx->RSSetViewports(1,&v);ID3D11RenderTargetView* t=bigV;ctx->OMSetRenderTargets(1,&t,depthV);ctx->ClearRenderTargetView(bigV,frame.back);ctx->ClearDepthStencilView(depthV,D3D11_CLEAR_DEPTH,1,0);ctx->OMSetBlendState(nullptr,nullptr,~0u);ctx->OMSetDepthStencilState(nullptr,0);bind(ps);pieces(s,false,false);
        ctx->OMSetBlendState(blend,nullptr,~0u);ctx->OMSetDepthStencilState(depthRead,0);{GroupData g{};float k=(float)mid;V3 f=toward(s.yaw,0);g.world.m[0][0]=f.x;g.world.m[0][1]=f.y;g.world.m[0][2]=(float)std::max(.22,std::fabs(s.pitch));g.world.m[0][3]=(float)(.62+.38*s.grip);
            g.part[0]=T[0][0]+(T[1][0]-T[0][0])*k;g.part[1]=T[0][1]+(T[1][1]-T[0][1])*k;g.part[2]=ringR[0]+(ringR[1]-ringR[0])*k;g.part[3]=-1.7f;put(cg,g);ctx->IASetInputLayout(nullptr);ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);ctx->VSSetShader(ringv,nullptr,0);ctx->PSSetShader(ring,nullptr,0);ctx->Draw(4,0);bind(ps);}
        if(s.open<.42){ctx->PSSetShader(glass,nullptr,0);pieces(s,false,true);}ctx->OMSetBlendState(nullptr,nullptr,~0u);ctx->OMSetDepthStencilState(nullptr,0);
        ctx->ResolveSubresource(flat,0,big,0,DXGI_FORMAT_B8G8R8A8_UNORM);t=smallV;v={0,0,(float)w,(float)h,0,1};ctx->RSSetViewports(1,&v);ctx->OMSetRenderTargets(1,&t,nullptr);ctx->IASetInputLayout(nullptr);ctx->VSSetShader(full,nullptr,0);ctx->PSSetShader(shrink,nullptr,0);ID3D11ShaderResourceView* r=flatS;ctx->PSSetShaderResources(0,1,&r);ctx->Draw(3,0);r=nullptr;ctx->PSSetShaderResources(0,1,&r);
        ctx->CopyResource(read,small);D3D11_MAPPED_SUBRESOURCE m;if(FAILED(ctx->Map(read,0,D3D11_MAP_READ,0,&m))){lost();return false;}for(int y=0;y<h;y++)memcpy(&pixels[(size_t)y*w*4],(BYTE*)m.pData+(size_t)y*m.RowPitch,(size_t)w*4);ctx->Unmap(read,0);return true;}
    // The part under a pixel of the last picture drawn (-1 = none).
    int at(const State& s,int x,int y){if(stage!=2||!w||x<0||y<0||x>=w||y>=h)return -1;D3D11_VIEWPORT v={0,0,(float)w,(float)h,0,1};ctx->RSSetViewports(1,&v);ID3D11RenderTargetView* t=idV;const float none[4]={};ctx->OMSetRenderTargets(1,&t,idD);ctx->ClearRenderTargetView(idV,none);ctx->ClearDepthStencilView(idD,D3D11_CLEAR_DEPTH,1,0);bind(ident);pieces(s,true,false);
        D3D11_BOX b={(UINT)x,(UINT)y,0,(UINT)x+1,(UINT)y+1,1};ctx->CopySubresourceRegion(idR,0,0,0,0,idT,0,&b);D3D11_MAPPED_SUBRESOURCE m;int r=-1;if(SUCCEEDED(ctx->Map(idR,0,D3D11_MAP_READ,0,&m))){r=(int)*(BYTE*)m.pData-1;ctx->Unmap(idR,0);}return r;}
    void lost(){stage=-1;} // the driver was updated or reset: the page asks for a new one when it opens again
};
}
