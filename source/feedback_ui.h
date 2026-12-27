#pragma once
// 설정 > 문제·건의 보내기 (page 10): a message, an optional contact, up to 3 pictures and, if left on, the diagnostics
// text go to the relay (relay/feedback.js POST /feedback), where only the developer reads them. Paths under the user's
// profile are masked. Pictures (a file, or a screen capture from the clipboard) are shrunk to a JPEG of at most
// 1920 px before sending; the page shows them as thumbnails that are removed with a click.
// What follows a report is a conversation in its own window (chat_window.h), which shares the pictures code here.
bool feedbackDiag=true;
struct FeedbackShot{std::string jpeg;Gdiplus::Bitmap* thumb=nullptr;};
std::vector<FeedbackShot> feedbackShots,chatShots; // the form's, the conversation window's
HWND chatWnd=nullptr;void chatShotsChanged();void openChat();void chatTab();bool chatExists();void chatFetch(HWND target); // chat_window.h
std::vector<FeedbackShot>& shotsOf(HWND h){return h==chatWnd&&h?chatShots:feedbackShots;}
const int shotW=76,shotH=58,shotY=110,shotX=560,shotGap=8;
// Two columns: what happened and where to answer on the left; pictures and the diagnostics on the right.
const RECT fbLeft={28,28,524,540},fbPhotos={540,28,824,356},fbPrivacy={540,372,824,540},fbText={48,104,504,392},fbContact={48,474,504,518};
std::string jsonText(const std::wstring& w){
    int n=WideCharToMultiByte(CP_UTF8,0,w.c_str(),(int)w.size(),nullptr,0,nullptr,nullptr);std::string u(n,'\0');if(n)WideCharToMultiByte(CP_UTF8,0,w.c_str(),(int)w.size(),&u[0],n,nullptr,nullptr);
    std::string o="\"";for(unsigned char c:u){if(c=='"'||c=='\\'){o+='\\';o+=(char)c;}else if(c=='\n')o+="\\n";else if(c=='\r')o+="\\r";else if(c=='\t')o+="\\t";else if(c<0x20){char b[8];snprintf(b,8,"\\u%04x",c);o+=b;}else o+=(char)c;}
    return o+"\"";
}
std::wstring maskProfile(std::wstring s){
    wchar_t home[MAX_PATH]={};if(!GetEnvironmentVariableW(L"USERPROFILE",home,MAX_PATH)||!home[0])return s;std::wstring h=home,low=s;
    auto lower=[](std::wstring& t){CharLowerBuffW(&t[0],(DWORD)t.size());};std::wstring hl=h;lower(hl);lower(low);
    for(size_t at=low.find(hl);at!=std::wstring::npos;at=low.find(hl,at+12)){s.replace(at,h.size(),L"%USERPROFILE%");low.replace(at,h.size(),L"%userprofile%");}
    return s;
}
std::wstring controlText(HWND c){int n=GetWindowTextLengthW(c);std::wstring s(n,L'\0');if(n)GetWindowTextW(c,&s[0],n+1);return s;}
void chatStatus(const wchar_t* text,bool bad);
void feedbackStatus(HWND h,const wchar_t* text,bool bad=false){if(h==chatWnd){chatStatus(text,bad);return;}HWND s=GetDlgItem(h,243);SetWindowLongPtrW(s,GWLP_USERDATA,bad?3:1);SetWindowTextW(s,text);InvalidateRect(s,nullptr,TRUE);}
CLSID jpegEncoder(){
    UINT n=0,size=0;Gdiplus::GetImageEncodersSize(&n,&size);std::vector<BYTE> buf(size);auto* e=(Gdiplus::ImageCodecInfo*)buf.data();
    if(size&&Gdiplus::GetImageEncoders(n,size,e)==Gdiplus::Ok)for(UINT i=0;i<n;i++)if(!wcscmp(e[i].MimeType,L"image/jpeg"))return e[i].Clsid;
    return CLSID{};
}
// Longest side at most maxSide, then JPEG at the given quality; "" when GDI+ cannot.
std::string shrinkJpeg(Gdiplus::Bitmap& src,int maxSide,ULONG quality){
    int w=(int)src.GetWidth(),h=(int)src.GetHeight();if(w<1||h<1)return {};double k=std::min(1.0,(double)maxSide/std::max(w,h));int ow=std::max(1,(int)(w*k+.5)),oh=std::max(1,(int)(h*k+.5));
    Gdiplus::Bitmap out(ow,oh,PixelFormat24bppRGB);{Gdiplus::Graphics g(&out);g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);g.DrawImage(&src,0,0,ow,oh);}
    IStream* s=nullptr;if(FAILED(CreateStreamOnHGlobal(nullptr,TRUE,&s)))return {};CLSID jpg=jpegEncoder();
    Gdiplus::EncoderParameters p;p.Count=1;p.Parameter[0].Guid=Gdiplus::EncoderQuality;p.Parameter[0].Type=Gdiplus::EncoderParameterValueTypeLong;p.Parameter[0].NumberOfValues=1;p.Parameter[0].Value=&quality;
    std::string bytes;if(out.Save(s,&jpg,&p)==Gdiplus::Ok){STATSTG st={};LARGE_INTEGER zero={};if(SUCCEEDED(s->Stat(&st,STATFLAG_NONAME))&&SUCCEEDED(s->Seek(zero,STREAM_SEEK_SET,nullptr))){bytes.resize((size_t)st.cbSize.QuadPart);ULONG got=0;s->Read(&bytes[0],(ULONG)bytes.size(),&got);bytes.resize(got);}}
    s->Release();return bytes;
}
// Adds one picture (taken from src); the relay takes 1.5 MB each, so a big one is retried smaller.
bool addShot(HWND h,Gdiplus::Bitmap* src){
    if(!src||src->GetLastStatus()!=Gdiplus::Ok||src->GetWidth()<2){delete src;feedbackStatus(h,i18n::text(L"사진을 읽지 못했습니다."),true);return false;}
    std::string jpg=shrinkJpeg(*src,1920,85);if(jpg.size()>1400000)jpg=shrinkJpeg(*src,1440,72);if(jpg.size()>1400000)jpg=shrinkJpeg(*src,1100,65);
    if(jpg.empty()||jpg.size()>1400000){delete src;feedbackStatus(h,i18n::text(L"사진을 읽지 못했습니다."),true);return false;}
    auto* thumb=new Gdiplus::Bitmap(shotW,shotH,PixelFormat32bppARGB);
    {Gdiplus::Graphics g(thumb);g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);g.Clear(Gdiplus::Color(255,GetRValue(well),GetGValue(well),GetBValue(well)));
     double k=std::max((double)shotW/src->GetWidth(),(double)shotH/src->GetHeight());int w=(int)(src->GetWidth()*k+.5),hh=(int)(src->GetHeight()*k+.5);g.DrawImage(src,(shotW-w)/2,(shotH-hh)/2,w,hh);}
    delete src;shotsOf(h).push_back({jpg,thumb});if(h==chatWnd){chatShotsChanged();return true;}
    for(int id:{246,247})EnableWindow(GetDlgItem(h,id),feedbackShots.size()<3);
    RECT area={shotX-4,shotY-4,shotX+3*(shotW+shotGap),shotY+shotH+6};InvalidateRect(h,&area,TRUE);feedbackStatus(h,L"");return true;
}
void clearShots(std::vector<FeedbackShot>& all=feedbackShots){for(auto& s:all)delete s.thumb;all.clear();}
void pickShotFile(HWND h){
    wchar_t file[MAX_PATH]=L"";std::wstring filter=std::wstring(i18n::text(L"사진"))+L" (png, jpg, bmp, gif)";filter.push_back(L'\0');filter+=L"*.png;*.jpg;*.jpeg;*.bmp;*.gif";filter.push_back(L'\0');filter.push_back(L'\0');
    OPENFILENAMEW o={};o.lStructSize=sizeof(o);o.hwndOwner=h==chatWnd?h:win;o.lpstrFilter=filter.c_str();o.lpstrFile=file;o.nMaxFile=MAX_PATH;o.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_EXPLORER;
    if(!GetOpenFileNameW(&o))return;
    WIN32_FILE_ATTRIBUTE_DATA a={};if(GetFileAttributesExW(file,GetFileExInfoStandard,&a)&&(a.nFileSizeHigh||a.nFileSizeLow>40u*1024*1024)){feedbackStatus(h,i18n::text(L"사진 파일이 너무 큽니다 (40MB까지)."),true);return;}
    addShot(h,new Gdiplus::Bitmap(file));
}
// A screen capture (Win+Shift+S, Print Screen) sits in the clipboard as a bitmap.
void pasteShot(HWND h){
    if(!IsClipboardFormatAvailable(CF_BITMAP)||!OpenClipboard(h)){feedbackStatus(h,i18n::text(L"클립보드에 캡처한 화면이 없습니다. Win+Shift+S로 화면을 캡처한 뒤 눌러 주세요."),true);return;}
    HBITMAP b=(HBITMAP)GetClipboardData(CF_BITMAP);Gdiplus::Bitmap* copy=nullptr;
    // Drawn into our own bitmap: a Clone() would keep pointing at source, which is gone after this block.
    if(b){Gdiplus::Bitmap source(b,nullptr);if(source.GetLastStatus()==Gdiplus::Ok&&source.GetWidth()>1){copy=new Gdiplus::Bitmap((INT)source.GetWidth(),(INT)source.GetHeight(),PixelFormat24bppRGB);Gdiplus::Graphics c(copy);c.DrawImage(&source,0,0,(INT)source.GetWidth(),(INT)source.GetHeight());}}
    CloseClipboard();addShot(h,copy);
}
// The slot under the pointer, filled or still empty.
int shotAt(int x,int y){for(int i=0;i<3;i++){int l=shotX+i*(shotW+shotGap);if(x>=l&&x<l+shotW&&y>=shotY&&y<shotY+shotH)return i;}return -1;}
void paintShots(HDC dc){
    if(!painting::token){return;}Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    // Slot i on the page.
    auto slot=[](int i){RECT r={shotX+i*(shotW+shotGap),shotY,shotX+i*(shotW+shotGap)+shotW,shotY+shotH};return r;};
    // Empty slots: a dashed outline and a plus (a click picks a file). (No icon-font mark: GDI text drawn while this GDI+
    // Graphics holds the DC ignored the DPI transform and landed as small boxes elsewhere.)
    for(int i=(int)feedbackShots.size();i<3;i++){Gdiplus::GraphicsPath slotPath;painting::path(slotPath,slot(i),12);
        Gdiplus::SolidBrush in(painting::color(bg));g.FillPath(&in,&slotPath);Gdiplus::Pen dash(painting::color(RGB(52,78,146)),1.2f);dash.SetDashStyle(Gdiplus::DashStyleDash);g.DrawPath(&dash,&slotPath);
        RECT s=slot(i);int cx=(s.left+s.right)/2,cy=(s.top+s.bottom)/2;Gdiplus::Pen plus(painting::color(muted),1.6f);plus.SetStartCap(Gdiplus::LineCapRound);plus.SetEndCap(Gdiplus::LineCapRound);g.DrawLine(&plus,cx-6,cy,cx+6,cy);g.DrawLine(&plus,cx,cy-6,cx,cy+6);}
    for(int i=0;i<(int)feedbackShots.size();i++){RECT s=slot(i);int l=s.left,top=s.top;
        Gdiplus::GraphicsPath clip;painting::path(clip,s,12);g.SetClip(&clip);g.DrawImage(feedbackShots[i].thumb,l,top,shotW,shotH);g.ResetClip();
        Gdiplus::Pen edge(painting::color(line),1.f);g.DrawPath(&edge,&clip);
        // The remove mark: a small dark disc with an ✕ in the top-right corner.
        int cx=l+shotW-12,cy=top+12;Gdiplus::SolidBrush disc(Gdiplus::Color(210,7,12,24));g.FillEllipse(&disc,cx-9,cy-9,18,18);
        Gdiplus::Pen x(painting::color(ink),1.6f);g.DrawLine(&x,cx-4,cy-4,cx+4,cy+4);g.DrawLine(&x,cx+4,cy-4,cx-4,cy+4);}
}
// "Heading (optional) · the rest" or "Question? The rest": the heading, and the rest as a quieter line under it.
void feedbackHead(HDC dc,wchar_t icon,const wchar_t* text,int x,int y,int right,int subLines){
    std::wstring head=i18n::text(text),sub;size_t at=head.find_first_of(L"·?？");
    if(at!=std::wstring::npos){sub=head.substr(at+1);head.resize(head[at]==L'·'?at:at+1);}
    while(!head.empty()&&head.back()==L' ')head.pop_back();
    while(!sub.empty()&&sub[0]==L' ')sub.erase(0,1);
    if(!sub.empty())CharUpperBuffW(&sub[0],1); // a line of its own now
    glyph(dc,icon,{x,y,x+20,y+24},iconFont,RGB(157,178,255));textAt(dc,head,{x+30,y,right,y+24},boldFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    if(!sub.empty())textAt(dc,sub,{x,y+28,x==48?504:right,y+28+20*subLines},smallFont,muted,DT_LEFT|DT_WORDBREAK);
}
void paintFeedback(HWND h,HDC dc){
    roundBox(dc,fbLeft,rowFill,rowFill,24);roundBox(dc,fbPhotos,rowFill,rowFill,24);roundBox(dc,fbPrivacy,rowFill,rowFill,24);
    // The boxes to type in: dark wells, cobalt while typing (the edits inside have no frame of their own).
    HWND at=GetFocus();roundBox(dc,fbText,bg,at==GetDlgItem(h,240)?blue:line,16);roundBox(dc,fbContact,bg,at==GetDlgItem(h,241)?blue:line,16);
    feedbackHead(dc,0xE8BD,L"무엇이 문제였나요? 바라는 점도 편하게 적어 주세요.",48,46,414,1);
    feedbackHead(dc,0xE715,L"답장 받을 곳 (선택) · 디스코드나 이메일, 비워 두면 BlueAsh 알림 종으로 답해 드립니다",48,412,504,1);
    feedbackHead(dc,0xE722,L"사진 (선택) · 3장까지, 문제가 보이는 화면을 넣어 주세요.",560,46,804,1);
    textAt(dc,i18n::text(L"Win+Shift+S로 화면을 캡처하고 캡처 붙여넣기를 누르세요. 사진을 누르면 뺍니다."),{560,282,804,344},smallFont,muted,DT_LEFT|DT_WORDBREAK);
    glyph(dc,0xEA18,{560,390,580,414},iconFont,RGB(157,178,255));textAt(dc,i18n::text(L"진단 정보 같이 보내기"),{590,390,742,414},boldFont,ink,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);
    std::wstring what=i18n::text(L"진단 정보: BlueAsh 버전, Windows 버전, 관리자 권한 여부, 타르코프 화면 모드·지도 키, 도우미 오류 기록. 사용자 폴더 경로는 가려서 보냅니다.");if(size_t c=what.find_first_of(L":：");c!=std::wstring::npos){what.erase(0,c+1);if(what[0]==L' ')what.erase(0,1);CharUpperBuffW(&what[0],1);} // its heading already says what it is
    textAt(dc,what,{560,422,804,528},smallFont,muted,DT_LEFT|DT_WORDBREAK);
    paintShots(dc);
}
// The empty message box says what helps most (Windows' own cue text does not exist for boxes of several lines).
WNDPROC feedbackEditBase=nullptr;
LRESULT CALLBACK feedbackEditProc(HWND h,UINT m,WPARAM w,LPARAM l){
    LRESULT x=CallWindowProcW(feedbackEditBase,h,m,w,l);
    if((m==WM_PAINT||m==WM_PRINTCLIENT)&&!GetWindowTextLengthW(h)){RECT r;GetClientRect(h,&r);r.left+=5;HideCaret(h);HDC dc=m==WM_PAINT?dpi::getDC(h):(HDC)w;
        textAt(dc,i18n::text(L"언제, 어느 화면에서, 어떻게 됐는지 적어 주시면 더 빨리 고칠 수 있습니다."),r,font,RGB(112,126,160),DT_LEFT|DT_WORDBREAK);if(m==WM_PAINT)ReleaseDC(h,dc);ShowCaret(h);}
    return x;
}
void feedbackCount(HWND h){SetDlgItemTextW(h,248,(std::to_wstring(GetWindowTextLengthW(GetDlgItem(h,240)))+L" / 2000").c_str());}
void feedbackTalkButton(HWND h){ShowWindow(GetDlgItem(h,249),SW_SHOW);SetWindowPos(GetDlgItem(h,243),nullptr,220,558,308,40,SWP_NOZORDER|SWP_NOACTIVATE);}
LRESULT CALLBACK feedbackProc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE:{
        clearShots();
        // No Windows scroll bar (it looked pasted on): the box still scrolls with the wheel, arrows and while typing.
        HWND text=addSetting(h,L"EDIT",L"",WS_TABSTOP|ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN,fbText.left+14,fbText.top+12,fbText.right-fbText.left-28,fbText.bottom-fbText.top-24,240);SendMessageW(text,EM_SETLIMITTEXT,2000,0);
        {WNDPROC old=(WNDPROC)SetWindowLongPtrW(text,GWLP_WNDPROC,(LONG_PTR)feedbackEditProc);if(!feedbackEditBase)feedbackEditBase=old;}
        HWND contact=addSetting(h,L"EDIT",L"",WS_TABSTOP|ES_AUTOHSCROLL,fbContact.left+14,fbContact.top+11,fbContact.right-fbContact.left-28,22,241);SendMessageW(contact,EM_SETLIMITTEXT,100,0);
        for(HWND e:{text,contact})SetPropW(e,L"BlueAsh.Plain",(HANDLE)1); // the page draws the rounded box around them
        HWND count=addSetting(h,L"STATIC",L"",SS_RIGHT,420,50,84,20,248);SendMessageW(count,WM_SETFONT,(WPARAM)smallFont,TRUE);feedbackCount(h);
        for(int i:{0,1}){SetPropW(pageButton(h,i18n::text(i?L"캡처 붙여넣기":L"사진 추가"),shotX,184+i*46,244,246+i),L"BlueAsh.OnRow",(HANDLE)1);}
        HWND diag=pageSwitch(h,i18n::text(L"진단 정보 같이 보내기"),750,388,54,28,242);SetPropW(diag,L"BlueAsh.OnRow",(HANDLE)1);SetPropW(diag,L"BlueAsh.Right",(HANDLE)1);checkBox(h,242,feedbackDiag);
        pageLabel(h,L"",28,558,492,40,1,243);
        ShowWindow(pageButton(h,i18n::text(L"대화 열기"),28,556,180,249),SW_HIDE);if(chatExists())feedbackTalkButton(h);
        chatFetch(h); // someone who wrote before conversations existed: the old reports and answers are on the server
        // Same order as every other page: close on the left, the main action (blue) at the right edge.
        pageButton(h,i18n::text(L"닫기"),540,556,126,244);
        pageButton(h,i18n::text(L"보내기"),680,556,144,245,true);
        // The screen of the last price miss (the price worker saves it, 1600 px, after an inspect it could not read) is
        // put in as the first picture when it is under 30 minutes old: it is what shows why. Clicking it takes it out.
        {wchar_t local[MAX_PATH]={};if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,local))){std::wstring miss=std::wstring(local)+dataSub()+L"\\price-miss-frame.jpg";
         WIN32_FILE_ATTRIBUTE_DATA a={};FILETIME now={};GetSystemTimeAsFileTime(&now);
         if(GetFileAttributesExW(miss.c_str(),GetFileExInfoStandard,&a)){ULONGLONG t=((ULONGLONG)a.ftLastWriteTime.dwHighDateTime<<32)|a.ftLastWriteTime.dwLowDateTime,n=((ULONGLONG)now.dwHighDateTime<<32)|now.dwLowDateTime;
          if(n>t&&n-t<30ull*60*10000000&&addShot(h,new Gdiplus::Bitmap(miss.c_str())))feedbackStatus(h,i18n::text(L"최근 시세 인식에 실패한 화면을 사진에 넣었습니다. 보내지 않으려면 사진을 누르세요."));}}}
#ifdef BLUEASH_TT
        {wchar_t p[MAX_PATH];if(GetEnvironmentVariableW(L"BLUEASH_TT_SHOT",p,MAX_PATH)){addShot(h,new Gdiplus::Bitmap(p));addShot(h,new Gdiplus::Bitmap(p));SetWindowTextW(text,i18n::text(L"게임이 시작될 때 자리에 없으면 휴대폰으로 알려 줍니다."));SendMessageW(text,EM_SETSEL,1000,1000);SendMessageW(text,WM_CHAR,L'!',0);SetWindowTextW(contact,L"player@example.com");feedbackStatus(h,i18n::text(L"클립보드에 캡처한 화면이 없습니다. Win+Shift+S로 화면을 캡처한 뒤 눌러 주세요."),true);}} // pictures: a filled page
#endif
        SetFocus(text);return 0;}
    case WM_PAINT:{PAINTSTRUCT ps;BeginPaint(h,&ps);EndPaint(h,&ps);return 0;} // everything is drawn with the background, in one copy
    // Without its scroll bar the text box may pass the wheel up to the page: scroll it here (3 lines a notch).
    case WM_MOUSEWHEEL:SendDlgItemMessageW(h,240,EM_LINESCROLL,0,-3*GET_WHEEL_DELTA_WPARAM(wp)/WHEEL_DELTA);return 0;
    case WM_SETCURSOR:if((HWND)wp==h){POINT p;GetCursorPos(&p);ScreenToClient(h,&p);if(shotAt(p.x,p.y)>=0){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}}break;
    case WM_LBUTTONDOWN:{POINT p={(short)LOWORD(lp),(short)HIWORD(lp)};int i=shotAt(p.x,p.y);if(PtInRect(&fbText,p))SetFocus(GetDlgItem(h,240));else if(PtInRect(&fbContact,p))SetFocus(GetDlgItem(h,241));
        else if(i>=(int)feedbackShots.size()){if(IsWindowEnabled(GetDlgItem(h,246)))pickShotFile(h);}
        else if(i>=0&&IsWindowEnabled(GetDlgItem(h,245))){delete feedbackShots[i].thumb;feedbackShots.erase(feedbackShots.begin()+i);for(int id:{246,247})EnableWindow(GetDlgItem(h,id),TRUE);
        RECT area={shotX-4,shotY-4,shotX+3*(shotW+shotGap),shotY+shotH+6};InvalidateRect(h,&area,TRUE);}return 0;}
    case WM_COMMAND:if(LOWORD(wp)==240||LOWORD(wp)==241){
            if(HIWORD(wp)==EN_SETFOCUS||HIWORD(wp)==EN_KILLFOCUS)InvalidateRect(h,LOWORD(wp)==240?&fbText:&fbContact,TRUE);
            else if(HIWORD(wp)==EN_CHANGE&&LOWORD(wp)==240){feedbackCount(h);if(GetWindowTextLengthW((HWND)lp)<2)InvalidateRect((HWND)lp,nullptr,TRUE);} /* the hint comes and goes */
            return 0;}
        if(HIWORD(wp)==BN_CLICKED){int id=LOWORD(wp);
        if(id==244)DestroyWindow(h);
        else if(id==249)openChat();
        else if(id==246)pickShotFile(h);
        else if(id==247)pasteShot(h);
        else if(id==242){feedbackDiag=!feedbackDiag;checkBox(h,242,feedbackDiag);}
        else if(id==245){
            std::wstring text=controlText(GetDlgItem(h,240));size_t a=text.find_first_not_of(L" \r\n\t");
            if(a==std::wstring::npos){feedbackStatus(h,i18n::text(L"보낼 내용을 적어 주세요."),true);SetFocus(GetDlgItem(h,240));return 0;}
            auto id32=installId();if(id32.empty()){feedbackStatus(h,i18n::text(L"보내지 못했습니다. 잠시 뒤 다시 시도해 주세요."),true);return 0;}
            std::string images="[";for(size_t i=0;i<feedbackShots.size();i++){auto b=base64(feedbackShots[i].jpeg);images+=(i?",\"":"\"")+std::string(b.begin(),b.end())+"\"";}images+="]";
            std::string body="{\"id\":"+jsonText(id32)+",\"v\":"+jsonText(appVersion)+",\"lang\":"+jsonText(i18n::languageCode())+",\"text\":"+jsonText(text)
                +",\"contact\":"+jsonText(controlText(GetDlgItem(h,241)))+",\"diag\":"+jsonText(feedbackDiag?maskProfile(diagnosticsText()):L"")+",\"images\":"+images+"}";
            for(int c:{245,246,247}){EnableWindow(GetDlgItem(h,c),FALSE);}feedbackStatus(h,feedbackShots.empty()?i18n::text(L"보내는 중…"):i18n::text(L"사진과 함께 보내는 중…"));
#ifdef BLUEASH_TT
            PostMessageW(h,WM_APP+180,200,0);return 0; // a test copy never writes to the developer
#endif
            struct Job{HWND page;std::string body;};auto* job=new Job{h,body};
            HANDLE t=CreateThread(nullptr,0,[](LPVOID p)->DWORD{auto* j=(Job*)p;DWORD s=relayRequest(L"POST",L"/feedback",j->body);PostMessageW(j->page,WM_APP+180,s,0);delete j;return 0;},job,0,nullptr);
            if(t)CloseHandle(t);else{delete job;for(int c:{245,246,247})EnableWindow(GetDlgItem(h,c),TRUE);feedbackStatus(h,i18n::text(L"보내지 못했습니다. 잠시 뒤 다시 시도해 주세요."),true);}
        }}return 0;
    case WM_APP+183:if(chatExists()){feedbackTalkButton(h);chatTab();}return 0;
    case WM_APP+180:
        EnableWindow(GetDlgItem(h,245),TRUE);
        if(wp==200){saveString(configPath,L"FeedbackSent",std::to_wstring((long long)time(nullptr)));SetWindowTextW(GetDlgItem(h,240),L"");feedbackCount(h);clearShots();InvalidateRect(h,nullptr,TRUE);feedbackStatus(h,i18n::text(L"보냈습니다. 고맙습니다! 확인해서 다음 업데이트에 반영할게요."));openChat();feedbackTalkButton(h);}
        else if(wp==429)feedbackStatus(h,i18n::text(L"너무 자주 보냈습니다. 한 시간쯤 뒤에 다시 보내 주세요."),true);
        else if(wp==413)feedbackStatus(h,i18n::text(L"사진이 너무 큽니다. 사진을 빼고 다시 보내 주세요."),true);
        else feedbackStatus(h,wp?i18n::text(L"보내지 못했습니다. 잠시 뒤 다시 시도해 주세요."):i18n::text(L"서버에 연결하지 못했습니다. 인터넷 연결을 확인하세요."),true);
        for(int id:{246,247})EnableWindow(GetDlgItem(h,id),feedbackShots.size()<3);
        return 0;
    case WM_ERASEBKGND:pagePanels(h,(HDC)wp,[h](HDC dc){paintFeedback(h,dc);});return 1;
    case WM_CTLCOLORSTATIC:{if(GetDlgCtrlID((HWND)lp)==248){SetTextColor((HDC)wp,muted);return staticBackground((HDC)wp,(HWND)lp,rowBrush);}if(GetWindowLongPtrW((HWND)lp,GWLP_USERDATA)==3){HDC dc=(HDC)wp;SetTextColor(dc,danger);SetBkColor(dc,panel);return staticBackground(dc,(HWND)lp);}return pageStatic(wp,lp);}
    case WM_CTLCOLOREDIT:{HDC dc=(HDC)wp;SetTextColor(dc,ink);SetBkColor(dc,bg);static HBRUSH in=CreateSolidBrush(bg);return (LRESULT)in;}
    case WM_DRAWITEM:drawButton((DRAWITEMSTRUCT*)lp);return TRUE;
    case WM_CLOSE:DestroyWindow(h);return 0;
    case WM_DESTROY:clearShots();return 0;
    }return DefWindowProcW(h,msg,wp,lp);
}
