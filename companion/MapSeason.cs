using System;
using System.Collections;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Linq;
using System.Windows.Forms;

namespace ModePulse {
 // The season banner at the map's bottom left and the panel it opens: this season's rules and its new quests.
 // Text and quests come with the quest data (relay/public/quest-guide/season.json, Quests.AddSeason); no season = no banner.
 public static class SeasonArt{
  public static readonly Color Un=Color.FromArgb(104,182,255);
  // source/season-icons (source/build-season-icons.mjs): each picture is already centred in its square. Scaled once per size.
  static readonly Dictionary<string,Bitmap> scaled=new Dictionary<string,Bitmap>();
  public static Bitmap Picture(string name,int size){Bitmap b;var key=name+"|"+size;if(scaled.TryGetValue(key,out b))return b;
   using(var s=typeof(SeasonArt).Assembly.GetManifestResourceStream("BlueAsh.SeasonIcons."+name+".png"))if(s!=null)using(var full=Image.FromStream(s)){b=new Bitmap(size,size,System.Drawing.Imaging.PixelFormat.Format32bppPArgb);using(var g=Graphics.FromImage(b)){g.InterpolationMode=InterpolationMode.HighQualityBicubic;g.PixelOffsetMode=PixelOffsetMode.HighQuality;using(var edge=new System.Drawing.Imaging.ImageAttributes()){edge.SetWrapMode(WrapMode.TileFlipXY);g.DrawImage(full,new Rectangle(0,0,size,size),0,0,full.Width,full.Height,GraphicsUnit.Pixel,edge);}}}
   scaled[key]=b;return b;}
  /* even size: an odd one cannot be centred on a pixel */ public static void Draw(Graphics g,string name,float x,float y,float s){int n=2*(int)Math.Round(s/2);var b=n>0?Picture(name,n):null;if(b!=null)g.DrawImageUnscaled(b,(int)Math.Round(x-n/2f),(int)Math.Round(y-n/2f));}
  public static void Chevron(Graphics g,float x,float y,float s,Color c,float width){using(var p=new Pen(c,width){StartCap=LineCap.Round,EndCap=LineCap.Round,LineJoin=LineJoin.Round})g.DrawLines(p,new[]{new PointF(x-s*.5f,y-s),new PointF(x+s*.5f,y),new PointF(x-s*.5f,y+s)});}
 }
 public partial class MapCanvas {
  // Season exits: a tag under the sign with the short conditions and when it opens. During a raid the time left counts down
  // (RaidClock = ms since this raid began on this map, -1 = no raid here); then the tag turns green.
  public Func<long> RaidClock;Timer exitClock;readonly List<RectangleF> exitTags=new List<RectangleF>();
  static readonly Color TagWait=Color.FromArgb(255,196,92),TagOpen=Color.FromArgb(96,222,140);
  long RaidMs(){try{return RaidClock==null?-1:RaidClock();}catch{return -1;}}
  public bool ExitShut(Pin p){if(p.Opens<=0)return false;long ms=RaidMs();return ms>=0&&ms<p.Opens*60000L;}
  public string ExitTime(Pin p,out bool open){open=false;if(p.Opens<0)return "";if(p.Opens==0)return I18n.Text("나중에 열림");long ms=RaidMs();if(ms<0)return I18n.Format(p.OpensAbout?"약 {0}분 뒤 열림":"{0}분 뒤 열림",p.Opens);
   long left=(p.Opens*60000L-ms+999)/1000;if(left<=0){open=true;return I18n.Text(p.OpensAbout?"열렸을 시간":"열림");}return I18n.Format(p.OpensAbout?"약 {0} 뒤 열림":"{0} 뒤 열림",left/60+":"+(left%60).ToString("00"));}
  void DrawExitTags(Graphics g){exitTags.Clear();if(MapImage==null||EditMode)return;float k=KindK;var f=KindFont;float s=Scale,small=Radius*.42f;bool roomy=MapImage.Width*s*MapImage.Height*s>240000*k*k,live=false;
   foreach(var p in Pins){if(p.Kind!="exit"||p.Opens<0&&p.Tag.Length==0)continue;var at=ToScreen(p);if(p.Opens>0&&ExitShut(p))live=true;if(at.X<-40*k||at.Y<-40*k||at.X>Width+40*k||at.Y>Height+40*k)continue;
    bool open;var time=ExitTime(p,out open);var tag=roomy||p==hover?p.Tag:"";if(tag.Length+time.Length==0)continue;var gap=tag.Length>0&&time.Length>0?" · ":"";var a=tag.Length>0?g.MeasureString(tag+gap,f,9999,TagFormat):SizeF.Empty;var b=time.Length>0?g.MeasureString(time,f,9999,TagFormat):SizeF.Empty;
    float th=Math.Max(a.Height,b.Height),h=th+5*k,w=a.Width+b.Width+16*k;bool named=Available.Contains(p.Name);var box=new RectangleF(Math.Max(4*k,Math.Min(at.X-w/2,Width-w-4*k)),at.Y+Math.Max(small*1.7f,12*k)+(named?24*k:0),w,h);
    for(int n=0;n<8;n++){int hit=exitTags.FindIndex(t=>t.IntersectsWith(box));if(hit<0)break;box.Y=exitTags[hit].Bottom+2*k;}
    float low=KindBarTop;if(at.Y>low)continue;if(box.Bottom>low-2*k)box.Y=at.Y-Math.Max(small*1.7f,12*k)-h; /* the pills start here: above the sign instead */
    var c=open?TagOpen:TagWait;Theme.Round(g,box,h/2,Color.FromArgb(226,11,19,40),time.Length>0?Color.FromArgb(210,c):Color.FromArgb(120,150,170,210),1.1f*k);
    float ty=box.Y+(h-th)/2;if(a.Width>0)using(var ink=new SolidBrush(Color.FromArgb(222,230,246)))g.DrawString(tag+gap,f,ink,box.X+8*k,ty,TagFormat);if(b.Width>0)using(var ink=new SolidBrush(c))g.DrawString(time,f,ink,box.X+8*k+a.Width,ty,TagFormat);
    exitTags.Add(box);}
   if(live&&exitClock==null){exitClock=new Timer{Interval=500};exitClock.Tick+=delegate{if(!Visible||!Pins.Exists(ExitShut)){exitClock.Stop();if(Visible)Invalidate();return;}foreach(var t in exitTags)Invalidate(Rectangle.Ceiling(RectangleF.Inflate(t,3,3)));};Disposed+=delegate{exitClock.Dispose();};}
   if(live&&!exitClock.Enabled)exitClock.Start();}
  static readonly StringFormat TagFormat=MakeTagFormat();static StringFormat MakeTagFormat(){var t=new StringFormat(StringFormat.GenericTypographic);t.FormatFlags|=StringFormatFlags.MeasureTrailingSpaces|StringFormatFlags.NoWrap;return t;}
  // UN troops: a tag per zone (helmet, who, how many) and a dot on every spot they can start from. Hovering a tag lights its dots.
  readonly List<KeyValuePair<RectangleF,Pin>> untarTags=new List<KeyValuePair<RectangleF,Pin>>();
  Pin UntarAt(Point at){foreach(var t in untarTags)if(t.Key.Contains(at)&&Pins.Contains(t.Value))return t.Value;return null;}
  void DrawUntar(Graphics g){untarTags.Clear();if(MapImage==null)return;float k=KindK;var f=KindFont;var o=Origin;float s=Scale,limit=KindBarTop-8*k;bool roomy=MapImage.Width*s*MapImage.Height*s>420000*k*k;
   foreach(var p in Pins){if(p.Kind!="untar")continue;bool on=p==hover||kindHot=="untar";float r=(on?4.6f:3.4f)*k;
    using(var edge=new SolidBrush(Color.FromArgb(p.Faded&&!on?120:215,8,14,31)))using(var dot=new SolidBrush(on?Color.White:Color.FromArgb(p.Faded?130:255,SeasonArt.Un)))
     foreach(var q in p.Outline){float x=o.X+q.X*MapImage.Width*s,y=o.Y+q.Y*MapImage.Height*s;g.FillEllipse(edge,x-r-1.4f*k,y-r-1.4f*k,2*r+2.8f*k,2*r+2.8f*k);g.FillEllipse(dot,x-r,y-r,2*r,2*r);}}
   DrawExitTags(g); /* over the dots, under the zone tags */
   foreach(var p in Pins){if(p.Kind!="untar")continue;var at=ToScreen(p);if(at.X<-40*k||at.Y<-40*k||at.X>Width+40*k||at.Y>Height+40*k)continue;bool on=p==hover;
    // Troops that only come later, or a small map: the helmet alone, the rest is in the tooltip.
    var text=roomy||on?p.Tier:"";var ts=text.Length>0?g.MeasureString(text,f):SizeF.Empty;float h=26*k,art=(p.Faded?18:22)*k,w=text.Length>0?art+ts.Width+19*k:h;var box=new RectangleF(Math.Max(4*k,Math.Min(at.X-w/2,Width-w-4*k)),Math.Max(4*k,Math.Min(at.Y-h-8*k,limit-h)),w,h);
    for(int n=0;n<8;n++){int hit=untarTags.FindIndex(t=>t.Key.IntersectsWith(box)),exit=hit<0?exitTags.FindIndex(t=>t.IntersectsWith(box)):-1;if(hit<0&&exit<0)break;box.Y=(hit>=0?untarTags[hit].Key.Bottom:exitTags[exit].Bottom)+3*k;} /* two zones close together, or an exit tag: one under the other */
    Theme.Round(g,box,h/2,Color.FromArgb(on?250:p.Faded?190:232,11,19,40),on?Color.White:Color.FromArgb(p.Faded?110:230,SeasonArt.Un),1.2f*k);
    SeasonArt.Draw(g,"helmet",text.Length>0?box.X+7*k+art/2:box.X+w/2,box.Y+h/2,art);using(var ink=new SolidBrush(Color.FromArgb(p.Faded&&!on?190:255,236,242,252)))g.DrawString(text,f,ink,box.X+art+10*k,box.Y+(h-ts.Height)/2);
    untarTags.Add(new KeyValuePair<RectangleF,Pin>(box,p));}}
  public string SeasonLabel="",SeasonName="",SeasonSub="";public bool SeasonOpen;public event EventHandler SeasonClicked;public RectangleF SeasonBox{get{return seasonBox;}}
  RectangleF seasonBox;bool seasonHot;static Font seasonBold,seasonSmall,seasonNew;static float seasonDpi;Timer seasonGlow;
  // Not opened yet: two lines, a NEW tag and a slow glow, so it reads as something to press. Afterwards (or on a narrow map) one short line.
  void DrawSeason(Graphics g){seasonBox=RectangleF.Empty;bool fresh=!Story.SeasonSeen;
   if(SeasonLabel.Length==0||EditMode||MapImage==null){if(seasonGlow!=null)seasonGlow.Stop();return;}float k=KindK;
   if(seasonBold==null||seasonDpi!=DeviceDpi){foreach(var f in new[]{seasonBold,seasonSmall,seasonNew})if(f!=null)f.Dispose();seasonBold=BlueAshUi.UiFont.New(I18n.FontName,11f,FontStyle.Bold);seasonSmall=BlueAshUi.UiFont.New(I18n.FontName,9f);seasonNew=BlueAshUi.UiFont.New("Segoe UI",7.5f,FontStyle.Bold);seasonDpi=DeviceDpi;}
   bool full=fresh&&Width>560*k;string title=full?SeasonLabel+"  "+SeasonName:SeasonLabel;var ts=g.MeasureString(title,seasonBold);var ss=full?g.MeasureString(SeasonSub,seasonSmall):SizeF.Empty;var ns=fresh?g.MeasureString("NEW",seasonNew):SizeF.Empty;
   float pad=12*k,art=full?44*k:30*k,tag=fresh?ns.Width+10*k:0,tx=pad+art+10*k,w=tx+Math.Max(ts.Width+(fresh?8*k+tag:0),ss.Width)+30*k,h=full?58*k:38*k,x=14*k,y=(storyChip.IsEmpty?kindTop>0?kindTop:Height-34*k:storyChip.Top)-h-14*k,r=12*k;bool on=seasonHot||SeasonOpen;
   if(fresh&&!SeasonOpen){if(seasonGlow==null){seasonGlow=new Timer{Interval=60};seasonGlow.Tick+=delegate{if(!Visible||seasonBox.IsEmpty||Story.SeasonSeen){seasonGlow.Stop();return;}Invalidate(Rectangle.Ceiling(RectangleF.Inflate(seasonBox,9*KindK,9*KindK)));};Disposed+=delegate{seasonGlow.Dispose();};}if(!seasonGlow.Enabled)seasonGlow.Start();
    float a=(float)(.5-.5*Math.Cos((Environment.TickCount&0x7fffffff)/1100.0*Math.PI));for(int i=3;i>0;i--)Theme.Round(g,RectangleF.Inflate(new RectangleF(x,y,w,h),i*2*k,i*2*k),r+i*2*k,Color.FromArgb((int)(34*a),SeasonArt.Un),Color.Empty,0f);}
   using(var p=new GraphicsPath()){float d=2*r;p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);p.CloseFigure();
    using(var b=new LinearGradientBrush(new RectangleF(x-1,y-1,w+2,h+2),on?Color.FromArgb(44,84,190):Color.FromArgb(26,54,128),on?Color.FromArgb(26,48,112):Color.FromArgb(13,25,58),0f))g.FillPath(b,p);using(var e=new Pen(on?Color.FromArgb(190,220,255):Color.FromArgb(200,SeasonArt.Un),1.4f*k))g.DrawPath(e,p);}
   SeasonArt.Draw(g,"helmet",x+pad+art/2,y+h/2,art);float ty=full?y+9*k:y+(h-ts.Height)/2;g.DrawString(title,seasonBold,Brushes.White,x+tx,ty);
   if(fresh){var t=new RectangleF(x+tx+ts.Width+6*k,ty+(ts.Height-16*k)/2,tag,16*k);Theme.Round(g,t,8*k,Color.FromArgb(255,86,118),Color.Empty,0f);g.DrawString("NEW",seasonNew,Brushes.White,t.X+(t.Width-ns.Width)/2,t.Y+(t.Height-ns.Height)/2);}
   if(full)using(var dim=new SolidBrush(Color.FromArgb(200,214,240)))g.DrawString(SeasonSub,seasonSmall,dim,x+tx,ty+ts.Height+1*k);
   SeasonArt.Chevron(g,x+w-15*k,y+h/2,4.5f*k,Color.FromArgb(on?255:190,255,255,255),1.8f*k);seasonBox=new RectangleF(x,y,w,h);}
  bool SeasonMove(Point p){bool h=seasonBox.Contains(p);if(h!=seasonHot){seasonHot=h;Invalidate();}if(h)Cursor=Cursors.Hand;return h;}
  void SeasonLeave(){if(seasonHot){seasonHot=false;Invalidate();}}
  bool SeasonDown(MouseEventArgs e){if(e.Button!=MouseButtons.Left||!seasonBox.Contains(e.Location))return false;if(SeasonClicked!=null)SeasonClicked(this,EventArgs.Empty);return true;}
 }

 // The way to the season's new map: which steps are done. A later step done proves the earlier ones; a quest's own log or tick,
 // a story step's tick and "any quest of that trader taken" count too.
 public static class SeasonPath{
  static string S(IDictionary r,string k){return Convert.ToString(r[k]);}
  static List<IDictionary> Rows(IDictionary path){return ((IEnumerable)path["rows"]).Cast<IDictionary>().ToList();}
  public static bool[] Done(IDictionary path,string mode,string logs,string store){var rows=Rows(path);var done=new bool[rows.Count];var have=Quests.Completed(logs,mode);int far=0;
   for(int i=0;i<rows.Count;i++){var r=rows[i];if((bool)r["group"])continue;bool d=S(r,"quest").Length>0&&(have.Contains(S(r,"quest"))||Quests.DoneByHand(mode,S(r,"quest")))||S(r,"story").Length>0&&Story.IsDone(mode,S(r,"story"))||S(r,"hand").Length>0&&Quests.DoneByHand(mode,S(r,"hand"));
    if(!d&&S(r,"proof").Length>0)d=have.Concat(Quests.Active(logs,mode)).Any(q=>{string t;var x=Quests.Quest(logs,store,q,out t);return x!=null&&x.Contains("trader")&&Convert.ToString(x["trader"])==S(r,"proof");});
    done[i]=d;if(d)far=Math.Max(far,Convert.ToInt32(r["n"]));}
   for(int i=0;i<rows.Count;i++)if(Convert.ToInt32(rows[i]["n"])<far)done[i]=true;for(int i=0;i<rows.Count;i++)if((bool)rows[i]["group"])done[i]=Stage(rows,done,Convert.ToInt32(rows[i]["n"]));return done;}
  static bool Stage(List<IDictionary> rows,bool[] done,int n){for(int i=0;i<rows.Count;i++)if(Convert.ToInt32(rows[i]["n"])==n&&!(bool)rows[i]["group"]&&!done[i])return false;return true;}
  // The first stage that is not finished; past the last one = everything done.
  public static int Now(IDictionary path,bool[] done){var rows=Rows(path);for(int i=0;i<rows.Count;i++)if(!done[i])return Convert.ToInt32(rows[i]["n"]);return Last(path)+1;}
  public static int Last(IDictionary path){return Rows(path).Max(r=>Convert.ToInt32(r["n"]));}
  // Ticking a step whose quest is on the map puts the next stage's quests there. Taking a tick back takes the later ones back too.
  public static void Tick(IDictionary path,int at,bool on,string mode,string logs,string store){var rows=Rows(path);int n=Convert.ToInt32(rows[at]["n"]);
   Action<IDictionary,bool> set=(r,v)=>{if(S(r,"story").Length>0){if(Story.IsDone(mode,S(r,"story"))!=v)Story.SetDone(mode,S(r,"story"),v);return;}foreach(var k in new[]{"quest","hand","with"})if(S(r,k).Length>0&&Quests.DoneByHand(mode,S(r,k))!=v)Quests.SetDone(mode,S(r,k),v);};
   if(!on){for(int i=0;i<rows.Count;i++)if(i==at||Convert.ToInt32(rows[i]["n"])>n)set(rows[i],false);return;}
   bool shown=Story.AddedQuests.Contains(S(rows[at],"quest"));set(rows[at],true);var done=Done(path,mode,logs,store);if(!Stage(rows,done,n))return;
   foreach(var r in rows){if(Convert.ToInt32(r["n"])!=n+1)continue;if(S(r,"with").Length>0)Quests.SetDone(mode,S(r,"with"),true);if(shown&&S(r,"quest").Length>0){Story.AddedQuests.Add(S(r,"quest"));Story.HiddenQuests.Remove(S(r,"quest"));}}Story.Save();}
 }
 public class SeasonPathEventArgs:EventArgs{public int Row;public string Map="";public bool Tick,On;}

 // Four tabs (season rules, every mode, new quests, the way to the new map). Rules are tiles with a picture of the thing the rule is about;
 // the first sentence is bright, the rest quieter.
 public class SeasonCard:Control{
  class Row{public int N,Index;public bool Group,Done,Now;public List<KeyValuePair<string,string>> Maps=new List<KeyValuePair<string,string>>();public List<Rectangle> MapBox=new List<Rectangle>();public Rectangle DoneBox;public int Tab;public string Kind="",Title="",Body="",Id="",Icon="";public Rectangle Box;public List<string> Lead,Rest;}
  readonly List<Row> rows=new List<Row>();readonly string[] tabs=new string[4];readonly Rectangle[] tabBox=new Rectangle[4];Rectangle closeBox;Font head,bold,text,small;
  int tab,hot=-1,hotTab=-1,scroll,full,headH;bool closeHot,jump;string title="",dates="",hotKey="";IDictionary path;bool[] pathDone=new bool[0];int pathNow,pathLast;Font tabFont;
  public Func<IDictionary,bool[]> PathDone;public event EventHandler<SeasonPathEventArgs> PathClicked;public int Tab{get{return tab;}}
  public Func<string,bool> Shown;public event EventHandler<KeyLocationEventArgs> QuestClicked;public event EventHandler Closed,TabChanged;
  float K{get{return DeviceDpi/96f;}}
  const TextFormatFlags Size1=TextFormatFlags.SingleLine|TextFormatFlags.NoPrefix|TextFormatFlags.NoPadding,Mid=Size1|TextFormatFlags.VerticalCenter,One=Mid|TextFormatFlags.EndEllipsis; /* One's ellipsis measures as a few pixels: measure with Size1 */
  public SeasonCard(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);BackColor=Theme.Panel;TabStop=false;}
  protected override void Dispose(bool d){if(d)foreach(var f in new[]{head,bold,text,small})if(f!=null)f.Dispose();base.Dispose(d);}
  static string S(IDictionary d,string k){return d!=null&&d.Contains(k)?Convert.ToString(d[k]):"";}
  public void SetData(IDictionary season,string label,bool seasonMode,string mode){tab=seasonMode?0:1;rows.Clear();scroll=0;title=label+"  "+S(season,"name");dates=S(season,"from").Replace('-','.')+" ~ "+S(season,"to").Replace('-','.');
   var rules=((IEnumerable)season["rules"]).Cast<IDictionary>().ToList();var quests=((IEnumerable)season["quests"]).Cast<IDictionary>().ToList();
   if(!seasonMode)rows.Add(new Row{Tab=0,Kind="note",Body=I18n.Format("{0}에는 적용되지 않는 내용입니다 · PvP 시즌에서만 적용됩니다",mode=="regular"?I18n.Text("PvP 일반"):"PvE")}); /* still readable, but nobody should take it for their own mode's rules */
   foreach(var r in rules)rows.Add(new Row{Tab=S(r,"mode").Length>0?0:1,Kind="rule",Title=S(r,"title"),Body=S(r,"body"),Icon=S(r,"icon")});
   if(quests.Count>0)rows.Add(new Row{Tab=2,Kind="hint",Title=I18n.Text("누르면 지도에 표시")});
   string who=null;foreach(var q in quests){if(S(q,"trader")!=who){who=S(q,"trader");rows.Add(new Row{Tab=2,Kind="head",Title=who});}rows.Add(new Row{Tab=2,Kind="quest",Title=S(q,"name"),Body=S(q,"maps"),Id=S(q,"id")});}
   tabs[0]=I18n.Text("PvP 시즌에서만");tabs[1]=I18n.Text("모든 모드");tabs[2]=quests.Count>0?I18n.Text("새 퀘스트")+" "+quests.Count:"";
   path=season.Contains("path")?season["path"] as IDictionary:null;tabs[3]=path!=null?I18n.Text("새 맵 해금"):"";if(path!=null){rows.Add(new Row{Tab=3,Kind="intro",Title=S(path,"title"),Body=S(path,"note")});int at=0;
    foreach(var r in ((IEnumerable)path["rows"]).Cast<IDictionary>()){var row=new Row{Tab=3,Kind="path",Index=at++,N=Convert.ToInt32(r["n"]),Group=(bool)r["group"],Title=S(r,"title"),Body=S(r,"body"),Id=S(r,"quest")};foreach(var m in ((IEnumerable)r["maps"]).Cast<IDictionary>())row.Maps.Add(new KeyValuePair<string,string>(S(m,"id"),S(m,"name")));rows.Add(row);}
    rows.Add(new Row{Tab=3,Kind="after",Body=S(path,"after")});}
   if(tabs[tab].Length==0)tab=0;}
  public void Reopen(){jump=tab==3;}
  public void SetTab(int t){if(t==tab||t<0||t>3||tabs[t].Length==0)return;tab=t;scroll=0;hot=-1;jump=t==3;var h=TabChanged;if(h!=null)h(this,EventArgs.Empty);}
  // Two tiles a row where the map has room, else one; taller than the map = the wheel scrolls it.
  public void Fit(Size room){float k=K;if(head==null){head=BlueAshUi.UiFont.New(I18n.FontName,15f,FontStyle.Bold);bold=BlueAshUi.UiFont.New(I18n.FontName,11.5f,FontStyle.Bold);text=BlueAshUi.UiFont.New(I18n.FontName,10.5f);small=BlueAshUi.UiFont.New(I18n.FontName,9f);}
   int pad=(int)(20*k),gap=(int)(10*k);bool two=room.Width>=800*k;int col=two?(int)(370*k):(int)Math.Min(400*k,room.Width-2*pad),width=pad*2+(two?col*2+gap:col);headH=(int)(112*k);int line=(int)(20*k),icon=(int)(78*k),y=0;
   using(var g=CreateGraphics()){
    int tx=pad;tabFont=text;for(int pass=0;pass<3;pass++){int side=(int)((pass==0&&two?30:pass<2?20:10)*k);if(pass==2)tabFont=small;tx=pad;for(int i=0;i<4;i++){int w=tabs[i].Length==0?0:TextRenderer.MeasureText(g,tabs[i],tabFont,new Size(int.MaxValue,int.MaxValue),Size1).Width+side;tabBox[i]=new Rectangle(tx,(int)(62*k),w,(int)(34*k));if(w>0)tx+=w+(int)(6*k);}if(tx-(int)(6*k)+pad<=room.Width)break;}
    if(tab==3)FitPath(g,Math.Min(Math.Max(width,tx-(int)(6*k)+pad),room.Width)-2*pad,pad);
    width=Math.Min(Math.Max(width,tx-(int)(6*k)+pad),room.Width);if(!two)col=width-2*pad;var mine=rows.Where(r=>r.Tab==tab).ToList();
    for(int i=0;i<mine.Count;){var r=mine[i];
     if(r.Kind=="note"){r.Lead=MapCanvas.Lines(g,r.Body,text,width-2*pad-(int)(58*k));r.Box=new Rectangle(pad,y,width-2*pad,r.Lead.Count*line+(int)(22*k));y+=r.Box.Height+gap;i++;continue;}
     if(r.Kind!="rule"){int rh=r.Tab==3?r.Box.Height:(int)((r.Kind=="quest"?46:r.Kind=="hint"?24:32)*k);r.Box=new Rectangle(pad,y,width-2*pad,rh);y+=rh;i++;continue;}
     int h=0,n=two&&i+1<mine.Count&&mine[i+1].Kind=="rule"?2:1;for(int j=0;j<n;j++){var t=mine[i+j];int cut=t.Body.IndexOf(". ",StringComparison.Ordinal);var lead=cut<0?t.Body:t.Body.Substring(0,cut+1);int inner=col-icon-(int)(14*k);
      t.Lead=MapCanvas.Lines(g,lead,text,inner);t.Rest=cut<0?new List<string>():MapCanvas.Lines(g,t.Body.Substring(cut+2),text,inner);h=Math.Max(h,(int)(40*k)+(t.Lead.Count+t.Rest.Count)*line+(int)(8*k));}
     for(int j=0;j<n;j++)mine[i+j].Box=new Rectangle(pad+j*(col+gap),y,col,h);y+=h+gap;i+=n;}}
   full=headH+y+(int)(12*k);Size=new Size(width,Math.Min(full,room.Height));if(jump){jump=false;var at=rows.Find(r=>r.Tab==3&&r.Kind=="path"&&r.Now);if(at!=null&&headH+at.Box.Bottom>Height)scroll=at.Box.Y-(int)(8*k);} /* a small map: open at the step to do now */scroll=Math.Max(0,Math.Min(scroll,full-Height));closeBox=new Rectangle(Width-(int)(46*k),(int)(14*k),(int)(32*k),(int)(32*k));
   using(var p=new GraphicsPath()){float d=28*k;p.AddArc(0,0,d,d,180,90);p.AddArc(Width-d,0,d,d,270,90);p.AddArc(Width-d,Height-d,d,d,0,90);p.AddArc(0,Height-d,d,d,90,90);p.CloseFigure();var old=Region;Region=new Region(p);if(old!=null)old.Dispose();}
   Invalidate();}
  // Heights of the path rows; the boxes inside a row are relative to it. A finished step folds to its title.
  void FitPath(Graphics g,int w,int pad){float k=K;int line=(int)(20*k),rail=(int)(54*k);pathDone=PathDone!=null&&path!=null?PathDone(path):pathDone;pathNow=path!=null?SeasonPath.Now(path,pathDone):0;pathLast=path!=null?SeasonPath.Last(path):0;
   foreach(var r in rows){if(r.Tab!=3)continue;r.MapBox.Clear();r.DoneBox=Rectangle.Empty;
    if(r.Kind=="intro"){r.Lead=MapCanvas.Lines(g,r.Body,text,w);r.Box=new Rectangle(pad,0,w,(int)(66*k)+r.Lead.Count*line);continue;}
    if(r.Kind=="after"){r.Lead=MapCanvas.Lines(g,r.Body,text,w-(int)(28*k));r.Box=new Rectangle(pad,0,w,r.Lead.Count*line+(int)(30*k));continue;}
    r.Done=r.Index<pathDone.Length&&pathDone[r.Index];r.Now=r.N==pathNow;int dw=r.Group?0:TextRenderer.MeasureText(g,I18n.Text("완료"),small,new Size(int.MaxValue,int.MaxValue),Size1).Width+(int)(40*k);
    if(r.Done&&!(r.N==pathNow)){r.Lead=new List<string>();r.Box=new Rectangle(pad,0,w,(int)(r.Group?36*k:46*k));}
    else{r.Lead=MapCanvas.Lines(g,r.Body,text,w-rail-(int)(14*k));int y=(int)(44*k)+r.Lead.Count*line,x=rail;
     if(r.Maps.Count>0){y+=(int)(8*k);int ph=(int)(28*k);foreach(var m in r.Maps){int pw=TextRenderer.MeasureText(g,m.Value,small,new Size(int.MaxValue,int.MaxValue),Size1).Width+(int)(36*k);if(x+pw>w-(int)(12*k)&&x>rail){x=rail;y+=ph+(int)(6*k);}r.MapBox.Add(new Rectangle(x,y,pw,ph));x+=pw+(int)(6*k);}y+=ph;}
     r.Box=new Rectangle(pad,0,w,y+(int)((r.Group?8:r.Maps.Count>0?20:14)*k));}
    if(dw>0)r.DoneBox=new Rectangle(w-dw-(int)(10*k),(int)(9*k),dw,(int)(26*k));}}
  void PaintPath(Graphics g,Row r,Rectangle b,float k){int line=(int)(20*k),rail=(int)(54*k);
   if(r.Kind=="intro"){int left=Math.Min(pathNow-1,pathLast);bool all=pathNow>pathLast,open=pathNow==pathLast;var state=all?I18n.Text("모두 완료"):open?I18n.Text("이제 들어갈 수 있습니다"):I18n.Format("{0} / {1} 단계 완료",left,pathLast);var c=all||open?Ok:SeasonArt.Un;
    int sw=TextRenderer.MeasureText(g,state,bold,new Size(int.MaxValue,int.MaxValue),Size1).Width+2;TextRenderer.DrawText(g,r.Title,bold,new Rectangle(b.X,b.Y,b.Width-sw-(int)(12*k),(int)(26*k)),Theme.Ink,One);TextRenderer.DrawText(g,state,bold,new Rectangle(b.Right-sw,b.Y,sw,(int)(26*k)),c,Mid);
    var bar=new RectangleF(b.X,b.Y+34*k,b.Width,6*k);Theme.Round(g,bar,3*k,Theme.Card,Color.Empty,0f);if(left>0){bar.Width=Math.Max(6*k,b.Width*left/(float)pathLast);Theme.Round(g,bar,3*k,c,Color.Empty,0f);}
    for(int i=0;i<r.Lead.Count;i++)TextRenderer.DrawText(g,r.Lead[i],text,new Rectangle(b.X,b.Y+(int)(48*k)+i*line,b.Width,line),Theme.Muted,Mid);return;}
   if(r.Kind=="after"){Theme.Round(g,new RectangleF(b.X+.5f,b.Y+4*k,b.Width-1,b.Height-8*k),12*k,Theme.Card,Theme.Border,1f);for(int i=0;i<r.Lead.Count;i++)TextRenderer.DrawText(g,r.Lead[i],text,new Rectangle(b.X+(int)(14*k),b.Y+(int)(15*k)+i*line,b.Width-(int)(28*k),line),Theme.Muted,Mid);return;}
   // The rail: a line through every stage, a numbered disc per stage (a tick when done), a small dot for the steps inside one.
   float cx=b.X+20*k,cy=b.Y+22*k;bool first=r.Index==0,last=rows.FindLast(x=>x.Kind=="path")==r,inner=!r.Group&&rows.Exists(x=>x.Kind=="path"&&x.Group&&x.N==r.N);
   using(var p=new Pen(r.Done?Color.FromArgb(150,Ok):Theme.Border,2*k)){if(!first)g.DrawLine(p,cx,b.Y,cx,cy);}using(var p=new Pen(r.Done?Color.FromArgb(150,Ok):Theme.Border,2*k)){if(!last)g.DrawLine(p,cx,cy,cx,b.Bottom);}
   if(!r.Group){bool on=hotKey.StartsWith("row"+r.Index);Theme.Round(g,new RectangleF(b.X+42*k,b.Y+2*k,b.Width-42*k-1,b.Height-6*k),12*k,r.Now&&!r.Done?Color.FromArgb(28,50,104):Theme.Card,r.Now&&!r.Done?Theme.Accent:Theme.Border,r.Now&&!r.Done?1.5f*k:1f);}
   float d=inner?6*k:14*k;var disc=r.Done?Ok:r.Now?Theme.Accent:Theme.Card;using(var back=new SolidBrush(Theme.Panel))g.FillEllipse(back,cx-d-3*k,cy-d-3*k,2*d+6*k,2*d+6*k);using(var fill=new SolidBrush(disc))g.FillEllipse(fill,cx-d,cy-d,2*d,2*d);if(!r.Done&&!r.Now)using(var p=new Pen(Theme.Border,1.4f*k))g.DrawEllipse(p,cx-d,cy-d,2*d,2*d);
   if(!inner){if(r.Done)Check(g,cx,cy,5.5f*k,Color.FromArgb(8,30,20),2.2f*k);else using(var ink=new SolidBrush(r.Now?Color.White:Theme.Muted))using(var gp=new GraphicsPath()){ /* centred by its visible shape */gp.AddString(r.N.ToString(),new FontFamily("Segoe UI"),(int)FontStyle.Bold,14*k,PointF.Empty,StringFormat.GenericTypographic);var gb=gp.GetBounds();using(var m=new Matrix()){m.Translate(cx-gb.X-gb.Width/2,cy-gb.Y-gb.Height/2);gp.Transform(m);}g.FillPath(ink,gp);}}
   int tx=b.X+(r.Group?(int)(44*k):rail),tr=r.DoneBox.IsEmpty?b.Right:b.X+r.DoneBox.X-(int)(8*k);TextRenderer.DrawText(g,r.Title,bold,new Rectangle(tx,b.Y+(int)(9*k),tr-tx,(int)(26*k)),r.Done?Theme.Muted:Theme.Ink,One);
   for(int i=0;i<r.Lead.Count;i++)TextRenderer.DrawText(g,r.Lead[i],text,new Rectangle(tx,b.Y+(int)(38*k)+i*line,b.Right-tx,line),r.Now?Color.FromArgb(214,222,240):Theme.Muted,Mid);
   for(int i=0;i<r.MapBox.Count;i++){var m=r.MapBox[i];m.Offset(b.Location);bool on=hotKey=="row"+r.Index+"map"+i;Theme.Round(g,m,m.Height/2f,on?Theme.Accent:Color.FromArgb(29,47,92),on?Theme.Accent:Color.FromArgb(90,SeasonArt.Un),1f);Spot(g,m.X+15*k,m.Y+m.Height/2f,5*k,Color.White);TextRenderer.DrawText(g,r.Maps[i].Value,small,new Rectangle(m.X+(int)(25*k),m.Y,m.Width-(int)(30*k),m.Height),Color.White,Mid);}
   if(!r.DoneBox.IsEmpty){var t=r.DoneBox;t.Offset(b.Location);bool on=hotKey=="row"+r.Index+"done";Theme.Round(g,t,t.Height/2f,r.Done?Color.FromArgb(on?70:40,Ok):on?Theme.Hover:Theme.Panel,r.Done?Color.FromArgb(150,Ok):on?Theme.Ink:Color.FromArgb(120,150,170,210),1f);Check(g,t.X+16*k,t.Y+t.Height/2f,4*k,r.Done?Ok:Theme.Muted,1.8f*k);
    TextRenderer.DrawText(g,I18n.Text("완료"),small,new Rectangle(t.X+(int)(27*k),t.Y,t.Width-(int)(30*k),t.Height),r.Done?Ok:Theme.Ink,Mid);}}
  static readonly Color Ok=Color.FromArgb(96,222,140);
  static void Check(Graphics g,float x,float y,float s,Color c,float w){using(var p=new Pen(c,w){StartCap=LineCap.Round,EndCap=LineCap.Round,LineJoin=LineJoin.Round})g.DrawLines(p,new[]{new PointF(x-s,y),new PointF(x-s*.25f,y+s*.72f),new PointF(x+s,y-s*.72f)});}
  static void Spot(Graphics g,float x,float y,float s,Color c){using(var p=new GraphicsPath(FillMode.Alternate)){float r=s*.78f,t=y-s*.32f;p.AddArc(x-r,t-r,2*r,2*r,150,240);p.AddLine(x+r*.866f,t+r*.5f,x,y+s*1.1f);p.CloseFigure();p.AddEllipse(x-r*.4f,t-r*.4f,r*.8f,r*.8f);using(var b=new SolidBrush(c))g.FillPath(b,p);}}
  // What the mouse is on: "row3done", "row3map1", "tile" (the new map's rule opens the path) or "".
  string PathAt(Point p,out Row at,out int map){at=null;map=-1;if(p.Y<headH)return "";foreach(var r in rows){if(r.Tab!=tab)continue;var b=r.Box;b.Offset(0,headH-scroll);if(!b.Contains(p))continue;at=r;if(r.Kind=="rule")return r.Icon=="map"&&tabs[3].Length>0?"tile":"";if(r.Kind!="path")return "";
    var q=new Point(p.X-b.X,p.Y-b.Y);if(r.DoneBox.Contains(q))return "row"+r.Index+"done";for(int i=0;i<r.MapBox.Count;i++)if(r.MapBox[i].Contains(q)){map=i;return "row"+r.Index+"map"+i;}return "";}return "";}
  protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;float k=K;g.SmoothingMode=SmoothingMode.AntiAlias;g.Clear(Theme.Panel);if(head==null)return;int pad=(int)(20*k),line=(int)(20*k),icon=(int)(78*k);
   for(int i=0;i<rows.Count;i++){var r=rows[i];if(r.Tab!=tab)continue;var b=r.Box;b.Offset(0,headH-scroll);if(b.Bottom<headH||b.Top>Height)continue;
    if(r.Tab==3){PaintPath(g,r,b,k);continue;}
    if(r.Kind=="note"){Theme.Round(g,new RectangleF(b.X+.5f,b.Y+.5f,b.Width-1,b.Height-1),12*k,Color.FromArgb(58,40,14),Color.FromArgb(214,150,60),1.2f);SeasonArt.Draw(g,"warning",b.X+26*k,b.Y+b.Height/2f,20*k);for(int n=0;n<r.Lead.Count;n++)TextRenderer.DrawText(g,r.Lead[n],text,new Rectangle(b.X+(int)(48*k),b.Y+(int)(11*k)+n*line,b.Width-(int)(56*k),line),Color.FromArgb(255,222,170),Mid);continue;}
    if(r.Kind=="hint")TextRenderer.DrawText(g,r.Title,small,b,Theme.Muted,One);
    else if(r.Kind=="head")TextRenderer.DrawText(g,r.Title,bold,b,SeasonArt.Un,One);
    else if(r.Kind=="rule"){Theme.Round(g,new RectangleF(b.X+.5f,b.Y+.5f,b.Width-1,b.Height-1),12*k,r.Icon=="map"&&hotKey=="tile"?Theme.Hover:Theme.Card,r.Icon=="map"&&tabs[3].Length>0?Color.FromArgb(hotKey=="tile"?255:150,SeasonArt.Un):Theme.Border,1f);if(r.Icon=="map"&&tabs[3].Length>0)SeasonArt.Chevron(g,b.Right-16*k,b.Y+20*k,4.5f*k,SeasonArt.Un,1.8f*k);SeasonArt.Draw(g,r.Icon,b.X+icon/2f,b.Y+b.Height/2f,(r.Icon=="helmet"?46:38)*k);
     int x=b.X+icon,y=b.Y+(b.Height-(int)(27*k)-(r.Lead.Count+r.Rest.Count)*line)/2;TextRenderer.DrawText(g,r.Title,bold,new Rectangle(x,y,b.Right-x-(int)(8*k),(int)(24*k)),Theme.Ink,One);y+=(int)(27*k);
     foreach(var l in r.Lead){TextRenderer.DrawText(g,l,text,new Rectangle(x,y,b.Right-x,line),Color.FromArgb(214,222,240),Mid);y+=line;}foreach(var l in r.Rest){TextRenderer.DrawText(g,l,text,new Rectangle(x,y,b.Right-x,line),Theme.Muted,Mid);y+=line;}}
    else{bool on=Shown!=null&&Shown(r.Id);var box=new RectangleF(b.X+.5f,b.Y+2*k,b.Width-1,b.Height-6*k);Theme.Round(g,box,10*k,i==hot?Theme.Hover:Theme.Card,on?Theme.Accent:Theme.Border,1f);
     float sw=36*k,sh=20*k,sx=box.Right-14*k-sw,sy=box.Y+(box.Height-sh)/2;Theme.Round(g,new RectangleF(sx,sy,sw,sh),sh/2,on?Theme.Accent:Color.FromArgb(62,75,112),Color.Empty,0f);using(var knob=new SolidBrush(Color.White))g.FillEllipse(knob,on?sx+sw-sh+3*k:sx+3*k,sy+3*k,sh-6*k,sh-6*k);
     int left=(int)(box.X+14*k),right=(int)(sx-12*k),nw=Math.Min(right-left,TextRenderer.MeasureText(g,r.Title,text,new Size(int.MaxValue,int.MaxValue),Size1).Width+2);TextRenderer.DrawText(g,r.Title,text,new Rectangle(left,(int)box.Y,nw,(int)box.Height),Theme.Ink,One);
     int mx=left+nw+(int)(14*k);if(right-mx>50*k)TextRenderer.DrawText(g,r.Body,small,new Rectangle(mx,(int)box.Y,right-mx,(int)box.Height),Theme.Muted,One|TextFormatFlags.Right);}}
   // The header is drawn last: rows scroll away under it.
   using(var top=new LinearGradientBrush(new Rectangle(0,0,Width,(int)(56*k)+1),Color.FromArgb(28,58,136),Theme.Panel,90f))g.FillRectangle(top,0,0,Width,(int)(56*k));using(var fill=new SolidBrush(Theme.Panel))g.FillRectangle(fill,0,(int)(56*k),Width,headH-(int)(56*k)-(int)(4*k));
   SeasonArt.Draw(g,"helmet",pad+21*k,31*k,44*k);int hx=pad+(int)(52*k),hr=closeBox.X-(int)(10*k),dw=TextRenderer.MeasureText(g,dates,small,new Size(int.MaxValue,int.MaxValue),Size1).Width,tw=TextRenderer.MeasureText(g,title,head,new Size(int.MaxValue,int.MaxValue),Size1).Width+2;
   TextRenderer.DrawText(g,title,head,new Rectangle(hx,(int)(14*k),Math.Min(tw,hr-hx),(int)(32*k)),Theme.Ink,One);if(hx+tw+14*k+dw<hr)TextRenderer.DrawText(g,dates,small,new Rectangle(hx+tw+(int)(14*k),(int)(16*k),dw+2,(int)(32*k)),Color.FromArgb(190,206,238),Mid);
   if(closeHot)Theme.Round(g,closeBox,9*k,Theme.Hover,Theme.Hover,1f);using(var p=new Pen(Theme.Ink,1.7f*k){StartCap=LineCap.Round,EndCap=LineCap.Round}){float cx=closeBox.X+closeBox.Width/2f,cy=closeBox.Y+closeBox.Height/2f,m=5*k;g.DrawLine(p,cx-m,cy-m,cx+m,cy+m);g.DrawLine(p,cx+m,cy-m,cx-m,cy+m);}
   for(int i=0;i<4;i++){if(tabs[i].Length==0)continue;bool sel=i==tab;Theme.Round(g,tabBox[i],17*k,sel?Theme.Accent:i==hotTab?Theme.Hover:Theme.Card,sel?Theme.Accent:Theme.Border,1f);TextRenderer.DrawText(g,tabs[i],tabFont??text,tabBox[i],sel?Color.White:Color.FromArgb(200,210,232),Mid|TextFormatFlags.HorizontalCenter);}
   if(full>Height){float room=Height-headH-14*k,len=Math.Max(30*k,room*(Height-headH)/(full-headH)),at=headH+(room-len)*scroll/Math.Max(1,full-Height);Theme.Round(g,new RectangleF(Width-11*k,at,5*k,len),2.5f*k,Color.FromArgb(150,163,173,196),Color.Empty,0f);}
   using(var edge=new GraphicsPath()){var r=new RectangleF(.75f,.75f,Width-1.5f,Height-1.5f);float d=28*k;edge.AddArc(r.X,r.Y,d,d,180,90);edge.AddArc(r.Right-d,r.Y,d,d,270,90);edge.AddArc(r.Right-d,r.Bottom-d,d,d,0,90);edge.AddArc(r.X,r.Bottom-d,d,d,90,90);edge.CloseFigure();using(var pen=new Pen(Color.FromArgb(70,108,196),1.5f))g.DrawPath(pen,edge);}}
  int At(Point p){if(p.Y<headH)return -1;for(int i=0;i<rows.Count;i++)if(rows[i].Tab==tab&&rows[i].Kind=="quest"){var b=rows[i].Box;b.Offset(0,headH-scroll);if(b.Contains(p))return i;}return -1;}
  int TabAt(Point p){for(int i=0;i<4;i++)if(tabBox[i].Contains(p))return i;return -1;}
  protected override void OnMouseMove(MouseEventArgs e){base.OnMouseMove(e);int h=At(e.Location),t=TabAt(e.Location);bool c=closeBox.Contains(e.Location);Row row;int m;var key=PathAt(e.Location,out row,out m);if(h!=hot||t!=hotTab||c!=closeHot||key!=hotKey){hot=h;hotTab=t;closeHot=c;hotKey=key;Invalidate();}Cursor=h>=0||t>=0||c||key.Length>0?Cursors.Hand:Cursors.Default;}
  protected override void OnMouseEnter(EventArgs e){base.OnMouseEnter(e);if(full>Height)Focus();}
  protected override void OnMouseLeave(EventArgs e){base.OnMouseLeave(e);if(hot>=0||hotTab>=0||closeHot||hotKey.Length>0){hot=hotTab=-1;hotKey="";closeHot=false;Invalidate();}}
  protected override void OnMouseUp(MouseEventArgs e){base.OnMouseUp(e);if(e.Button!=MouseButtons.Left)return;if(closeBox.Contains(e.Location)){closeHot=false;var h=Closed;if(h!=null)h(this,EventArgs.Empty);return;}
   int t=TabAt(e.Location);if(t>=0){SetTab(t);return;}Row row;int m;var key=PathAt(e.Location,out row,out m);if(key=="tile"){hotKey="";SetTab(3);return;}if(key.Length>0){var pc=PathClicked;if(pc!=null)pc(this,new SeasonPathEventArgs{Row=row.Index,Map=m>=0?row.Maps[m].Key:"",Tick=m<0,On=!row.Done});return;}int i=At(e.Location);if(i>=0&&QuestClicked!=null){QuestClicked(this,new KeyLocationEventArgs(rows[i].Id,""));Invalidate();}}
  protected override void OnMouseWheel(MouseEventArgs e){int s=Math.Max(0,Math.Min(full-Height,scroll-Math.Sign(e.Delta)*(int)(60*K)));if(s!=scroll){scroll=s;hot=At(e.Location);Row row;int m;hotKey=PathAt(e.Location,out row,out m);Invalidate();}}
 }

 public partial class MapWindow{
  SeasonCard seasonCard;
  // From the helper's LoadMap with this mode's quest data. The banner opens the panel; the banner, ✕, Esc or a click on the map closes it.
  public void SetSeason(IDictionary season,bool seasonMode){string end=season!=null&&season.Contains("to")?Convert.ToString(season["to"]):"";
   bool on=end.Length>0&&string.CompareOrdinal(DateTime.UtcNow.ToString("yyyy-MM-dd",System.Globalization.CultureInfo.InvariantCulture),end)<=0;Canvas.SeasonLabel=on?I18n.Format("시즌 {0}",season["season"]):"";if(!on){CloseSeason();return;}
   int quests=((IEnumerable)season["quests"]).Cast<object>().Count();Canvas.SeasonName=Convert.ToString(season["name"]);Canvas.SeasonSub=I18n.Format("달라진 규칙 {0} · 새 퀘스트 {1}",((IEnumerable)season["rules"]).Cast<IDictionary>().Count(r=>seasonMode||Convert.ToString(r["mode"]).Length==0),quests);
   if(seasonCard==null){seasonCard=new SeasonCard{Visible=false,Shown=id=>Story.AddedQuests.Contains(id)&&!Story.HiddenQuests.Contains(id)};Canvas.Controls.Add(seasonCard);
    seasonCard.QuestClicked+=(s,e)=>{if(Story.AddedQuests.Contains(e.Id)&&!Story.HiddenQuests.Contains(e.Id)){Story.AddedQuests.Remove(e.Id);if(shownPin!=null&&(","+shownPin.Ref+",").IndexOf(","+e.Id+",",StringComparison.Ordinal)>=0){CloseCard();shownPin=null;}}else{Story.AddedQuests.Add(e.Id);Story.HiddenQuests.Remove(e.Id);}Story.Save();StoryUpdated();};
    seasonCard.PathDone=p=>{var m=Mode;try{return SeasonPath.Done(p,m,QuestLogs,Store);}catch{return new bool[((IEnumerable)p["rows"]).Cast<object>().Count()];}};
    seasonCard.PathClicked+=(s,e)=>{var p=seasonShown==null?null:seasonShown["path"] as IDictionary;if(p==null)return;if(e.Tick){SeasonPath.Tick(p,e.Row,e.On,Mode,QuestLogs,Store);StoryUpdated();return;}GoSeasonStep(((IEnumerable)p["rows"]).Cast<IDictionary>().ElementAt(e.Row),e.Map);};
    seasonCard.Closed+=delegate{CloseSeason();};seasonCard.TabChanged+=delegate{PlaceSeason();};Canvas.SeasonClicked+=delegate{if(!CloseSeason())OpenSeason();};
    Canvas.MouseDown+=(s,e)=>{if(!Canvas.SeasonBox.Contains(e.Location))CloseSeason();};Canvas.Resize+=delegate{if(Canvas.SeasonOpen)PlaceSeason();};VisibleChanged+=delegate{if(!Visible)CloseSeason();};}
   // A quest switched on reloads the map with the panel open: the same data, so its scroll and tab stay.
   if(!Canvas.SeasonOpen||!ReferenceEquals(season,seasonShown)){seasonShown=season;seasonCard.SetData(season,Canvas.SeasonLabel,seasonMode,Mode);}if(Canvas.SeasonOpen)PlaceSeason();}
  // A map pill of the path: that map, with the step's marks and its card.
  void GoSeasonStep(IDictionary row,string target){CloseSeason();var step=Convert.ToString(row["story"]);if(step.Length>0){CloseCard();shownPin=null;LocateStory(step);return;}
   var id=Convert.ToString(row["quest"]);if(id.Length==0)return;Story.AddedQuests.Add(id);Story.HiddenQuests.Remove(id);Story.ShowGeneral=true;Story.Save();
   if(target!=MapId){var h=ShareMapRequested;if(h!=null)h(this,new KeyLocationEventArgs(id,target));}else StoryUpdated();CloseCard();shownPin=null;ShowQuest(new Pin{Kind="quest",Ref=id});}
  IDictionary seasonShown;
  public SeasonCard Season{get{return seasonCard;}}
  public void OpenSeason(){if(seasonCard==null)return;CloseCard();Canvas.SeasonOpen=true;if(!Story.SeasonSeen){Story.SeasonSeen=true;Story.Save();}seasonCard.Reopen();PlaceSeason();seasonCard.Visible=true;seasonCard.BringToFront();Canvas.Invalidate();}
  public bool CloseSeason(){if(!Canvas.SeasonOpen)return false; /* not Visible: that reads false while the window is hidden, and the card came back with the next map */seasonCard.Visible=false;Canvas.SeasonOpen=false;if(Visible)Canvas.Focus();Canvas.Invalidate();return true;}
  void PlaceSeason(){float k=DeviceDpi/96f;var b=Canvas.SeasonBox;int bottom=(int)((b.IsEmpty?Canvas.Height-90*k:b.Bottom-38*k)-10*k),x=(int)(14*k);seasonCard.Fit(new Size(Canvas.Width-2*x,bottom-(int)(10*k)));seasonCard.Location=new Point(x,bottom-seasonCard.Height);}
 }
}
