using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
using System.Windows.Forms;

namespace ModePulse {
 // The legend under the map as switches (report #47): one pill per kind of mark on this map, with its icon and count.
 // A pill turned off takes that kind off the map entirely (nothing faded left behind); the pill itself stays, dimmed,
 // so it can be turned on again. Hovering a pill rings that kind's marks for a moment.
 public partial class MapCanvas {
  public class KindChip{public string Key="",Label="";public int Count;public bool On=true;}
  public List<KindChip> Kinds=new List<KindChip>();
  public event EventHandler<KeyLocationEventArgs> KindToggled;
  // Marks of the kinds turned off: off the map, still there for what is not drawing (exit OCR matching, the role guess, the
  // pin editor's save), which read AllPins.
  public List<Pin> OffPins=new List<Pin>();
  public IEnumerable<Pin> AllPins{get{return OffPins.Count==0?(IEnumerable<Pin>)Pins:Pins.Concat(OffPins);}}
  readonly List<KeyValuePair<RectangleF,KindChip>> kindRects=new List<KeyValuePair<RectangleF,KindChip>>();string kindHot="";
  // Which pill a mark belongs to; "" for marks no pill controls.
  public static string KindOf(Pin p){switch(p.Kind){case "exit":return "exit";case "transit":return "transit";case "pmc":return "pmc";case "boss":case "cultist":return "boss";
   case "quest":return "quest";case "key":case "keycard":case "lock":return "key";case "story":return "story";default:return "";}}
  public static readonly string[] KindOrder={"exit","transit","pmc","boss","quest","key","story"};
  public static string KindLabel(string key){switch(key){case "exit":return I18n.Text("탈출구");case "transit":return I18n.Text("트랜짓");case "pmc":return I18n.Text("PMC 스폰");case "boss":return I18n.Text("보스");
   case "quest":return I18n.Text("퀘스트");case "key":return I18n.Text("열쇠");default:return I18n.Text("스토리");}}
  float KindK{get{return DeviceDpi/96f;}}
  // Where the bar starts, from the size alone (the story chip and the floor switch, drawn earlier in the frame, sit above it).
  float kindTop{get{return Kinds.Count>0&&MapImage!=null?Height-(30+30+5)*KindK:-1;}}
  float KindBarTop{get{return kindTop>0?kindTop:Height;}}
  // One font for the bar: the paint runs 20 times a second while marks pulse, new fonts each time were GDI churn.
  static Font kindFont;static float kindFontDpi;
  Font KindFont{get{if(kindFont==null||kindFontDpi!=DeviceDpi){if(kindFont!=null)kindFont.Dispose();kindFont=BlueAshUi.UiFont.New(I18n.FontName,9f,FontStyle.Bold);kindFontDpi=DeviceDpi;}return kindFont;}}
  // The open quest / story card covers the canvas from its left edge: the bar is laid out left of it (it was cut under the card).
  public Func<Rectangle> CardArea;
  void DrawKinds(Graphics g){kindRects.Clear();if(kindTop<0)return;float k=KindK,h=30*k,pad=10*k,icon=18*k,gap=6*k;var f=KindFont;
   float room=Width;var card=CardArea!=null?CardArea():Rectangle.Empty;if(!card.IsEmpty&&card.Left>200*k&&card.Left<Width)room=card.Left;
   // A narrow window (detached map on a portrait screen): icons and counts only, so every pill stays on screen.
   bool compact=false;Func<KindChip,string> text=c=>compact?(c.On&&c.Count>0?c.Count.ToString():""):ChipText(c);
   Func<List<float>> measure=()=>Kinds.Select(c=>{var t=text(c);return icon+(t.Length>0?6*k+g.MeasureString(t,f).Width:0)+2*pad;}).ToList();
   var widths=measure();float total=widths.Sum()+gap*(Kinds.Count-1)+10*k;if(total>room-16*k){compact=true;widths=measure();total=widths.Sum()+gap*(Kinds.Count-1)+10*k;}
   float y=Height-h-30*k;var bar=new RectangleF(Math.Max(8*k,(room-total)/2),y-5*k,total,h+10*k);
   Theme.Round(g,bar,bar.Height/2,Color.FromArgb(225,11,19,40),Color.FromArgb(120,90,120,170),1f);float x=bar.X+5*k;
   for(int i=0;i<Kinds.Count;i++){var c=Kinds[i];var r=new RectangleF(x,y,widths[i],h);kindRects.Add(new KeyValuePair<RectangleF,KindChip>(r,c));bool hot=c.Key==kindHot;
    if(c.On||hot)Theme.Round(g,r,h/2,hot?Color.FromArgb(c.On?70:40,120,150,210):Color.FromArgb(40,120,150,210),Color.Empty,0f);
    float ix=r.X+pad+icon/2,iy=r.Y+h/2;Icon(g,c.Key,ix,iy,icon);
    // Off: the icon under a veil of the bar's colour (no per-frame bitmap) and the label struck through.
    if(!c.On)using(var veil=new SolidBrush(Color.FromArgb(170,11,19,40)))g.FillRectangle(veil,ix-icon*0.7f,iy-icon*0.7f,icon*1.4f,icon*1.4f);
    var t=text(c);if(t.Length>0){var sz=g.MeasureString(t,f);using(var b=new SolidBrush(c.On?Color.FromArgb(240,232,238,250):Color.FromArgb(130,170,182,204)))g.DrawString(t,f,b,r.X+pad+icon+6*k,r.Y+(h-sz.Height)/2);
     if(!c.On)using(var p=new Pen(Color.FromArgb(150,170,182,204),1.3f*k))g.DrawLine(p,r.X+pad+icon+6*k,r.Y+h/2,r.X+pad+icon+6*k+sz.Width-2*k,r.Y+h/2);}
    else if(!c.On)using(var p=new Pen(Color.FromArgb(170,170,182,204),1.4f*k))g.DrawLine(p,ix-icon*0.55f,iy+icon*0.55f,ix+icon*0.55f,iy-icon*0.55f);
    x+=widths[i]+gap;}}
  static string ChipText(KindChip c){return c.On&&c.Count>0?c.Label+" "+c.Count:c.Label;}
  void Icon(Graphics g,string key,float x,float y,float s){
   using(var dot=new SolidBrush(Color.FromArgb(225,226,214,170)))using(var edge=new Pen(Color.FromArgb(220,10,10,10),1.5f)){
    if(key=="exit")ExitSign.Draw(g,x,y,s,ExitSign.Green,false);else if(key=="transit")ExitSign.Draw(g,x,y,s,ExitSign.Orange,false);
    else if(key=="pmc")DrawMarker(g,"pmc",x,y,s*0.3f,dot,edge);else if(key=="boss")DrawSkull(g,x,y,s*0.5f);
    else if(key=="key")DrawKeyBadge(g,x,y,s*0.42f,KeyStyle.Normal,false);
    else if(key=="quest"){float r=s*0.46f;using(var b=new SolidBrush(QuestBlue))g.FillEllipse(b,x-r,y-r,2*r,2*r);using(var w=new Pen(Color.White,1.3f))g.DrawEllipse(w,x-r,y-r,2*r,2*r);
     using(var wb=new SolidBrush(Color.White)){float bw=r*0.3f;g.FillRectangle(wb,x-bw/2,y-r*0.55f,bw,r*0.62f);g.FillEllipse(wb,x-bw*0.65f,y+r*0.25f,bw*1.3f,bw*1.3f);}}
    else{float r=s*0.48f;var d=new[]{new PointF(x,y-r),new PointF(x+r,y),new PointF(x,y+r),new PointF(x-r,y)};using(var b=new SolidBrush(Color.FromArgb(255,214,170,70)))g.FillPolygon(b,d);using(var w=new Pen(Color.White,1.2f))g.DrawPolygon(w,d);}}}
  // White rings on the hovered pill's marks, so its kind is easy to find on a busy map.
  void DrawKindRings(Graphics g){if(kindHot.Length==0)return;float r=Radius*1.1f;
   using(var halo=new Pen(Color.FromArgb(200,0,0,0),4.4f))using(var ring=new Pen(Color.White,2.2f))
    foreach(var p in Pins)if(KindOf(p)==kindHot){var at=ToScreen(p);g.DrawEllipse(halo,at.X-r,at.Y-r,2*r,2*r);g.DrawEllipse(ring,at.X-r,at.Y-r,2*r,2*r);}}
  KindChip KindAt(Point p){foreach(var kv in kindRects)if(kv.Key.Contains(p))return kv.Value;return null;}
  bool KindClick(Point p){var c=KindAt(p);if(c==null)return false;var h=KindToggled;if(h!=null)h(this,new KeyLocationEventArgs(c.Key,""));return true;}
  // Only with no button held: a sketch or a pan passing over the bar keeps going.
  bool KindHover(Point p){if(Control.MouseButtons!=MouseButtons.None){KindLeave();return false;}var c=KindAt(p);var key=c==null?"":c.Key;if(key!=kindHot){kindHot=key;Invalidate();}if(c!=null){Cursor=Cursors.Hand;return true;}return false;}
  void KindLeave(){if(kindHot.Length>0){kindHot="";Invalidate();}}
 }
}
