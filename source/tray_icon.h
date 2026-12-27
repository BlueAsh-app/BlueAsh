#pragma once
// The tray icon, drawn at the exact size the taskbar uses (a scaled 32 px icon was soft at 150 %): the cobalt BlueAsh mark,
// a small green dot at the bottom right in game mode, and an amber disc with a wrench there while Tarkov's servers are in
// maintenance (not a red "!": that looked like a fault of BlueAsh itself).
Gdiplus::Bitmap* trayArt(int n,bool game,bool down){
    if(!painting::token||n<8){return nullptr;}
    static Gdiplus::Bitmap* mark=[]{HICON i=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(105),IMAGE_ICON,128,128,LR_DEFAULTCOLOR);auto* b=i?painting::iconBitmap(i):nullptr;if(i)DestroyIcon(i);return b;}();
    if(!mark){return nullptr;}
    auto* out=new Gdiplus::Bitmap(n,n,PixelFormat32bppARGB);Gdiplus::Graphics g(out);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.Clear(Gdiplus::Color(0,0,0,0));float s=(float)n;
    float size=down?s*.70f:game?s*.94f:s,up=down?s*.05f:game?s*.08f:0;g.DrawImage(mark,Gdiplus::RectF(0,-up,size,size),0,0,(float)mark->GetWidth(),(float)mark->GetHeight(),Gdiplus::UnitPixel);
    if(down||game){float d=down?s*.60f:s*.31f,gap=s*.045f,x=s-d,y=s-d;
        g.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);Gdiplus::SolidBrush none(Gdiplus::Color(0,0,0,0));g.FillEllipse(&none,x-gap,y-gap,d+2*gap,d+2*gap);g.SetCompositingMode(Gdiplus::CompositingModeSourceOver);
        Gdiplus::SolidBrush disc(down?Gdiplus::Color(255,255,178,62):Gdiplus::Color(255,52,211,128));g.FillEllipse(&disc,x,y,d,d);
        if(down){float w=d*.78f;painting::wrench(g,x+(d-w)/2,y+(d-w)/2,w,Gdiplus::Color(255,44,26,4));}}
    return out;
}
HICON trayIcon(int n,bool game,bool down){auto* b=trayArt(n,game,down);HICON i=nullptr;if(b){b->GetHICON(&i);delete b;}return i;}
