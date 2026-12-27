#pragma once
// Game helper > Tarkov: a warning card above the feature rows when the game is set up so that the map and price tags
// will not work, shown BEFORE the game starts (a player who launches, sees nothing and uninstalls never reads a tray
// notice shown during the game, which Windows hides anyway in fullscreen games).
// - Administrator: the "Run as administrator" box on EscapeFromTarkov.exe / BsgLauncher.exe (AppCompatFlags Layers,
//   RUNASADMIN) or a launcher already running elevated. The game then hides its input from a normal BlueAsh (UIPI).
//   Fix: restart BlueAsh as administrator now, before the game starts.
// - Fullscreen: Graphics.ini FullScreenMode 0. Fix: the borderless switch of tarkov_screen.h, written now when the
//   game is closed, or as soon as it closes.
// Button 94 is the whole card; the rows below move down while it shows.
bool tarkovRunAsAdminSet(){
    for(HKEY root:{HKEY_CURRENT_USER,HKEY_LOCAL_MACHINE}){HKEY k=nullptr;
        if(RegOpenKeyExW(root,L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers",0,KEY_READ,&k)!=ERROR_SUCCESS)continue;
        bool hit=false;for(DWORD i=0;!hit;i++){wchar_t name[1024];DWORD nl=1024;wchar_t data[512]={};DWORD dl=sizeof(data)-sizeof(wchar_t),type=0;
            LONG r=RegEnumValueW(k,i,name,&nl,nullptr,&type,(BYTE*)data,&dl);if(r==ERROR_NO_MORE_ITEMS)break;if(r!=ERROR_SUCCESS||type!=REG_SZ)continue;
            const wchar_t* exe=wcsrchr(name,L'\\');exe=exe?exe+1:name;
            hit=(_wcsicmp(exe,L"EscapeFromTarkov.exe")==0||_wcsicmp(exe,L"BsgLauncher.exe")==0)&&wcsstr(data,L"RUNASADMIN")!=nullptr;}
        RegCloseKey(k);if(hit)return true;}
    return false;
}
struct TarkovSetup{
    int issue=0;ULONGLONG next=0; // 0 none, 1 administrator, 2 fullscreen
    static const int shift=84;
    static int check(){
#ifdef BLUEASH_TT
        if(const char* f=getenv("BLUEASH_FAKE_SETUP"))return atoi(f); // test build: show the card without touching the real game settings
#endif
        if(!selfElevated()&&(adminMismatch()||tarkovRunAsAdminSet()||launcherAdmin()==1))return 1;
        std::string text;size_t at;if(TarkovScreen::read(TarkovScreen::path(),text)&&(at=TarkovScreen::modeAt(text))!=std::string::npos&&text[at]=='0')return 2;
        return 0;
    }
    bool showing(){return mainPage==1&&selectedGame==0&&issue!=0;}
    void place(){
        struct R{int id,x,y,w,h;};static const R rows[]={{33,260,296,796,64},{133,1060,296,52,64},{37,260,362,796,64},{137,1060,362,52,64},{39,260,428,796,64},{139,1060,428,52,64},{46,260,494,852,64},{92,260,560,852,64}};
        int d=issue?shift:0;for(int id:{95,96,97})if(HWND c=GetDlgItem(win,id))ShowWindow(c,mainPage==1&&selectedGame==0&&!d?SW_SHOW:SW_HIDE); /* the links make room for the card */
        for(auto& r:rows)if(HWND c=GetDlgItem(win,r.id))moveChild(c,{r.x,r.y+d,r.x+r.w,r.y+d+r.h},win);
        if(HWND c=GetDlgItem(win,94)){ShowWindow(c,showing()?SW_SHOW:SW_HIDE);InvalidateRect(c,nullptr,FALSE);}
    }
    // Called every second (and when the page opens); the files and registry are read every 2 s while the page shows.
    void poll(bool now=false){
        if(mainPage!=1||selectedGame!=0){if(HWND c=GetDlgItem(win,94))ShowWindow(c,SW_HIDE);return;}
        ULONGLONG t=GetTickCount64();if(!now&&t<next)return;next=t+2000;int v=check();
        if(v!=issue||now){issue=v;place();InvalidateRect(win,nullptr,FALSE);}
    }
    void fix(){
        if(issue==1){restartAsAdmin();return;}
        if(issue==2){tarkovScreen.setEnabled(true);if(!tarkovProcess()){tarkovScreen.next=0;tarkovScreen.poll();}poll(true);}
    }
    void draw(HDC dc,RECT r,double mh,double mp){
        bool admin=issue==1,waiting=issue==2&&tarkovProcess()&&tarkovScreen.enabled();
        COLORREF edge=admin?RGB(236,86,104):RGB(255,176,64);
        roundBox(dc,r,admin?RGB(48,16,26):RGB(44,32,10),painting::mixColor(edge,RGB(255,255,255),mh*0.25),18);
        int cy=(r.top+r.bottom)/2;RECT dot={r.left+20,cy-18,r.left+56,cy+18};roundBox(dc,dot,admin?RGB(92,24,38):RGB(88,62,14),CLR_NONE,18);glyph(dc,0xE7BA,dot,iconFont,edge);
        std::wstring btn=waiting?L"":i18n::text(admin?L"관리자 권한으로 전환":L"전체창모드로 바꾸기");RECT pill={r.right,r.top,r.right,r.bottom};
        if(!btn.empty()){SIZE bs={};HGDIOBJ o=SelectObject(dc,smallBold);GetTextExtentPoint32W(dc,btn.c_str(),(int)btn.size(),&bs);SelectObject(dc,o);
            pill={r.right-18-(int)bs.cx-36,cy-19,r.right-18,cy+19};roundBox(dc,pill,painting::mixColor(edge,RGB(255,255,255),std::max(mh,mp)*0.18),CLR_NONE,19);
            textAt(dc,btn,pill,smallBold,admin?RGB(255,255,255):RGB(40,26,4),DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
        int tx=dot.right+16,tr=pill.left-16;
        textAt(dc,i18n::text(admin?L"타르코프가 관리자 권한으로 실행되도록 설정돼 있습니다":L"타르코프가 전체화면으로 설정돼 있습니다"),{tx,r.top+12,tr,r.top+38},boldFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        textAt(dc,i18n::text(admin?L"이대로 게임을 켜면 지도 키와 시세 클릭이 동작하지 않습니다. 게임을 켜기 전에 BlueAsh도 관리자 권한으로 바꿔 주세요."
            :waiting?L"게임을 끄면 BlueAsh가 전체창모드로 바꿉니다. 다음 실행부터 지도와 시세가 게임 위에 보입니다."
            :L"전체화면에서는 지도와 시세가 게임 위에 보이지 않습니다. 게임을 켜기 전에 전체창모드로 바꿔 주세요."),{tx,r.top+38,tr,r.bottom-10},smallFont,RGB(214,206,214),DT_LEFT|DT_WORDBREAK|DT_END_ELLIPSIS);
    }
} tarkovSetup;
void drawTarkovSetup(HDC dc,RECT r,double mh,double mp){tarkovSetup.draw(dc,r,mh,mp);}
