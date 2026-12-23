#pragma once
// How the bell list and the language list come and go: the window is painted in full while still invisible, then fades in
// and settles a few pixels down (and back out the same way). Windows blends it, so nothing is repainted on the way. The
// lists used to unroll through a growing window region: rows showed before they were painted (white lines) and jerked.
// Clicking again while it is still closing turns it round. The popup needs WS_EX_LAYERED and calls step() from timer 1.
#include <map>
#include <chrono>
namespace popfade {
struct State{double v=0;bool out=false;std::chrono::steady_clock::time_point t;int x=0,y=0;};
inline std::map<HWND,State> all;
// The button under the popup was pressed while it was open: that press closed it (it lost activation), its click must not open it again.
inline HWND swallow=nullptr;
inline void apply(HWND h,State& s){double e=1-(1-s.v)*(1-s.v)*(1-s.v);SetLayeredWindowAttributes(h,0,(BYTE)std::lround(255*e),LWA_ALPHA);SetWindowPos(h,nullptr,s.x,s.y-(int)std::lround(10*(1-e)),0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);}
inline void open(HWND h){auto it=all.find(h);if(it==all.end()){State s;RECT r;GetWindowRect(h,&r);s.x=r.left;s.y=r.top;it=all.emplace(h,s).first;apply(h,it->second);ShowWindow(h,SW_SHOW);UpdateWindow(h);}
 it->second.out=false;it->second.t=std::chrono::steady_clock::now();SetForegroundWindow(h);SetTimer(h,1,10,nullptr);}
inline bool closing(HWND h){auto it=all.find(h);return it!=all.end()&&it->second.out;}
inline void close(HWND h){auto it=all.find(h);if(it==all.end()||it->second.out)return;it->second.out=true;it->second.t=std::chrono::steady_clock::now();SetTimer(h,1,10,nullptr);}
// One frame; true when a closing popup is gone from view (the caller destroys it).
inline bool step(HWND h){auto it=all.find(h);if(it==all.end())return false;auto& s=it->second;auto now=std::chrono::steady_clock::now();double d=std::min(40.0,std::chrono::duration<double,std::milli>(now-s.t).count());s.t=now;
 s.v=std::clamp(s.v+(s.out?-d/130:d/190),0.0,1.0);apply(h,s);if(s.v>=1||s.v<=0)KillTimer(h,1);return s.out&&s.v<=0;}
inline void gone(HWND h){all.erase(h);}
// Lost activation: close, and remember when it was the popup's own button that was pressed.
inline void deactivated(HWND h,HWND button){POINT p;GetCursorPos(&p);RECT r;GetWindowRect(button,&r);if(PtInRect(&r,p)&&GetAsyncKeyState(VK_LBUTTON)<0)swallow=button;close(h);}
inline bool swallowed(HWND button){bool y=swallow==button;swallow=nullptr;return y;}
}
