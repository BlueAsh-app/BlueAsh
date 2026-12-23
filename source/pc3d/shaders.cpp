// Compiles pc.hlsl into source/pc_shaders.h: g++ source/pc3d/shaders.cpp -o x.exe -municode && x.exe source/pc3d/pc.hlsl source/pc_shaders.h
#include <windows.h>
#include <d3dcommon.h>
#include <cstdio>
#include <string>
typedef HRESULT(WINAPI* Compile)(LPCVOID,SIZE_T,LPCSTR,const void*,void*,LPCSTR,LPCSTR,UINT,UINT,ID3DBlob**,ID3DBlob**);
int wmain(int n,wchar_t** a){if(n<3)return 2;FILE* f=_wfopen(a[1],L"rb");if(!f)return 2;std::string s(1<<20,0);s.resize(fread(&s[0],1,s.size(),f));fclose(f);
    auto c=(Compile)(void*)GetProcAddress(LoadLibraryW(L"d3dcompiler_47.dll"),"D3DCompile");if(!c)return 3;f=_wfopen(a[2],L"wb");fputs("#pragma once\n// Generated from source/pc3d/pc.hlsl by source/pc3d/shaders.cpp.\nnamespace pcshader {\n",f);
    const char* list[][2]={{"vs","vs_4_0"},{"ps","ps_4_0"},{"glass","ps_4_0"},{"id","ps_4_0"},{"ringv","vs_4_0"},{"ring","ps_4_0"},{"full","vs_4_0"},{"shrink","ps_4_0"}};
    for(auto& e:list){ID3DBlob *b=nullptr,*err=nullptr;HRESULT r=c(s.data(),s.size(),"pc.hlsl",nullptr,nullptr,e[0],e[1],1<<15,0,&b,&err);if(err)printf("%s\n",(const char*)err->GetBufferPointer());if(FAILED(r)){fclose(f);return 1;}
        auto* p=(const unsigned char*)b->GetBufferPointer();size_t z=b->GetBufferSize();fprintf(f,"inline const unsigned char %s[]={",e[0]);for(size_t i=0;i<z;i++)fprintf(f,"%u%s",p[i],i+1<z?",":"");fputs("};\n",f);printf("%s %zu\n",e[0],z);}
    fputs("}\n",f);fclose(f);return 0;}
