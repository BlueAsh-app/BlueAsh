using System;using System.Collections;using System.Collections.Generic;using System.Drawing;using System.Drawing.Imaging;using System.IO;using System.Linq;using System.Runtime.InteropServices;using System.Text.RegularExpressions;using ModeSwitchPrice;
namespace ModePulse {
 // The game's exit list (top right: a lime header, then one row per exit and transit): found by its layout and read row by
 // row with the same recognizer as the item prices. Windows OCR on the whole corner misses ZB-1011, D-2, V-Ex and Dorms too often.
 public sealed class ExitRow{public int Index;public Rectangle Box,Label,Time;public bool Red,Timed;public string Text="";public double Confidence;public string Clock="";
  // "??:??:??" in the time cell: the game does not say whether this exit is open. A real countdown has its digits.
  public bool Unsure{get{return Timed&&(Clock.IndexOf('?')>=0||!Regex.IsMatch(Clock,@"\d{1,2}[:：.]\d{2}"));}}}
 public sealed class ExitFrame{public bool Seen;public int Count;public List<ExitRow> Rows=new List<ExitRow>();public Dictionary<string,string> Taxi=new Dictionary<string,string>();}
 public static class ExitList {
  // The part of the game window the list is in, at full resolution.
  public static Bitmap Grab(IntPtr game){var r=Desktop.Bounds(game);if(r.Width<100||r.Height<100||r.Width>10000||r.Height>10000)throw new Exception(Language.T("게임 화면 크기 오류"));
   int w=Math.Min(r.Width,(int)(r.Height*.62)),h=(int)(r.Height*.9);var b=new Bitmap(w,h,PixelFormat.Format32bppArgb);
   try{using(var g=Graphics.FromImage(b))g.CopyFromScreen(r.Right-w,r.Top,0,0,b.Size,CopyPixelOperation.SourceCopy);return b;}catch{b.Dispose();throw;}}
  static bool Lime(byte[] p,int o){int bl=p[o],g=p[o+1],r=p[o+2];return g>70&&g*10>=r*12&&g*10>=bl*18;}
  static int Max(byte[] p,int o){return Math.Max(p[o],Math.Max(p[o+1],p[o+2]));}
  // screen = height of the whole game window (b is only its corner). Empty when no list is on screen.
  public static List<ExitRow> Find(Bitmap b,int screen){
   var rows=new List<ExitRow>();int w=b.Width,h=b.Height;var px=Desktop.Pixels(b);
   // Header: the longest lime run near the top (black letters inside it may interrupt it briefly).
   int bestX=0,bestW=0,bestY=0;for(int y=Math.Max(2,screen/250);y<Math.Min(h,screen*6/100);y+=Math.Max(1,screen/360)){
    int start=-1,last=-1,lime=0;for(int x=0;x<=w;x++){bool on=x<w&&Lime(px,(y*w+x)*4);if(on){if(start<0){start=x;lime=0;}last=x;lime++;}
     if(start>=0&&(x==w||x-last>screen/25)){int run=last-start+1;if(run>bestW&&lime>run*.8){bestW=run;bestX=start;bestY=y;}start=-1;}}}
   if(bestW<screen*.25)return rows;
   // Greenery next to the header (behind the dimmed time cell) can stretch the run: keep the part as bright as the header itself.
   {var lit=new List<int>();for(int x=bestX;x<bestX+bestW;x++)if(Lime(px,(bestY*w+x)*4))lit.Add(px[(bestY*w+x)*4+1]);lit.Sort();double floor=lit[lit.Count*3/4]*.6;int a=bestX,z=bestX+bestW-1;
    Func<int,bool> dull=x=>{int o=(bestY*w+x)*4;return !Lime(px,o)||px[o+1]<floor;};while(a<z&&dull(a))a++;while(z>a&&dull(z))z--;bestX=a;bestW=z-a+1;}
   if(bestW<screen*.25||bestW>screen*.6)return rows;
   double s=bestW/860.0;int col=bestX+(int)(12*s),top=bestY,bottom=bestY;while(top>0&&Lime(px,((top-1)*w+col)*4))top--;while(bottom+1<h&&Lime(px,((bottom+1)*w+col)*4))bottom++;
   if(bottom-top<70*s||bottom-top>140*s)return rows;
   // Letters are nearly as bright as the header and at least twice as bright as the dimmed scene behind the rows (also while the picture is dark).
   int inside=top+(bottom-top)/9; /* not the blended edge */ var greens=new List<int>();for(int x=bestX;x<bestX+bestW;x+=Math.Max(1,(int)(6*s)))greens.Add(px[(inside*w+x)*4+1]);greens.Sort();double ink=Math.Max(48,greens[greens.Count/2]*.55);
   int lx=bestX+(int)(28*s),lw=(int)(246*s);if(lx+lw>w)return rows;double prev=bottom-50*s;bool any=false;
   int bandTop=-1,quiet=0;for(int y=bottom+2;y<h&&y<prev+215*s;y++){
    int n=0;for(int x=lx;x<lx+lw;x++)if(Max(px,(y*w+x)*4)>ink)n++;bool on=n>lw*.06&&n<lw*.9; /* .9: the bright line between two rows */
    if(on){if(bandTop<0)bandTop=y;quiet=0;if(y<h-1)continue;}else if(bandTop>=0&&++quiet<=3*s)continue;
    if(bandTop<0)continue;int bandEnd=y-quiet,height=bandEnd-bandTop+1;double cy=(bandTop+bandEnd)/2.0;bandTop=-1;quiet=0;
    if(height<28*s||height>70*s||cy-prev<80*s)continue;
    if(!any&&cy-bottom>110*s)break;any=true;prev=cy;int red=0,white=0;for(int yy=(int)(cy-20*s);yy<cy+20*s;yy++)for(int x=lx;x<lx+lw;x++){int o=(yy*w+x)*4;if(yy<0||yy>=h||Max(px,o)<=ink)continue;if(px[o+2]>px[o+1]*1.4)red++;else white++;}
    int rt=(int)(cy-30*s),rh=(int)(60*s),lit=0;for(int yy=(int)(cy-20*s);yy<cy+20*s;yy++)for(int x=bestX+(int)(900*s);x<Math.Min(w,bestX+(int)(1110*s));x++)if(yy>=0&&yy<h&&Max(px,(yy*w+x)*4)>ink)lit++;
    rows.Add(new ExitRow{Index=rows.Count,Red=red>white,Timed=lit>210*s*40*s*.04,Box=Rectangle.Intersect(new Rectangle(bestX+(int)(22*s),rt,(int)(836*s),rh),new Rectangle(0,0,w,h)),
     Label=new Rectangle(lx,rt,lw,rh),Time=Rectangle.Intersect(new Rectangle(bestX+(int)(872*s),rt,(int)(262*s),rh),new Rectangle(0,0,w,h))});
    if(rows.Count>=20)break;}
   return rows;}
  // The row with everything darker than its letters turned black: thin names over grass or branches read far better.
  static Bitmap Clean(Bitmap b,Rectangle box){var c=b.Clone(box,PixelFormat.Format32bppArgb);var px=Desktop.Pixels(c);var peak=new List<int>();for(int i=0;i<px.Length;i+=4)peak.Add(Max(px,i));peak.Sort();double hi=peak[(int)(peak.Count*.985)],lo=hi*.55;
   var outPx=new byte[px.Length];for(int i=0;i<px.Length;i+=4){byte v=(byte)Math.Max(0,Math.Min(235,(Max(px,i)-lo)*235/Math.Max(1,hi-lo)));outPx[i]=outPx[i+1]=outPx[i+2]=v;outPx[i+3]=255;}
   var d=c.LockBits(new Rectangle(0,0,c.Width,c.Height),ImageLockMode.WriteOnly,PixelFormat.Format32bppArgb);for(int y=0;y<c.Height;y++)Marshal.Copy(outPx,y*c.Width*4,IntPtr.Add(d.Scan0,y*d.Stride),c.Width*4);c.UnlockBits(d);return c;}
  // The exit's whole name is in the text, letter for letter (one look is enough for these).
  public static bool Exact(string text,string name){var n=ExitMatch.Normalize(Regex.Replace(name??"",@"\s*\([^)]*\)",""));return n.Length>0&&ExitMatch.Normalize(text).Contains(n)||ExitMatch.Renamed(text,name);}
  // A row of the list, not a stray mark under it: a label with its number, or a name long enough.
  public static bool Real(ExitRow r){return r.Text.Length>=5&&Regex.IsMatch(r.Text,@"\p{L}{2}");}
  // One look at the screen: rows already read (skip) are only counted.
  public static ExitFrame Read(Bitmap b,int screen,PaddleRec ocr,ICollection<int> skip,IEnumerable<Pin> pins){
   var f=new ExitFrame();var rows=Find(b,screen);f.Seen=rows.Count>0;f.Count=rows.Count;var all=pins.ToList();var taxi=all.Where(p=>TaxiMarker.IsTaxi(p)).ToList();
   foreach(var r in rows){if(skip.Contains(r.Index))continue;double c;r.Text=ocr.Recognize(b,r.Box,out c);r.Confidence=c;f.Rows.Add(r);
    if(c<.85||ExitMatch.Match(new[]{r.Text},all).Count==0)using(var clean=Clean(b,r.Box)){double c2;var t2=ocr.Recognize(clean,out c2);bool m1=ExitMatch.Match(new[]{r.Text},all).Count>0,m2=ExitMatch.Match(new[]{t2},all).Count>0;if(m2&&!m1||m1==m2&&c2>c){r.Text=t2;r.Confidence=c2;}}
    if(r.Timed&&!r.Red){double tc;r.Clock=ocr.Recognize(b,r.Time,out tc);}
    // A paid car: the colour of its label and a running countdown say whether it is leaving or gone.
    if(taxi.Count>0&&ExitMatch.Match(new[]{r.Text},taxi).Count>0){byte[] png;
     using(var ms=new MemoryStream())using(var strip=b.Clone(r.Box,PixelFormat.Format32bppArgb)){strip.Save(ms,ImageFormat.Png);png=ms.ToArray();}
     var line=new OcrLine{Text=r.Text};var at=new RectangleF(r.Label.X-r.Box.X,8,r.Label.Width,Math.Max(4,r.Box.Height-16));line.Words.Add(new OcrWord{Text="01",Box=at});line.Words.Add(new OcrWord{Text=r.Clock,Box=at});
     var text=new OcrText();text.Lines.Add(line);foreach(var t in TaxiRead.Observe(text,png,taxi))f.Taxi[t.Key]=t.Value;}}
   // Marks of the scene under the list can look like one more row: the list ends at its last real one.
   int end=0;foreach(var r in rows)if(skip.Contains(r.Index)||Real(r))end=r.Index+1;f.Count=end;f.Seen=end>0;f.Rows.RemoveAll(r=>r.Index>=end);
   return f;}
 }
}
