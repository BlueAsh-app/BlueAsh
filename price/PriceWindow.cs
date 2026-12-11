using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Windows.Forms;
namespace ModeSwitchPrice {
 public class Overlay:Form {
  public readonly Label TextBox=new Label();
  public Overlay(){FormBorderStyle=FormBorderStyle.None;ShowInTaskbar=false;TopMost=true;BackColor=Color.FromArgb(22,24,31);Opacity=.94;Size=new Size(430,135);TextBox.Dock=DockStyle.Fill;TextBox.Padding=new Padding(12);TextBox.Font=BlueAshUi.UiFont.New(Language.FontName,10);TextBox.ForeColor=Color.FromArgb(242,244,248);Controls.Add(TextBox);var accent=new Panel();accent.Dock=DockStyle.Left;accent.Width=3;accent.BackColor=Color.FromArgb(52,92,255);Controls.Add(accent);}
  protected override bool ShowWithoutActivation {get{return true;}}
  protected override CreateParams CreateParams {get{var c=base.CreateParams;c.ExStyle|=0x08000000|0x20|0x80;return c;}}
 }
 // One price line drawn inside the inspect window's picture panel (bottom-right corner), no backdrop:
 // a per-pixel-alpha layered window holding only the outlined text. Click-through, never takes focus.
 // Latin/digits use Bahnschrift SemiBold (DIN-like, close to Tarkov's Bender); Hangul falls back to Malgun Gothic Bold.
 public class PriceTag:Form {
  [StructLayout(LayoutKind.Sequential)] struct SIZE{public int cx,cy;}
  [StructLayout(LayoutKind.Sequential,Pack=1)] struct BLEND{public byte Op,Flags,Alpha,Format;}
  [DllImport("user32.dll")] static extern bool UpdateLayeredWindow(IntPtr h,IntPtr dst,ref Desktop.POINT pos,ref SIZE size,IntPtr src,ref Desktop.POINT srcPos,int key,ref BLEND blend,int flags);
  [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h,IntPtr after,int x,int y,int w,int ht,uint flags);
  [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr h);
  [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h,IntPtr dc);
  [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleDC(IntPtr dc);
  [DllImport("gdi32.dll")] static extern bool DeleteDC(IntPtr dc);
  [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr dc,IntPtr o);
  [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr o);
  public PriceTag(){FormBorderStyle=FormBorderStyle.None;ShowInTaskbar=false;TopMost=true;StartPosition=FormStartPosition.Manual;}
  protected override bool ShowWithoutActivation {get{return true;}}
  // NOACTIVATE | LAYERED | TRANSPARENT (click-through) | TOOLWINDOW | TOPMOST
  protected override CreateParams CreateParams {get{var c=base.CreateParams;c.ExStyle|=0x08000000|0x80000|0x20|0x80|0x8;return c;}}
  // All text uses Malgun Gothic Bold (user preference: cleaner than Bahnschrift digits). Set false to put
  // Latin/digits back in the Latin family.
  public static bool KoreanOnly=true;
  static bool Hangul(char c){return KoreanOnly||(c>=0xAC00&&c<=0xD7A3)||(c>=0x3130&&c<=0x318F);}
  public static string Latin="Bahnschrift SemiBold",Korean=Language.FontName;
  // Renders the text with an outline into a premultiplied-alpha bitmap sized to fit.
  public static Bitmap Render(string text,Color color,int textHeight){
   float em=Math.Max(12,textHeight);int outline=Math.Max(2,textHeight/9),pad=outline+2;
   // Split into Hangul / non-Hangul runs: GraphicsPath.AddString does no font fallback.
   var runs=new System.Collections.Generic.List<string>();foreach(var ch in text){if(runs.Count==0||Hangul(runs[runs.Count-1][0])!=Hangul(ch))runs.Add(ch.ToString());else runs[runs.Count-1]+=ch;}
   using(var path=new System.Drawing.Drawing2D.GraphicsPath())using(var fmt=(StringFormat)StringFormat.GenericTypographic.Clone()){
    fmt.FormatFlags|=StringFormatFlags.MeasureTrailingSpaces;float x=0;
    using(var probe=new Bitmap(1,1))using(var pg=Graphics.FromImage(probe))using(var latin=new FontFamily(Latin))using(var korean=new FontFamily(Korean)){
     // Hangul is optically larger: shrink it slightly. Both scripts sit on one baseline (fonts' ascents differ).
     Func<bool,float> sizeOf=k=>k?em*0.9f:em;Func<bool,FontStyle> styleOf=k=>k?FontStyle.Bold:FontStyle.Regular;
     Func<bool,float> baseOf=k=>{var f=k?korean:latin;var s=styleOf(k);return sizeOf(k)*f.GetCellAscent(s)/f.GetEmHeight(s);};
     float baseline=Math.Max(baseOf(true),baseOf(false));
     foreach(var run in runs){
      bool k=Hangul(run[0]);var family=k?korean:latin;var style=styleOf(k);float size=sizeOf(k);
      using(var font=new Font(family,size,style,GraphicsUnit.Pixel)){path.AddString(run,family,(int)style,size,new PointF(x,baseline-baseOf(k)),fmt);x+=pg.MeasureString(run,font,PointF.Empty,fmt).Width;}
     }
    }
    var box=path.GetBounds();var bmp=new Bitmap((int)Math.Ceiling(box.Width)+2*pad,(int)Math.Ceiling(box.Height)+2*pad,PixelFormat.Format32bppArgb);
    using(var g=Graphics.FromImage(bmp)){g.SmoothingMode=System.Drawing.Drawing2D.SmoothingMode.AntiAlias;g.Clear(Color.Transparent);
     g.TranslateTransform(pad-box.X,pad-box.Y);
     using(var pen=new Pen(Color.FromArgb(225,0,0,0),outline*2){LineJoin=System.Drawing.Drawing2D.LineJoin.Round})g.DrawPath(pen,path);
     using(var brush=new SolidBrush(color))g.FillPath(brush,path);}
    return bmp;
   }
  }
  // Width in pixels Render would give the text (same runs, sizes and outline padding), without drawing it: the price, quest and
  // hideout lines are laid out against each other before any is shown.
  public static int Measure(string text,int textHeight){
   if(string.IsNullOrEmpty(text))return 0;float em=Math.Max(12,textHeight);int pad=Math.Max(2,textHeight/9)+2;float x=0;
   var runs=new System.Collections.Generic.List<string>();foreach(var ch in text){if(runs.Count==0||Hangul(runs[runs.Count-1][0])!=Hangul(ch))runs.Add(ch.ToString());else runs[runs.Count-1]+=ch;}
   using(var fmt=(StringFormat)StringFormat.GenericTypographic.Clone())using(var probe=new Bitmap(1,1))using(var pg=Graphics.FromImage(probe))using(var latin=new FontFamily(Latin))using(var korean=new FontFamily(Korean)){
    fmt.FormatFlags|=StringFormatFlags.MeasureTrailingSpaces;
    foreach(var run in runs){bool k=Hangul(run[0]);using(var font=new Font(k?korean:latin,k?em*0.9f:em,k?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel))x+=pg.MeasureString(run,font,PointF.Empty,fmt).Width;}}
   return (int)Math.Ceiling(x)+2*pad;
  }
  // Quest lines from left, hideout lines around centre, price (optional small top line over the line) ending at right, all on one
  // bottom: the price scale pk shrinks when the price meets the others, the hideout lines move into the free gap and their scale hs
  // shrinks when they meet the quest lines (each down to 0.7). hx = centre of the hideout lines.
  public static void FitBottom(string top,string line,string[] ql,string[] hl,int th,int left,int right,int centre,out double pk,out double hs,out int hx){
   ql=ql??new string[0];hl=hl??new string[0];int gap=(int)(th*0.5),wq=0;foreach(var t in ql)wq=Math.Max(wq,Measure(t,(int)(th*0.45)));int qEnd=wq>0?left+wq+gap:left;
   Func<double,int> wp=k=>Math.Max(top!=null?Measure(top,(int)(th*0.42*k)):0,Measure(line,(int)(th*0.55*k)));
   Func<double,int> wh=k=>{int w=0;foreach(var t in hl)w=Math.Max(w,Measure(t,(int)(th*0.45*k)));return w;};
   double p=1,h=1;
   for(int guard=0;guard<14;guard++){int pStart=right-wp(p)-gap,need=hl.Length>0?wh(h):0;if(pStart-qEnd>=need)break;
    bool priceSide=hl.Length==0||centre+need/2>pStart;if(priceSide&&p>0.71)p-=0.05;else if(hl.Length>0&&h>0.71)h-=0.05;else if(p>0.71)p-=0.05;else break;}
   int hw=wh(h);pk=p;hs=h;hx=Math.Max(qEnd+hw/2,Math.Min(centre,right-wp(p)-gap-hw/2));
  }
  // A tag that disappears together with this one (the quest lines follow the price).
  public readonly System.Collections.Generic.List<PriceTag> Linked=new System.Collections.Generic.List<PriceTag>();
  protected override void OnVisibleChanged(EventArgs e){base.OnVisibleChanged(e);if(!Visible)foreach(var t in Linked)if(t.Visible)t.Hide();}
  // Several lines stacked upwards from bottom, left-aligned at left (quest lines, bottom-left of the picture panel).
  public void ShowLines(string[] lines,Color color,int left,int bottom,int textHeight){ShowLines(lines,color,left,bottom,textHeight,false);}
  // centered: x is the horizontal centre (hideout lines in the middle of the panel); otherwise the left edge.
  public void ShowLines(string[] lines,Color color,int x,int bottom,int textHeight,bool centered){
   var colors=new Color[lines==null?0:lines.Length];for(int i=0;i<colors.Length;i++)colors[i]=color;ShowLines(lines,colors,x,bottom,textHeight,centered);
  }
  // One color per line (hideout: bright for the next upgrade, dim for later ones).
  public void ShowLines(string[] lines,Color[] colors,int x,int bottom,int textHeight,bool centered){
   if(lines==null||lines.Length==0){Hide();return;}
   var parts=new System.Collections.Generic.List<Bitmap>();try{
    for(int i=0;i<lines.Length;i++)parts.Add(Render(lines[i],colors[Math.Min(i,colors.Length-1)],textHeight));int w=0,h=0;foreach(var p in parts){w=Math.Max(w,p.Width);h+=p.Height-2;}
    using(var bmp=new Bitmap(w,h+2,PixelFormat.Format32bppArgb)){using(var g=Graphics.FromImage(bmp)){g.Clear(Color.Transparent);int y=0;foreach(var p in parts){g.DrawImageUnscaled(p,centered?(w-p.Width)/2:0,y);y+=p.Height-2;}}
     Blit(bmp,centered?x-w/2:x,bottom-bmp.Height);}
   }finally{foreach(var p in parts)p.Dispose();}
  }
  // A ready-made picture (premultiplied 32-bit, e.g. the restock card) at screen x,y, click-through like the price tags.
  public void ShowBitmap(Bitmap bmp,int x,int y){Blit(bmp,x,y);}
  void Blit(Bitmap bmp,int x,int y){
   if(!Visible)Show();
   var screen=GetDC(IntPtr.Zero);var mem=CreateCompatibleDC(screen);var hbmp=bmp.GetHbitmap(Color.FromArgb(0));var old=SelectObject(mem,hbmp);
   try{var size=new SIZE{cx=bmp.Width,cy=bmp.Height};var pos=new Desktop.POINT{X=x,Y=y};var src=new Desktop.POINT();var blend=new BLEND{Op=0,Flags=0,Alpha=255,Format=1};UpdateLayeredWindow(Handle,screen,ref pos,ref size,mem,ref src,0,ref blend,2);}
   finally{SelectObject(mem,old);DeleteObject(hbmp);DeleteDC(mem);ReleaseDC(IntPtr.Zero,screen);}
   SetWindowPos(Handle,new IntPtr(-1),0,0,0,0,0x2|0x1|0x10|0x40);
  }
  // Lines stacked upwards, right-aligned to right/bottom, each with its own color and text height (a small line over the price).
  // left: x is the left edge and the lines are left-aligned (the loot grade under the item's category line).
  public void ShowStack(string[] lines,Color[] colors,int[] heights,int x,int bottom,bool left=false){
   var parts=new System.Collections.Generic.List<Bitmap>();try{
    for(int i=0;i<lines.Length;i++)parts.Add(Render(lines[i],colors[i],heights[i]));int w=0,h=0;foreach(var p in parts){w=Math.Max(w,p.Width);h+=p.Height-2;}
    using(var bmp=new Bitmap(w,h+2,PixelFormat.Format32bppArgb)){using(var g=Graphics.FromImage(bmp)){g.Clear(Color.Transparent);int y=0;foreach(var p in parts){g.DrawImageUnscaled(p,left?0:w-p.Width,y);y+=p.Height-2;}}
     Blit(bmp,left?x:x-w,bottom-bmp.Height);}
   }finally{foreach(var p in parts)p.Dispose();}
  }
  // right/bottom: screen pixels of the corner to align to; textHeight: pixel height of the text.
  public void ShowAt(string value,Color color,int right,int bottom,int textHeight){
   if(!Visible)Show();
   using(var bmp=Render(value,color,textHeight)){
    var screen=GetDC(IntPtr.Zero);var mem=CreateCompatibleDC(screen);var hbmp=bmp.GetHbitmap(Color.FromArgb(0));var old=SelectObject(mem,hbmp);
    try{var size=new SIZE{cx=bmp.Width,cy=bmp.Height};var pos=new Desktop.POINT{X=right-bmp.Width,Y=bottom-bmp.Height};var src=new Desktop.POINT();
     var blend=new BLEND{Op=0,Flags=0,Alpha=255,Format=1};UpdateLayeredWindow(Handle,screen,ref pos,ref size,mem,ref src,0,ref blend,2);}
    finally{SelectObject(mem,old);DeleteObject(hbmp);DeleteDC(mem);ReleaseDC(IntPtr.Zero,screen);}
   }
   // Re-assert topmost over the borderless game every time (SWP_NOMOVE|NOSIZE|NOACTIVATE|SHOWWINDOW).
   SetWindowPos(Handle,new IntPtr(-1),0,0,0,0,0x2|0x1|0x10|0x40);
  }
 }
 // "지도에 열쇠 등록" on a key's inspect window (top-left of the picture panel): one click puts the key in my-keys.json
 // (the map then marks every lock it opens), and the button turns green "✓ 지도에 등록됨"; hovering a registered key
 // shows "누르면 빼기" and a click takes it out again. Unlike the price tags it takes clicks, but never focus
 // (NOACTIVATE, MA_NOACTIVATE), so the game stays in front and keeps its cursor.
 public class KeyButton:Form {
  [StructLayout(LayoutKind.Sequential)] struct SIZE{public int cx,cy;}
  [StructLayout(LayoutKind.Sequential,Pack=1)] struct BLEND{public byte Op,Flags,Alpha,Format;}
  [StructLayout(LayoutKind.Sequential)] struct TRACK{public int Size;public int Flags;public IntPtr Window;public int Hover;}
  [DllImport("user32.dll")] static extern bool UpdateLayeredWindow(IntPtr h,IntPtr dst,ref Desktop.POINT pos,ref SIZE size,IntPtr src,ref Desktop.POINT srcPos,int key,ref BLEND blend,int flags);
  [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h,IntPtr after,int x,int y,int w,int ht,uint flags);
  [DllImport("user32.dll")] static extern bool TrackMouseEvent(ref TRACK t);
  [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr h);
  [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h,IntPtr dc);
  [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleDC(IntPtr dc);
  [DllImport("gdi32.dll")] static extern bool DeleteDC(IntPtr dc);
  [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr dc,IntPtr o);
  [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr o);
  string path,mode,id,name;int x,y,textHeight;bool hot,tracking;
  public bool Registered{get;private set;}
  public event EventHandler Toggled;
  public KeyButton(){FormBorderStyle=FormBorderStyle.None;ShowInTaskbar=false;TopMost=true;StartPosition=FormStartPosition.Manual;Cursor=Cursors.Hand;}
  protected override bool ShowWithoutActivation {get{return true;}}
  // NOACTIVATE | LAYERED | TOOLWINDOW | TOPMOST (no TRANSPARENT: this one is clicked)
  protected override CreateParams CreateParams {get{var c=base.CreateParams;c.ExStyle|=0x08000000|0x80000|0x80|0x8;return c;}}
  public void ShowFor(string keysPath,string gameMode,string keyId,string keyName,int left,int top,int height){
   path=keysPath;mode=gameMode;id=keyId;name=keyName;x=left;y=top;textHeight=Math.Max(12,height);Registered=MyKeys.Has(path,mode,id);if(!Visible)Show();Draw();
  }
  protected override void OnVisibleChanged(EventArgs e){if(!Visible){hot=false;tracking=false;}base.OnVisibleChanged(e);}
  protected override void WndProc(ref Message m){
   const int MOUSEACTIVATE=0x21,MOUSEMOVE=0x200,LBUTTONUP=0x202,MOUSELEAVE=0x2A3;
   if(m.Msg==MOUSEACTIVATE){m.Result=new IntPtr(3);return;} // MA_NOACTIVATE: clicking does not take focus from the game
   if(Visible){
   if(m.Msg==MOUSEMOVE){if(!tracking){var t=new TRACK{Size=Marshal.SizeOf(typeof(TRACK)),Flags=2,Window=Handle};tracking=TrackMouseEvent(ref t);}if(!hot){hot=true;Draw();}}
   else if(m.Msg==MOUSELEAVE){tracking=false;if(hot){hot=false;Draw();}}
   else if(m.Msg==LBUTTONUP&&id!=null){
    if(Registered){if(MyKeys.Remove(path,mode,id)||!MyKeys.Has(path,mode,id))Registered=false;}else{if(MyKeys.Add(path,mode,id,name)||MyKeys.Has(path,mode,id))Registered=true;}
    hot=false;Draw();var h=Toggled;if(h!=null)h(this,EventArgs.Empty);
   }
   }
   base.WndProc(ref m);
  }
  // A rounded pill: registered = green with a check, hovering it = red "빼기"; not registered = dark with a gold key mark.
  void Draw(){
   string text;Color fill,edge,ink;
   if(Registered&&hot){text=Language.T("누르면 지도에서 빼기");fill=Color.FromArgb(235,196,54,66);edge=Color.FromArgb(255,236,96,108);ink=Color.White;}
   else if(Registered){text="✓ "+Language.T("지도에 등록됨");fill=Color.FromArgb(235,34,150,84);edge=Color.FromArgb(255,92,210,140);ink=Color.White;}
   else{text="+ "+Language.T("지도에 열쇠 등록");fill=Color.FromArgb(hot?245:225,hot?36:18,hot?44:22,hot?62:30);edge=Color.FromArgb(255,255,206,84);ink=Color.FromArgb(255,255,226,140);}
   using(var font=BlueAshUi.UiFont.New(Language.FontName,textHeight,FontStyle.Bold,GraphicsUnit.Pixel))using(var probe=new Bitmap(1,1))using(var pg=Graphics.FromImage(probe)){
    var size=pg.MeasureString(text,font,PointF.Empty,StringFormat.GenericTypographic);int padX=textHeight,padY=textHeight/2,w=(int)Math.Ceiling(size.Width)+padX*2,h=(int)Math.Ceiling(size.Height)+padY*2;
    using(var bmp=new Bitmap(w+2,h+2,PixelFormat.Format32bppArgb)){
     using(var g=Graphics.FromImage(bmp)){g.SmoothingMode=System.Drawing.Drawing2D.SmoothingMode.AntiAlias;g.TextRenderingHint=System.Drawing.Text.TextRenderingHint.AntiAliasGridFit;g.Clear(Color.Transparent);
      float r=h/2f;using(var p=new System.Drawing.Drawing2D.GraphicsPath()){p.AddArc(1,1,h,h,90,180);p.AddArc(w-h+1,1,h,h,270,180);p.CloseFigure();
       using(var b=new SolidBrush(fill))g.FillPath(b,p);using(var pen=new Pen(edge,Math.Max(1.5f,textHeight/10f)))g.DrawPath(pen,p);}
      using(var b=new SolidBrush(ink))g.DrawString(text,font,b,1+padX,1+padY,StringFormat.GenericTypographic);}
     Blit(bmp);
    }
   }
  }
  void Blit(Bitmap bmp){
   // A delayed mouse-leave after Hide must never bring a closed inspect button back.
   if(!Visible)return;
   var screen=GetDC(IntPtr.Zero);var mem=CreateCompatibleDC(screen);var hbmp=bmp.GetHbitmap(Color.FromArgb(0));var old=SelectObject(mem,hbmp);
   try{var size=new SIZE{cx=bmp.Width,cy=bmp.Height};var pos=new Desktop.POINT{X=x,Y=y};var src=new Desktop.POINT();var blend=new BLEND{Op=0,Flags=0,Alpha=255,Format=1};UpdateLayeredWindow(Handle,screen,ref pos,ref size,mem,ref src,0,ref blend,2);}
   finally{SelectObject(mem,old);DeleteObject(hbmp);DeleteDC(mem);ReleaseDC(IntPtr.Zero,screen);}
   SetWindowPos(Handle,new IntPtr(-1),0,0,0,0,0x2|0x1|0x10|0x40);
  }
 }
 // Barter / craft icons at the top-right of the inspect picture: hovering one shows a card (what it makes, where,
 // which loyalty level or quest opens it, and whether it beats selling). Takes the mouse but never focus, like KeyButton.
 public class RecipeButton:Form {
  public sealed class Row{public bool Only;public string[] InIds;public string OutId;public string Name,Detail,Verdict,Sum;public Color VerdictColor;public Image[] Inputs;public int[] InCounts;public int MoreInputs;public Image Output;public int OutCount;}
  [StructLayout(LayoutKind.Sequential)] struct SIZE{public int cx,cy;}
  [StructLayout(LayoutKind.Sequential,Pack=1)] struct BLEND{public byte Op,Flags,Alpha,Format;}
  [StructLayout(LayoutKind.Sequential)] struct TRACK{public int Size;public int Flags;public IntPtr Window;public int Hover;}
  [DllImport("user32.dll")] static extern bool UpdateLayeredWindow(IntPtr h,IntPtr dst,ref Desktop.POINT pos,ref SIZE size,IntPtr src,ref Desktop.POINT srcPos,int key,ref BLEND blend,int flags);
  [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h,IntPtr after,int x,int y,int w,int ht,uint flags);
  [DllImport("user32.dll")] static extern bool TrackMouseEvent(ref TRACK t);
  [DllImport("user32.dll")] static extern IntPtr GetDC(IntPtr h);
  [DllImport("user32.dll")] static extern int ReleaseDC(IntPtr h,IntPtr dc);
  [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleDC(IntPtr dc);
  [DllImport("gdi32.dll")] static extern bool DeleteDC(IntPtr dc);
  [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr dc,IntPtr o);
  [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr o);
  public readonly PriceTag Tip=new PriceTag();
  // kind 0 = barter (amber), 1 = craft (cobalt)
  static readonly Color[] Accent={Color.FromArgb(236,168,84),Color.FromArgb(104,176,255)};
  static readonly string[] Glyph={"",""};
  readonly System.Collections.Generic.List<int> kinds=new System.Collections.Generic.List<int>();
  Func<int,Bitmap> card;int right,top,size,gap,hot=-1;bool tracking;
  // Cards built once per ShowFor (right after showing, while the mouse is still elsewhere) so hovering shows them at once.
  readonly Bitmap[] cards=new Bitmap[2];
  void DropCards(){for(int i=0;i<cards.Length;i++){if(cards[i]!=null)cards[i].Dispose();cards[i]=null;}}
  Bitmap CardFor(int k){if(cards[k]==null&&card!=null){try{cards[k]=card(k);}catch{}}return cards[k];}
  public RecipeButton(){FormBorderStyle=FormBorderStyle.None;ShowInTaskbar=false;TopMost=true;StartPosition=FormStartPosition.Manual;}
  protected override bool ShowWithoutActivation {get{return true;}}
  protected override CreateParams CreateParams {get{var c=base.CreateParams;c.ExStyle|=0x08000000|0x80000|0x80|0x8;return c;}}
  protected override void Dispose(bool disposing){if(disposing){Tip.Dispose();DropCards();if(settle!=null)settle.Dispose();}base.Dispose(disposing);}
  public void ShowFor(bool barter,bool craft,int rightEdge,int topEdge,int tile,Func<int,Bitmap> makeCard){
   kinds.Clear();if(barter)kinds.Add(0);if(craft)kinds.Add(1);if(kinds.Count==0){Hide();return;}
   right=rightEdge;top=topEdge;size=Math.Max(16,tile);gap=Math.Max(4,size/5);card=makeCard;DropCards();if(!kinds.Contains(hot))hot=-1;
   if(!Visible)Show();Draw();if(hot>=0)ShowTip();
   var mine=makeCard;BeginInvoke((Action)(()=>{if(card!=mine||!Visible)return;foreach(var k in kinds)CardFor(k);}));
  }
  protected override void OnVisibleChanged(EventArgs e){if(!Visible){hot=-1;tracking=false;if(Tip.Visible)Tip.Hide();}base.OnVisibleChanged(e);}
  protected override void WndProc(ref Message m){
   const int MOUSEACTIVATE=0x21,MOUSEMOVE=0x200,MOUSELEAVE=0x2A3;
   if(m.Msg==MOUSEACTIVATE){m.Result=new IntPtr(3);return;}
   if(Visible&&kinds.Count>0){
    if(m.Msg==MOUSEMOVE){if(!tracking){var t=new TRACK{Size=Marshal.SizeOf(typeof(TRACK)),Flags=2,Window=Handle};tracking=TrackMouseEvent(ref t);}
     int x=(short)(m.LParam.ToInt64()&0xFFFF);int k=kinds[Math.Max(0,Math.Min(kinds.Count-1,x/(size+gap)))];if(k!=hot){hot=k;Draw();ShowTip();}}
    else if(m.Msg==MOUSELEAVE){tracking=false;if(hot>=0){hot=-1;Draw();Tip.Hide();}}
   }
   base.WndProc(ref m);
  }
  // A picture arrived: draw every open card again (cheap; only shows while hovered).
  // Many icons can land at once: redraw once they settle (250 ms), not once per icon.
  System.Windows.Forms.Timer settle;
  public void RefreshTip(){if(settle==null){settle=new System.Windows.Forms.Timer{Interval=250};settle.Tick+=(s,e)=>{settle.Stop();DropCards();if(Visible&&hot>=0)ShowTip();};}settle.Stop();settle.Start();}
  // The card stays on the screen and never over the tiles: below them, else above, else beside them (left, then right).
  void ShowTip(){if(card==null||hot<0)return;var b=CardFor(hot);if(b==null){Tip.Hide();return;}int tw=kinds.Count*size+(kinds.Count-1)*gap+2;var tiles=new Rectangle(right-tw,top,tw,size+2);
   var p=Place(tiles,b.Width,b.Height,gap,Screen.FromRectangle(tiles).Bounds);Tip.ShowBitmap(b,p.X,p.Y);}
  public static Point Place(Rectangle tiles,int w,int h,int gap,Rectangle sc){
   Func<int,int,int,int> clamp=(v,lo,hi)=>Math.Max(lo,Math.Min(v,Math.Max(lo,hi)));int x=clamp(tiles.Right-w,sc.Left,sc.Right-w);
   if(tiles.Bottom+gap+h<=sc.Bottom)return new Point(x,tiles.Bottom+gap);
   if(tiles.Top-gap-h>=sc.Top)return new Point(x,tiles.Top-gap-h);
   int y=clamp(tiles.Top,sc.Top,sc.Bottom-h);
   if(tiles.Left-gap-w>=sc.Left)return new Point(tiles.Left-gap-w,y);
   return new Point(clamp(tiles.Right+gap,sc.Left,sc.Right-w),y);}
  // The barter mark: two arrows chasing each other round a circle (one over the top, one under), round caps, solid heads.
  static void Swap(Graphics g,RectangleF r,Color c){
   float cx=r.X+r.Width/2,cy=r.Y+r.Height/2,R=r.Width*0.27f,w=Math.Max(1.6f,r.Width*0.085f),h=w*2.1f;
   using(var pen=new Pen(c,w){StartCap=System.Drawing.Drawing2D.LineCap.Round,EndCap=System.Drawing.Drawing2D.LineCap.Flat})using(var b=new SolidBrush(c)){
    foreach(var start in new[]{200f,20f}){float sweep=118f;g.DrawArc(pen,cx-R,cy-R,2*R,2*R,start,sweep);
     double an=Math.PI/180*(start+sweep);var px=cx+(float)(R*Math.Cos(an));var py=cy+(float)(R*Math.Sin(an));
     float tx=-(float)Math.Sin(an),ty=(float)Math.Cos(an),nx=(float)Math.Cos(an),ny=(float)Math.Sin(an);
     var head=new[]{new PointF(px+tx*h*1.05f,py+ty*h*1.05f),new PointF(px-tx*h*0.25f+nx*h*0.8f,py-ty*h*0.25f+ny*h*0.8f),new PointF(px-tx*h*0.25f-nx*h*0.8f,py-ty*h*0.25f-ny*h*0.8f)};
     using(var hp=new System.Drawing.Drawing2D.GraphicsPath()){hp.AddPolygon(head);g.FillPath(b,hp);using(var jp=new Pen(c,w*0.35f){LineJoin=System.Drawing.Drawing2D.LineJoin.Round})g.DrawPath(jp,hp);}}
   }
  }
  // The craft mark: a wrench and a hammer crossed, drawn on a 24-unit grid with the swap mark's round-capped stroke.
  static void Wrench(Graphics g,RectangleF r,Color c){
   var st=g.Save();float k=r.Width*0.66f/24f;g.TranslateTransform(r.X+r.Width/2,r.Y+r.Height/2);g.ScaleTransform(k,k);g.TranslateTransform(-12,-12);
   using(var b=new SolidBrush(c))using(var pen=new Pen(c,2.7f){StartCap=System.Drawing.Drawing2D.LineCap.Round,EndCap=System.Drawing.Drawing2D.LineCap.Round})using(var jp=new Pen(c,1.5f){LineJoin=System.Drawing.Drawing2D.LineJoin.Round}){
    // Hammer: handle from bottom-right, a slim head across it at the top-left.
    g.DrawLine(pen,19.6f,19.6f,8.4f,8.4f);
    using(var head=new System.Drawing.Drawing2D.GraphicsPath()){head.AddPolygon(new[]{new PointF(8.97f,3.03f),new PointF(11.37f,5.43f),new PointF(5.43f,11.37f),new PointF(3.03f,8.97f)});g.FillPath(b,head);g.DrawPath(jp,head);}
    // Wrench: handle from bottom-left to a round head at the top-right with a U jaw opening outwards.
    g.DrawLine(pen,4.4f,19.6f,15.2f,8.8f);
    using(var ring=new System.Drawing.Drawing2D.GraphicsPath())using(var notch=new System.Drawing.Drawing2D.GraphicsPath()){
     ring.AddEllipse(12.7f,2.3f,9.0f,9.0f);notch.AddPolygon(new[]{new PointF(15.72f,6.02f),new PointF(20.31f,1.43f),new PointF(22.57f,3.69f),new PointF(17.98f,8.28f)});
     using(var reg=new Region(ring)){reg.Exclude(notch);g.FillRegion(b,reg);}}
   }
   g.Restore(st);
  }
  static System.Drawing.Drawing2D.GraphicsPath Round(float x,float y,float w,float h,float r){var p=new System.Drawing.Drawing2D.GraphicsPath();float d=r*2;p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);p.CloseFigure();return p;}
  // Round navy tiles with the Segoe MDL2 swap (barter) / repair (craft) glyph in the kind's colour; the hovered one lights up.
  void Draw(){if(!Visible)return;using(var bmp=Tiles(kinds,hot,size,gap))Blit(bmp,right-bmp.Width,top);}
  public static Bitmap Tiles(System.Collections.Generic.IList<int> kinds,int hot,int size,int gap){
   int w=kinds.Count*size+(kinds.Count-1)*gap+2,h=size+2;
   var bmp=new Bitmap(w,h,PixelFormat.Format32bppArgb);{
    using(var g=Graphics.FromImage(bmp))using(var font=new Font("Segoe MDL2 Assets",size*0.46f,GraphicsUnit.Pixel))using(var fmt=new StringFormat{Alignment=StringAlignment.Center,LineAlignment=StringAlignment.Center}){
     g.SmoothingMode=System.Drawing.Drawing2D.SmoothingMode.AntiAlias;g.TextRenderingHint=System.Drawing.Text.TextRenderingHint.AntiAlias;g.Clear(Color.Transparent);
     for(int i=0;i<kinds.Count;i++){int k=kinds[i];bool on=k==hot;float x=1+i*(size+gap);var a=Accent[k];
      // Navy glass tile: soft vertical gradient, a faint top sheen, a thin accent rim; the hovered tile glows a little.
      using(var p=Round(x,1,size-1,size-1,size*0.26f)){
       using(var b=new System.Drawing.Drawing2D.LinearGradientBrush(new RectangleF(x,1,size,size),on?Color.FromArgb(250,40,62,108):Color.FromArgb(235,28,42,74),on?Color.FromArgb(250,16,26,52):Color.FromArgb(235,10,16,32),90f))g.FillPath(b,p);
       using(var sheen=Round(x+size*0.1f,1+size*0.06f,size*0.8f-1,size*0.38f,size*0.18f))using(var b=new System.Drawing.Drawing2D.LinearGradientBrush(new RectangleF(x,1,size,size*0.45f),Color.FromArgb(on?46:30,255,255,255),Color.FromArgb(0,255,255,255),90f))g.FillPath(b,sheen);
       using(var pen=new Pen(Color.FromArgb(on?255:150,a),Math.Max(1.2f,size/24f)))g.DrawPath(pen,p);}
      var ink=on?Color.White:a;if(k==0)Swap(g,new RectangleF(x,1,size-1,size-1),ink);else Wrench(g,new RectangleF(x,1,size-1,size-1),ink);}
    }
   }
   return bmp;
  }
  void Blit(Bitmap bmp,int x,int y){
   var screen=GetDC(IntPtr.Zero);var mem=CreateCompatibleDC(screen);var hbmp=bmp.GetHbitmap(Color.FromArgb(0));var old=SelectObject(mem,hbmp);
   try{var sz=new SIZE{cx=bmp.Width,cy=bmp.Height};var pos=new Desktop.POINT{X=x,Y=y};var src=new Desktop.POINT();var blend=new BLEND{Op=0,Flags=0,Alpha=255,Format=1};UpdateLayeredWindow(Handle,screen,ref pos,ref sz,mem,ref src,0,ref blend,2);}
   finally{SelectObject(mem,old);DeleteObject(hbmp);DeleteDC(mem);ReleaseDC(IntPtr.Zero,screen);}
   SetWindowPos(Handle,new IntPtr(-1),0,0,0,0,0x2|0x1|0x10|0x40);
  }
  // The hover card: title, then per recipe the result (with the verdict on the right) and one dim line of where / unlock / materials.
  // The hover card, drawn like the wiki's barter rows: material icons (with counts) → result icon, then the result's
  // name with the verdict on the right and one dim line of where / level / quest / time. Missing icons show an empty tile.
  // Rows that fit in maxH pixels: the same sizes Card() uses below (keep the two in step), with the "외 N개" line when some are left out.
  public static int FitRows(int total,bool sums,bool note,int th,int maxH){
   float f1=Math.Max(13,th*0.38f),f2=Math.Max(11,th*0.29f),pad=th*0.42f,gapR=th*0.26f,s=Math.Max(28,th*0.95f),rh=Math.Max(s,f1*1.3f+f2*1.4f*(sums?3:2));
   Func<int,bool,float> h=(n,more)=>pad+f1*1.32f+th*0.22f+n*rh+Math.Max(0,n-1)*gapR+(more?f2*1.4f+th*0.12f:0)+(note?f2*1.4f+th*0.08f:0)+pad+4;
   if(h(total,false)<=maxH)return total;int k=1;while(k+1<total&&h(k+1,true)<=maxH)k++;return k;}
  // The width the text really takes when drawn with this format (MeasureString under-reports bold antialiased text).
  static float InkWidth(Graphics g,string t,Font f,StringFormat fmt){using(var sf=new StringFormat(fmt)){sf.SetMeasurableCharacterRanges(new[]{new CharacterRange(0,t.Length)});var r=g.MeasureCharacterRanges(t,f,new RectangleF(0,0,100000,1000),sf);try{return r[0].GetBounds(g).Width;}finally{foreach(var x in r)x.Dispose();}}}
  public static Bitmap Card(int kind,string title,Row[] rows,string more,string note,int th){
   float f1=Math.Max(13,th*0.38f),f2=Math.Max(11,th*0.29f),pad=th*0.42f,gapR=th*0.26f,s=Math.Max(28,th*0.95f),ig=Math.Max(3,th*0.08f),arrow=th*0.55f;var a=Accent[kind];
   using(var big=BlueAshUi.UiFont.New(Language.FontName,f1,FontStyle.Bold,GraphicsUnit.Pixel))using(var small=BlueAshUi.UiFont.New(Language.FontName,f2,FontStyle.Regular,GraphicsUnit.Pixel))
   using(var badge=BlueAshUi.UiFont.New(Language.FontName,Math.Max(10,th*0.25f),FontStyle.Bold,GraphicsUnit.Pixel))
   using(var icon=new Font("Segoe MDL2 Assets",f1*0.95f,GraphicsUnit.Pixel))using(var probe=new Bitmap(1,1))using(var pg=Graphics.FromImage(probe)){
    var gt=StringFormat.GenericTypographic;Func<string,Font,float> W=(t,f)=>string.IsNullOrEmpty(t)?0:pg.MeasureString(t,f,PointF.Empty,gt).Width;
    Func<int,int> cols=n=>n>4?(n+1)/2:n; /* 5-8 materials: two rows of up to 4 (a "+N" for the rest read like a bug) */
    int maxIn=0;foreach(var r in rows)maxIn=Math.Max(maxIn,cols(r.Inputs==null?0:r.Inputs.Length)+(r.MoreInputs>0?1:0));
    float strip=maxIn*(s+ig)+arrow+s;float textW=th*4.5f;
    foreach(var r in rows){textW=Math.Max(textW,Math.Max(Math.Max(W(r.Name,big),(r.Only?W(r.Verdict,big)*(f2*1.05f/f1)*1.12f+f2*2f:W(r.Verdict,small)*1.08f) /* the pill: bold text plus even padding */),Math.Max(W(r.Detail,small),W(r.Sum,small))));}
    textW=Math.Min(textW,th*10f);float inner=Math.Max(strip+th*0.4f+textW,Math.Max(W(title,big)+f1*1.6f,Math.Max(W(more,small),W(note,small))));
    int w=(int)Math.Ceiling(inner+pad*2);bool sums=false;foreach(var r in rows)if(!string.IsNullOrEmpty(r.Sum))sums=true;float lines=f1*1.3f+f2*1.4f*(sums?3:2),rh=Math.Max(s,lines);
    float hgt=pad+f1*1.32f+th*0.22f+rows.Length*rh+Math.Max(0,rows.Length-1)*gapR+(string.IsNullOrEmpty(more)?0:f2*1.4f+th*0.12f)+(string.IsNullOrEmpty(note)?0:f2*1.4f+th*0.08f)+pad;
    var bmp=new Bitmap(w+2,(int)Math.Ceiling(hgt)+2,PixelFormat.Format32bppArgb);
    using(var g=Graphics.FromImage(bmp)){
     g.SmoothingMode=System.Drawing.Drawing2D.SmoothingMode.AntiAlias;g.TextRenderingHint=System.Drawing.Text.TextRenderingHint.AntiAlias;g.InterpolationMode=System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;g.Clear(Color.Transparent);
     using(var p=Round(1,1,w-1,bmp.Height-3,th*0.28f)){using(var b=new System.Drawing.Drawing2D.LinearGradientBrush(new RectangleF(0,0,w,bmp.Height),Color.FromArgb(250,18,30,58),Color.FromArgb(250,9,15,32),90f))g.FillPath(b,p);
      using(var pen=new Pen(Color.FromArgb(150,a),Math.Max(1f,th/30f)))g.DrawPath(pen,p);}
     float x0=1+pad,y=1+pad;var ellipsis=new StringFormat(gt){Trimming=StringTrimming.EllipsisCharacter,FormatFlags=StringFormatFlags.NoWrap};
     using(var ab=new SolidBrush(a))using(var ink=new SolidBrush(Color.FromArgb(240,244,250)))using(var dim=new SolidBrush(Color.FromArgb(150,162,184)))using(var tileFill=new SolidBrush(Color.FromArgb(255,26,38,64)))using(var tileEdge=new Pen(Color.FromArgb(120,92,112,150),1f))
     using(var pill=new SolidBrush(Color.FromArgb(225,6,10,20))){
      if(kind==0)Swap(g,new RectangleF(x0-f1*0.12f,y-f1*0.05f,f1*1.3f,f1*1.3f),a);else Wrench(g,new RectangleF(x0-f1*0.12f,y-f1*0.05f,f1*1.3f,f1*1.3f),a);g.DrawString(title,big,ab,x0+f1*1.45f,y,gt);y+=f1*1.32f+th*0.22f;
      Action<Image,int,float,float,float> tile=(img,count,tx,ty,z)=>{
       using(var tp=Round(tx,ty,z,z,z*0.14f)){g.FillPath(tileFill,tp);if(img!=null){var st=g.Save();g.SetClip(tp);float k=Math.Min(z/img.Width,z/img.Height);float iw=img.Width*k,ih=img.Height*k;g.DrawImage(img,tx+(z-iw)/2,ty+(z-ih)/2,iw,ih);g.Restore(st);}
        else g.DrawString("?",big,dim,tx+z/2-W("?",big)/2,ty+z/2-f1*0.6f,gt);g.DrawPath(tileEdge,tp);}
       if(count>1){var c="×"+count;float cw=W(c,badge)+th*0.12f,ch=badge.Size*1.3f;using(var bp=Round(tx+z-cw-1,ty+z-ch-1,cw,ch,ch*0.4f))g.FillPath(pill,bp);g.DrawString(c,badge,ink,tx+z-cw-1+th*0.06f,ty+z-ch-1+badge.Size*0.12f,gt);}};
      float tx0=x0+strip+th*0.4f,tw=inner-strip-th*0.4f;
      foreach(var r in rows){
       float cy=y+(rh-s)/2,x=x0;int n=r.Inputs==null?0:r.Inputs.Length,nc=cols(n);bool two=n>4;float z=two?Math.Min(s,(rh-ig*3)/2):s,top=two?y+(rh-(2*z+ig))/2:cy;
       // Inputs right-aligned to the arrow, so every arrow and result sits in one column; two rows share the width of one.
       float step=z+ig,used=nc*step+(r.MoreInputs>0?s+ig:0);x=x0+(maxIn*(s+ig))-used;
       for(int i=0;i<n;i++){int row=two&&i>=nc?1:0,col=row==1?i-nc:i;tile(r.Inputs[i],r.InCounts[i],x+col*step,top+row*(z+ig),z);}x+=nc*step;
       if(r.MoreInputs>0){var mt="+"+r.MoreInputs;g.DrawString(mt,big,dim,x+s/2-W(mt,big)/2,cy+s/2-f1*0.6f,gt);x+=s+ig;}
       float ax=x0+maxIn*(s+ig),am=cy+s/2;using(var ap=new Pen(a,Math.Max(2f,th/18f)){StartCap=System.Drawing.Drawing2D.LineCap.Round,EndCap=System.Drawing.Drawing2D.LineCap.Round,LineJoin=System.Drawing.Drawing2D.LineJoin.Round}){
        float l=ax+arrow*0.18f,rr=ax+arrow*0.78f,hh=arrow*0.24f;g.DrawLine(ap,l,am,rr,am);g.DrawLines(ap,new[]{new PointF(rr-hh,am-hh),new PointF(rr,am),new PointF(rr-hh,am+hh)});}
       tile(r.Output,r.OutCount,ax+arrow,cy,s);
       bool has=!string.IsNullOrEmpty(r.Sum);float ty=y+(rh-(f1*1.3f+f2*1.4f*(has?3:2)))/2,ly=ty+f1*1.3f+f2*1.4f;
       g.DrawString(r.Name,big,ink,new RectangleF(tx0,ty,tw,f1*1.35f),ellipsis);
       using(var vb=new SolidBrush(r.VerdictColor))using(var vf=BlueAshUi.UiFont.New(Language.FontName,f2*1.05f,FontStyle.Bold,GraphicsUnit.Pixel)){
        // Barter-only result: the verdict sits in a gold pill so it stands out from the rouble verdicts.
        if(r.Only){float padX=f2*0.85f,pw=Math.Min(tw+padX,InkWidth(g,r.Verdict,vf,gt)+padX*2),ph=f2*1.5f,py=ty+f1*1.3f-f2*0.1f; /* even padding left and right */
         using(var onlyPill=Round(tx0-padX*0.5f,py,pw,ph,ph/2))using(var pf=new SolidBrush(Color.FromArgb(56,255,196,80)))using(var pp=new Pen(Color.FromArgb(200,255,204,92),Math.Max(1f,th/32f))){g.FillPath(pf,onlyPill);g.DrawPath(pp,onlyPill);}
         g.DrawString(r.Verdict,vf,vb,new RectangleF(tx0+padX*0.5f,ty+f1*1.3f,tw,f2*1.5f),ellipsis);}
        else g.DrawString(r.Verdict,vf,vb,new RectangleF(tx0,ty+f1*1.3f,tw,f2*1.5f),ellipsis);}
       if(has){using(var sb2=new SolidBrush(Color.FromArgb(205,214,230)))g.DrawString(r.Sum,small,sb2,new RectangleF(tx0,ly,tw,f2*1.45f),ellipsis);ly+=f2*1.4f;}
       g.DrawString(r.Detail,small,dim,new RectangleF(tx0,ly,tw,f2*1.45f),ellipsis);
       y+=rh+gapR;}
      y-=gapR;
      if(!string.IsNullOrEmpty(more)){y+=th*0.12f;g.DrawString(more,small,dim,x0,y,gt);y+=f2*1.4f;}
      if(!string.IsNullOrEmpty(note)){y+=th*0.08f;g.DrawString(note,small,dim,x0,y,gt);}
     }
    }
    return bmp;
   }
  }
  // The loot grade as a mark: a hexagon in the grade colour with the letter (or "!" for items with no grade), and to its
  // right what to do (bold) over the roubles per slot, outlined like the price tags so it reads over any item picture.
  public static Bitmap GradeBadge(string mark,Color c,string word,string sub,int th){
   float H=Math.Max(30,th*1.2f);
   using(var wb=PriceTag.Render(word,c,(int)(th*0.5f)))using(var sb=PriceTag.Render(sub,Color.FromArgb(225,232,244),(int)(th*0.36f))){
    int textH=wb.Height+sb.Height-4,w=(int)Math.Ceiling(H+th*0.25f)+Math.Max(wb.Width,sb.Width)+2,h=(int)Math.Ceiling(Math.Max(H+4,textH));
    var bmp=new Bitmap(w,h,PixelFormat.Format32bppArgb);
    using(var g=Graphics.FromImage(bmp)){g.SmoothingMode=System.Drawing.Drawing2D.SmoothingMode.AntiAlias;g.Clear(Color.Transparent);
     float cx=2+H/2,cy=h/2f,R=H/2-1;var pts=new PointF[6];for(int i=0;i<6;i++){double an=Math.PI/180*(60*i-90);pts[i]=new PointF(cx+(float)(R*Math.Cos(an)),cy+(float)(R*Math.Sin(an)));}
     Func<Color,int,Color> mix=(col,d)=>Color.FromArgb(Math.Max(0,Math.Min(255,col.R+d)),Math.Max(0,Math.Min(255,col.G+d)),Math.Max(0,Math.Min(255,col.B+d)));
     using(var hex=new System.Drawing.Drawing2D.GraphicsPath()){hex.AddPolygon(pts);
      using(var shadow=new SolidBrush(Color.FromArgb(150,0,0,0))){var st=g.Save();g.TranslateTransform(0,H*0.05f);g.FillPath(shadow,hex);g.Restore(st);}
      using(var b=new System.Drawing.Drawing2D.LinearGradientBrush(new RectangleF(cx-R,cy-R,2*R,2*R),mix(c,30),mix(c,-70),90f))g.FillPath(b,hex);
      using(var pen=new Pen(Color.FromArgb(235,mix(c,90)),Math.Max(1.5f,H/16f)))g.DrawPath(pen,hex);
      // Letter centred by its outline, not by the font box, with a dark rim.
      using(var lp=new System.Drawing.Drawing2D.GraphicsPath())using(var fam=new FontFamily("Segoe UI")){lp.AddString(mark,fam,(int)FontStyle.Bold,H*0.62f,PointF.Empty,StringFormat.GenericTypographic);var bx=lp.GetBounds();
       using(var m=new System.Drawing.Drawing2D.Matrix()){m.Translate(cx-bx.X-bx.Width/2,cy-bx.Y-bx.Height/2);lp.Transform(m);}
       using(var rim=new Pen(Color.FromArgb(170,0,0,0),Math.Max(2f,H/14f)){LineJoin=System.Drawing.Drawing2D.LineJoin.Round})g.DrawPath(rim,lp);using(var lb=new SolidBrush(Color.White))g.FillPath(lb,lp);}}
     int tx=(int)Math.Ceiling(H+th*0.25f),ty=(h-textH)/2;g.DrawImageUnscaled(wb,tx,ty);g.DrawImageUnscaled(sb,tx,ty+wb.Height-4);}
    return bmp;
   }
  }
 }
 public static class Desktop {
  // The close button is a deep red (~#480D0D) with almost no green/blue; red bricks or blood in the scene are not.
  static bool CloseRed(Color c){return c.R>=40&&c.R<=120&&c.G<=24&&c.B<=24;}
  static bool TitleGrey(Color c){return c.R>=12&&c.R<=40&&Math.Abs(c.R-c.G)<6&&Math.Abs(c.G-c.B)<6;}
  // Is the inspect window's close button still at (cx,cy)? r = half the red box tested; the title bar's
  // grey must also sit just left of it (2.5 r), so a red scene behind a closed window does not count.
  public static bool CloseVisible(Bitmap b,int cx,int cy,int r){
   int hit=0,total=0;for(int y=Math.Max(0,cy-r);y<Math.Min(b.Height,cy+r);y+=2)for(int x=Math.Max(0,cx-r);x<Math.Min(b.Width,cx+r);x+=2){total++;if(CloseRed(b.GetPixel(x,y)))hit++;}
   int gx=cx-r*5/2,grey=0;if(gx<0)return false;for(int d=-r/2;d<=r/2;d+=2){if(TitleGrey(b.GetPixel(gx,Math.Min(b.Height-1,Math.Max(0,cy+d)))))grey++;}
   return total>0&&hit*4>=total&&grey*2>=(r/2+1);
  }
  // Tiny screen grab (button plus a strip of title bar to its left) so a shown price drops the moment the window closes.
  public static bool StillOpen(int cx,int cy,int r){
   int left=r*3;using(var b=new Bitmap(left+r,2*r,PixelFormat.Format32bppArgb)){using(var g=Graphics.FromImage(b))g.CopyFromScreen(cx-left,cy-r,0,0,b.Size,CopyPixelOperation.SourceCopy);return CloseVisible(b,left,r,r);}
  }
  public static void SaveGrab(int x,int y,int w,int h,string path){using(var b=new Bitmap(Math.Max(1,w),Math.Max(1,h),PixelFormat.Format32bppArgb)){using(var g=Graphics.FromImage(b))g.CopyFromScreen(x,y,0,0,b.Size,CopyPixelOperation.SourceCopy);b.Save(path,ImageFormat.Png);}}
  static bool Toolbar(Color c){return c.R>=15&&c.R<=48&&Math.Abs(c.R-c.G)<7&&Math.Abs(c.G-c.B)<7;}
  // Top of the inspect window's button row (장착하기/버리기): the first flat grey band (>=20 px) under the
  // near-black picture panel, at three columns left of the window's right edge. Frame pixels; -1 if not found.
  public static int PanelBottom(Bitmap b,int windowRight,int titleBottom,int titleHeight){
   int[] xs={windowRight-titleHeight,windowRight-titleHeight*2,windowRight-titleHeight*3};
   foreach(var x in xs)if(x<0||x>=b.Width)return -1;
   int band=Math.Max(12,titleHeight/3),limit=Math.Min(b.Height-band-1,titleBottom+titleHeight*30);
   for(int y=titleBottom+titleHeight*3;y<limit;y+=2){
    bool ok=true;
    foreach(var x in xs){var above=b.GetPixel(x,y-4);if(above.R+above.G+above.B>45){ok=false;break;}for(int d=0;d<band&&ok;d+=4)if(!Toolbar(b.GetPixel(x,y+d)))ok=false;if(!ok)break;}
    if(ok)return y;
   }
   return -1;
  }
  [StructLayout(LayoutKind.Sequential)] public struct RECT{public int Left,Top,Right,Bottom;}
  [StructLayout(LayoutKind.Sequential)] public struct POINT{public int X,Y;}
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h,out uint pid);
  [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h,out RECT r);
  [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr h,ref POINT p);
  [DllImport("user32.dll")] static extern bool IsIconic(IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  // Process.GetProcessById snapshots every process; resolve the name only when the foreground pid changes.
  static uint lastPid;static bool lastIsGame;
  public static IntPtr Game(){
   var h=GetForegroundWindow();uint pid;GetWindowThreadProcessId(h,out pid);
   if(pid!=lastPid){lastPid=pid;try{lastIsGame=Process.GetProcessById((int)pid).ProcessName.Equals("EscapeFromTarkov",StringComparison.OrdinalIgnoreCase);}catch{lastIsGame=false;}}
   return lastIsGame&&!IsIconic(h)?h:IntPtr.Zero;
  }
  public static Rectangle Bounds(IntPtr h){RECT r;POINT p=new POINT();if(!GetClientRect(h,out r)||!ClientToScreen(h,ref p))return Rectangle.Empty;return new Rectangle(p.X,p.Y,r.Right-r.Left,r.Bottom-r.Top);}
  public static Bitmap Capture(IntPtr h){var r=Bounds(h);if(r.Width<100||r.Height<100||r.Width>10000||r.Height>10000)throw new Exception(Language.T("게임 화면 크기 오류"));using(var full=new Bitmap(r.Width,r.Height,PixelFormat.Format32bppArgb)){using(var g=Graphics.FromImage(full))g.CopyFromScreen(r.Location,Point.Empty,r.Size,CopyPixelOperation.SourceCopy);int w=Math.Min(2048,r.Width),height=(int)Math.Round((double)r.Height*w/r.Width);var b=new Bitmap(w,height,PixelFormat.Format32bppArgb);using(var g=Graphics.FromImage(b)){g.InterpolationMode=System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;g.DrawImage(full,0,0,w,height);}return b;}}
  // Full-resolution grab without the bicubic resize (that resize cost ~125 ms per 4K frame).
  public static Bitmap Grab(IntPtr h){var r=Bounds(h);if(r.Width<100||r.Height<100||r.Width>10000||r.Height>10000)throw new Exception(Language.T("게임 화면 크기 오류"));var b=new Bitmap(r.Width,r.Height,PixelFormat.Format32bppArgb);try{using(var g=Graphics.FromImage(b))g.CopyFromScreen(r.Location,Point.Empty,r.Size,CopyPixelOperation.SourceCopy);return b;}catch{b.Dispose();throw;}}
  // Nearest-neighbour BGRA sample at <=maxWidth: same geometry TitleBars was tuned on, a few ms instead of a resize.
  public static byte[] Sample(Bitmap b,int maxWidth,out int w,out int h){
   w=Math.Min(maxWidth,b.Width);h=(int)Math.Round((double)b.Height*w/b.Width);var outp=new int[w*h];var row=new int[b.Width];var sx=new int[w];
   for(int x=0;x<w;x++)sx[x]=Math.Min(b.Width-1,(int)((long)x*b.Width/w));
   var d=b.LockBits(new Rectangle(0,0,b.Width,b.Height),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
   try{for(int y=0;y<h;y++){int sy=Math.Min(b.Height-1,(int)((long)y*b.Height/h));Marshal.Copy(IntPtr.Add(d.Scan0,sy*d.Stride),row,0,row.Length);int o=y*w;for(int x=0;x<w;x++)outp[o+x]=row[sx[x]];}}
   finally{b.UnlockBits(d);}
   var bytes=new byte[outp.Length*4];Buffer.BlockCopy(outp,0,bytes,0,bytes.Length);return bytes;
  }
  // Title-bar OCR input: trimmed to the text, inverted to dark-on-light, 2x, with a 20 px margin.
  // Windows OCR drops words when glyphs touch the image edge ("Military cable 군용 케이블" -> "cable").
  public static byte[] TitlePng(Bitmap b,int x,int y,int w,int h){return TextPng(b,x,y,w,h,450,2,false);}
  // bright: R+G+B above which a pixel counts as text when trimming (grey category text needs ~250);
  // binarize: hard black/white after inversion, a second chance when anti-aliased glyphs misread.
  public static byte[] TextPng(Bitmap b,int x,int y,int w,int h,int bright,int scale,bool binarize){
   x=Math.Max(0,x);y=Math.Max(0,y);w=Math.Min(w,b.Width-x);h=Math.Min(h,b.Height-y);if(w<8||h<8)throw new Exception(Language.T("OCR 영역 오류"));
   int end=x;for(int xx=x;xx<x+w;xx+=2)for(int yy=y;yy<y+h;yy+=2){var p=b.GetPixel(xx,yy);if(p.R+p.G+p.B>bright){end=xx;break;}}
   int cw=Math.Max(8,Math.Min(x+w,end+30)-x),pad=20;scale=Math.Max(1,scale);
   using(var outp=new Bitmap(cw*scale+2*pad,h*scale+2*pad,PixelFormat.Format32bppArgb)){
    using(var g=Graphics.FromImage(outp)){g.Clear(Color.White);g.InterpolationMode=System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
     var invert=new ColorMatrix(new float[][]{new float[]{-1,0,0,0,0},new float[]{0,-1,0,0,0},new float[]{0,0,-1,0,0},new float[]{0,0,0,1,0},new float[]{1,1,1,0,1}});
     using(var attr=new ImageAttributes()){attr.SetColorMatrix(invert);g.DrawImage(b,new Rectangle(pad,pad,cw*scale,h*scale),x,y,cw,h,GraphicsUnit.Pixel,attr);}}
    if(binarize){var d=outp.LockBits(new Rectangle(0,0,outp.Width,outp.Height),ImageLockMode.ReadWrite,PixelFormat.Format32bppArgb);
     try{var px=new int[outp.Width*outp.Height];Marshal.Copy(d.Scan0,px,0,px.Length);int cut=255*3-bright/2;
      for(int i=0;i<px.Length;i++){int c=px[i];int s=((c>>16)&255)+((c>>8)&255)+(c&255);px[i]=s<cut?unchecked((int)0xFF000000):unchecked((int)0xFFFFFFFF);}
      Marshal.Copy(px,0,d.Scan0,px.Length);}finally{outp.UnlockBits(d);}}
    using(var ms=new System.IO.MemoryStream()){outp.Save(ms,ImageFormat.Png);return ms.ToArray();}
   }
  }
  public static byte[] Pixels(Bitmap b){var d=b.LockBits(new Rectangle(0,0,b.Width,b.Height),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);try{byte[] pixels=new byte[b.Width*b.Height*4];for(int y=0;y<b.Height;y++)Marshal.Copy(IntPtr.Add(d.Scan0,y*d.Stride),pixels,y*b.Width*4,b.Width*4);return pixels;}finally{b.UnlockBits(d);}}
  // The exit list region (right 55 %, top 72 %, doubled) as PNG, captured on a pool thread: the helper's loop keeps
  // reading keys meanwhile (done inline it held the loop ~0.25-0.5 s per read, so the map key went unanswered).
  public static System.Threading.Tasks.Task<byte[]> ExitListPngAsync(IntPtr game){return System.Threading.Tasks.Task.Run(()=>{using(var f=Capture(game))return CropPng(f,(int)(f.Width*.45),0,(int)(f.Width*.55),(int)(f.Height*.72),2);});}
  public static byte[] CropPng(Bitmap b,int x,int y,int w,int h,int scale){x=Math.Max(0,x);y=Math.Max(0,y);w=Math.Min(w,b.Width-x);h=Math.Min(h,b.Height-y);if(w<1||h<1)throw new Exception(Language.T("OCR 영역 오류"));scale=Math.Min(scale,Math.Max(1,2500/w));using(var crop=new Bitmap(w*scale,h*scale)){using(var g=Graphics.FromImage(crop)){g.InterpolationMode=System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;g.DrawImage(b,new Rectangle(0,0,crop.Width,crop.Height),new Rectangle(x,y,w,h),GraphicsUnit.Pixel);}using(var ms=new System.IO.MemoryStream()){crop.Save(ms,ImageFormat.Png);return ms.ToArray();}}}
 }
 // Polls mouse/Esc state; no global hook. Two ways open an inspect window: right click (context menu)
 // then a left release within 3 s ("Inspect"), or a left double-click on the item. While a raid runs
 // the OS cursor must be visible, so aiming (right) + firing (left, double taps) never triggers a capture.
 public class ClickTrigger {
  [StructLayout(LayoutKind.Sequential)] struct CURSORINFO{public int cbSize,flags;public IntPtr hCursor;public Desktop.POINT pt;}
  [DllImport("user32.dll")] static extern short GetAsyncKeyState(int key);
  [DllImport("user32.dll")] static extern bool GetCursorInfo(ref CURSORINFO info);
  [DllImport("user32.dll")] static extern uint GetDoubleClickTime();
  [DllImport("user32.dll")] static extern int GetSystemMetrics(int i);
  bool left,right,esc;long rightAt=-1,clickAt=-1;int clickX,clickY;public int X,Y;
  // The last Inspect came from a double-click (containers open their own window that way, not the inspect window).
  public bool Double;
  // Windows' double-click time plus one poll of slack; distance is 3x the system box (4 px is tiny at 4K).
  static readonly long doubleMs=GetDoubleClickTime()+60;static readonly int doubleW=Math.Max(12,GetSystemMetrics(36)*3),doubleH=Math.Max(12,GetSystemMetrics(37)*3);
  public const int None=0,Inspect=1,Click=2,Escape=3;
  public static bool CursorShown(){var c=new CURSORINFO();c.cbSize=Marshal.SizeOf(c);return GetCursorInfo(ref c)&&(c.flags&1)!=0;}
  static bool Down(int vk){return GetAsyncKeyState(vk)<0;}
  public void Reset(){left=Down(1);right=Down(2);esc=Down(27);rightAt=-1;clickAt=-1;}
  // The fast part stays in C#: sample buttons every 20 ms (a click lasts 50-120 ms, so none is missed) and
  // return on the first event or after maxMs. The PowerShell loop then wakes ~4x/s instead of 40x/s.
  public readonly Stopwatch Clock=Stopwatch.StartNew();
  public int Wait(bool requireCursor,int maxMs){
   long until=Clock.ElapsedMilliseconds+maxMs;
   while(true){int e=Poll(requireCursor,Clock.ElapsedMilliseconds);if(e!=None)return e;if(Clock.ElapsedMilliseconds>=until)return None;System.Threading.Thread.Sleep(20);}
  }
  public int Poll(bool requireCursor,long nowMs){
   bool l=Down(1),r=Down(2),e=Down(27);bool rPress=r&&!right,lRelease=!l&&left,ePress=e&&!esc;left=l;right=r;esc=e;
   if(ePress){rightAt=-1;clickAt=-1;return Escape;}
   if(!rPress&&!lRelease)return None;
   if(requireCursor&&!CursorShown()){rightAt=-1;clickAt=-1;return None;}
   if(rPress){rightAt=nowMs;clickAt=-1;return None;}
   var c=new CURSORINFO();c.cbSize=Marshal.SizeOf(c);if(GetCursorInfo(ref c)){X=c.pt.X;Y=c.pt.Y;}
   return Left(nowMs,X,Y);
  }
  // Left release at (x,y): menu pick after a right click, second half of a double-click, or a plain click.
  public int Left(long nowMs,int x,int y){
   if(rightAt>=0&&nowMs-rightAt<=3000){rightAt=-1;clickAt=-1;Double=false;return Inspect;}
   if(clickAt>=0&&nowMs-clickAt<=doubleMs&&Math.Abs(x-clickX)<=doubleW&&Math.Abs(y-clickY)<=doubleH){clickAt=-1;Double=true;return Inspect;}
   clickAt=nowMs;clickX=x;clickY=y;return Click;
  }
 }
}
