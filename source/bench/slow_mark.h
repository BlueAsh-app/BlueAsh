#pragma once
// Test copies only: SLOW("name") writes how long the rest of its block took to BLUEASH_SLOW_LOG (all of it over 2 ms). The
// message loop is marked too, so every pause of the window shows with its cause. Read with bench/slow.ps1.
#ifdef BLUEASH_TT
#include <windows.h>
#include <cstdio>
#include <cstdlib>
struct SlowMark{const char* n;unsigned a,b;LARGE_INTEGER t;static int& depth(){static int d=0;return d;}
 SlowMark(const char* s,unsigned x=0,unsigned y=0):n(s),a(x),b(y){QueryPerformanceCounter(&t);depth()++;}
 ~SlowMark(){depth()--;static const char* f=getenv("BLUEASH_SLOW_LOG");if(!f)return;LARGE_INTEGER e,q;QueryPerformanceCounter(&e);QueryPerformanceFrequency(&q);double ms=(e.QuadPart-t.QuadPart)*1000.0/q.QuadPart;if(ms<2)return;
  static FILE* o=fopen(f,"a");if(o){fprintf(o,"%lu %*s%s %x %x %.1f\n",(unsigned long)GetTickCount(),depth()*2,"",n,a,b,ms);fflush(o);}}};
// SLOWSUM("name"): short pieces called many times, added up and written with the paint around them (slowSums()).
struct SlowSum{const char* n;double ms=0;int calls=0;SlowSum* next;static SlowSum*& all(){static SlowSum* a=nullptr;return a;}SlowSum(const char* s):n(s),next(all()){all()=this;}};
struct SlowAdd{SlowSum& s;LARGE_INTEGER t;SlowAdd(SlowSum& x):s(x){QueryPerformanceCounter(&t);}~SlowAdd(){LARGE_INTEGER e,q;QueryPerformanceCounter(&e);QueryPerformanceFrequency(&q);s.ms+=(e.QuadPart-t.QuadPart)*1000.0/q.QuadPart;s.calls++;}};
inline void slowSums(){for(auto* s=SlowSum::all();s;s=s->next){const char* f=getenv("BLUEASH_SLOW_LOG");if(f&&s->ms>=1){static FILE* o=fopen(f,"a");if(o){fprintf(o,"%lu     sum-%s %d %.1f\n",(unsigned long)GetTickCount(),s->n,s->calls,s->ms);fflush(o);}}s->ms=0;s->calls=0;}}
// SLOWGAP("name"): the time since it was last passed, for the evenness of an animation.
inline void slowGap(const char* n,LARGE_INTEGER& last){LARGE_INTEGER e,q;QueryPerformanceCounter(&e);QueryPerformanceFrequency(&q);double ms=(e.QuadPart-last.QuadPart)*1000.0/q.QuadPart;last=e;const char* f=getenv("BLUEASH_SLOW_LOG");static FILE* o=f?fopen(f,"a"):nullptr;if(o&&ms<1000){fprintf(o,"%lu gap-%s %.1f\n",(unsigned long)GetTickCount(),n,ms);fflush(o);}}
#define SLOWGAP(x) do{static LARGE_INTEGER slowLast_={};slowGap(x,slowLast_);}while(0)
#define SLOWSUM(x) static SlowSum slowSum_(x);SlowAdd slowAdd_(slowSum_)
#define SLOW(...) SlowMark slowMark(__VA_ARGS__)
#else
#define SLOW(...) ((void)0)
#define SLOWSUM(x) ((void)0)
#define SLOWGAP(x) ((void)0)
inline void slowSums(){}
#endif
