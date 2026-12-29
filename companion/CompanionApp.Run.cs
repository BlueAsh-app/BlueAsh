using System;
using System.Collections.Generic;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Net.Http;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using System.Windows.Forms;
using ModeSwitchPrice;
using BlueAshUi;
using Windows.Media.Ocr;
namespace ModePulse {
 public sealed partial class CompanionApp {
  // A scroll bar, when a long translation needs one, in the dark system style instead of the white default.
  [System.Runtime.InteropServices.DllImport("uxtheme.dll",CharSet=System.Runtime.InteropServices.CharSet.Unicode)] static extern int SetWindowTheme(IntPtr h,string app,string id);
  static void DarkScroll(Control c){EventHandler set=delegate{try{SetWindowTheme(c.Handle,"DarkMode_Explorer",null);}catch{}};if(c.IsHandleCreated)set(c,EventArgs.Empty);else c.HandleCreated+=set;}
  // ---- layout: the pages are built in 96-DPI design units and scaled to the system DPI (k) before fitting ----
  // Rows retain their original gaps. Longer translations wrap and scroll at the native page size.
  void FitPage(Form f){
   var actions=f.Controls.Cast<Control>().Where(c=>c==closeMapBtn||c==saveMapBtn).ToList();var footer=new Panel{Dock=DockStyle.Bottom,Height=Px(56),Width=f.ClientSize.Width,BackColor=Theme.Panel};
   foreach(var c in actions){footer.Controls.Add(c);c.Top=Px(6);if(c.Left>=Px(400))c.Anchor=AnchorStyles.Top|AnchorStyles.Right;}
   var body=new Panel{Dock=DockStyle.Fill,Width=f.ClientSize.Width,BackColor=Theme.Panel,AutoScroll=true};
   foreach(var c in f.Controls.Cast<Control>().ToList()){body.Controls.Add(c);if(c.Right>=Px(660)){c.Width=Math.Max(Px(40),f.ClientSize.Width-Px(16)-c.Left);c.Anchor=AnchorStyles.Top|AnchorStyles.Left|AnchorStyles.Right;}}
   f.Controls.Add(body);f.Controls.Add(footer);body.BringToFront();DarkScroll(body);
   var rows=new List<List<Control>>();var rowTops=new List<int>();
   foreach(var c in body.Controls.Cast<Control>().OrderBy(c=>c.Top)){if(rows.Count==0||c.Top-rowTops[rowTops.Count-1]>Px(8)){rows.Add(new List<Control>{c});rowTops.Add(c.Top);}else rows[rows.Count-1].Add(c);}
   int shift=0,end=0,originalEnd=0;
   for(int i=0;i<rows.Count;i++){var row=rows[i];int oldEnd=row.Max(c=>c.Bottom);
    if(end!=0)shift=Math.Max(shift,end+Math.Max(Px(4),rowTops[i]-originalEnd)-rowTops[i]);
    foreach(var c in row){
     if(c is Label&&!string.IsNullOrEmpty(c.Text)){int h=TextRenderer.MeasureText(c.Text,c.Font,new Size(c.Width,0),TextFormatFlags.WordBreak).Height+Px(4);c.Height=Math.Max(c.Height,h);}
     // A button whose translation does not fit on one line shows it on two, split at the space nearest the middle (the
     // button's own word wrap split words), and grows to fit instead of cutting the text off.
     else if(c is Button&&!string.IsNullOrEmpty(c.Text)&&c.Text.IndexOf('\n')<0&&TextRenderer.MeasureText(c.Text,c.Font).Width>c.Width-Px(16)){
      int mid=c.Text.Length/2,cut=-1;for(int d=0;d<mid&&cut<0;d++){if(mid+d<c.Text.Length&&c.Text[mid+d]==' ')cut=mid+d;else if(c.Text[mid-d]==' ')cut=mid-d;}
      if(cut>0)c.Text=c.Text.Substring(0,cut)+"\n"+c.Text.Substring(cut+1);
      int h=TextRenderer.MeasureText(c.Text,c.Font,new Size(c.Width-Px(16),0),TextFormatFlags.WordBreak).Height+Px(18);c.Height=Math.Max(c.Height,h);}
     c.Top+=shift;}
    end=row.Max(c=>c.Bottom);originalEnd=oldEnd;
   }
   body.AutoScrollMinSize=new Size(0,end+Px(10));
  }
  // The notifications page uses two measured blocks instead of a status box that fills the unused height.
  // Control variables and event handlers stay the same, including the relay-free webhook route.
  Panel discordBody,discordActions;ThemeCard connectionCard,alertCard;bool notificationLayout;
  // 휴대폰 알림: a card with the phone and its state, a card with the alerts (a line each, the switch at its end), then the buttons
  // where every BlueAsh page has them.
  void FitNotifications(){
   discordForm.BackColor=Theme.Panel;
   discordBody=new Panel{Dock=DockStyle.Fill,BackColor=Theme.Panel,AutoScroll=true};
   connectionCard=new ThemeCard{BackColor=Theme.Card,Edge=Theme.Card,Radius=12};alertCard=new ThemeCard{BackColor=Theme.Card,Edge=Theme.Card,Radius=12};
   discordActions=new Panel{BackColor=Theme.Panel};var px=GraphicsUnit.Pixel;
   phoneArt=new PhoneArt{Message=T("게임이 곧 시작됩니다. 자리로 돌아오세요!"),Bold=UiFont.New(fontName,15*k,FontStyle.Bold,px),Small=UiFont.New(fontName,12.5f*k,FontStyle.Bold,px),Clock=UiFont.New(fontName,31*k,FontStyle.Bold,px)};
   phoneLabel.BigFont=UiFont.New(fontName,25*k,FontStyle.Bold,px);phoneLabel.Font=pageFont;phoneTitle.Visible=alertTitle.Visible=false;
   Action<ThemeSwitch,string,string> row=(c,head,text)=>{c.Heading=head;c.HeadingFont=sectionFont;c.Text=text;c.Font=hintFont;};var restock=restockCheck.Text.Split(new[]{" · "},2,StringSplitOptions.None);
   row(discordCheck,T("자리 비움 알림"),discordCheck.Text);row(restockCheck,restock[0],restock.Length>1?restock[1]:"");
   idleRow=new RowLabel{Heading=idleLabel.Text,HeadingFont=sectionFont,Font=hintFont};idleLabel.Visible=idleHint.Visible=false;ShowIdle();
   foreach(var c in new Control[]{phoneArt,phoneLabel,phoneBtn,phoneHelp,helpBtn,hookLabel,hook,discordStatus})connectionCard.Controls.Add(c);
   foreach(var c in new Control[]{discordCheck,restockCheck,idleRow,idleBox,serverHint})alertCard.Controls.Add(c);idleBox.BringToFront();
   foreach(var c in new Control[]{phoneHelp,hookLabel,discordStatus,serverHint,idleBox,idleValue})c.BackColor=Theme.Card;
   foreach(var c in new Control[]{testBtn,hideBtn,saveBtn}){discordActions.Controls.Add(c);c.Top=0;}
   foreach(var c in new Control[]{connectionCard,alertCard,discordActions})discordBody.Controls.Add(c);
   discordForm.Controls.Add(discordBody);DarkScroll(discordBody);
   alertCard.Paint+=(s,e)=>{using(var p=new Pen(Theme.Border))foreach(var y in new[]{discordCheck.Bottom,restockCheck.Bottom,idleRow.Bottom})e.Graphics.DrawLine(p,Px(20),y+Px(1),alertCard.Width-Px(20),y+Px(1));};
   discordForm.Resize+=delegate{LayoutNotifications();};discordBody.SizeChanged+=delegate{LayoutNotifications();};
   LayoutNotifications();
  }
  int TextHeight(Control c,int width,int minimum){
   return Math.Max(minimum,TextRenderer.MeasureText(c.Text,c.Font,new Size(width,0),TextFormatFlags.WordBreak|TextFormatFlags.NoPrefix).Height+Px(4));
  }
  void LayoutNotifications(){
   if(notificationLayout||discordBody==null)return;notificationLayout=true;var body=discordBody;
   try{
    body.SuspendLayout();int side=Px(28),w=Math.Max(Px(560),body.ClientSize.Width-2*side),art=Px(264),x=art+Px(8),inner=w-x-Px(28);
    // the phone on the left, what it says on the right
    connectionCard.SetBounds(side,side,w,Px(244));phoneArt.SetBounds(Px(6),0,art-Px(6),Px(243));
    phoneLabel.SetBounds(x,Px(18),inner,Px(62));
    if(webhookRoute){hookLabel.SetBounds(x,Px(92),inner,Px(24));hook.SetBounds(x,Px(118),inner,Px(30));helpBtn.SetBounds(x,Px(158),Px(224),Px(40));phoneHelp.Visible=false;}
    else{phoneHelp.SetBounds(x,Px(84),inner,Px(80));phoneBtn.SetBounds(x,Px(176),Math.Min(inner,Math.Max(Px(190),TextRenderer.MeasureText(phoneBtn.Text,phoneBtn.Font).Width+Px(40))),Px(42));}
    int sx=phoneBtn.Right+Px(16);if(webhookRoute)sx=helpBtn.Right+Px(16);discordStatus.SetBounds(sx,Px(webhookRoute?158:178),Math.Max(Px(60),x+inner-sx),Px(webhookRoute?40:56));
    DStatus(dText);if(phoneHelp.Tag==null)phoneHelp.Tag=phoneHelp.Text.Replace("\r","");phoneHelp.Text=KeyPanel.Wrap((string)phoneHelp.Tag,phoneHelp.Font,phoneHelp.Width-Px(6));
    int row=Px(64),y=Px(4);foreach(var c in new Control[]{discordCheck,restockCheck,idleRow}){c.SetBounds(Px(20),y,w-Px(40),row);y+=row+Px(2);}idleRow.Width=w-Px(40)-Px(150);idleBox.Location=new Point(w-Px(20)-idleBox.Width,idleRow.Top+(row-idleBox.Height)/2);
    int note=TextHeight(serverHint,w-Px(40),Px(24));serverHint.SetBounds(Px(20),y+Px(10),w-Px(40),note);y+=note+Px(16);alertCard.SetBounds(side,connectionCard.Bottom+Px(12),w,y);
    discordActions.SetBounds(side,Math.Max(alertCard.Bottom+Px(12),body.ClientSize.Height-Px(66)),w,Px(40));
    int testWidth=Math.Min(Px(280),Math.Max(Px(200),TextRenderer.MeasureText(testBtn.Text,testBtn.Font).Width+Px(24)));
    testBtn.SetBounds(0,0,testWidth,Px(40));saveBtn.SetBounds(w-Px(136),0,Px(136),Px(40));hideBtn.SetBounds(w-Px(268),0,Px(120),Px(40));
    body.AutoScrollMinSize=new Size(0,discordActions.Bottom+Px(12));
   }finally{body.ResumeLayout(true);notificationLayout=false;}
  }

  // ---- screenshots: new in-raid screenshots carry position and facing in their names ----
  sealed class PendingDelete{public string Path;public DateTime At,Until;}
  readonly List<PendingDelete> shotDeletes=new List<PendingDelete>();DateTime nextShotWatch=DateTime.MinValue,mapKeyAt=DateTime.MinValue;string raidPhase="";
  void ReadScreenshots(){
   var now=DateTime.UtcNow;bool watch=config.shotPos||shotOnMap.Checked;
   if(watch&&!ScreenshotPosition.Watching&&now>=nextShotWatch){nextShotWatch=now.AddSeconds(10);ScreenshotPosition.Watch(true);}
   string file;
   while((file=ScreenshotPosition.Next())!=null){
    // The map key is also the game's screenshot key ("지도 오픈 시 위치 갱신"), so the game saves one on every press,
    // menus and hideout included. Outside a raid such a screenshot is not wanted: remove it (PrintScreen ones stay).
    var pos=ScreenshotPosition.Parse(file);
    // An attach during a raid can leave phase unknown until the next log event. Keep actual coordinates.
    if((now-mapKeyAt).TotalSeconds<3&&raidPhase!="started"&&!(raidPhase=="unknown"&&pos!=null)){shotDeletes.Add(new PendingDelete{Path=file,At=now.AddSeconds(2),Until=now.AddSeconds(20)});continue;}
    if(pos==null||!config.shotPos||mapId.Length==0||raidPhase=="ended")continue;
    if(!string.IsNullOrEmpty(raidMap)&&raidPhase=="started"&&map.MapId!=raidMap){
     var target=CatalogRow(r=>S(r,"id")==raidMap);if(target==null)continue;
     map.Maps.SelectedItem=S(target,"displayName");if(map.MapId!=raidMap||mapId.Length==0)continue;
    }
    var id=map.MapId;var t=FandomMarkers.Transform(id,markerShipped);
    if(t==null||map.Canvas.MapImage==null){Status(T("이 지도는 스크린샷 위치 표시를 지원하지 않습니다 (탈출구 좌표가 부족한 지도)."));continue;}
    var c=map.Canvas;System.Collections.IDictionary level;var img=FandomMarkers.ToImage(id,markerShipped,pos[0],pos[1],pos[2],out level);c.MeX=(float)img[0];c.MeY=(float)img[1];
    c.MeFloor=level!=null&&level.Contains("floor")?T(Convert.ToString(level["floor"])):null;c.MePlace=level!=null&&level.Contains("place")?T(Convert.ToString(level["place"])):null;var outer=level!=null&&level.Contains("area")?FandomMarkers.ToImage(id,markerShipped,pos[0],pos[2]):null;c.MeGhost=outer!=null;if(outer!=null){c.MeGhostX=(float)outer[0];c.MeGhostY=(float)outer[1];}
    c.MeDirX=(float)((t[0]*pos[3]+t[1]*pos[4])*c.MapImage.Width);c.MeDirY=(float)((t[3]*pos[3]+t[4]*pos[4])*c.MapImage.Height);c.MeShown=true;shotAt=DateTime.UtcNow;if(c.PositionNote.Length==0||c.PositionNote[0]=='!'||map.Detached){var n=PositionNote(id);c.PositionNote=n.Length>0?n:DetachedNote();}c.Invalidate();map.SharePosition(c.MeX,c.MeY,c.MeDirX,c.MeDirY);
    Status(T("내 위치 표시 · ")+DateTime.Now.ToString("HH:mm:ss")+T(" 스크린샷 기준 · 지도 키로 확인하세요."));
    if(config.shotDelete)shotDeletes.Add(new PendingDelete{Path=file,At=now.AddSeconds(2),Until=now.AddSeconds(20)});
   }
   // The game may still be writing the PNG: delete a little later, retrying briefly.
   foreach(var d in shotDeletes.ToList()){if(now<d.At)continue;try{File.Delete(d.Path);if(!File.Exists(d.Path))shotDeletes.Remove(d);else throw new IOException();}catch{if(!File.Exists(d.Path)||now>d.Until)shotDeletes.Remove(d);else d.At=now.AddSeconds(1);}}
  }

  // ---- OCR: one WinRT operation chain at a time, polled alongside the map keys; no UI-thread waits ----
  OcrEngine engine,mapEngine;
  void InitOcr(){
   if(engine!=null)return;
   // Exit names are English in the game's list: English OCR reads them best, then Korean, then any installed language.
   foreach(var tag in new[]{"en","ko"}){if(engine!=null)break;engine=WinOcr.Engine(tag);}
   if(engine==null)engine=OcrEngine.TryCreateFromUserProfileLanguages();
   if(engine==null)throw new Exception(T("Windows 한국어 OCR 언어가 필요합니다."));
  }
  sealed class ExitRead{public Task<byte[]> Capture;public Task<OcrText> Recognize;public byte[] Png;public int Generation;public string Map;public DateTime Until;public bool Discard;}
  ExitRead exitRead;
  // The capture itself runs on a pool thread, so the map key is answered while the list is read.
  // Row by row (ExitList) once the recognizer is loaded; Windows OCR of the whole corner until then, and now and then when
  // no list is found by its layout (washed-out HDR pictures).
  Task<PaddleRec> exitOcr;DateTime exitOcrRetry=DateTime.MinValue;
  PaddleRec ExitOcr(){try{
   if(exitOcr!=null&&exitOcr.IsFaulted){exitOcr=null;exitOcrRetry=DateTime.UtcNow.AddMinutes(5);}
   if(exitOcr==null&&DateTime.UtcNow>=exitOcrRetry){var ini=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),"Battlestate Games","Escape from Tarkov","Settings","Game.ini");
    var model=OcrModels.ModelFor(GameLanguage.Api(ini))??"en_PP-OCRv5_mobile_rec";var from=OcrModels.Ready(store,model);if(string.IsNullOrEmpty(from))return null;exitOcr=PaddleRec.LoadAsync(from,model);}
   return exitOcr!=null&&exitOcr.Status==TaskStatus.RanToCompletion?exitOcr.Result:null;}catch{return null;}}
  sealed class ExitCheck{public Dictionary<int,string> Done=new Dictionary<int,string>(),Maybe=new Dictionary<int,string>();public Dictionary<int,ExitRow> Last=new Dictionary<int,ExitRow>();public Dictionary<int,int> Tries=new Dictionary<int,int>();public bool Seen;public int Count=-1,Same,Gone,Empty;public DateTime Since;}
  static int exitSettleMs=700; /* rows still slide in: done only when their number has not changed for this long */
  ExitCheck exitCheck=new ExitCheck();Task<ExitFrame> rowRead;int rowGeneration;string rowMap="";
  // Exits the game knows but the map's own markers lack (tarkov.dev), in the map's frame: shown only once the game lists them.
  // One that sits on a marker of another name is that exit (the wiki and the game name it differently).
  readonly List<Pin> extraShown=new List<Pin>();string extraMap="";
  List<Pin> ExtraExits(string side=null){var list=new List<Pin>();try{var data=FandomMarkers.Parsed(Quests.CachePath(store,CurrentMode()));if(data==null||!data.Contains("exits"))return list;var all=data["exits"] as System.Collections.IDictionary;var id=map.MapId;if(all==null||!all.Contains(id))return list;var role=(side??MapRole()).ToLowerInvariant();
   foreach(System.Collections.IDictionary e in (System.Collections.IEnumerable)all[id]){var faction=Convert.ToString(e["faction"]);if(faction!="shared"&&faction!=role)continue;var at=FandomMarkers.ToImage(id,markerShipped,Convert.ToDouble(e["x"]),Convert.ToDouble(e["y"]),Convert.ToDouble(e["z"]));if(at==null||at[0]<0||at[0]>1||at[1]<0||at[1]>1)continue;
    list.Add(new Pin{Name=Convert.ToString(e["name"]),Kind="exit",X=(float)at[0],Y=(float)at[1],Condition="",Count=Math.Max(1,e.Contains("euro")?Convert.ToInt32(e["euro"]):0)});}}catch{}return list;} /* Count: the fee in euros, 1 = none */
  // "Friend's Extract", a PvP Season modifier: one Scav exit more for the PMC in every raid. Which one is not documented anywhere, so
  // every Scav-only exit is a candidate (off until its switch under the map) until the game's own exit list names the open one.
  List<Pin> FriendExits(string id,string role){var list=new List<Pin>();if(role=="SCAV"||CurrentMode()!="pvp-season")return list;
   var mine=map.Canvas.Pins.Where(p=>p.Kind=="exit"&&!extraShown.Contains(p)).ToList();
   foreach(var p in FandomMarkers.Pins(id,"SCAV",markerCache,markerShipped).Where(p=>p.Kind=="exit").Concat(ExtraExits("SCAV"))){
    if(p.Name.Length==0||mine.Any(m=>m.Name==p.Name||SamePlace(m,p))||list.Any(m=>m.Name==p.Name||SamePlace(m,p))||OffMap(map.Canvas.MapImage as Bitmap,p))continue;
    p.Kind="scavexit";p.Count=1;p.Taxi=false;Line(p,T("시즌 특성 Friend's Extract를 고른 PMC만 쓸 수 있습니다"));Line(p,T("판마다 한 곳만 열립니다 · 게임의 탈출구 목록에서 확인되면 초록색으로 바뀝니다"));list.Add(p);}
   return list;}
  // The game listed one of them for this PMC: an exit like the others for the rest of the raid, whether the switch is on or not.
  void ShowFriend(){foreach(var p in map.Canvas.AllPins.Where(p=>p.Kind=="scavexit"&&map.Canvas.Available.Contains(p.Name)).ToList()){
    if(extraMap!=mapId){extraShown.Clear();extraMap=mapId;}if(extraShown.Any(x=>x.Name==p.Name))continue;
    var e=new Pin{Name=p.Name,Kind="exit",X=p.X,Y=p.Y,Condition=p.Condition,Tier="scav",Tag=T("특성")};extraShown.Add(e);map.Canvas.Pins.Add(e);}}
  static bool SamePlace(Pin a,Pin b){return Math.Abs(a.X-b.X)<.015&&Math.Abs(a.Y-b.Y)<.015;}
  // PvP Season: exits new this season are on the map from the start, the UN's cars replace the ones paid in roubles, and each exit
  // says what the season asks for (companion/season.json "exits"). Exits the player drew by hand are left alone.
  void SeasonExits(string id,string role){
   var mode=CurrentMode();if(mode!="pvp-season")return;var season=Quests.Season(store,mode);var all=season!=null&&season.Contains("exits")?season["exits"] as System.Collections.IDictionary:null;var rules=all!=null&&all.Contains(id)?all[id] as System.Collections.IDictionary:null;if(rules==null)return;
   Func<string,List<string>> of=n=>{var l=new List<string>();if(rules.Contains(n))foreach(var c in (System.Collections.IEnumerable)rules[n])l.Add(Convert.ToString(c));return l;};
   var exits=map.Canvas.Pins.Where(p=>p.Kind=="exit").ToList();foreach(var p in exits)if(TaxiMarker.IsTaxi(p))p.Condition=""; /* "~20,000 Roubles": no longer true */
   foreach(var e in ExtraExits()){var codes=of(e.Name);bool fresh=codes.Contains("new");int euro=e.Count;e.Count=1;if(codes.Count==0||role=="SCAV"&&!fresh)continue;
    var at=exits.FirstOrDefault(p=>p.Name==e.Name);if(at==null&&!fresh){at=exits.FirstOrDefault(p=>TaxiMarker.IsTaxi(p)==TaxiMarker.IsTaxi(e)&&SamePlace(p,e));if(at!=null)at.Name=e.Name;} /* the game's name now for an exit the map has under its old one */
    if(at==null){var under=exits.FirstOrDefault(p=>SamePlace(p,e));if(under!=null){Line(under,T("같은 자리: {0}",e.Name+string.Concat(codes.Where(c=>c!="new").Select(c=>" · "+SeasonText(c)))));continue;}if(OffMap(map.Canvas.MapImage as Bitmap,e))continue;at=e;exits.Add(e);map.Canvas.Pins.Add(e);}
    if(euro>1){Line(at,T("{0}유로 필요",euro));at.Tag=T("{0}유로",euro);}}
   foreach(var p in exits){var codes=of(p.Name);if(codes.Count==0||role=="SCAV"&&!codes.Contains("new"))continue;bool guide=false;
    foreach(var code in codes){var text=SeasonText(code);if(text.Length==0)continue;Line(p,text);if(code!="new"&&code!="?")guide=true;
     var part=code.Split(':');if(part[0]=="late"){int m=0;var n=part.Length>1?part[1]:"";p.OpensAbout=n.StartsWith("~");int.TryParse(n.TrimStart('~'),out m);p.Opens=m;}
     else{var tag=SeasonTag(part[0],part.Length>1?part[1]:"");if(tag.Length>0)p.Tag=p.Tag.Length>0?p.Tag+" · "+tag:tag;}}
    if(guide)Line(p,T("시즌 조건은 안내 자료 기준이라 실제와 다를 수 있습니다"));}
  }
  // The same, short, for the tag under the exit on the map.
  static string SeasonTag(string code,string n){switch(code){case "un":return T("UN 적대 불가");case "gps":return "GPS";case "solo":return T("혼자만");case "pack":return T("배낭 불가");case "end":return T("지구력 {0}",n);case "int":return T("지능 {0}",n);case "str":return T("근력 {0}",n);case "euro":return T("유로 요금");default:return "";}}
  static string SeasonText(string code){var part=code.Split(':');var n=part.Length>1?part[1]:"";switch(part[0]){
   case "new":return T("시즌 2에 새로 나온 탈출구");case "un":return T("UN군과 적대 상태면 이용할 수 없습니다");case "gps":return T("GPS 필요 (특수 슬롯에 넣어야 합니다)");
   case "solo":return T("혼자일 때만 이용할 수 있습니다");case "pack":return T("배낭을 메면 이용할 수 없습니다");case "late":return n.StartsWith("~")?T("시작하고 약 {0}분 뒤에 열립니다",n.Substring(1)):n.Length>0?T("시작하고 {0}분 뒤에 열립니다",n):T("시작하고 시간이 지나야 열립니다");
   case "end":return T("지구력 {0}레벨 필요",n);case "int":return T("지능 {0}레벨 필요",n);case "str":return T("근력 {0}레벨 필요",n);case "euro":return T("요금은 유로로 냅니다");case "?":return T("조건 미확인");default:return "";}}
  static void Line(Pin p,string text){p.Condition=p.Condition.Length>0?p.Condition+"\n"+text:text;}
  void ReadRows(IntPtr game,PaddleRec ocr){var skip=new HashSet<int>(exitCheck.Done.Keys);var pins=map.Canvas.AllPins.Where(p=>p.Kind=="exit"||p.Kind=="transit"||p.Kind=="scavexit").Concat(ExtraExits()).ToList();int screen=Desktop.Bounds(game).Height;
   rowGeneration=exitGeneration;rowMap=mapId;rowRead=Task.Run(()=>{using(var b=ExitList.Grab(game))return ExitList.Read(b,screen,ocr,skip,pins);});}
  void PollRowRead(){
   var t=rowRead;if(t==null||!t.IsCompleted)return;rowRead=null;
   if(rowGeneration!=exitGeneration||rowMap!=mapId||!mapsOn||(map.Visible&&!map.Detached))return;
   if(t.IsFaulted){autoExits=null;captures=0;Status(Message(t.Exception));return;}
   ApplyExitFrame(t.Result);}
  void ApplyExitFrame(ExitFrame f){
   var c=exitCheck;if(!f.Seen){c.Empty++;if(c.Seen&&++c.Gone>=3)EndExitCheck();return;}
   c.Seen=true;c.Gone=0;
   // The list slides in, and a transit zone shows a list of its own: rows read from another list are read again.
   if(f.Count!=c.Count){bool first=c.Count<0;c.Same=0;c.Since=DateTime.UtcNow;c.Count=f.Count;if(!first){c.Done.Clear();c.Maybe.Clear();c.Tries.Clear();c.Last.Clear();}}else c.Same++;
   foreach(var r in f.Rows){c.Last[r.Index]=r;int n;c.Tries.TryGetValue(r.Index,out n);c.Tries[r.Index]=n+1;}
   if(CheckRole(c.Last.Values.Select(r=>r.Text).ToList())){c.Done.Clear();c.Maybe.Clear();c.Tries.Clear();return;}
   var own=map.Canvas.AllPins.Where(p=>p.Kind=="exit"||p.Kind=="transit").ToList();List<Pin> extra=null;
   foreach(var r in f.Rows){if(!ExitList.Real(r))continue;var hit=ExitMatch.Match(new[]{r.Text},own);
    if(hit.Count==0&&!r.Red){if(extra==null)extra=ExtraExits();hit=ExitMatch.Match(new[]{r.Text},extra);if(hit.Count>0)hit=new List<string>{ShowExtra(extra.First(p=>p.Name==hit[0]),own)};}
    if(hit.Count==0&&!r.Red)hit=ExitMatch.Match(new[]{r.Text},map.Canvas.AllPins.Where(p=>p.Kind=="scavexit"));
    if(hit.Count==0)continue;var name=hit[0];string before;bool sure=(r.Red||ExitList.Exact(r.Text,name))&&r.Confidence>=.8;
    if(sure||c.Maybe.TryGetValue(r.Index,out before)&&before==name){c.Done[r.Index]=name;if(r.Unsure)map.Canvas.Unsure.Add(name);else map.Canvas.Unsure.Remove(name);if(!map.Canvas.Available.Contains(name))map.Canvas.Available.Add(name);}else c.Maybe[r.Index]=name;}
   ShowFriend();RememberExits(f.Rows.Select(r=>r.Text));UpdateTaxiStates(f.Taxi);
   if(c.Count>=3&&c.Same>=1&&(DateTime.UtcNow-c.Since).TotalMilliseconds>=exitSettleMs&&!c.Last.Values.Any(r=>r.Index<c.Count&&Open(c,r)))EndExitCheck();
   map.Canvas.ExitsPartial=autoExits!=null||captures>0;map.Canvas.Invalidate();
   map.State.Text=T("확인된 탈출구: ")+string.Join(", ",map.Canvas.Available.Select(n=>map.Canvas.Unsure.Contains(n)?n+" (?)":n));Status(map.State.Text);}
  // Still worth another look: an exit row without a match that was not read clearly (a clear name the map lacks is settled), a transit row up to three times.
  static bool Open(ExitCheck c,ExitRow r){if(c.Done.ContainsKey(r.Index)||!ExitList.Real(r))return false;return r.Red?c.Tries[r.Index]<3:c.Maybe.ContainsKey(r.Index)||r.Confidence<.85||c.Tries[r.Index]<3;}
  // The list was read (or closed): with every exit row settled the map shows exactly what the game lists; otherwise the exits not
  // read stay in their normal colour instead of grey.
  void EndExitCheck(){
   autoExits=null;captures=0;var c=exitCheck;if(!c.Seen)return;bool partial=!c.Last.Values.Any(r=>!r.Red&&ExitList.Real(r)) /* only a transit zone's own line was on screen */||c.Last.Values.Any(r=>r.Index<c.Count&&!r.Red&&ExitList.Real(r)&&!c.Done.ContainsKey(r.Index)&&(c.Maybe.ContainsKey(r.Index)||r.Confidence<.85));
   if(!partial&&c.Count>=3&&c.Done.Count>0){var now=new HashSet<string>(c.Done.Values);foreach(var n in map.Canvas.Available.ToList())if(!now.Contains(n))map.Canvas.Available.Remove(n);foreach(var s in map.Canvas.TaxiStates)if(s.Value==TaxiState.Gone)map.Canvas.Available.Remove(s.Key);}
   map.Canvas.ExitsPartial=partial;map.Canvas.Invalidate();}
  string ShowExtra(Pin p,List<Pin> own){
   var near=own.Where(o=>o.Kind=="exit").OrderBy(o=>(o.X-p.X)*(o.X-p.X)+(o.Y-p.Y)*(o.Y-p.Y)).FirstOrDefault();if(near!=null&&SamePlace(near,p))return near.Name;
   if(extraMap!=mapId){extraShown.Clear();extraMap=mapId;}if(!extraShown.Any(x=>x.Name==p.Name)){extraShown.Add(p);map.Canvas.Pins.Add(p);own.Add(p);}return p.Name;}
  void ReadExits(IntPtr game){
   var ocr=ExitOcr();if(ocr!=null&&(exitCheck.Seen||exitCheck.Empty<8||exitCheck.Empty%4!=0)){ReadRows(game,ocr);return;}exitCheck.Empty++;
   InitOcr();exitRead=new ExitRead{Capture=Desktop.ExitListPngAsync(game),Generation=exitGeneration,Map=mapId,Until=DateTime.UtcNow.AddSeconds(8)};
  }
  void PollExitRead(){
   var job=exitRead;if(job==null)return;var task=job.Recognize!=null?(Task)job.Recognize:job.Capture;
   if(!task.IsCompleted){
    if(!job.Discard&&DateTime.UtcNow>job.Until){job.Discard=true;Status(T("OCR 처리 시간 초과"));}
    return;
   }
   // A frame taken while the map window opened may show the map instead of the list: dropped.
   if(job.Discard||job.Generation!=exitGeneration||job.Map!=mapId||!mapsOn||(job.Recognize==null&&map.Visible&&!map.Detached)){exitRead=null;return;}
   try{
    if(job.Recognize==null){job.Png=job.Capture.GetAwaiter().GetResult();var png=job.Png;var e=engine;job.Recognize=Task.Run(()=>WinOcr.Read(e,png));return;}
    var result=job.Recognize.GetAwaiter().GetResult();var evidence=TaxiObservations(result,job.Png);exitRead=null;
    ApplyExitLines(result.Lines.Select(l=>l.Text).ToList(),evidence);
   }catch(Exception ex){exitRead=null;captures=0;autoExits=null;Status(Message(ex));}
  }
  static string Message(Exception ex){var a=ex as AggregateException;if(a!=null&&a.InnerException!=null)ex=a.InnerException;return ex.Message;}
  Dictionary<string,string> TaxiObservations(OcrText result,byte[] png){return map==null?new Dictionary<string,string>():TaxiRead.Observe(result,png,map.Canvas.AllPins);}
  void UpdateTaxiStates(Dictionary<string,string> observations){taxiLastFrame=TaxiRead.Update(map.Canvas.TaxiStates,map.Canvas.Available,map.Canvas.AllPins,observations,taxiLastFrame);}
  HashSet<string> otherRoleFrame;
  void ClearExitEvidence(){lastFrame.Clear();otherRoleFrame=null;exitCheck=new ExitCheck();}
  void ApplyExitLines(List<string> lines,Dictionary<string,string> taxiEvidence){
   bool swapped=CheckRole(lines);var hits=ExitMatch.Match(lines,map.Canvas.AllPins.Where(p=>p.Kind=="exit"||p.Kind=="transit"||p.Kind=="scavexit"));if(swapped)lastFrame=new HashSet<string>(hits);
   ApplyExitHits(lines,hits,taxiEvidence);}
  // PMC or Scav, when the raid log did not say: true when the map changed sides.
  bool CheckRole(List<string> lines){
   // Never override a role from the raid log. Infer an unknown side only from two independent frames.
   var previous=otherRoleFrame;otherRoleFrame=null;
   if(mapId.Length>0&&!raidRoleKnown){var id=map.MapId;var cur=MapRole();var other=cur=="SCAV"?"PMC":"SCAV";
    if(catalog.Any(r=>S(r,"id")==id&&S(r,"role")==other)){
     var alt=ExitMatch.Match(lines,FandomMarkers.Pins(id,other,markerCache,markerShipped).Where(p=>p.Kind=="exit"));
     var now1=ExitMatch.Match(lines,map.Canvas.AllPins.Where(p=>p.Kind=="exit"));
     if(alt.Count>=2&&alt.Count>now1.Count+1){
      if(previous!=null&&alt.Count(n=>previous.Contains(n))>=2){
       map.Role.SelectedItem=other;return true;
      }else otherRoleFrame=new HashSet<string>(alt);
     }
    }}
   return false;}
  void ApplyExitHits(List<string> lines,List<string> hits,Dictionary<string,string> taxiEvidence){
   RememberExits(lines);
   // Shown once a name is read in two frames of the same check (any two of them: a misread frame in between no longer
   // resets it); a new check (exit key, raid start) starts over.
   int known=map.Canvas.Available.Count;ExitMatch.Confirm(lastFrame,hits,map.Canvas.Available);ShowFriend();UpdateTaxiStates(taxiEvidence);map.Canvas.Invalidate();
   // the raid-start check stops once two reads in a row add nothing to what is shown (each read is a capture + OCR while the game renders)
   if(autoExits!=null){if(known>0&&map.Canvas.Available.Count==known){if(++autoQuiet>=2)autoExits=null;}else autoQuiet=0;}
   map.State.Text=T("확인된 탈출구: ")+string.Join(", ",map.Canvas.Available);
   Status(T("탈출구 OCR 읽음: ")+string.Join(" / ",lines)+T("\r\n등록 좌표와 일치한 이름만 2회 확인 후 표시합니다."));
  }

  // ---- map key: check only on a map-key request with a visible game cursor (the flea market / item search screens
  // take the key); gameplay and closing the map stay immediate ----
  void InitMapOcr(){
   InitOcr();if(mapEngine!=null)return;
   var ini=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),"Battlestate Games","Escape from Tarkov","Settings","Game.ini");
   mapEngine=WinOcr.Engine(GameLanguage.OcrTag(GameLanguage.Api(ini)))??engine;
  }
  sealed class MapRead{public IntPtr Game;public Bitmap Image;public int Nav;public Task<OcrText> Task;public bool Discard;public DateTime Until;}
  MapRead mapRead;
  void DisposeMapRead(MapRead job){if(job.Image!=null)job.Image.Dispose();}
  [System.Runtime.InteropServices.DllImport("user32.dll",CharSet=System.Runtime.InteropServices.CharSet.Unicode)] static extern IntPtr FindWindow(string cls,string title);
  [System.Runtime.InteropServices.DllImport("user32.dll")] static extern bool PostMessage(IntPtr h,int msg,IntPtr w,IntPtr l);
  // Graphics.ini "FullScreenMode": 0 = true fullscreen (no window can appear over the game), 1 borderless, 2 windowed.
  static bool TarkovFullscreen(){try{var f=System.IO.Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),@"Battlestate Games\Escape from Tarkov\Settings\Graphics.ini");
   if(!File.Exists(f))return false;string text;using(var s=new FileStream(f,FileMode.Open,FileAccess.Read,FileShare.ReadWrite))using(var r=new StreamReader(s))text=r.ReadToEnd();
   var m=Regex.Match(text,@"""FullScreenMode""\s*:\s*(\d+)");return m.Success&&m.Groups[1].Value=="0";}catch{return false;}}
  // The last few map key presses and what came of them (map-key.txt), for the diagnostics of "the map does not open" reports.
  readonly List<string> mapNotes=new List<string>();
  void MapNote(string what){mapNotes.Add(DateTime.Now.ToString("HH:mm:ss",CultureInfo.InvariantCulture)+" "+what);if(mapNotes.Count>6)mapNotes.RemoveAt(0);try{File.WriteAllLines(Path.Combine(store,"map-key.txt"),mapNotes.ToArray());}catch{}}
  void OpenMap(IntPtr game,string why){LoadMap();map.ShowOver(game);MapNote("opened ("+why+") · "+(map.Canvas.Visible?mapId:"no map picture yet")+(map.Detached?" · separate window at "+map.Bounds:""));}
  void RequestMapOpen(IntPtr game){
   if(map.Visible){if(!map.Detached)map.HideMap();return;}
   map.Canvas.FullscreenWarn=TarkovFullscreen();map.Canvas.FullscreenAuto=Reg("TarkovBorderless")!="0";
   if(mapRead!=null){mapRead.Discard=true;MapNote("cancelled: pressed again while the screen was being checked");return;}
   if(raidPhase=="started"&&!ClickTrigger.CursorShown()){OpenMap(game,"raid");return;}
   Bitmap frame=null;
   try{
    InitMapOcr();frame=Desktop.Grab(game);var job=new MapRead{Game=game,Until=DateTime.UtcNow.AddSeconds(2)};
    try{
     int w,h;var px=Desktop.Sample(frame,1600,out w,out h);var bars=Core.TitleBars(px,w,h,0).Select(b=>new Rectangle(b.X,b.Y,b.W,b.H)).ToArray();
     int nav;job.Image=MapSearch.Sheet(frame,bars,out nav);job.Nav=nav;byte[] bytes;
     using(var memory=new MemoryStream()){job.Image.Save(memory,System.Drawing.Imaging.ImageFormat.Png);bytes=memory.ToArray();}
     var e=mapEngine;job.Task=Task.Run(()=>WinOcr.Read(e,bytes));mapRead=job;
    }catch{DisposeMapRead(job);throw;}
   // The check only keeps a letter typed into a search box from opening the map. No text recognition on this Windows, or a failed
   // capture: the map opens (it used to stay closed without a word).
   }catch(Exception ex){Status(Message(ex));OpenMap(game,"screen not checked: "+ex.Message);}finally{if(frame!=null)frame.Dispose();}
  }
  void PollMapRead(IntPtr foreground){
   var job=mapRead;if(job==null)return;
   if(!mapsOn||foreground!=job.Game||map.Visible)job.Discard=true;
   if(!job.Discard&&!job.Task.IsCompleted&&DateTime.UtcNow>job.Until){job.Discard=true;OpenMap(foreground,"screen check took too long");} /* a PC at full load: open rather than nothing */
   if(!job.Task.IsCompleted)return;
   mapRead=null;
   try{
    if(job.Discard)return;
    var result=job.Task.GetAwaiter().GetResult();var text=new List<string>();var boxes=new List<RectangleF>();
    foreach(var line in result.Lines)foreach(var word in line.Words){text.Add(word.Text);boxes.Add(word.Box);}
    bool blocked=MapSearch.Blocked(job.Image,job.Nav,text.ToArray(),boxes.ToArray());
    if(blocked)MapNote("not opened: a search box is on the screen");
    else if(mapsOn&&!map.Visible&&foreground==job.Game&&foreground!=IntPtr.Zero)OpenMap(foreground,"menu");
   }catch(Exception ex){Status(Message(ex));if(!job.Discard&&!map.Visible&&foreground!=IntPtr.Zero)OpenMap(foreground,"screen check failed: "+ex.Message);}finally{DisposeMapRead(job);}
  }
 }
 // Vehicle (taxi) extracts: the car row in the exit list read for its identifier colour and countdown.
 public static class TaxiRead {
  // Match the car name first, then inspect that row's identifier colour and countdown only.
  public static Dictionary<string,string> Observe(OcrText result,byte[] png,IEnumerable<Pin> pins){
   var observations=new Dictionary<string,string>();if(png==null)return observations;
   var taxi=pins.Where(p=>TaxiMarker.IsTaxi(p)).ToList();if(taxi.Count==0)return observations;
   foreach(var line in result.Lines){
    if(line.Words.Count==0)continue;var names=ExitMatch.Match(new[]{line.Text},taxi);if(names.Count==0)continue;
    var r=line.Words[0].Box;bool identifier=Regex.IsMatch(line.Words[0].Text,@"\d{1,2}$");var colour=TaxiVision.Colour(png,r,identifier);var band=new List<string>();
    foreach(var other in result.Lines)foreach(var word in other.Words){var b=word.Box;if(Math.Abs((b.Y+b.Height/2)-(r.Y+r.Height/2))<=Math.Max(r.Height,b.Height)*0.6)band.Add(word.Text);}
    bool countdown=TaxiVision.Countdown(string.Join(" ",band));
    var state=colour=="red"?"Gone":colour=="green"&&countdown?"Using":colour=="white"?"Normal":"Unknown";
    foreach(var name in names){string was;if(observations.TryGetValue(name,out was)&&was!=state)observations[name]="Unknown";else observations[name]=state;}
   }
   return observations;
  }
  // A state is taken after two equal reads in a row; returns this frame as the next "last".
  public static Dictionary<string,string> Update(IDictionary<string,TaxiState> states,ICollection<string> available,IEnumerable<Pin> pins,Dictionary<string,string> observations,Dictionary<string,string> last){
   foreach(var p in observations){
    if(!pins.Any(x=>x.Name==p.Key&&TaxiMarker.IsTaxi(x)))continue;
    var state=(TaxiState)Enum.Parse(typeof(TaxiState),p.Value);string was;
    if(state!=TaxiState.Unknown&&last!=null&&last.TryGetValue(p.Key,out was)&&was==p.Value){
     TaxiState now;if(!states.TryGetValue(p.Key,out now)||now!=TaxiState.Gone)states[p.Key]=state;}
   }
   // Departure is terminal for this raid; a failed read or white/green false match cannot resurrect a car.
   foreach(var p in states)if(p.Value==TaxiState.Gone)available.Remove(p.Key);
   return observations;
  }
 }
 // Windows OCR without PowerShell's reflection: WinRT async operations bridged to tasks (no System.Runtime.WindowsRuntime
 // facade, so only the system's own WinMetadata is needed to build). Results are copied out as plain text and boxes.
 public sealed class OcrWord{public string Text;public RectangleF Box;}
 public sealed class OcrLine{public string Text;public List<OcrWord> Words=new List<OcrWord>();}
 public sealed class OcrText{public string Text="";public List<OcrLine> Lines=new List<OcrLine>();}
 public static class WinOcr {
  public static Task<T> Run<T>(Windows.Foundation.IAsyncOperation<T> op){
   var t=new TaskCompletionSource<T>();
   op.Completed=delegate(Windows.Foundation.IAsyncOperation<T> o,Windows.Foundation.AsyncStatus s){
    try{if(s==Windows.Foundation.AsyncStatus.Completed)t.TrySetResult(o.GetResults());else if(s==Windows.Foundation.AsyncStatus.Canceled)t.TrySetCanceled();else t.TrySetException(o.ErrorCode??new Exception("OCR"));}catch(Exception ex){t.TrySetException(ex);}};
   return t.Task;
  }
  public static OcrEngine Engine(string tag){
   if(string.IsNullOrEmpty(tag))return null;
   foreach(var l in OcrEngine.AvailableRecognizerLanguages)if(l.LanguageTag==tag||l.LanguageTag.StartsWith(tag+"-"))return OcrEngine.TryCreateFromLanguage(l);
   return null;
  }
  public static async Task<OcrText> Read(OcrEngine engine,byte[] png){
   using(var stream=new Windows.Storage.Streams.InMemoryRandomAccessStream()){
    using(var writer=new Windows.Storage.Streams.DataWriter(stream)){writer.WriteBytes(png);await Run(writer.StoreAsync());writer.DetachStream();}
    stream.Seek(0);var decoder=await Run(Windows.Graphics.Imaging.BitmapDecoder.CreateAsync(stream));
    using(var bitmap=await Run(decoder.GetSoftwareBitmapAsync())){
     var r=await Run(engine.RecognizeAsync(bitmap));var o=new OcrText{Text=r.Text??""};
     foreach(var line in r.Lines){var l=new OcrLine{Text=line.Text??""};foreach(var w in line.Words){var b=w.BoundingRect;l.Words.Add(new OcrWord{Text=w.Text??"",Box=new RectangleF((float)b.X,(float)b.Y,(float)b.Width,(float)b.Height)});}o.Lines.Add(l);}
     return o;
    }
   }
  }
  // Synchronous read for a worker loop that keeps pumping its windows meanwhile (the price helper).
  public static OcrText ReadPumping(OcrEngine engine,byte[] png,Action pump,int timeoutSeconds){
   var task=Task.Run(()=>Read(engine,png));var watch=System.Diagnostics.Stopwatch.StartNew();
   while(!task.IsCompleted){pump();System.Threading.Thread.Sleep(5);if(watch.Elapsed.TotalSeconds>timeoutSeconds)throw new Exception(Language.T("처리 시간 초과"));}
   return task.GetAwaiter().GetResult();
  }
 }
}
