#pragma once
// Start-up check on the game: when Tarkov or PUBG first comes to the front, a card at the top right of the game window checks each
// BlueAsh feature from top to bottom. Each row shows a turning arrow while it is being checked, then 정상 (green), 미작동 (red, with
// the reason under it) or 꺼짐 (grey, switched off by the user). The title reads 기능을 확인하는 중… until every row is done, then
// 정상 작동 중 or 일부 기능 미작동. Once per game run; it stays 6 s after the last row (12 s when something does not work), then fades.
// Click-through, never takes focus, physical pixels (ServerBadge::Aware). Exclusive fullscreen hides it like every other overlay.
struct GameCheck {
    enum {Checking,Ok,Fail,Off,Wait};
    struct Row {std::wstring name,detail;int st=Checking;ULONGLONG at=0;int fix=0;}; // fix: 1 administrator, 2 fullscreen (the popup offers the fix) // at: when it was resolved
    struct Probe {int st;std::wstring detail;int fix=0;};
    HWND window=nullptr;DWORD pid=0;int game=0;ULONGLONG startedAt=0,shownAt=0,doneAt=0,nextProbe=0;bool done=false,timer=false,popped=false;
    std::vector<Row> rows;
    static const ULONGLONG firstRow=250,rowGap=380,minCheck=650,giveUp=15000;
    static bool reg(const wchar_t* key,bool byDefault){auto v=regString(configPath,key);return v.empty()?byDefault:v!=L"0";}
    // price-health.txt from this run of the price worker (written after its process started, else it is last run's word).
    static std::string priceHealth(){
        if(!priceWatch.running()){return "";}FILETIME c,e,k,u;if(!GetProcessTimes(priceWatch.process,&c,&e,&k,&u)){return "";}
        WIN32_FILE_ATTRIBUTE_DATA a;auto f=PriceWatch::storeFile(L"price-health.txt");if(!GetFileAttributesExW(f.c_str(),GetFileExInfoStandard,&a)||CompareFileTime(&a.ftLastWriteTime,&c)<0){return "";}
        std::string s;if(FILE* h=_wfopen(f.c_str(),L"rb")){char b[32]={};size_t n=fread(b,1,31,h);fclose(h);s.assign(b,n);}
        while(!s.empty()&&isspace((unsigned char)s.back())){s.pop_back();}return s;}
    // One probe per row; st Checking = not known yet (the row keeps turning, at most giveUp ms after the card shows).
    Probe probe(size_t i,bool late){
        std::wstring adminNote=i18n::text(L"관리자 권한 필요 · Alt+Tab 후 BlueAsh에서 전환하세요");
#ifdef BLUEASH_TT
        if(const char* f=getenv("BLUEASH_CHECK_FAKE")){int v=i<strlen(f)?f[i]-'0':Ok;return {v,v==Fail?std::wstring(i18n::text(L"글자 인식 모델을 받지 못했습니다 · 인터넷 연결을 확인하세요")):L""};} /* test build: "1213" = one state per row */
#endif
        if(game==3){
            if(i==0){if(!reg(L"MapEnabled",true))return {Off,L""};if(adminMismatch())return {Fail,adminNote,1};
                if(companionProcess&&WaitForSingleObject(companionProcess,0)==WAIT_TIMEOUT)return {Ok,L""};
                return late?Probe{Fail,i18n::text(L"지도 도우미가 켜지지 않았습니다")}:Probe{Checking,L""};}
            if(i==1){if(!reg(L"PriceAuto",true))return {Off,L""};if(adminMismatch())return {Fail,adminNote,1};
                if(!priceWatch.running())return late?Probe{Fail,i18n::text(L"시세 도우미가 켜지지 않았습니다")}:Probe{Checking,L""};
                auto h=priceHealth();if(h=="ok")return {Ok,L""};
                if(h=="ocr-failed")return {Fail,i18n::text(L"글자 인식 모델을 받지 못했습니다 · 인터넷 연결을 확인하세요")};
                if(h=="data")return {Fail,i18n::text(L"시세 데이터를 받지 못했습니다 · 인터넷 연결을 확인하세요")};
                if(h=="error")return {Fail,i18n::text(L"시세 도우미에 오류가 났습니다")};
                if(late&&h=="ocr-wait")return {Wait,i18n::text(L"글자 인식 모델을 받는 중입니다")};
                return late?Probe{Fail,i18n::text(L"시세 도우미가 응답하지 않습니다")}:Probe{Checking,L""};}
            if(i==2){if(!raidWatch.enabled)return {Off,L""};if(!raidWatch.folder.empty())return {Ok,L""};
                return late?Probe{Fail,i18n::text(L"게임 로그 폴더를 찾지 못했습니다")}:Probe{Checking,L""};}
            std::string text;size_t at;if(TarkovScreen::read(TarkovScreen::path(),text)&&(at=TarkovScreen::modeAt(text))!=std::string::npos&&text[at]=='0')return {Fail,i18n::text(L"전체화면이라 지도와 시세가 보이지 않습니다"),2};
            return {Ok,L""};}
        if(i==0){if(!pubgJoinOn)return {Off,L""};if(GetFileAttributesW(pubgJoin.path.c_str())==INVALID_FILE_ATTRIBUTES)return late?Probe{Fail,i18n::text(L"배그 로그를 찾지 못했습니다")}:Probe{Checking,L""};return {Ok,L""};}
        if(i==1)return pubgMapOn?Probe{Ok,L""}:Probe{Off,L""};
        if(!soundboost::on()){return {Off,L""};}int s=soundboost::state;if(s==soundboost::Applied)return {Ok,L""};
        if(s==soundboost::Failed){std::wstring r;{std::lock_guard<std::mutex> l(soundboost::mu);r=soundboost::reason;}return {Fail,r.empty()?std::wstring(i18n::text(L"사운드 부스트를 적용하지 못했습니다")):r};}
        return late?Probe{Wait,i18n::text(L"배그 소리를 기다리는 중입니다")}:Probe{Checking,L""};}
    void reset(){rows.clear();if(game==3){for(auto n:{L"인게임 지도",L"실시간 시세",L"레이드 시작 알림",L"게임 위 표시"})rows.push_back({i18n::text(n),L""});}
        else if(game==2){for(auto n:{L"비행기 탑승 알림",L"지도 표시",L"사운드 부스트"})rows.push_back({i18n::text(n),L""});}}
    void hide(){if(window&&IsWindowVisible(window))ShowWindow(window,SW_HIDE);if(timer&&window){KillTimer(window,1);timer=false;}}
    static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l);
    // Every second from the main timer: find the game, wait until it is in front, start the card and its 30 ms frame timer.
    void poll(){
        DWORD tk=tarkovPid,pg=tk?0:pubggame::gamePid(),p=tk?tk:pg;
#ifdef BLUEASH_TT
        if(getenv("BLUEASH_CHECK_HWND")){p=1;tk=getenv("BLUEASH_CHECK_PUBG")?0:1;pg=!tk;}
#endif
        if(p!=pid){pid=p;game=tk?3:pg?2:0;startedAt=GetTickCount64();shownAt=doneAt=0;done=false;popped=false;hide();reset();}
        if(!pid||done||rows.empty())return;
        if(GetTickCount64()-startedAt>180000&&!shownAt){done=true;return;} // the game never came to the front: let it be
        if(!timer)frame();}
    HWND front(){
#ifdef BLUEASH_TT
        if(getenv("BLUEASH_CHECK_HWND"))return win; /* test build: the main window stands in for the game */
#endif
        HWND f=GetForegroundWindow();DWORD fp=0;GetWindowThreadProcessId(f,&fp);return fp==pid&&!IsIconic(f)?f:nullptr;}
    void frame(){
        ULONGLONG now=GetTickCount64();HWND g=front();bool serverShowing=serverBadge.window&&IsWindowVisible(serverBadge.window);
        if(!g||serverShowing||now-startedAt<2500){hide();return;}
        if(!shownAt){shownAt=now;}ULONGLONG t=now-shownAt;
        if(now>=nextProbe){nextProbe=now+250;bool late=t>giveUp;bool all=true; /* rows resolve top to bottom: one waits for the row above */
            for(size_t i=0;i<rows.size();i++){auto& r=rows[i];if(r.st!=Checking)continue;
                if(!all||t<firstRow+i*rowGap+minCheck){all=false;continue;}
                Probe p=probe(i,late);if(p.st==Checking){all=false;continue;}r.st=p.st;r.detail=p.detail;r.fix=p.fix;r.at=now;}
            if(all&&!doneAt)doneAt=now;}
        bool bad=false;for(auto& r:rows)bad|=r.st==Fail;
        if(doneAt&&bad&&!popped){popped=true;showProblems();} /* the same failures in a BlueAsh window, which stays until closed */
        double fade=1;if(doneAt){ULONGLONG hold=bad?12000:6000,since=now-doneAt;if(since>hold+400){hide();done=true;return;}if(since>hold)fade=1-(since-hold)/400.0;}
        draw(g,now,fade);
        if(!timer&&window){SetTimer(window,1,30,nullptr);timer=true;}}
    void draw(HWND game,ULONGLONG now,double fade);
    void showProblems();
} gameCheck;
inline LRESULT CALLBACK GameCheck::proc(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_NCHITTEST)return HTTRANSPARENT;if(m==WM_TIMER&&w==1){gameCheck.frame();return 0;}return DefWindowProcW(h,m,w,l);}
inline void GameCheck::draw(HWND g,ULONGLONG now,double fade){
    ServerBadge::Aware aw;RECT rc={};if(!GetClientRect(g,&rc)||rc.bottom<200)return;POINT org={0,0};ClientToScreen(g,&org);double k=std::max(0.75,rc.bottom/1080.0);
#ifdef BLUEASH_TT
    if(const char* s=getenv("BLUEASH_CHECK_K"))k=atof(s);
#endif
    if(!window){WNDCLASSW wc={};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"BlueAshGameCheck";RegisterClassW(&wc);
        window=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,wc.lpszClassName,L"",WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,nullptr);if(!window)return;}
    ULONGLONG t=now-shownAt;bool bad=false,checking=!doneAt;for(auto& r:rows)bad|=r.st==Fail;
    auto px=[&](double v){return (int)std::lround(v*k);};
    HDC screen=GetDC(nullptr);HDC dc=CreateCompatibleDC(screen);
    HFONT cap=CreateFontW(-px(12),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,i18n::fontFamily());
    HFONT head=CreateFontW(-px(17),0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,i18n::fontFamily());
    HFONT name=CreateFontW(-px(14),0,0,0,FW_SEMIBOLD,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,i18n::fontFamily());
    HFONT small=CreateFontW(-px(11.5),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,i18n::fontFamily());
    auto extent=[&](HFONT f,const std::wstring& s){HGDIOBJ o=SelectObject(dc,f);SIZE z={};GetTextExtentPoint32W(dc,s.c_str(),(int)s.size(),&z);SelectObject(dc,o);return z;};
    std::wstring title=checking?i18n::text(L"기능을 확인하는 중…"):bad?i18n::text(L"일부 기능 미작동"):i18n::text(L"정상 작동 중");
    auto label=[&](int st)->std::wstring{return st==Ok?i18n::text(L"정상"):st==Fail?i18n::text(L"미작동"):st==Off?i18n::text(L"꺼짐"):st==Wait?i18n::text(L"대기 중"):i18n::text(L"확인 중");};
    std::wstring busy=label(Checking)+L"...";int busyW=extent(name,busy).cx;
    // Width: the widest of the title, each name + its status word, each reason; rows are 40 px, a reason adds 18 px.
    int pad=px(18),icon=px(20),gap=px(12),rowH=px(40),detH=px(18),headH=px(66);int inner=std::max<int>(px(300),extent(head,title).cx+icon+gap);
    for(auto& r:rows){inner=std::max<int>(inner,icon+gap+extent(name,r.name).cx+px(24)+std::max<int>(busyW,extent(name,label(r.st)).cx));if(!r.detail.empty())inner=std::max<int>(inner,icon+gap+extent(small,r.detail).cx);}
    int w=pad*2+inner,h=headH+pad/2;for(auto& r:rows)h+=rowH+(r.detail.empty()?0:detH);h+=px(10);int sh=px(12),W=w+sh*2,H=h+sh*2;
    BITMAPINFO bi={};bi.bmiHeader.biSize=sizeof(bi.bmiHeader);bi.bmiHeader.biWidth=W;bi.bmiHeader.biHeight=-H;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;void* bits=nullptr;
    HBITMAP dib=CreateDIBSection(screen,&bi,DIB_RGB_COLORS,&bits,nullptr,0);void* mbits=nullptr;HBITMAP mdib=CreateDIBSection(screen,&bi,DIB_RGB_COLORS,&mbits,nullptr,0);
    if(dib&&mdib){HGDIOBJ ob=SelectObject(dc,dib);unsigned char* p=(unsigned char*)bits;memset(p,0,size_t(W)*H*4);
        using namespace Gdiplus;painting::initialize();
        auto eased=[](double x){x=std::clamp(x,0.0,1.0);return 1-std::pow(1-x,3);};
        {Bitmap canvas(W,H,W*4,PixelFormat32bppPARGB,(BYTE*)bits);Graphics gr(&canvas);gr.SetSmoothingMode(SmoothingModeAntiAlias);gr.SetPixelOffsetMode(PixelOffsetModeHighQuality);
            auto round=[&](GraphicsPath& gp,REAL x,REAL y,REAL ww,REAL hh,REAL r){REAL d=r*2;gp.AddArc(x,y,d,d,180,90);gp.AddArc(x+ww-d,y,d,d,270,90);gp.AddArc(x+ww-d,y+hh-d,d,d,0,90);gp.AddArc(x,y+hh-d,d,d,90,90);gp.CloseFigure();};
            for(int i=sh;i>0;i-=2){GraphicsPath s;round(s,(REAL)(sh-i),(REAL)(sh-i+px(3)),(REAL)(w+2*i),(REAL)(h+2*i),(REAL)(px(14)+i));SolidBrush b(Color(9,0,0,0));gr.FillPath(&b,&s);}
            GraphicsPath box;round(box,(REAL)sh,(REAL)sh,(REAL)w,(REAL)h,(REAL)px(14));
            {LinearGradientBrush b(PointF(0,(REAL)sh),PointF(0,(REAL)(sh+h)),Color(246,20,32,62),Color(246,12,20,42));gr.FillPath(&b,&box);}
            {Pen e(Color(150,72,104,190),(REAL)k);gr.DrawPath(&e,&box);}
            gr.SetClip(&box);{SolidBrush b(Color(255,52,92,255));gr.FillRectangle(&b,(REAL)(sh+w-px(3)),(REAL)sh,(REAL)px(3),(REAL)h);}gr.ResetClip();
            {Pen l(Color(60,120,150,220),(REAL)k);gr.DrawLine(&l,(REAL)(sh+pad),(REAL)(sh+headH),(REAL)(sh+w-pad),(REAL)(sh+headH));}
            // The icon: a turning cobalt arrow (arc + head) on a faint ring while checking; then a filled circle (green check, red
            // cross, amber clock hands, grey dash) that pops in over 220 ms.
            auto mark=[&](REAL cx,REAL cy,REAL r,int st,double since,double alpha){
                BYTE a=(BYTE)std::lround(255*alpha);
                if(st==Checking){Pen ring(Color((BYTE)(a*0.22),120,150,220),(REAL)(2.2*k));gr.DrawEllipse(&ring,cx-r,cy-r,r*2,r*2);
                    Pen arc(Color(a,90,140,255),(REAL)(2.4*k));arc.SetStartCap(LineCapRound);arc.SetEndCap(LineCapRound);REAL ang=(REAL)std::fmod(now*0.42,360.0);gr.DrawArc(&arc,cx-r,cy-r,r*2,r*2,ang,250);
                    double tip=(ang+250)*3.14159265/180;REAL ex=cx+r*(REAL)std::cos(tip),ey=cy+r*(REAL)std::sin(tip),fx=-(REAL)std::sin(tip),fy=(REAL)std::cos(tip),nx=(REAL)std::cos(tip),ny=(REAL)std::sin(tip),s=(REAL)(3.6*k);
                    PointF tri[3]={PointF(ex+fx*s*1.1f,ey+fy*s*1.1f),PointF(ex+nx*s-fx*s*0.35f,ey+ny*s-fy*s*0.35f),PointF(ex-nx*s-fx*s*0.35f,ey-ny*s-fy*s*0.35f)}; /* arrow head pointing along the turn */
                    SolidBrush hb(Color(a,90,140,255));gr.FillPolygon(&hb,tri,3);return;}
                double q=std::min(1.0,since/220.0),sc=0.55+0.45*eased(q)+0.12*std::sin(q*3.14159265);REAL rr=(REAL)(r*sc);a=(BYTE)std::lround(255*alpha*std::min(1.0,since/120.0));
                Color fill=st==Ok?Color(a,46,190,110):st==Fail?Color(a,236,86,104):st==Wait?Color(a,226,160,64):Color(a,96,106,126);
                SolidBrush fb(fill);gr.FillEllipse(&fb,cx-rr,cy-rr,rr*2,rr*2);Pen ink(Color(a,255,255,255),(REAL)(2.1*k));ink.SetStartCap(LineCapRound);ink.SetEndCap(LineCapRound);ink.SetLineJoin(LineJoinRound);
                REAL u=rr*0.42f;if(st==Ok){PointF pts[3]={PointF(cx-u*1.05f,cy+u*0.05f),PointF(cx-u*0.25f,cy+u*0.8f),PointF(cx+u*1.1f,cy-u*0.75f)};gr.DrawLines(&ink,pts,3);}
                else if(st==Fail){gr.DrawLine(&ink,cx-u*0.8f,cy-u*0.8f,cx+u*0.8f,cy+u*0.8f);gr.DrawLine(&ink,cx+u*0.8f,cy-u*0.8f,cx-u*0.8f,cy+u*0.8f);}
                else if(st==Wait){gr.DrawLine(&ink,cx,cy-u,cx,cy);gr.DrawLine(&ink,cx,cy,cx+u*0.75f,cy+u*0.4f);}
                else gr.DrawLine(&ink,cx-u*0.8f,cy,cx+u*0.8f,cy);};
            REAL hx=(REAL)(sh+pad+icon/2.0),hy=(REAL)(sh+headH/2.0+px(4));
            if(checking)mark(hx,hy,(REAL)(icon/2.0),Checking,0,1);else mark(hx,hy,(REAL)(icon/2.0),bad?Fail:Ok,(double)(now-doneAt),1);
            int y=sh+headH+pad/2;
            for(size_t i=0;i<rows.size();i++){auto& r=rows[i];double in=eased((double(t)-firstRow-double(i)*rowGap)/220.0);if(in<=0)break;
                mark((REAL)(sh+pad+icon/2.0),(REAL)(y+rowH/2.0+(1-in)*px(6)),(REAL)px(8.5),r.st,r.st==Checking?0:(double)(now-r.at),in);
                y+=rowH+(r.detail.empty()?0:detH);}}
        // Text: drawn white on the mask (GDI, so BlueAsh's own font works), then tinted into the card; only each line's rectangle is visited.
        HDC mdc=CreateCompatibleDC(screen);HGDIOBJ mob=SelectObject(mdc,mdib);SetBkMode(mdc,TRANSPARENT);SetTextColor(mdc,RGB(255,255,255));
        auto text=[&](HFONT f,const std::wstring& s,int x,int y,COLORREF c,double alpha,bool right){if(s.empty()||alpha<=0)return;HGDIOBJ o=SelectObject(mdc,f);SIZE z={};GetTextExtentPoint32W(mdc,s.c_str(),(int)s.size(),&z);if(right)x-=z.cx;
            RECT box={std::max(0,x-2),std::max(0,y-2),std::min(W,(int)(x+z.cx+4)),std::min(H,(int)(y+z.cy+4))};unsigned char* m=(unsigned char*)mbits;if(box.right<=box.left||box.bottom<=box.top){SelectObject(mdc,o);return;}
            for(int yy=box.top;yy<box.bottom;yy++)memset(m+(size_t(yy)*W+box.left)*4,0,size_t(box.right-box.left)*4);
            TextOutW(mdc,x,y,s.c_str(),(int)s.size());SelectObject(mdc,o);GdiFlush();
            for(int yy=box.top;yy<box.bottom;yy++)for(int xx=box.left;xx<box.right;xx++){size_t q=(size_t(yy)*W+xx)*4;double a=std::max(m[q],std::max(m[q+1],m[q+2]))/255.0*alpha;if(a<=0)continue;
                unsigned char* d=p+q;d[0]=(unsigned char)(d[0]*(1-a)+GetBValue(c)*a);d[1]=(unsigned char)(d[1]*(1-a)+GetGValue(c)*a);d[2]=(unsigned char)(d[2]*(1-a)+GetRValue(c)*a);d[3]=(unsigned char)std::max<double>(d[3],255*a);}};
        int tx=sh+pad+icon+gap,right=sh+w-pad;SIZE cz=extent(cap,L"BlueAsh");
        text(cap,L"BlueAsh",tx,sh+px(14),RGB(150,168,205),1,false);text(head,title,tx,sh+px(14)+cz.cy,bad&&!checking?RGB(255,170,180):RGB(240,244,255),1,false);
        int y=sh+headH+pad/2;
        for(size_t i=0;i<rows.size();i++){auto& r=rows[i];double in=eased((double(t)-firstRow-double(i)*rowGap)/220.0);if(in<=0)break;int dy=(int)std::lround((1-in)*px(6));
            SIZE nz=extent(name,r.name);int ny=y+(rowH-nz.cy)/2+dy;
            text(name,r.name,tx,ny,r.st==Off?RGB(140,150,170):RGB(230,236,250),in,false);
            COLORREF wc=r.st==Ok?RGB(96,220,150):r.st==Fail?RGB(255,120,136):r.st==Wait?RGB(240,186,96):r.st==Off?RGB(130,140,160):RGB(150,168,205);
            if(r.st==Checking)text(name,label(Checking)+std::wstring(size_t(now/350%4),L'.'),right-busyW,ny,wc,in,false); /* dots grow to the right of a still word */
            else text(name,label(r.st),right,ny,wc,in*std::min(1.0,double(now-r.at)/180.0),true);
            if(!r.detail.empty())text(small,r.detail,tx,y+rowH-px(6)+dy,r.st==Fail?RGB(240,150,160):RGB(170,180,200),in*std::min(1.0,double(now-r.at)/180.0),false);
            y+=rowH+(r.detail.empty()?0:detH);}
        SelectObject(mdc,mob);DeleteDC(mdc);
        POINT dst={org.x+rc.right-W+sh-px(24),org.y+px(20)-sh},src={0,0};SIZE size={W,H};BLENDFUNCTION bf={AC_SRC_OVER,0,(BYTE)std::lround(255*std::clamp(fade,0.0,1.0)),AC_SRC_ALPHA};
#ifdef BLUEASH_TT
        if(const char* dump=getenv("BLUEASH_CHECK_DUMP"))if(static int n=0;n++%5==0&&n<1500){std::string path=std::string(dump)+std::to_string(n/5)+".bmp";if(FILE* o=fopen(path.c_str(),"wb")){BITMAPFILEHEADER fh={};BITMAPINFOHEADER ih=bi.bmiHeader;fh.bfType=0x4D42;fh.bfOffBits=sizeof(fh)+sizeof(ih);fh.bfSize=fh.bfOffBits+W*H*4;fwrite(&fh,sizeof(fh),1,o);fwrite(&ih,sizeof(ih),1,o);fwrite(p,1,size_t(W)*H*4,o);fclose(o);}}
#endif
        UpdateLayeredWindow(window,screen,&dst,&size,dc,&src,0,&bf,ULW_ALPHA);if(!IsWindowVisible(window))SetWindowPos(window,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW);
        SelectObject(dc,ob);}
    if(dib){DeleteObject(dib);}if(mdib){DeleteObject(mdib);}for(HFONT f:{cap,head,name,small})DeleteObject(f);DeleteDC(dc);ReleaseDC(nullptr,screen);}

// ---- The BlueAsh window for features that do not work: "BlueAsh 기능 점검", which game, one line per failing feature (red cross,
// name, reason) and a button that fixes it when BlueAsh can (administrator → 관리자 권한으로 전환, fullscreen → 전체창모드로 바꾸기),
// else 자세히 보기 (the game's page in 게임 도우미). Topmost, shown without taking focus from the game (it never steals keys
// mid-load); a full-screen game holds it back until the game is left, like the Stability Guard window.
void selectMainPage(int page,int game); // ModeSwitch.cpp, later
namespace checkpop {
HWND wnd=nullptr;std::vector<GameCheck::Row> fails;int game=0,hover=0;
int fix(){for(auto& r:fails){if(r.fix){return r.fix;}}return 0;}
int height(){return 116+int(fails.size())*56+76;}
RECT closeBox(){int h=height();return {216,h-64,326,h-22};}RECT actionBox(){int h=height();return {338,h-64,512,h-22};}RECT xBox(){return {500,16,528,44};}
std::wstring actionText(){int f=fix();return f==1?i18n::text(L"관리자 권한으로 전환"):f==2?i18n::text(L"전체창모드로 바꾸기"):i18n::text(L"자세히 보기");}
void paint(HDC dc,RECT rc){
    if(painting::token){Gdiplus::Graphics g(dc);Gdiplus::LinearGradientBrush b(Gdiplus::Point(0,0),Gdiplus::Point(0,rc.bottom),Gdiplus::Color(255,20,32,62),Gdiplus::Color(255,10,16,34));g.FillRectangle(&b,0,0,rc.right,rc.bottom);}
    else{HBRUSH b=CreateSolidBrush(RGB(14,22,46));FillRect(dc,&rc,b);DeleteObject(b);}
    painting::glow(dc,{-20,-30,150,120},RGB(52,92,255),70);
    if(!painting::drawLogo(dc,{28,26,80,78}))glyph(dc,0xE7BA,{28,26,80,78},iconBig,RGB(130,160,255));
    textAt(dc,i18n::text(L"BlueAsh 기능 점검")+std::wstring(L" · ")+i18n::text(game==3?L"타르코프":L"배그"),{96,26,490,48},smallBold,RGB(130,160,255),DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    textAt(dc,i18n::text(L"일부 기능이 작동하지 않습니다"),{96,50,512,96},sectionFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    int y=116;
    for(auto& r:fails){RECT row={24,y,512,y+48};roundBox(dc,row,RGB(26,38,72),RGB(44,62,110),12);
        RECT c={40,y+14,60,y+34};painting::circle(dc,c,RGB(236,86,104),CLR_NONE);
        HPEN pen=CreatePen(PS_SOLID,2,RGB(255,255,255));HGDIOBJ op=SelectObject(dc,pen);MoveToEx(dc,46,y+20,nullptr);LineTo(dc,54,y+28);MoveToEx(dc,54,y+20,nullptr);LineTo(dc,46,y+28);SelectObject(dc,op);DeleteObject(pen);
        textAt(dc,r.name,{72,y+4,496,y+26},smallBold,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        textAt(dc,r.detail,{72,y+24,496,y+44},captionFont,RGB(240,150,160),DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
        y+=56;}
    RECT cb=closeBox(),ab=actionBox();
    roundBox(dc,cb,hover==1?RGB(40,56,100):RGB(28,40,74),RGB(60,82,140),12);textAt(dc,i18n::text(L"닫기"),cb,smallBold,ink,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    roundBox(dc,ab,hover==2?RGB(84,124,255):RGB(52,92,255),hover==2?RGB(84,124,255):RGB(52,92,255),12);textAt(dc,actionText(),ab,smallBold,RGB(255,255,255),DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    glyph(dc,0xE711,xBox(),iconFont,hover==3?ink:RGB(150,168,205));}
int hit(POINT p){RECT a=closeBox(),b=actionBox(),x=xBox();return PtInRect(&a,p)?1:PtInRect(&b,p)?2:PtInRect(&x,p)?3:0;}
LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);HDC mem=CreateCompatibleDC(dc);HBITMAP b=CreateCompatibleBitmap(dc,r.right,r.bottom);auto o=SelectObject(mem,b);
        paint(mem,r);BitBlt(dc,0,0,r.right,r.bottom,mem,0,0,SRCCOPY);SelectObject(mem,o);DeleteObject(b);DeleteDC(mem);EndPaint(h,&ps);return 0;}
    case WM_NCHITTEST:{LRESULT x=DefWindowProcW(h,m,w,l);if(x!=HTCLIENT)return x;POINT p={(short)LOWORD(l),(short)HIWORD(l)};ScreenToClient(h,&p);return hit(p)?HTCLIENT:HTCAPTION;}
    case WM_MOUSEMOVE:{POINT p={(short)LOWORD(l),(short)HIWORD(l)};int hv=hit(p);if(hv!=hover){hover=hv;InvalidateRect(h,nullptr,FALSE);TRACKMOUSEEVENT t={sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);}return 0;}
    case WM_MOUSELEAVE:if(hover){hover=0;InvalidateRect(h,nullptr,FALSE);}return 0;
    case WM_SETCURSOR:if(hover){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}break;
    case WM_LBUTTONUP:{POINT p={(short)LOWORD(l),(short)HIWORD(l)};int hv=hit(p);
        if(hv==2){int f=fix();int g=game;DestroyWindow(h);
            if(f==1){restartAsAdmin();}
            else if(f==2){tarkovScreen.setEnabled(true);}
            else{ShowWindow(win,SW_SHOW);ShowWindow(win,SW_RESTORE);SetForegroundWindow(win);selectMainPage(1,g==3?0:1);}}
        else if(hv==1||hv==3){DestroyWindow(h);}
        return 0;}
    case WM_KEYDOWN:if(w==VK_ESCAPE){DestroyWindow(h);}return 0;
    case WM_DESTROY:wnd=nullptr;hover=0;return 0;
    }return DefWindowProcW(h,m,w,l);}
void showNow(){
    if(wnd){DestroyWindow(wnd);}
    static bool reg=false;if(!reg){WNDCLASSW wc={};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"BlueAshCheck";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClassW(&wc);reg=true;}
    HWND g=GetForegroundWindow();HMONITOR mon=MonitorFromWindow(g?g:win,MONITOR_DEFAULTTOPRIMARY);MONITORINFO mi={};mi.cbSize=sizeof(mi);GetMonitorInfoW(mon,&mi);RECT wa=mi.rcWork;dpi::down(wa);
    const int W=540,H=height();int x=(wa.left+wa.right-W)/2,y=(wa.top+wa.bottom-H)/2;
#ifdef BLUEASH_TT
    if(GetEnvironmentVariableW(L"BLUEASH_TT_ALERT",nullptr,0)){x=-3000;} /* test builds: off screen */
#endif
    wnd=CreateWindowExW(WS_EX_TOPMOST,L"BlueAshCheck",L"BlueAsh",WS_POPUP,x,y,W,H,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);if(!wnd){return;}
    COLORREF border=RGB(60,90,170);roundCorners(wnd);DwmSetWindowAttribute(wnd,34,&border,sizeof(border));
    ShowWindow(wnd,SW_SHOWNOACTIVATE);}
void CALLBACK retry(HWND,UINT,UINT_PTR id,DWORD){if(stabui::fullScreenBusy()){return;}KillTimer(win,id);showNow();}
}
inline void GameCheck::showProblems(){
    checkpop::fails.clear();for(auto& r:rows){if(r.st==Fail){checkpop::fails.push_back(r);}}if(checkpop::fails.empty()){return;}checkpop::game=game;
    if(stabui::fullScreenBusy()){SetTimer(win,0xB22,3000,checkpop::retry);return;}checkpop::showNow();}
