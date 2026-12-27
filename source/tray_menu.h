#pragma once
// Tray right-click menu. Still a Windows menu (submenus, keyboard and closing behave as usual), but every item is drawn by
// BlueAsh (owner-draw, WM_MEASUREITEM / WM_DRAWITEM of the main window) in the app's own colours: the mark, name and
// version on top, one "게임 모드" row with a switch (a click flips the mode), then rows with the sidebar's icons. While
// Tarkov's servers are in maintenance an amber card says so, and that BlueAsh itself is fine. In the game submenus each
// feature shows the icon tile it has on the 게임 도우미 page and a small switch for on / off.
struct TrayItem{int kind;std::wstring text;bool checked,sub;wchar_t icon=0;int id=0;std::wstring note;}; // kind: 0 header, 1 item, 2 separator, 3 submenu, 4 on/off feature, 5 switch row, 6 maintenance card, 7 a little air
std::deque<TrayItem> trayItems; // the open menu's items (dwItemData points into it; a deque keeps the pointers)
const COLORREF trayBack=RGB(13,23,50),trayHover=RGB(28,45,91),trayText=RGB(214,221,238),trayBright=RGB(255,255,255),trayDim=RGB(136,149,180),trayRule=RGB(33,50,94),trayAmber=RGB(255,178,62);
HBRUSH trayBrush=nullptr;
HFONT trayFont(int kind){
    auto make=[](int px,int weight){return CreateFontW(-px,0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,i18n::fontFamily());};
    static HFONT item=make(14,FW_NORMAL),head=make(17,FW_BOLD),bold=make(14,FW_BOLD),note=make(12,FW_NORMAL),
        icons=[]{LOGFONTW lf={};GetObjectW(iconFont,sizeof(lf),&lf);lf.lfHeight=-16;return CreateFontIndirectW(&lf);}(),arrow=[]{LOGFONTW lf={};GetObjectW(iconFont,sizeof(lf),&lf);lf.lfHeight=-11;return CreateFontIndirectW(&lf);}();
    return kind==0?head:kind==5||kind==6?bold:kind==7?note:kind==8?arrow:kind==9?icons:item;
}
const int trayIconX=16,trayTextX=50,trayRight=34; // icon box 22 wide at trayIconX
void trayMeasure(MEASUREITEMSTRUCT* m){auto* it=(TrayItem*)m->itemData;if(!it){return;}
    if(it->kind==2||it->kind==7){m->itemHeight=it->kind==2?11:5;m->itemWidth=0;return;}
    HDC dc=dpi::getDC(win);auto wide=[&](const std::wstring& t,int f){SIZE a={};auto old=SelectObject(dc,trayFont(f));GetTextExtentPoint32W(dc,t.c_str(),(int)t.size(),&a);SelectObject(dc,old);return (int)a.cx;};
    int text=wide(it->text,it->kind),note=it->note.empty()?0:wide(it->note,7);ReleaseDC(win,dc);
    int w=trayTextX+(it->kind==6?std::max(text,note)+26:it->kind==4?text+66:it->kind==5?text+72:text+(note?note+34:0)+trayRight);
    // Windows adds its check-mark column to an owner-drawn item's width; take it back so the menu is as wide as drawn.
    m->itemWidth=std::max(248,w)-(GetSystemMetrics(SM_CXMENUCHECK)-1);m->itemHeight=it->kind==0?50:it->kind==6?62:it->kind==5?42:it->kind==4?40:34;
}
// Switch animation: the knob position 0 (normal) .. 1 (game) while it slides (trayAnimating), redrawn by a thread timer
// that the menu's own message loop dispatches.
TrayItem* traySwitch=nullptr;int trayRow=-1; // the switch row of the open menu and its position
bool trayAnimating=false,trayPending=false;double trayKnob=0,trayKnobFrom=0;ULONGLONG trayAnimAt=0;UINT_PTR trayTimer=0;HWND trayMenuHwnd=nullptr;
const int traySlideMs=180;
void trayDrawTo(DRAWITEMSTRUCT* ds){auto* it=(TrayItem*)ds->itemData;HDC dc=ds->hDC;RECT r=ds->rcItem;int cy=(r.top+r.bottom)/2;
    const UINT line1=DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS;
    FillRect(dc,&r,trayBrush);SetBkMode(dc,TRANSPARENT);
    if(it->kind==2){RECT rule={r.left+14,cy,r.right-14,cy+1};HBRUSH b=CreateSolidBrush(trayRule);FillRect(dc,&rule,b);DeleteObject(b);return;}
    if(it->kind==7){return;}
    if(it->kind==0){RECT mark={r.left+trayIconX-3,cy-14,r.left+trayIconX+25,cy+14};
        if(!painting::drawLogo(dc,mark))DrawIconEx(dc,mark.left,mark.top,logoIcon?logoIcon:icons[0],28,28,0,nullptr,DI_NORMAL);
        textAt(dc,it->text,{r.left+trayTextX+2,r.top,r.right-70,r.bottom},trayFont(0),trayBright,line1);
        textAt(dc,it->note,{r.right-90,r.top+1,r.right-16,r.bottom+1},trayFont(7),trayDim,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);return;}
    bool on=(ds->itemState&ODS_SELECTED)&&(it->kind==5||!(ds->itemState&ODS_DISABLED)); // the switch row is "disabled" only so a click keeps the menu open
    if(it->kind==6){ // amber card: a wrench, what is down, and that BlueAsh is fine
        COLORREF fill=painting::mixColor(trayBack,trayAmber,on?.20:.13);RECT card={r.left+8,r.top+2,r.right-8,r.bottom-4};int mid=(card.top+card.bottom)/2;roundBox(dc,card,fill,painting::mixColor(trayBack,trayAmber,.42),14);
        RECT disc={r.left+trayIconX,mid-13,r.left+trayIconX+26,mid+13};painting::circle(dc,disc,trayAmber,CLR_NONE);
        if(painting::token){Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);painting::wrench(g,disc.left+5.f,disc.top+5.f,16.f,Gdiplus::Color(255,44,26,4));}
        textAt(dc,it->text,{r.left+trayTextX+2,mid-20,r.right-14,mid},trayFont(6),RGB(255,214,150),line1);textAt(dc,it->note,{r.left+trayTextX+2,mid,r.right-14,mid+19},trayFont(7),RGB(214,196,166),line1);return;}
    if(on){RECT h={r.left+6,r.top+1,r.right-6,r.bottom-1};roundBox(dc,h,trayHover,trayHover,12);}
    COLORREF ink=on?trayBright:trayText,soft=on?trayBright:RGB(158,174,210);RECT box={r.left+trayIconX-1,cy-12,r.left+trayIconX+23,cy+12};
    if(it->id==42||it->id==43){auto* art=gameart::get(it->id==43?1:0);if(!art||!painting::art(dc,{box.left-1,cy-13,box.left+25,cy+13},art,9,gameart::anchor[it->id==43?1:0]))painting::gamepad(dc,{box.left+1,cy-8,box.right-1,cy+8},soft,1.6f);}
    else if(it->kind==5)painting::gamepad(dc,{box.left+1,cy-8,box.right-1,cy+8},soft,1.6f);
    else if(int kind=featureTile(it->id);kind>=0)painting::feature(dc,{box.left-1,cy-13,box.left+25,cy+13},kind,featureColor(it->id),on?trayHover:trayBack);
    else if(it->icon)glyph(dc,it->icon,box,trayFont(9),it->id==31&&on?RGB(255,150,158):soft);
    if(it->kind==5||it->kind==4){ // cobalt track with the knob right when on, grey with the knob left when off; the mode switch slides in between
        bool big=it->kind==5;double p=big&&trayAnimating?trayKnob:(it->checked?1:0);int w=big?40:32,h=big?22:18,k=h-6;RECT track={r.right-16-w,cy-h/2,r.right-16,cy+h/2};COLORREF c=painting::mixColor(RGB(62,75,112),blue,p);roundBox(dc,track,c,c,h);
        int x=(int)std::lround(track.left+3+(w-6-k)*p);painting::circle(dc,{x,cy-k/2,x+k,cy+k/2},painting::mixColor(RGB(198,206,224),RGB(255,255,255),p),CLR_NONE);}
    if(it->kind==3)glyph(dc,0xE76C,{r.right-trayRight+4,r.top,r.right-10,r.bottom},trayFont(8),on?trayBright:trayDim);
    if(!it->note.empty()){int w=textWidth(dc,trayFont(7),it->note.c_str())+18;RECT pill={r.right-14-w,cy-10,r.right-14,cy+10};roundBox(dc,pill,blue,blue,20);textAt(dc,it->note,pill,trayFont(7),RGB(255,255,255),DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
    textAt(dc,it->text,{r.left+trayTextX,r.top,r.right-(it->kind==5?64:it->kind==4?54:it->note.empty()?14:90),r.bottom},trayFont(it->kind),it->id==31&&on?RGB(255,170,176):ink,line1);
}
// Each row is drawn into a memory bitmap and copied in one go (as drawButton does), so no half-drawn row shows.
void trayDraw(DRAWITEMSTRUCT* ds){auto* it=(TrayItem*)ds->itemData;RECT r=ds->rcItem;int w=r.right-r.left,hh=r.bottom-r.top;if(!it||w<=0||hh<=0){return;}
    HDC mem=CreateCompatibleDC(ds->hDC);HBITMAP bmp=mem?CreateCompatibleBitmap(ds->hDC,w,hh):nullptr;
    if(!bmp){if(mem)DeleteDC(mem);trayDrawTo(ds);}
    else{auto old=SelectObject(mem,bmp);DRAWITEMSTRUCT copy=*ds;copy.hDC=mem;OffsetRect(&copy.rcItem,-r.left,-r.top);trayDrawTo(&copy);
        BitBlt(ds->hDC,r.left,r.top,w,hh,mem,0,0,SRCCOPY);SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);}
    // Keep Windows' own submenu arrow (drawn after this, black on black) out of the item.
    if(it->kind==3){ExcludeClipRect(ds->hDC,r.right-trayRight,r.top,r.right,r.bottom);}
}
// Owner-drawn menus come up square with a light edge on Windows 11; give each menu window (WM_ENTERIDLE names it) round
// corners and a dark edge like the rest of BlueAsh. Older Windows ignores both.
std::set<HWND> trayStyled; // menu windows already given round corners (cleared per menu)
HWND trayRootWindow=nullptr; // the top menu's window (the first one WM_ENTERIDLE names)
void trayMenuWindow(HWND m){if(!m||!trayStyled.insert(m).second){return;}if(!trayRootWindow){trayRootWindow=m;}int round=2;COLORREF edge=line;
    DwmSetWindowAttribute(m,33,&round,sizeof(round));DwmSetWindowAttribute(m,34,&edge,sizeof(edge));}
std::wstring trimmed(std::wstring s){while(!s.empty()&&s.back()==L' ')s.pop_back();return s;}
HMENU trayRoot=nullptr; // the top menu of the open tray menu
TrayItem& trayAdd(HMENU m,int kind,UINT_PTR id,const std::wstring& text,bool checked=false,int art=0){
    TrayItem t={};t.kind=kind;t.text=text;t.checked=checked;t.sub=m!=trayRoot;t.id=art?art:kind==3?0:(int)id;t.icon=id==98?0xE8A7:kind==1?navGlyph((int)id):0;trayItems.push_back(t);
    UINT f=MF_OWNERDRAW|(kind==0||kind==5?MF_DISABLED:kind==2||kind==7?MF_SEPARATOR:kind==3?MF_POPUP:0);
    AppendMenuW(m,f,id,(LPCWSTR)&trayItems.back());return trayItems.back();
}
// The switch row flips the mode without closing the menu: it is a disabled item (a click on it does not end the menu), and a
// message filter hook on the menu loop catches the click (or Enter / Space on it) and slides the knob; the mode itself
// changes once the slide ends (applying it blocks for a moment), or when the menu closes first.
void trayApply(){if(!trayPending||!traySwitch){return;}trayPending=false;if(traySwitch->checked!=fps&&!changeMode(traySwitch->checked)){showWindow();}traySwitch->checked=fps;}
// Menu windows ignore InvalidateRect for owner-drawn rows, so the switch row is drawn straight onto the menu window.
void trayRedrawSwitch(){if(!trayMenuHwnd||!traySwitch){return;}RECT row;if(!GetMenuItemRect(trayMenuHwnd,trayRoot,trayRow,&row)){return;}
    MapWindowPoints(nullptr,trayMenuHwnd,(POINT*)&row,2);HDC dc=dpi::getDC(trayMenuHwnd);if(!dc){return;}
    DRAWITEMSTRUCT ds={};ds.CtlType=ODT_MENU;ds.itemAction=ODA_DRAWENTIRE;ds.itemState=ODS_DISABLED|((GetMenuState(trayRoot,trayRow,MF_BYPOSITION)&MF_HILITE)?ODS_SELECTED:0);
    ds.hwndItem=(HWND)trayRoot;ds.hDC=dc;ds.rcItem=row;ds.itemData=(ULONG_PTR)traySwitch;trayDraw(&ds);ReleaseDC(trayMenuHwnd,dc);}
void CALLBACK trayTick(HWND,UINT,UINT_PTR,DWORD){double t=std::min(1.0,(GetTickCount64()-trayAnimAt)/(double)traySlideMs),e=1-(1-t)*(1-t)*(1-t);
    double to=traySwitch&&traySwitch->checked?1:0;trayKnob=trayKnobFrom+(to-trayKnobFrom)*e;trayRedrawSwitch();
    if(t>=1){KillTimer(win,trayTimer);trayTimer=0;trayAnimating=false;trayApply();trayRedrawSwitch();}}
void trayFlip(HWND menuWindow){if(!traySwitch){return;}trayKnobFrom=trayAnimating?trayKnob:(traySwitch->checked?1:0);traySwitch->checked=!traySwitch->checked;trayPending=true;
    trayAnimating=true;trayAnimAt=GetTickCount64();trayMenuHwnd=menuWindow;if(!trayTimer){trayTimer=SetTimer(win,0xB1B,10,trayTick);} /* on the main window: the menu loop does not run window-less timers */}
LRESULT CALLBACK trayFilter(int code,WPARAM w,LPARAM l){
    if(code==MSGF_MENU&&traySwitch){MSG* m=(MSG*)l;
        RECT row={};bool click=m->message==WM_LBUTTONUP&&GetMenuItemRect(trayRootWindow,trayRoot,trayRow,&row)&&[&]{POINT p=m->pt;dpi::down(p);return PtInRect(&row,p)!=FALSE;}();
        bool key=m->message==WM_KEYDOWN&&(m->wParam==VK_RETURN||m->wParam==VK_SPACE)&&(GetMenuState(trayRoot,trayRow,MF_BYPOSITION)&MF_HILITE);
        if((click||key)&&trayRootWindow){trayFlip(trayRootWindow);return 1;}} // m->hwnd is not the menu window (mouse messages name the owner)
    return CallNextHookEx(nullptr,code,w,l);}
HMENU trayBuild(HMENU& tarkov,HMENU& pubg){
    if(!trayBrush){trayBrush=CreateSolidBrush(trayBack);}trayItems.clear();trayStyled.clear();trayRootWindow=nullptr;
    HMENU menu=CreatePopupMenu();tarkov=CreatePopupMenu();pubg=CreatePopupMenu();trayRoot=menu;
    trayAdd(menu,0,0,L"BlueAsh").note=std::wstring(L"v")+appVersion;
    if(maintenance.current==1)trayAdd(menu,6,41,i18n::text(L"타르코프 점검 중")).note=i18n::text(L"BlueAsh는 정상 작동 중입니다");
    // One switch row: on = game mode (trayFilter flips it).
    trayRow=GetMenuItemCount(menu);trayAdd(menu,5,0,trimmed(i18n::text(L"게임 모드      ")),fps);traySwitch=&trayItems.back();trayAnimating=trayPending=false;
    trayAdd(menu,2,0,L"");
    trayAdd(menu,1,40,i18n::text(L"대시보드"));trayAdd(menu,1,32,i18n::text(L"프로필"));
    trayAdd(tarkov,7,0,L"");trayAdd(tarkov,1,98,i18n::text(L"지도 열기"));trayAdd(tarkov,2,0,L""); // also without the game running
    for(int id:{33,37,39}){trayAdd(tarkov,4,id,featureTitle(id),featureOn(id));}trayAdd(tarkov,1,46,featureTitle(46));trayAdd(tarkov,7,0,L"");
    trayAdd(pubg,7,0,L"");trayAdd(pubg,4,47,featureTitle(47),pubgJoinOn);trayAdd(pubg,4,48,featureTitle(48),pubgMapOn);trayAdd(pubg,7,0,L"");
    trayAdd(menu,3,(UINT_PTR)tarkov,i18n::text(L"타르코프"),false,42);trayAdd(menu,3,(UINT_PTR)pubg,i18n::text(L"배그"),false,43);
    trayAdd(menu,1,44,i18n::text(L"휴대폰 알림")).icon=0xE8EA;
    trayAdd(menu,2,0,L"");
    trayAdd(menu,1,38,i18n::text(L"업데이트")).note=updateReady?updateVersion:L"";
    trayAdd(menu,1,50,i18n::text(L"설정"));trayAdd(menu,1,31,i18n::text(L"완전 종료 (일반 모드로 복귀)"));trayAdd(menu,7,0,L"");
    MENUINFO mi={};mi.cbSize=sizeof(mi);mi.fMask=MIM_BACKGROUND|MIM_APPLYTOSUBMENUS;mi.hbrBack=trayBrush;SetMenuInfo(menu,&mi);return menu;
}
void trayMenu(){
    if(editor){showWindow();return;}
    HMENU tarkov,pubg,menu=trayBuild(tarkov,pubg);
    POINT p;GetCursorPos(&p);SetForegroundWindow(win);
    HHOOK hook=SetWindowsHookExW(WH_MSGFILTER,trayFilter,nullptr,GetCurrentThreadId());
    int command=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,win,nullptr);
    if(hook){UnhookWindowsHookEx(hook);}if(trayTimer){KillTimer(win,trayTimer);trayTimer=0;}trayAnimating=false;trayMenuHwnd=nullptr;trayApply(); // closed mid-slide
    DestroyMenu(menu);PostMessageW(win,WM_NULL,0,0);traySwitch=nullptr;trayRow=-1;trayRootWindow=nullptr;trayItems.clear();trayStyled.clear();
    if(command)SendMessageW(win,WM_COMMAND,command,0);
}
#ifdef BLUEASH_TT
// Test build: the menu, its submenus and the tray icons as PNGs in a folder (a real menu would open over the person's screen).
void traySheet(const std::wstring& dir){
    UINT n=0,sz=0;Gdiplus::GetImageEncodersSize(&n,&sz);std::vector<BYTE> buf(sz);auto* e=(Gdiplus::ImageCodecInfo*)buf.data();Gdiplus::GetImageEncoders(n,sz,e);CLSID png={};for(UINT i=0;i<n;i++)if(!wcscmp(e[i].MimeType,L"image/png"))png=e[i].Clsid;
    HMENU sub[2],menus[3];menus[0]=trayBuild(sub[0],sub[1]);menus[1]=sub[0];menus[2]=sub[1];const wchar_t* names[]={L"menu",L"tarkov",L"pubg"};
    for(int k=0;k<3;k++){int count=GetMenuItemCount(menus[k]),W=0,H=0;std::vector<MEASUREITEMSTRUCT> ms(count);
        for(int i=0;i<count;i++){MENUITEMINFOW mi={};mi.cbSize=sizeof(mi);mi.fMask=MIIM_DATA;GetMenuItemInfoW(menus[k],i,TRUE,&mi);ms[i].itemData=mi.dwItemData;trayMeasure(&ms[i]);W=std::max(W,(int)ms[i].itemWidth+GetSystemMetrics(SM_CXMENUCHECK)-1);H+=ms[i].itemHeight;}
        HDC screen=dpi::getDC(win),dc=CreateCompatibleDC(screen);HBITMAP bm=CreateCompatibleBitmap(screen,W,H);auto old=SelectObject(dc,bm);int y=0;
        for(int i=0;i<count;i++){DRAWITEMSTRUCT ds={};ds.CtlType=ODT_MENU;ds.hDC=dc;ds.rcItem={0,y,W,y+(int)ms[i].itemHeight};ds.itemData=ms[i].itemData;if(i==4)ds.itemState=ODS_SELECTED;trayDraw(&ds);SelectClipRgn(dc,nullptr);y+=ms[i].itemHeight;}
        SelectObject(dc,old);{Gdiplus::Bitmap out(bm,nullptr);out.Save((dir+L"\\"+names[k]+L".png").c_str(),&png,nullptr);}DeleteObject(bm);DeleteDC(dc);ReleaseDC(win,screen);}
    for(int size:{16,20,24,32})for(int s=0;s<4;s++){auto* b=trayArt(size,s&1,s>1);if(b){b->Save((dir+L"\\icon-"+std::to_wstring(size)+L"-"+std::to_wstring(s)+L".png").c_str(),&png,nullptr);delete b;}}
    DestroyMenu(menus[0]);trayItems.clear();traySwitch=nullptr;}
#endif
