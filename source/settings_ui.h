#pragma once
#include "i18n.h"
// Included after the shared Win32 drawing helpers.
HWND addSetting(HWND parent,const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int height,int id=0){
    if(!_wcsicmp(cls,L"COMBOBOX"))style|=CBS_OWNERDRAWFIXED|CBS_HASSTRINGS; // items drawn in the theme (drawComboItem)
    HWND c=CreateWindowExW(0,cls,i18n::text(text),WS_CHILD|WS_VISIBLE|style,x,y,w,height,parent,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);
    SendMessageW(c,WM_SETFONT,(WPARAM)font,TRUE);darkControl(c,cls);return c;
}
// Page building blocks shared by every settings page (a child 736x622 under the main header; content x 24~712).
// Label kinds: 0 text, 1 muted hint (small), 2 section heading (bold). WM_CTLCOLORSTATIC reads the kind back (pageStatic).
HWND pageLabel(HWND parent,const wchar_t* text,int x,int y,int w,int height,int kind=0,int id=0){
    HWND c=addSetting(parent,L"STATIC",text,0,x,y,w,height,id);SetWindowLongPtrW(c,GWLP_USERDATA,kind);
    if(kind){SendMessageW(c,WM_SETFONT,(WPARAM)(kind==1?smallFont:boldFont),TRUE);}return c;
}
// Bottom-row buttons sit at y 556; the page's main action (저장) is marked primary and drawn cobalt.
HWND pageButton(HWND parent,const wchar_t* text,int x,int y,int w,int id,bool primary=false){
    HWND c=addSetting(parent,L"BUTTON",text,BS_OWNERDRAW|WS_TABSTOP,x,y,w,40,id);if(primary)SetWindowLongPtrW(c,GWLP_USERDATA,1);return c;
}
LRESULT pageStatic(WPARAM wp,LPARAM lp){HDC dc=(HDC)wp;SetTextColor(dc,GetWindowLongPtrW((HWND)lp,GWLP_USERDATA)==1?muted:ink);SetBkColor(dc,panel);return staticBackground(dc,(HWND)lp);}
// Switches (2.21): owner-drawn buttons whose state is GWLP_USERDATA 2 (off) / 3 (on); drawButton draws the track and the
// label. checkBox/checked work for them and for ordinary check boxes.
HWND pageSwitch(HWND parent,const wchar_t* text,int x,int y,int w,int height,int id){HWND c=addSetting(parent,L"BUTTON",text,BS_OWNERDRAW|WS_TABSTOP,x,y,w,height,id);SetWindowLongPtrW(c,GWLP_USERDATA,2);return c;}
bool isSwitch(HWND c){LONG_PTR v=GetWindowLongPtrW(c,GWLP_USERDATA);return (v==2||v==3)&&(GetWindowLongW(c,GWL_STYLE)&BS_TYPEMASK)==BS_OWNERDRAW;}
void checkBox(HWND h,int id,bool on){HWND c=GetDlgItem(h,id);if(c&&isSwitch(c)){if(GetWindowLongPtrW(c,GWLP_USERDATA)!=(on?3:2)){SetWindowLongPtrW(c,GWLP_USERDATA,on?3:2);InvalidateRect(c,nullptr,FALSE);}return;}SendDlgItemMessageW(h,id,BM_SETCHECK,on?BST_CHECKED:BST_UNCHECKED,0);}
bool checked(HWND h,int id){HWND c=GetDlgItem(h,id);if(c&&isSwitch(c))return GetWindowLongPtrW(c,GWLP_USERDATA)==3;return SendDlgItemMessageW(h,id,BM_GETCHECK,0,0)==BST_CHECKED;}
// Profile sliders (2.21): each mirrors the edit box id-100. It reads the value from the box and writes it back when
// dragged or moved with the arrow keys; an empty box (the channels differ) shows no knob.
namespace valueSlider{
struct Range{int low,high;bool gamma;};
inline Range range(int id){switch(id){case 150:return {30,150,false};case 151:return {60,150,false}; /* brightness: under 30 the driver ignores it, over 150 the screen washes out white */case 152:return {70,250,true}; /* contrast and gamma: the readable limits (settings::readable) */case 154:return {0,359,false};default:return {0,100,false};}}
inline bool read(HWND s,int& v){wchar_t b[32]={};GetDlgItemTextW(GetParent(s),GetDlgCtrlID(s)-100,b,32);unsigned u=0;auto r=range(GetDlgCtrlID(s));if(!(r.gamma?settings::parseGamma(b,u):settings::integer(b,u)))return false;v=std::clamp((int)u,r.low,r.high);return true;}
inline void write(HWND s,int v){auto r=range(GetDlgCtrlID(s));v=std::clamp(v,r.low,r.high);SetDlgItemTextW(GetParent(s),GetDlgCtrlID(s)-100,(r.gamma?settings::gammaText((unsigned)v):std::to_wstring(v)).c_str());}
constexpr int pad=9;
inline int at(HWND s,int x){RECT c;GetClientRect(s,&c);auto r=range(GetDlgCtrlID(s));int span=std::max(1,(int)c.right-2*pad);return r.low+(int)std::lround((double)(x-pad)*(r.high-r.low)/span);}
inline LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==WM_PAINT){PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT c;GetClientRect(h,&c);HDC mem=CreateCompatibleDC(dc);HBITMAP bmp=CreateCompatibleBitmap(dc,std::max(1L,c.right),std::max(1L,c.bottom));auto o=SelectObject(mem,bmp);FillRect(mem,&c,panelBrush);
  int cy=c.bottom/2,v=0;bool has=read(h,v);auto r=range(GetDlgCtrlID(h));int x=pad+(int)((long long)(v-r.low)*(c.right-2*pad)/std::max(1,r.high-r.low));
  roundBox(mem,{pad,cy-2,c.right-pad,cy+3},well,well,5);
  if(has){if(x>pad){roundBox(mem,{pad,cy-2,x,cy+3},blue,blue,5);}painting::circle(mem,{x-8,cy-8,x+8,cy+8},ink,GetFocus()==h?blue:CLR_NONE,2.f);}
  BitBlt(dc,0,0,c.right,c.bottom,mem,0,0,SRCCOPY);SelectObject(mem,o);DeleteObject(bmp);DeleteDC(mem);EndPaint(h,&ps);return 0;}
 if(m==WM_ERASEBKGND)return 1;
 if(m==WM_GETDLGCODE)return DLGC_WANTARROWS;
 if(m==WM_LBUTTONDOWN){SetFocus(h);SetCapture(h);}
 if(m==WM_LBUTTONDOWN||(m==WM_MOUSEMOVE&&GetCapture()==h)){write(h,at(h,(short)LOWORD(l)));InvalidateRect(h,nullptr,FALSE);return 0;}
 if(m==WM_LBUTTONUP&&GetCapture()==h){ReleaseCapture();return 0;}
 if(m==WM_KEYDOWN&&(w==VK_LEFT||w==VK_RIGHT)){int v=0;auto r=range(GetDlgCtrlID(h));if(!read(h,v)){int id=GetDlgCtrlID(h);v=id>=150&&id<=152?100:r.low;}/* empty box: brightness/contrast 100, gamma 1.00, others their minimum */write(h,v+(w==VK_RIGHT?1:-1));InvalidateRect(h,nullptr,FALSE);return 0;}
 if(m==WM_SETFOCUS||m==WM_KILLFOCUS)InvalidateRect(h,nullptr,FALSE);
 return DefWindowProcW(h,m,w,l);
}
inline void registerClass(){static bool done=false;if(done){return;}done=true;WNDCLASSW wc={};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"BlueAshValueSlider";wc.hCursor=LoadCursorW(nullptr,IDC_HAND);RegisterClassW(&wc);}
}
settings::Profiles draft;
int editProfile=0,editChannel=0;
// Items 4+ of the profile list are PC games (gameswitch::rows); a game without its own entry shows 게임 모드's values.
std::vector<gameswitch::Row> editRows;std::map<std::wstring,settings::Profile> gameDraft;
settings::Profile shownProfile(){if(editProfile<4)return draft[editProfile];auto f=gameDraft.find(editRows[editProfile-4].dir);return f!=gameDraft.end()?f->second:draft[1];}
void addGameRows(HWND h){if(!editRows.empty())return;editRows=gameswitch::rows;HWND box=GetDlgItem(h,60);for(auto& r:editRows){SendMessageW(box,CB_ADDSTRING,0,(LPARAM)r.name.c_str());}}
bool filling=false,colorDirty[3]={};
void fillColorEditor(HWND h){
    filling=true;const auto p=shownProfile();int c=editChannel?editChannel-1:0;
    SetDlgItemTextW(h,50,std::to_wstring(p.brightness[c]).c_str());
    SetDlgItemTextW(h,51,std::to_wstring(p.contrast[c]).c_str());
    SetDlgItemTextW(h,52,settings::gammaText(settings::channelGamma(p,c)).c_str());
    if(!editChannel)for(int i=0;i<3;i++){
        bool mixed=i==0?(p.brightness[0]!=p.brightness[1]||p.brightness[0]!=p.brightness[2]):i==1?(p.contrast[0]!=p.contrast[1]||p.contrast[0]!=p.contrast[2]):(p.gamma!=p.greenGamma||p.gamma!=p.blueGamma);
        if(mixed){SetDlgItemTextW(h,50+i,L"");SendDlgItemMessageW(h,50+i,EM_SETCUEBANNER,TRUE,(LPARAM)i18n::text(L"채널별 값 다름"));}
    }
    SetDlgItemTextW(h,53,std::to_wstring(p.vibrance).c_str());
    SetDlgItemTextW(h,54,std::to_wstring(p.hue).c_str());
    SetDlgItemTextW(h,55,std::to_wstring(p.volume).c_str());
    checkBox(h,57,p.extended);
    for(auto& dirty:colorDirty){dirty=false;}
    filling=false;
}
bool collectColorEditor(HWND h){
    auto p=shownProfile();unsigned values[3]={};
    for(int i=0;i<3;i++)if(colorDirty[i]){
        bool ok=i==2?settings::parseGamma(field(h,50+i),values[i]):settings::integer(field(h,50+i),values[i])&&values[i]<=199;
        if(!ok){SetDlgItemTextW(h,59,i18n::text(L"밝기 30~150, 대비 60~150, 감마 0.70~2.50 사이로 넣어 주세요."));return false;}
    }
    if(!settings::parseVolume(field(h,53),p.vibrance)||!settings::integer(field(h,54),p.hue)||p.hue>359||!settings::parseVolume(field(h,55),p.volume)){
        SetDlgItemTextW(h,59,i18n::text(L"선명도·볼륨은 0~100, 색조는 0~359 사이로 넣어 주세요."));return false;
    }
    for(int c=0;c<3;c++)if(!editChannel||c==editChannel-1){
        if(colorDirty[0])p.brightness[c]=std::clamp(values[0],30u,150u);
        if(colorDirty[1])p.contrast[c]=values[1];
        if(colorDirty[2])settings::setGamma(p,c,values[2]);
    }
    p.extended=checked(h,57);if(!p.extended)settings::allGamma(p,p.gamma);settings::readable(p);
    if(editProfile<4)draft[editProfile]=p;else{auto& id=editRows[editProfile-4].dir;if(gameDraft.count(id)||!gameswitch::same(p,draft[1]))gameDraft[id]=p;} /* an untouched game gets no entry: it will not switch modes */
    return true;
}
bool readEditor(HWND h,settings::Profile& p){p=shownProfile();unsigned values[3]={};
    for(int i=0;i<3;i++)if(colorDirty[i]){bool ok=i==2?settings::parseGamma(field(h,50+i),values[i]):settings::integer(field(h,50+i),values[i])&&values[i]<=199;if(!ok)return false;}
    if(!settings::parseVolume(field(h,53),p.vibrance)||!settings::integer(field(h,54),p.hue)||p.hue>359||!settings::parseVolume(field(h,55),p.volume))return false;
    for(int c=0;c<3;c++)if(!editChannel||c==editChannel-1){if(colorDirty[0])p.brightness[c]=std::clamp(values[0],30u,150u);if(colorDirty[1])p.contrast[c]=values[1];if(colorDirty[2])settings::setGamma(p,c,values[2]);}
    p.extended=checked(h,57);if(!p.extended)settings::allGamma(p,p.gamma);settings::readable(p);return true;}
// Is the profile on the page the one the current mode uses (then saving applies it, otherwise it waits for its mode)?
bool editingInUse(){if(!fps)return editProfile==0;if(appliedProfileIndex==4)return editProfile>=4&&editProfile-4<(int)editRows.size()&&editRows[editProfile-4].dir==gameProfileId;return editProfile==appliedProfileIndex;}
void storeColorEditor(HWND h){
    if(!collectColorEditor(h))return;
    bool automatic=checked(h,58);
    if(automatic){draft[0].extended=true;draft[2].extended=true;draft[3].extended=true;}
    if(!saveString(configPath,L"ProfilesV2",settings::encodeV2(draft,automatic))){SetDlgItemTextW(h,59,i18n::text(L"저장하지 못했습니다. 기존 설정은 그대로입니다."));return;}
    std::map<std::wstring,settings::Profile> keep;for(auto& [k,v]:gameDraft){if(k.size()<=200)keep[k]=v;}
    if(!saveString(configPath,L"GameProfiles",gameprofiles::encodeProfiles(keep))){SetDlgItemTextW(h,59,i18n::text(L"저장하지 못했습니다. 기존 설정은 그대로입니다."));return;}
    gameProfiles=keep;gameswitch::setDirs();
    profiles=draft;autoGame=automatic;fillColorEditor(h);
    for(int id:{1,2,61,62}){InvalidateRect(GetDlgItem(win,id),nullptr,TRUE);}
    // The preview goes back first; then the profile the current mode uses is applied (pinned, so the normal profile
    // applies even before any mode was applied this run); a profile of another mode waits for that mode.
    endPreview();if(!editingInUse()){SetDlgItemTextW(h,59,i18n::text(L"저장했습니다. 이 프로필을 쓰는 모드에서 적용됩니다."));return;}
    bool ok=changeMode(fps,fps?appliedProfileIndex:0);
    SetDlgItemTextW(h,59,ok?i18n::text(L"저장했습니다. 지금 모드에도 바로 적용했습니다."):i18n::text(L"저장은 했지만 적용하지 못했습니다. 컨트롤 센터의 오류 문구를 확인하세요."));
}
// 모드 설정 has two tabs, each its own page: switching asks the main window to open the other one (90 -> 32, 91 -> 34).
// The tabs sit above the page's panels, on the window backdrop (2.21).
void modeTabs(HWND h){addSetting(h,L"BUTTON",i18n::text(L"컬러 & 사운드"),BS_OWNERDRAW|WS_TABSTOP,12,2,180,38,90);addSetting(h,L"BUTTON",i18n::text(L"모드 변경 단축키"),BS_OWNERDRAW|WS_TABSTOP,202,2,250,38,91);}
// Both tab pages paint the backdrop and their own panels (no picture behind them), off-screen and copied once.
void pagePanels(HWND h,HDC target,const std::function<void(HDC)>& draw){
    RECT r={};GetClientRect(h,&r);HDC dc=CreateCompatibleDC(target);HBITMAP bmp=CreateCompatibleBitmap(target,std::max(1L,r.right),std::max(1L,r.bottom));auto old=SelectObject(dc,bmp);
    {POINT o={};MapWindowPoints(h,win,&o,1);if(!copyBackdrop(dc,r,o)){FillRect(dc,&r,backgroundBrush);}}draw(dc);
    BitBlt(target,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);
}
// The status line (59) of the tab pages sits on the backdrop below the panels. The label stays hidden and only keeps
// the text (SetDlgItemTextW as before); setting it repaints that spot of the page, which draws the text (drawStatus).
WNDPROC statusBase=nullptr;
LRESULT CALLBACK statusProc(HWND h,UINT m,WPARAM w,LPARAM l){LRESULT r=CallWindowProcW(statusBase,h,m,w,l);if(m==WM_SETTEXT){RECT q;GetWindowRect(h,&q);MapWindowPoints(nullptr,GetParent(h),(POINT*)&q,2);InvalidateRect(GetParent(h),&q,TRUE);}return r;}
void canvasStatus(HWND page){HWND c=pageLabel(page,L"",204,556,356,40,1,59);ShowWindow(c,SW_HIDE);WNDPROC old=(WNDPROC)SetWindowLongPtrW(c,GWLP_WNDPROC,(LONG_PTR)statusProc);if(!statusBase)statusBase=old;}
void drawStatus(HWND page,HDC dc){wchar_t t[512]={};GetDlgItemTextW(page,59,t,512);if(*t)textAt(dc,t,{204,558,560,598},smallFont,muted,DT_LEFT|DT_WORDBREAK);}
// Layout (2.21.2): one quiet row for profile and channel, then the two colour panels and the options; nothing else.
void paintProfilePage(HDC dc){
    COLORREF ac=RGB(84,140,255),ri=RGB(196,208,232);HBRUSH sep=CreateSolidBrush(line);
    for(RECT p:std::initializer_list<RECT>{{12,48,840,120},{12,134,422,378},{430,134,840,378},{12,388,840,544}})roundBox(dc,p,panel,line,18);
    roundBox(dc,{28,428,824,474},rowFill,rowFill,14);roundBox(dc,{28,482,824,528},rowFill,rowFill,14); // the automatic-switch row (switch + gear), like 게임 도우미's feature rows
    for(RECT d:std::initializer_list<RECT>{{426,64,427,104},{28,210,406,211},{446,210,824,211},{28,264,406,265},{28,316,406,317},{446,264,824,265},{446,316,824,317}}){painting::hairline(dc,d,sep);}DeleteObject(sep);
    glyph(dc,0xE81E,{26,66,62,102},tileFont,ac);textAt(dc,i18n::text(L"프로필"),{72,66,190,102},boldFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    glyph(dc,0xE701,{442,66,478,102},tileFont,ac);textAt(dc,i18n::text(L"채널"),{488,66,600,102},boldFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    glyph(dc,0xE7F4,{24,150,62,190},tileFont,ac);textAt(dc,i18n::text(L"디스플레이 컬러"),{74,148,410,172},sectionFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);textAt(dc,i18n::text(L"게임 화면의 색감과 밝기를 조정합니다."),{74,175,410,197},smallFont,muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    glyph(dc,0xE790,{442,150,480,190},tileFont,ac);textAt(dc,i18n::text(L"고급 컬러"),{492,148,828,172},sectionFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);textAt(dc,i18n::text(L"더 세밀한 화면 표현을 조정합니다."),{492,175,828,197},smallFont,muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    if(painting::token){Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);Gdiplus::Pen pen(painting::color(ri),1.6f);painting::roundCaps(pen);Gdiplus::SolidBrush fill(painting::color(ri));
        // contrast: a circle half filled; sharpness: a half-filled triangle; hue: a circle split in three
        g.DrawEllipse(&pen,33.f,281.f,18.f,18.f);g.FillPie(&fill,33.f,281.f,18.f,18.f,90.f,180.f);
        Gdiplus::PointF tri[]={{460.f,229.f},{470.f,247.f},{450.f,247.f}},half[]={{460.f,229.f},{470.f,247.f},{460.f,247.f}};g.DrawPolygon(&pen,tri,3);g.FillPolygon(&fill,half,3);
        g.DrawEllipse(&pen,451.f,281.f,18.f,18.f);g.FillPie(&fill,451.f,281.f,18.f,18.f,-90.f,120.f);g.DrawLine(&pen,460.f,290.f,460.f,281.f);g.DrawLine(&pen,460.f,290.f,468.f,295.f);g.DrawLine(&pen,460.f,290.f,452.f,295.f);}
    glyph(dc,0xE706,{26,224,58,252},iconFont,ri);textAt(dc,L"γ",{26,328,58,356},sectionFont,ri,DT_CENTER|DT_VCENTER|DT_SINGLELINE);glyph(dc,0xE995,{444,328,476,356},iconFont,ri);
    glyph(dc,0xE713,{22,394,58,430},tileFont,ac);std::wstring more=i18n::text(L"추가 옵션");SIZE ts={};auto of=SelectObject(dc,boldFont);GetTextExtentPoint32W(dc,more.c_str(),(int)more.size(),&ts);SelectObject(dc,of);
    textAt(dc,more,{72,398,72+ts.cx+4,422},boldFont,ink);textAt(dc,i18n::text(L"환경에 맞게 자동 적용 기능을 설정합니다."),{86+ts.cx,398,828,422},smallFont,muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
}
inline bool modeTabClick(int id){if(id!=90&&id!=91)return false;if(id-90!=modeTab)PostMessageW(win,WM_COMMAND,MAKEWPARAM(id==90?32:34,BN_CLICKED),0);return true;}
// 프로필 > 추가 옵션 > 톱니바퀴: a small popup (the bell list's look) with how the automatic switch works.
// ① 감마만 바꾸기 (AutoGammaOnly) ② 프로필에서 따로 설정한 게임만 (AutoSetOnly, default on). Click away or Esc closes it.
HWND autoMenu=nullptr;
LRESULT CALLBACK autoMenuProc(HWND h,UINT m,WPARAM w,LPARAM l){switch(m){
 case WM_CREATE:{pageSwitch(h,i18n::text(L"감마만 바꾸기 (선명도·색조는 그대로)"),30,84,380,30,67);SetPropW(GetDlgItem(h,67),L"BlueAsh.OnRow",(HANDLE)1);checkBox(h,67,regString(configPath,L"AutoGammaOnly")==L"1");
  pageSwitch(h,i18n::text(L"프로필에서 따로 설정한 게임만 (끄면 모든 게임)"),30,142,380,30,68);SetPropW(GetDlgItem(h,68),L"BlueAsh.OnRow",(HANDLE)1);checkBox(h,68,regString(configPath,L"AutoSetOnly")!=L"0");return 0;}
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);HBRUSH b=CreateSolidBrush(panel);FillRect(dc,&r,b);DeleteObject(b);
  textAt(dc,i18n::text(L"자동 전환 설정"),{20,14,r.right-20,38},boldFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
  textAt(dc,i18n::text(L"게임을 켜서 자동으로 게임 모드가 될 때만 적용됩니다."),{20,38,r.right-20,62},smallFont,muted,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
  roundBox(dc,{14,74,r.right-14,124},rowFill,rowFill,12);roundBox(dc,{14,132,r.right-14,182},rowFill,rowFill,12);EndPaint(h,&ps);return 0;}
 case WM_DRAWITEM:drawButton((DRAWITEMSTRUCT*)l);return TRUE;
 case WM_COMMAND:{int id=LOWORD(w);if(HIWORD(w)==BN_CLICKED&&(id==67||id==68)){bool on=!checked(h,id);checkBox(h,id,on);saveString(configPath,id==67?L"AutoGammaOnly":L"AutoSetOnly",on?L"1":L"0");if(id==68){gameswitch::setDirs();if(!on)gameswitch::scan(nullptr);}}return 0;}
 case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE)DestroyWindow(h);return 0;
 case WM_KEYDOWN:if(w==VK_ESCAPE)DestroyWindow(h);return 0;
 case WM_DESTROY:autoMenu=nullptr;return 0;}
 return DefWindowProcW(h,m,w,l);}
void autoGearMenu(HWND gear){if(autoMenu){DestroyWindow(autoMenu);return;}static bool registered=false;
 if(!registered){WNDCLASSW wc={};wc.lpfnWndProc=autoMenuProc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"BlueAshAutoMenu";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&wc);registered=true;}
 RECT b;GetWindowRect(gear,&b);autoMenu=CreateWindowExW(WS_EX_TOOLWINDOW,L"BlueAshAutoMenu",L"",WS_POPUP,b.right-440,b.bottom+8,440,196,win,nullptr,GetModuleHandleW(nullptr),nullptr);if(!autoMenu)return;
 int round=2;DwmSetWindowAttribute(autoMenu,33,&round,sizeof(round));COLORREF edge=line;DwmSetWindowAttribute(autoMenu,34,&edge,sizeof(edge));ShowWindow(autoMenu,SW_SHOW);SetForegroundWindow(autoMenu);}
LRESULT CALLBACK editorProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE:{
        draft=profiles;editProfile=0;editChannel=0;gameDraft=gameProfiles;editRows.clear();
        auto add=[&](const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int height,int id=0){return addSetting(h,cls,text,style,x,y,w,height,id);};
        modeTabs(h);valueSlider::registerClass();
        HWND box=add(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,196,68,210,420,60);
        for(int i=0;i<4;i++){SendMessageW(box,CB_ADDSTRING,0,(LPARAM)i18n::text(settings::profileName(i)));}SendMessageW(box,CB_SETITEMDATA,1,1);
        // Hovering the profile list explains the per-game profiles (the games under the line switch the mode by themselves).
        if(tips){TOOLINFOW tool={};tool.cbSize=TTTOOLINFOW_V2_SIZE;tool.uFlags=TTF_IDISHWND|TTF_SUBCLASS;tool.hwnd=h;tool.uId=(UINT_PTR)box;
            tool.lpszText=(LPWSTR)i18n::text(L"목록에서 게임을 고르고 원하는 설정값을 지정해 저장하면, 그 게임이 시작될 때 자동으로 게임 모드로 바뀝니다.");SendMessageW(tips,TTM_ADDTOOLW,0,(LPARAM)&tool);}
        if(gameswitch::scanned)addGameRows(h);else gameswitch::scan(h);
        SendMessageW(box,CB_SETCURSEL,0,0);SendMessageW(box,CB_SETITEMHEIGHT,(WPARAM)-1,26);
        box=add(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,610,68,214,180,61);
        for(auto label:{i18n::text(L"모든 채널"),i18n::text(L"적색 (R)"),i18n::text(L"녹색 (G)"),i18n::text(L"청색 (B)")}){SendMessageW(box,CB_ADDSTRING,0,(LPARAM)label);}
        SendMessageW(box,CB_SETCURSEL,0,0);SendMessageW(box,CB_SETITEMHEIGHT,(WPARAM)-1,26);
        // Rows: label, slider, value box (two panels of three; the row icons are painted by paintProfilePage).
        const wchar_t* labels[]={i18n::text(L"밝기"),i18n::text(L"대비"),i18n::text(L"감마"),i18n::text(L"디지털 선명도 (%)"),i18n::text(L"색조 (°)"),i18n::text(L"브라우저 볼륨 (%)")};
        for(int i=0;i<6;i++){
            int col=i/3,cy=238+(i%3)*52,x=col?418:0;
            HWND label=add(L"STATIC",labels[i],SS_LEFTNOWORDWRAP|SS_ENDELLIPSIS|SS_CENTERIMAGE,x+64,cy-14,col?150:90,28);SendMessageW(label,WM_SETFONT,(WPARAM)smallFont,TRUE);
            add(L"BlueAshValueSlider",L"",WS_TABSTOP,x+(col?218:158),cy-14,col?110:170,28,150+i);
            HWND input=add(L"EDIT",L"",WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL|ES_CENTER,x+336,cy-16,70,32,50+i);SendMessageW(input,EM_SETLIMITTEXT,12,0);
        }
        pageSwitch(h,i18n::text(L"이 프로필에서 밝기·대비·디지털 선명도·색조까지 바꾸기 (끄면 감마만)"),70,428,758,30,57);ShowWindow(GetDlgItem(h,57),SW_HIDE); /* hidden (the user, 2026-12-19: only the auto switch); still read and saved per profile */
        pageSwitch(h,i18n::text(L"게임 모드에서 배그·타르코프 전용 프로필 쓰기 (끄면 공통 게임 모드 프로필)"),70,460,758,30,58);checkBox(h,58,autoGame);ShowWindow(GetDlgItem(h,58),SW_HIDE);
        pageSwitch(h,i18n::text(L"게임을 켜면 게임 모드로 자동 전환"),44,436,700,30,64);SetPropW(GetDlgItem(h,64),L"BlueAsh.OnRow",(HANDLE)1);checkBox(h,64,regString(configPath,L"AutoGameMode")!=L"0");
        // the gear (66 draws as one) opens a small popup with how the automatic switch works (autoGearMenu)
        {HWND g=addSetting(h,L"BUTTON",i18n::text(L"자동 전환 설정"),BS_OWNERDRAW|WS_TABSTOP,776,433,38,36,66);SetPropW(g,L"BlueAsh.OnRow",(HANDLE)1);SetPropW(g,L"BlueAsh.Quiet",(HANDLE)1);}
        pageSwitch(h,i18n::text(L"모드를 바꿀 때 화면 조정도 하기 (끄면 브라우저 볼륨만 바꿉니다)"),44,490,770,30,63);SetPropW(GetDlgItem(h,63),L"BlueAsh.OnRow",(HANDLE)1);checkBox(h,63,screenAdjust());
        canvasStatus(h);
        pageButton(h,i18n::text(L"기본값으로"),12,556,178,41);
        pageButton(h,i18n::text(L"닫기"),572,556,120,42);
        pageButton(h,i18n::text(L"저장"),704,556,136,40,true);
        fillColorEditor(h);return 0;
    }
    case WM_COMMAND:{int id=LOWORD(wp),event=HIWORD(wp);
        if(event==EN_CHANGE&&!filling){
            if(id>=50&&id<=52)colorDirty[id-50]=true;
            if(id==50||id==51||id==53||id==54||(id==52&&editChannel))checkBox(h,57,true);
        }
        if(event==EN_CHANGE&&id>=50&&id<=55){InvalidateRect(GetDlgItem(h,id+100),nullptr,FALSE);if(!filling)SetTimer(h,3,60,nullptr);}
        if(event==CBN_SELCHANGE&&(id==60||id==61)){
            int previous=id==60?editProfile:editChannel;
            int next=(int)SendDlgItemMessageW(h,id,CB_GETCURSEL,0,0);
            if(!collectColorEditor(h)){SendDlgItemMessageW(h,id,CB_SETCURSEL,previous,0);return 0;}
            if(id==60)editProfile=next;else editChannel=next;fillColorEditor(h);if(previewOn)SetTimer(h,3,60,nullptr); /* while previewing, another profile shows at once */
        }
        if(event==BN_CLICKED){
            if(modeTabClick(id))return 0;
            if(id==66){autoGearMenu(GetDlgItem(h,66));return 0;}
            // off in game mode: put the player's own screen back now; the volume still follows the modes
            if(id==63){bool on=!checked(h,63);checkBox(h,63,on);saveString(configPath,L"DisplayAdjust",on?L"1":L"0");
                if(!on){endPreview();if(screenChanged&&normalSnapshotValid){try{nv.apply(activeDisplay,normalSnapshot.profile,&normalSnapshot);screenChanged=false;}catch(const std::wstring& e){problem(e);}}}return 0;}
            if(id==64){bool on=!checked(h,64);checkBox(h,64,on);saveString(configPath,L"AutoGameMode",on?L"1":L"0");return 0;}
            if(id==57||id==58){checkBox(h,id,!checked(h,id));if(id==57)SetTimer(h,3,60,nullptr);return 0;}
            if(id==40||id==IDOK)storeColorEditor(h);
            else if(id==41){if(editProfile<4)draft[editProfile]=settings::defaults()[editProfile];else gameDraft.erase(editRows[editProfile-4].dir);fillColorEditor(h);SetTimer(h,3,60,nullptr);SetDlgItemTextW(h,59,i18n::text(L"기본값으로 되돌렸습니다. 저장을 눌러야 반영됩니다."));}
            else if(id==42||id==IDCANCEL)DestroyWindow(h);
        }return 0;
    }
    case WM_TIMER:if(wp==3){KillTimer(h,3);settings::Profile p;if(readEditor(h,p)&&previewProfile(p)){wchar_t t[512]={};GetDlgItemTextW(h,59,t,512);std::wstring want=i18n::text(L"화면에 미리 적용 중 · 저장을 누르면 저장되고, 닫으면 원래대로 돌아갑니다.");if(want!=t)SetDlgItemTextW(h,59,want.c_str());}}return 0;
    case WM_ERASEBKGND:pagePanels(h,(HDC)wp,[&](HDC dc){paintProfilePage(dc);drawStatus(h,dc);});return 1;
    case WM_CTLCOLORSTATIC:return pageStatic(wp,lp);
    case WM_CTLCOLORLISTBOX:case WM_CTLCOLOREDIT:{HDC dc=(HDC)wp;SetTextColor(dc,ink);SetBkColor(dc,panel);return (LRESULT)panelBrush;}
    case WM_DRAWITEM:drawButton((DRAWITEMSTRUCT*)lp);return TRUE;
    case WM_CLOSE:DestroyWindow(h);return 0;
    case WM_DESTROY:if(autoMenu)DestroyWindow(autoMenu);KillTimer(h,3);endPreview();editor=nullptr;if(IsWindow(win)){EnableWindow(win,TRUE);SetForegroundWindow(win);}return 0;
    }return DefWindowProcW(h,msg,wp,lp);
}
std::vector<unsigned> shortcutKeys;
LRESULT CALLBACK shortcutProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE:{
        auto add=[&](const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int height,int id=0){return addSetting(h,cls,text,style,x,y,w,height,id);};
        modeTabs(h);
        pageLabel(h,i18n::text(L"키"),36,86,80,26);
        HWND box=add(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,122,80,300,240,60);
        shortcutKeys={VK_SUBTRACT,VK_ADD,VK_MULTIPLY,VK_DIVIDE,VK_DECIMAL};
        for(unsigned k=VK_NUMPAD0;k<=VK_NUMPAD9;k++)shortcutKeys.push_back(k);
        // F1~F11 only (F13~F24 are not on ordinary keyboards); a key already chosen outside the list stays in it.
        for(unsigned k=VK_F1;k<=VK_F11;k++)shortcutKeys.push_back(k);
        for(unsigned k='A';k<='Z';k++)shortcutKeys.push_back(k);
        for(unsigned k='0';k<='9';k++)shortcutKeys.push_back(k);
        for(unsigned k:{VK_PAUSE,VK_SCROLL,VK_INSERT,VK_DELETE,VK_HOME,VK_END,VK_PRIOR,VK_NEXT,VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN})shortcutKeys.push_back(k);
        if(std::find(shortcutKeys.begin(),shortcutKeys.end(),hotkeyVk)==shortcutKeys.end())shortcutKeys.push_back(hotkeyVk);
        unsigned oldVk=hotkeyVk,oldMods=hotkeyMods;int selected=0;hotkeyMods=0;
        for(size_t i=0;i<shortcutKeys.size();i++){hotkeyVk=shortcutKeys[i];auto name=hotkeyName();SendMessageW(box,CB_ADDSTRING,0,(LPARAM)name.c_str());if(hotkeyVk==oldVk)selected=(int)i;}
        hotkeyVk=oldVk;hotkeyMods=oldMods;SendMessageW(box,CB_SETCURSEL,selected,0);
        pageLabel(h,i18n::text(L"조합 키"),36,144,80,26);
        const wchar_t* names[]={L"Ctrl",L"Alt",L"Shift",L"Win"};unsigned mods[]={MOD_CONTROL,MOD_ALT,MOD_SHIFT,MOD_WIN};
        for(int i=0;i<4;i++){pageSwitch(h,names[i],122+i*130,140,124,32,70+i);checkBox(h,70+i,(hotkeyMods&mods[i])!=0);}
        pageLabel(h,i18n::text(L"기본값: 숫자패드 − (조합 키 없음)  ·  F12는 Windows가 쓰는 키라 목록에 없습니다."),36,198,780,24,1);
        pageLabel(h,i18n::text(L"다른 프로그램이 쓰는 키를 고르면 저장되지 않고 지금 키가 그대로 남습니다."),36,224,780,24,1);
        canvasStatus(h);
        pageButton(h,i18n::text(L"기본값으로"),12,556,178,41);
        pageButton(h,i18n::text(L"닫기"),572,556,120,42);
        pageButton(h,i18n::text(L"저장"),704,556,136,40,true);
        return 0;
    }
    case WM_COMMAND:if(HIWORD(wp)==BN_CLICKED){int id=LOWORD(wp);
        if(modeTabClick(id))return 0;
        if(id>=70&&id<=73){checkBox(h,id,!checked(h,id));return 0;}
        if(id==41){SendDlgItemMessageW(h,60,CB_SETCURSEL,0,0);for(int i=70;i<74;i++)checkBox(h,i,false);}
        else if(id==42||id==IDCANCEL)DestroyWindow(h);
        else if(id==40||id==IDOK){
            int selection=(int)SendDlgItemMessageW(h,60,CB_GETCURSEL,0,0);if(selection<0||selection>=(int)shortcutKeys.size())return 0;
            unsigned mods=0,bits[]={MOD_CONTROL,MOD_ALT,MOD_SHIFT,MOD_WIN};for(int i=0;i<4;i++)if(checked(h,70+i))mods|=bits[i];
            unsigned key=shortcutKeys[selection],oldKey=hotkeyVk,oldMods=hotkeyMods;
            if(hotkeyRegistered){UnregisterHotKey(win,1);hotkeyRegistered=false;}
            if(!RegisterHotKey(win,1,MOD_NOREPEAT|mods,key)){
                registerShortcut();SetDlgItemTextW(h,59,i18n::text(L"이 키는 다른 프로그램이나 Windows가 쓰고 있습니다. 지금 키를 그대로 두었습니다."));return 0;
            }
            hotkeyRegistered=true;
            if(!saveString(configPath,L"HotkeyBindingV1",std::to_wstring(mods)+L","+std::to_wstring(key))){
                hotkeyVk=oldKey;hotkeyMods=oldMods;registerShortcut();SetDlgItemTextW(h,59,i18n::text(L"저장하지 못했습니다. 지금 키를 그대로 두었습니다."));return 0;
            }
            hotkeyVk=key;hotkeyMods=mods;
            setText(hotkeyLabel,hotkeyName());
            SetDlgItemTextW(h,59,(i18n::text(L"저장했습니다: ")+hotkeyName()).c_str());
        }
        }return 0;
    case WM_ERASEBKGND:pagePanels(h,(HDC)wp,[&](HDC dc){roundBox(dc,{12,48,840,384},panel,line,18);drawStatus(h,dc);});return 1;
    case WM_CTLCOLORSTATIC:return pageStatic(wp,lp);
    case WM_CTLCOLORLISTBOX:case WM_CTLCOLOREDIT:{HDC dc=(HDC)wp;SetTextColor(dc,ink);SetBkColor(dc,panel);return (LRESULT)panelBrush;}
    case WM_DRAWITEM:drawButton((DRAWITEMSTRUCT*)lp);return TRUE;
    case WM_CLOSE:DestroyWindow(h);return 0;
    case WM_DESTROY:editor=nullptr;if(IsWindow(win)){EnableWindow(win,TRUE);SetForegroundWindow(win);}return 0;
    }return DefWindowProcW(h,msg,wp,lp);
}
