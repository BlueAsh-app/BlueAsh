// Test builds for the promo videos (FILM=1 sh bench/tt-build.sh ...): the pointer is the one bench/film.ps1 plays
// (window properties FilmX/FilmY, screen pixels), never the person's own, and questions answer themselves.
#pragma once
#include <windows.h>
#include <commctrl.h>
inline BOOL filmTrack(TRACKMOUSEEVENT*){return TRUE;}
inline BOOL filmCursor(POINT* p){HWND h=FindWindowW(L"ModeSwitchTT",nullptr);HANDLE x=h?GetPropW(h,L"FilmX"):nullptr,y=h?GetPropW(h,L"FilmY"):nullptr;if(!x||!y)return (GetCursorPos)(p);p->x=(LONG)(LONG_PTR)x;p->y=(LONG)(LONG_PTR)y;return TRUE;}
inline int filmBox(HWND,const wchar_t*,const wchar_t*,UINT f){return (f&15)==MB_YESNO?IDNO:IDOK;}
#define TrackMouseEvent(t) filmTrack(t)
#define MessageBoxW filmBox
