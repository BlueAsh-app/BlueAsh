#pragma once
// Pictures of parts (PUBG attachments, the PC of 내 PC 성능 체크): rendered in 3D, or the earlier line drawings. One choice for both, kept in the registry.
namespace artstyle {
inline int& kept(){static int v=-1;return v;}
inline bool line(){int& v=kept();if(v<0)v=regString(configPath,L"ArtStyle")==L"line"?1:0;return v==1;}
inline void set(bool on){kept()=on?1:0;saveString(configPath,L"ArtStyle",on?L"line":L"3d");}
// The two buttons that show the choice: the picked one wears the accent.
inline void mark(HWND page,int id3d,int idLine){for(int i=0;i<2;i++){HWND b=GetDlgItem(page,i?idLine:id3d);LONG_PTR on=(i==1)==line()?4:0;if(b&&GetWindowLongPtrW(b,GWLP_USERDATA)!=on){SetWindowLongPtrW(b,GWLP_USERDATA,on);InvalidateRect(b,nullptr,FALSE);}}}
}
