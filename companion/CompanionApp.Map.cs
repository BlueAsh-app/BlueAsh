using System;
using System.Collections;
using System.Collections.Generic;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;
using Microsoft.Win32;
using ModeSwitchPrice;
using BlueAshUi;
namespace ModePulse {
 public sealed partial class CompanionApp {
  // mapId is the view key (e.g. bigmap_PMC_wiki). Use map.MapId for game coordinates and exits.
  MapWindow map;string mapId="";string questLogs="",markerShipped,markerCache,seenPath,mode="";
  Dictionary<string,string[]> seenExits=new Dictionary<string,string[]>();object extracts;
  HashSet<string> lastFrame=new HashSet<string>();Dictionary<string,string> taxiLastFrame=new Dictionary<string,string>();
  DateTime pendingAt=DateTime.MaxValue;int captures=0;bool ocrBlocked;int exitGeneration=0;ExitSchedule autoExits;int autoQuiet;string autoExitKey="";

  void SavePins(){
   var b=new StringBuilder("{");bool first=true;
   foreach(var p in pins){if(!first)b.Append(',');first=false;b.Append(Json.Write(p.Key)).Append(':').Append(Json.Write(p.Value.ToArray()));}
   File.WriteAllText(pinsPath,b.Append('}').ToString(),new UTF8Encoding(true));
  }
  List<Dictionary<string,object>> PinsFor(string key){List<Dictionary<string,object>> l;return pins.TryGetValue(key,out l)?l:new List<Dictionary<string,object>>();}
  // Name suggestions: names seen in the in-game list first, then tarkov.dev's exits for this side and transits (with conditions).
  void SetSuggestions(string id,string role){
   var names=new List<string>();var conds=new List<string>();string[] seen;
   if(seenExits.TryGetValue(id+"_"+role,out seen))foreach(var n in seen)if(!string.IsNullOrEmpty(n)){names.Add(n);conds.Add("");}
   var m=Json.Get(extracts,id);
   if(m!=null){var want=role=="SCAV"?"scav":"pmc";
    foreach(var e in Json.List(Json.Get(m,"extracts"))){var f=Json.Str(Json.Get(e,"faction"));if(string.Equals(f,want,StringComparison.OrdinalIgnoreCase)||string.Equals(f,"shared",StringComparison.OrdinalIgnoreCase)){names.Add(Json.Str(Json.Get(e,"name")));conds.Add(Json.Bool(Json.Get(e,"switch"),false)?T("스위치 작동 필요"):"");}}
    foreach(var t in Json.List(Json.Get(m,"transits"))){var ko=Json.Str(Json.Get(t,"ko"));if(ko.Length>0){names.Add(ko);conds.Add(Json.Str(Json.Get(t,"conditions")));}}}
   map.SetSuggestions(names.ToArray(),conds.ToArray());
  }
  void RememberExits(IEnumerable<string> lines){
   if(mapId.Length==0)return;var list=new List<string>();string[] old;if(seenExits.TryGetValue(mapId,out old))foreach(var n in old)if(!string.IsNullOrEmpty(n))list.Add(n);
   bool changed=false;foreach(var l in lines){var t=(l??"").Trim();if(t.Length>=3&&Regex.IsMatch(t,"[A-Za-z가-힣]{2}")&&!list.Contains(t)){list.Add(t);changed=true;}}
   if(changed){while(list.Count>60)list.RemoveAt(0);seenExits[mapId]=list.ToArray();try{File.WriteAllText(seenPath,Json.Write(seenExits),new UTF8Encoding(true));}catch{}}
  }
  Dictionary<string,object> CatalogRow(Func<Dictionary<string,object>,bool> pick){foreach(var r in catalog)if(pick(r))return r;return null;}
  string MapRole(){return Convert.ToString(map.Role.SelectedItem)??"";}
  string MapName(){return Convert.ToString(map.Maps.SelectedItem)??"";}
  /* the wiki page title is the quest's English name: .../wiki/Shooting_Cans -> Shooting Cans */
  static string EnglishName(string wiki){int i=wiki.LastIndexOf("/wiki/",StringComparison.Ordinal);if(i<0)return "";var t=wiki.Substring(i+6);int h=t.IndexOf('#');if(h>=0)t=t.Substring(0,h);try{t=Uri.UnescapeDataString(t);}catch{}return t.Replace('_',' ').Trim();}
  string CurrentMode(){try{mode=Quests.CurrentMode(questLogs);}catch{}return mode;}

  // A quest mark without the quests the player hid (Story.HiddenQuests); gone when all of its quests are hidden.
  static bool Shown(Pin p){if(p.Kind!="quest"||Story.HiddenQuests.Count==0||string.IsNullOrEmpty(p.Ref))return true;
   var keep=p.Ref.Split(',').Where(q=>!Story.HiddenQuests.Contains(q)).ToArray();if(keep.Length==0)return false;p.Ref=string.Join(",",keep);return true;}
  // "3개 중 1개" for quests that shut each other out, "이벤트 퀘스트" for event quests; first in the row, so they are never cut off.
  string Tags(IDictionary data,string q){try{var root=FandomMarkers.Parsed(Quests.CachePath(store,CurrentMode()));int n=root==null?0:Quests.Group(root["quests"] as IDictionary,q).Count;return string.Join(" · ",new[]{Quests.IsEvent(data)?T("이벤트 퀘스트"):"",n>1?T("{0}개 중 1개",n):""}.Where(x=>x.Length>0));}catch{return "";}}
  // One row per active quest with work on this map: its trader and how many marks it has here (or why it has none).
  // Ticked objectives leave the map but the quest stays listed ("완료 1/3", "이 맵 목표 모두 완료"); hand-added quests always list.
  List<KeyPanel.QuestRow> QuestRows(string mapId,List<Pin> pins,List<Pin> side){var rows=new List<KeyPanel.QuestRow>();var seen=new Dictionary<string,KeyPanel.QuestRow>();var marks=new Dictionary<string,int>();
   foreach(var p in pins)foreach(var q in p.Ref.Split(','))if(q.Length>0){int n;marks.TryGetValue(q,out n);marks[q]=n+1;}
   Action<string,string> add=(q,why)=>{if(seen.ContainsKey(q))return;string trader="";IDictionary data=null;try{data=Quests.Quest(questLogs,store,q,out trader);}catch{}if(data==null)return;
    var here=new HashSet<string>();if(data.Contains("places"))foreach(IDictionary pl in (IEnumerable)data["places"])if(FandomMarkers.CanonicalMapId(Convert.ToString(pl["map"]))==mapId)here.Add(Convert.ToString(pl["text"]));
    int done=here.Count(t=>Story.DoneSteps.Contains(Story.StepKey(q,t)));int left;marks.TryGetValue(q,out left);bool added=Story.AddedQuests.Contains(q);
    bool away=why==null&&left==0&&here.Count==0;if(why==null)why=here.Count>0&&done==here.Count?T("이 맵 목표 모두 완료"):left>0?T("이 맵 목표 {0}곳",left)+(done>0?" · "+T("완료 {0}/{1}",done,here.Count):""):added?T("이 맵 목표 없음"):"";
    var r=new KeyPanel.QuestRow{Id=q,Trader=data.Contains("trader")?Convert.ToString(data["trader"]):"",Name=Convert.ToString(data["name"]),Sub=string.Join(" · ",new[]{Tags(data,q),trader,why,added?T("직접 추가"):""}.Where(x=>!string.IsNullOrEmpty(x))),Hidden=Story.HiddenQuests.Contains(q),Added=added,Away=away};seen[q]=r;rows.Add(r);};
   foreach(var m in marks)add(m.Key,null);foreach(var p in side)add(p.Ref,p.Condition);
   // Quests whose every objective here is ticked have no mark left: still listed, so the tick can be undone on the card.
   try{var mode=CurrentMode();foreach(var q in Quests.Tracked(questLogs,mode)){if(seen.ContainsKey(q))continue;string tr;var d=Quests.Quest(questLogs,store,q,out tr);if(d==null)continue;
    int n=0,ticked=0;if(d.Contains("places"))foreach(IDictionary pl in (IEnumerable)d["places"])if(FandomMarkers.CanonicalMapId(Convert.ToString(pl["map"]))==mapId){n++;if(Story.DoneSteps.Contains(Story.StepKey(q,Convert.ToString(pl["text"]))))ticked++;}
    if(n>0&&ticked==n||Story.AddedQuests.Contains(q))add(q,null);}}catch{}
   return rows;}
  void LoadMap(){
   var rows=catalog.Where(r=>S(r,"displayName")==MapName()&&S(r,"role")==MapRole()).ToList();
   if(rows.Count!=1){map.Canvas.Visible=false;map.Canvas.OffPins=new List<Pin>();map.State.Text=T("이 역할의 지도는 제공되지 않았습니다.");return;}
   var row=rows[0];string id=S(row,"id"),role=S(row,"role"),key=id+"_"+role;
   // The picture comes with the data pack (downloaded after BlueAsh starts): until it is there, say so and try again next time.
   var picture=Path.Combine(root,"..","maps",S(row,"file"));if(!File.Exists(picture)){map.Canvas.Visible=false;map.State.Text=T("지도 그림을 받는 중입니다. 잠시 뒤 다시 열어 주세요.");mapId="";return;}
   // Wiki style (map filter): the old Fandom picture kept in maps/fandom/ for the maps drawn in its frame.
   Story.Use(Path.Combine(store,"story-progress.json"));var wikiPicture=Path.Combine(root,"..","maps","fandom",S(row,"file"));bool wiki=Story.WikiMap&&FandomMarkers.HasWiki(id,markerShipped)&&File.Exists(wikiPicture);FandomMarkers.WikiOn=wiki;if(wiki){picture=wikiPicture;key+="_wiki";}
   if(key!=mapId){bool samePicture=mapId.Length>0&&map.MapId==id&&mapId.EndsWith("_wiki")==wiki;
    mapId=key;exitGeneration++;if(!samePicture)map.Canvas.MeShown=false;ClearExitEvidence();map.Canvas.Available.Clear();map.Canvas.Unsure.Clear();map.Canvas.ExitsPartial=false;map.Canvas.TaxiStates.Clear();taxiLastFrame=new Dictionary<string,string>();if(!samePicture)map.Canvas.LoadMap(picture);}
   map.Canvas.Visible=true;map.Canvas.Pins.Clear();map.Canvas.OffPins=new List<Pin>();map.Canvas.Selected=null;map.Canvas.GameName=p=>ExitMatch.GameName(p.Name,p.Kind=="scavexit"||p.Tier=="scav"?"SCAV":role);map.MapId=id;map.ShareMapChanged();map.QuestLogs=questLogs;map.Store=store;map.MyKeys=Path.Combine(store,"my-keys.json");
   map.Canvas.PositionNote=PositionNote(id);if(map.Canvas.PositionNote.Length==0)map.Canvas.PositionNote=DetachedNote();
   // The player's own exit edits replace the Fandom exits/transits only; spawns, bosses and quests stay live.
   var own=PinsFor(key);
   foreach(var p in own){if(p==null)continue;var pin=new Pin{Name=Json.Str(Json.Get(p,"Name")),X=(float)Json.Num(Json.Get(p,"X"),0),Y=(float)Json.Num(Json.Get(p,"Y"),0),Taxi=Json.Bool(Json.Get(p,"Taxi"),false),Destination=Json.Str(Json.Get(p,"Destination")),Condition=Json.Str(Json.Get(p,"Condition")),Kind=Json.Str(Json.Get(p,"Kind"))=="transit"?"transit":"exit"};map.Canvas.Pins.Add(pin);}
   foreach(var pin in FandomMarkers.Pins(id,role,markerCache,markerShipped))if(own.Count==0||(pin.Kind!="exit"&&pin.Kind!="transit"))map.Canvas.Pins.Add(pin);
   if(extraMap==key)foreach(var pin in extraShown)if(!map.Canvas.Pins.Any(p=>p.Name==pin.Name))map.Canvas.Pins.Add(pin); /* listed by the game this raid, no marker of their own */
   // Bosses with this mode's spawn chance, map texts in the UI language; then my keys and the active quests.
   try{CurrentMode();Quests.RefreshIfStale(store,mode,TimeSpan.FromHours(24));}catch{}
   try{Quests.Decorate(map.Canvas.Pins,id,questLogs,store);}catch{}
   if(own.Count==0)try{SeasonExits(id,role);}catch{}
   map.Canvas.FriendNote="";try{var friend=FriendExits(id,role);map.Canvas.Pins.InsertRange(0,friend);if(Story.ShowFriend&&friend.Count>0)map.Canvas.FriendNote=T("Friend's Extract 특성이 있을 때만 · 이 중 판마다 한 곳");}catch{}
   // Top-left box: every boss this mode's game data lists on this map, with its chance (also ones the map has no marker for).
   map.Canvas.Info="";try{map.Canvas.Info=Quests.BossSummary(id,questLogs,store,map.Canvas.Pins);}catch{}
   if(map.Canvas.ExitsPartial){var line=T("탈출구 목록을 다 읽지 못했습니다 · 탈출구 확인 키를 다시 누르세요");map.Canvas.Info=string.IsNullOrEmpty(map.Canvas.Info)?line:line+"\n"+map.Canvas.Info;}
   // Active quests missing from the quest data (new event quests): say so instead of showing nothing.
   // The side panel's 퀘스트 tab lists every active quest here, hidden ones included (so they can be shown again).
   bool questsOn=config.showQuests&&role!="SCAV";var questPins=new List<Pin>();var side=new List<Pin>();
   if(questsOn){try{questPins=Quests.Pins(id,questLogs,store,markerShipped);}catch{}try{side=Quests.SideQuests(id,questLogs,store);}catch{}}
   var questRows=questsOn?QuestRows(id,questPins,side):new List<KeyPanel.QuestRow>();map.Canvas.QuestAll=questPins.Select(p=>new Pin{Kind="quest",Name=p.Name,X=p.X,Y=p.Y,Ref=p.Ref,Count=p.Count}).ToList(); /* copies: Shown() trims Ref of hidden quests */
   map.Canvas.SideQuests=new List<Pin>();if(questsOn&&Story.ShowGeneral)map.Canvas.SideQuests=side.FindAll(Shown);
   if(config.showQuests&&role!="SCAV"){try{int n=Quests.Unlisted(questLogs,store);if(n>0){var line=T("진행 중 퀘스트 {0}개는 아직 위치 데이터가 없습니다 (이벤트 퀘스트 등)",n);map.Canvas.Info=string.IsNullOrEmpty(map.Canvas.Info)?line:map.Canvas.Info+"\n"+line;}}catch{}}
   if(config.showKeys){try{var kp=Quests.KeyPins(id,questLogs,store,markerShipped,Path.Combine(store,"my-keys.json"),Story.AllLocks||Story.NotableLocks,Story.NotableLocks);kp.RemoveAll(p=>OffMap(map.Canvas.MapImage as Bitmap,p));map.Canvas.Pins.InsertRange(0,kp.FindAll(p=>p.Kind=="lock")); /* other locks under every marker */ map.Canvas.Pins.AddRange(kp.FindAll(p=>p.Kind!="lock"));}catch{}}
   // Battle-pass documents: under every other marker, off until their switch under the map is turned on.
   map.Canvas.DocLegend.Clear();try{var docs=Quests.DocPins(id,questLogs,store,markerShipped);docs.RemoveAll(p=>OffMap(map.Canvas.MapImage as Bitmap,p));map.Canvas.Pins.InsertRange(0,docs);if(Story.ShowDocs)map.Canvas.DocLegend.AddRange(docs.GroupBy(p=>p.Tier).OrderBy(d=>d.First().Count));}catch{}
   // UN troops where they first appear (PvP Season).
   try{map.Canvas.Pins.AddRange(Quests.UntarPins(id,questLogs,store,markerShipped,p=>OffMap(map.Canvas.MapImage as Bitmap,p)));}catch{}
   // The key list beside the map (add / remove there; its Changed event redraws the map).
   map.KeyList.QuestCandidates=()=>{var list=new List<KeyPanel.QuestRow>();var m=CurrentMode();var qr=FandomMarkers.Parsed(Quests.CachePath(store,m));var data=qr==null?null:qr["quests"] as IDictionary;if(data==null)return list;
    var tracked=Quests.Tracked(questLogs,m);var done=Quests.Completed(questLogs,m);var tr=qr.Contains("traders")?qr["traders"] as IDictionary:null;
    foreach(DictionaryEntry e in data){var q=(string)e.Key;bool byHand=Quests.DoneByHand(m,q),active=tracked.Contains(q);if(done.Contains(q)&&!byHand)continue; /* the log says completed: nothing to add or mark */var d=(IDictionary)e.Value;var t=d.Contains("trader")?Convert.ToString(d["trader"]):"";
     var name=Convert.ToString(d["name"]);var en=EnglishName(d.Contains("wiki")?Convert.ToString(d["wiki"]):"");var sub=tr!=null&&tr.Contains(t)?Convert.ToString(tr[t]):"";if(en.Length>0&&!en.Equals(name,StringComparison.OrdinalIgnoreCase))sub=en; /* the English name tells parts apart better than the trader */
     list.Add(new KeyPanel.QuestRow{Id=q,Trader=t,Name=name,Sub=active?T("진행 중")+(sub.Length>0?" · "+sub:""):sub,En=en,Active=active,Done=done.Contains(q)});}
    list.Sort((a,b)=>string.Compare(a.Name,b.Name,StringComparison.CurrentCulture));return list;};
   map.KeyList.Visible=config.showKeys||questsOn;map.KeyList.SetQuests(questRows,config.showKeys,questsOn);
   if(config.showKeys){try{map.KeyList.Load(Quests.CachePath(store,mode),Path.Combine(store,"my-keys.json"),mode,id);}catch{}}
   // Quest marks only on the PMC map: a Scav run cannot do PMC quests, the marks would only cover the map.
   Story.Use(Path.Combine(store,"story-progress.json"));
   map.Canvas.Labels=MapLabels.For(id,Path.Combine(root,"map-labels.tsv"),markerShipped);map.Canvas.ShowLabels=Story.ShowLabels;map.Canvas.LabelsChanged();
   if(questsOn&&Story.ShowGeneral)foreach(var pin in questPins)if(Shown(pin))map.Canvas.Pins.Add(pin);
   // Story marks show either way, so a hidden quest switch looked like a bug (report #13): say why there are no quest marks.
   if(role!="SCAV"){string why=!config.showQuests?T("퀘스트 표시가 꺼져 있습니다 · 지도 설정의 '진행 중인 퀘스트 목표'를 켜세요"):!Story.ShowGeneral?T("필터에서 '일반 퀘스트'가 꺼져 있어 퀘스트 위치를 숨겼습니다"):"";
    if(why.Length==0){try{if(Quests.Tracked(questLogs,mode).Count==0)why=T("게임 기록에서 진행 중인 퀘스트를 찾지 못했습니다");}catch{}}
    if(why.Length>0)map.Canvas.Info=string.IsNullOrEmpty(map.Canvas.Info)?why:map.Canvas.Info+"\n"+why;}
   // Story chapters (ticked by the player, per mode): PMC map only, like the quest marks.
   map.Canvas.StoryUnknown="";if(role!="SCAV"){try{Story.Apply(map.Canvas,id,markerShipped,Quests.CurrentMode(questLogs),store);}catch{}}
   bool ours=!wiki&&FandomMarkers.OwnPicture(id,markerShipped);if(ours)map.Canvas.Pins.RemoveAll(p=>!map.Canvas.OnPicture(p.X,p.Y));
   if(map.Canvas.Floors.Count==0&&ours)map.Canvas.SetFloors(FandomMarkers.FloorsOf(id,markerShipped));
   // Pills under the map: every kind this map has (or that is turned off), then the off kinds leave the map entirely.
   {var kinds=new List<MapCanvas.KindChip>();foreach(var kk in MapCanvas.KindOrder){int n=kk=="quest"?questRows.Count(q=>!q.Hidden&&!q.Away):map.Canvas.Pins.Count(p=>MapCanvas.KindOf(p)==kk);bool on=Story.KindOn(kk);
     if(kk=="quest"&&!questsOn||kk=="story"&&role=="SCAV"||(kk=="scavexit"||kk=="doc")&&n==0)continue;if(kk=="label"){if(map.Canvas.Labels.Count>0)kinds.Add(new MapCanvas.KindChip{Key=kk,Label=MapCanvas.KindLabel(kk),On=on});continue;}if(n>0||!on)kinds.Add(new MapCanvas.KindChip{Key=kk,Label=MapCanvas.KindLabel(kk),Count=n,On=on});}
    map.Canvas.Kinds=kinds;Predicate<Pin> off=p=>{var k=MapCanvas.KindOf(p);return k.Length>0&&!Story.KindOn(k);};map.Canvas.OffPins=map.Canvas.Pins.FindAll(off);map.Canvas.Pins.RemoveAll(off);}
   map.Canvas.Credit=ours?"Map: tarkov-dev-svg-maps (Shebuka et al.) · CC BY-NC-SA 4.0 · recoloured by BlueAsh · data: tarkov.dev":"Map: Escape from Tarkov Wiki (Fandom) interactive map, credited authors · CC BY-NC-SA";
   try{map.SetSeason(role=="SCAV"?null:Quests.Season(store,mode),mode=="pvp-season");}catch{}
   SetSuggestions(id,role);
   int exits=map.Canvas.Pins.Count(p=>p.Kind=="exit"||p.Kind=="transit");
   map.Canvas.Invalidate();map.State.Text=T("탈출구 {0}곳 · 레이드 시작 시 자동 확인 · 확인 키로 재확인\n초록 비상구: 탈출구 · 두 사람: 협동 탈출구 · 주황 비상구: 트랜짓 · 미확인: 회색 · 신호탄 권총: 플레어 탈출",exits);
  }
  void LocateKey(KeyLocationEventArgs e){
   var target=CatalogRow(r=>S(r,"id")==e.MapId&&S(r,"role")==MapRole())??CatalogRow(r=>S(r,"id")==e.MapId&&S(r,"role")=="PMC");if(target==null)return;
   map.Role.SelectedItem=S(target,"role");map.Maps.SelectedItem=S(target,"displayName");
   if(mapId!=S(target,"id")+"_"+S(target,"role"))LoadMap();
   if(!map.Canvas.FocusKey(e.Id))map.State.Text=T("이 지도의 열쇠 사용처 좌표를 찾지 못했습니다.");
  }
  void ResetRaid(){exitGeneration++;autoExits=null;map.Canvas.MeShown=false;ClearExitEvidence();captures=0;pendingAt=DateTime.MaxValue;foreach(var p in extraShown)map.Canvas.Pins.Remove(p);extraShown.Clear();map.Canvas.ExitsPartial=false;map.Canvas.Available.Clear();map.Canvas.Unsure.Clear();map.Canvas.TaxiStates.Clear();taxiLastFrame=new Dictionary<string,string>();map.Canvas.Invalidate();}

  void BuildMapWindow(){
   map=new MapWindow();map.Canvas.RaidClock=RaidClock;
   foreach(var name in catalog.Select(r=>S(r,"displayName")).Distinct())map.Maps.Items.Add(name);map.Maps.SelectedIndex=0;
   map.MapKey=config.mapKey;map.SavedBounds=config.mapBounds;map.PopupBounds=config.mapPopup;map.SetDetached(config.mapDetached);map.SetFull(config.mapFull,false);map.BoundsSaved+=delegate{config.mapBounds=map.SavedBounds;config.mapPopup=map.PopupBounds;config.mapFull=map.Full;try{config.Save(settingsPath);}catch{}};
   map.Canvas.FullscreenFix+=delegate{var w=FindWindow("ModeSwitch",null);if(w!=IntPtr.Zero)PostMessage(w,0x8000+208,IntPtr.Zero,IntPtr.Zero);};
   // Map markers (exits, transits, PMC spawns, bosses, cultists) from the Fandom interactive maps: the snapshot shipped
   // in maps/markers.json, replaced by a copy refreshed at most daily in the background. The user's own pin edits
   // (map-pins.json) still win per map.
   markerShipped=Path.Combine(root,"..","maps","markers.json");markerCache=Path.Combine(store,"fandom-markers.json");
   FandomMarkers.RefreshIfStale(markerCache,TimeSpan.FromHours(24));
   // Accepted quests (from the game's push-notification logs) and their objective places (tarkov.dev, refreshed daily).
   questLogs=Reg("RaidLogs");if(questLogs.Length==0)questLogs=@"C:\Battlestate Games\Escape from Tarkov\Logs";
   Quests.CacheFile=Path.Combine(store,"quest-log-index.json");Quests.AmmoGrade=AmmoGrade;Quests.ItemWorth=ItemWorth;
   // First log scan now (seconds once ever, then cached on disk), so opening the map only re-reads the newest logs.
   try{mode=Quests.CurrentMode(questLogs);Quests.RefreshIfStale(store,mode,TimeSpan.FromHours(24));}catch{}
   // Exit names read from the in-game exit list (F4), per map, offered as names in the pin editor.
   seenPath=Path.Combine(store,"seen-exits.json");
   try{if(File.Exists(seenPath)){var obj=Json.Parse(File.ReadAllText(seenPath,Encoding.UTF8)) as IDictionary<string,object>;if(obj!=null)foreach(var p in obj)seenExits[p.Key]=Json.List(p.Value).Select(x=>Json.Str(x)).ToArray();}}catch{}
   try{extracts=Json.Parse(File.ReadAllText(Path.Combine(root,"..","maps","extracts.json"),Encoding.UTF8));}catch{}
   map.KeyList.LocateRequested+=delegate(object s,KeyLocationEventArgs e){LocateKey(e);};
   // Story card: a tick or a filter change redraws the map; "show on map" for a step on another map switches to it (PMC).
   map.StoryChanged+=delegate{LoadMap();};
   map.StoryLocateRequested+=delegate(object s,KeyLocationEventArgs e){
    var target=CatalogRow(r=>S(r,"id")==e.MapId&&S(r,"role")=="PMC");if(target==null)return;
    map.Role.SelectedItem="PMC";map.Maps.SelectedItem=S(target,"displayName");LoadMap();
    if(!map.Canvas.FocusStory(e.Id))map.State.Text=T("이 지도에서 이 목표의 위치를 찾지 못했습니다.");};
   // A friend drawing on another map: "보기" on the banner switches to it (same role when that map has it).
   map.ShareMapRequested+=delegate(object s,KeyLocationEventArgs e){var role=Convert.ToString(map.Role.SelectedItem);var target=CatalogRow(r=>S(r,"id")==e.MapId&&S(r,"role")==role)??CatalogRow(r=>S(r,"id")==e.MapId);if(target==null)return;
    map.Role.SelectedItem=S(target,"role");map.Maps.SelectedItem=S(target,"displayName");LoadMap();};
   map.KeyList.Changed+=delegate{LoadMap();};map.Maps.SelectedIndexChanged+=delegate{LoadMap();};map.Role.SelectedIndexChanged+=delegate{LoadMap();};
   map.ClearPins.Click+=delegate{if(MessageBox.Show(T("이 지도에서 직접 고친 탈출구를 지우고 기본(공유) 데이터로 되돌릴까요?"),"BlueAsh",MessageBoxButtons.YesNo)==DialogResult.Yes){pins.Remove(mapId);SavePins();mapId="";LoadMap();}};
   resetBtn.Click+=delegate{ResetRaid();Status(T("이번 레이드 표시를 지웠습니다."));};
   mapBtn.Click+=delegate{map.Canvas.FullscreenWarn=false;LoadMap();map.ShowOver(Desktop.Game());};
   hideBtn.Click+=delegate{discordForm.Hide();};closeMapBtn.Click+=delegate{mapForm.Hide();};
   saveMapBtn.Click+=delegate{int before=config.mapKey;if(SaveConfig()){Status(T("저장했습니다."));if(config.mapKey!=before)config.mapKeyIgnore="";CheckMapKeyConflicts(false);}};
   saveBtn.Click+=delegate{if(SaveConfig())DStatus(T("저장했습니다."));};
  }
  bool SaveConfig(){
   var url=hook.Text.Trim();
   if(url.Length>0&&!ExitMatch.ValidWebhook(url)){var m=T("웹후크 주소가 올바르지 않습니다. 비워 두거나 discord.com 웹후크 주소를 넣어 주세요.");Status(m);DStatus(m);return false;}
   if(discordCheck.Checked&&!phonePaired&&url.Length==0){var m=relay.Length>0?T("자리 비움 알림을 켜려면 먼저 휴대폰 연결(또는 Discord 연결)을 해 주세요."):T("디스코드 알림을 켜려면 먼저 웹후크 주소를 넣어 주세요. (웹후크 만드는 법 참고)");Status(m);DStatus(m);return false;}
   if(mapKeyBox.SelectedIndex<0){Status(T("지도 키를 골라 주세요."));return false;}
   config.showQuests=questCheck.Checked;config.showKeys=keyCheck.Checked;config.prep=prepCheck.Checked;config.shotPos=shotCheck.Checked;config.shotDelete=shotDelete.Checked;ScreenshotPosition.Watch(config.shotPos);config.mapDetached=detachCheck.Checked;map.SetDetached(config.mapDetached);if(mapId.Length>0)LoadMap();
   config.discord=discordCheck.Checked;config.restock=restockCheck.Checked;config.maintenance=maintenanceCheck.Checked;config.idle=(int)idle.Value;config.mapKey=EftControl.MapKeys[mapKeyBox.SelectedIndex];
   config.webhook=Protect(url);config.relayKey=Protect(relayKey);
   activeUrl=url;map.MapKey=config.mapKey;
   config.Save(settingsPath);
   SetReg("MapScreenshotKey",shotOnMap.Checked&&config.shotPos?EftControl.GameName(config.mapKey):"");SetReg("CompanionEnabled",(config.maps||config.discord||config.maintenance)?"1":"0");
   ocrBlocked=false;UpdateLink();return true;
  }

  // ---- 지도 키 충돌 (타르코프 키 설정) ----
  // The map key alone (no Ctrl/Alt/Shift) must not also do something in the game. When Control.ini binds it, ask once
  // per key whether to move those game bindings; chosen keys go to TarkovKeyMoves, which BlueAsh writes into
  // Control.ini while the game is closed (tarkov_keys.h). "No" is remembered for that key (mapKeyIgnore).
  static readonly string[,] gameKeyNameList={{"WeaponMounting","무기 거치"},{"Recorder","녹음기"},{"ToggleBipods","양각대"},{"Walk","걷기"},{"Sprint","달리기"},{"Jump","점프"},{"Vaulting","넘어가기"},{"Duck","앉기"},{"Prone","엎드리기"},{"StepRight","오른쪽 기울이기"},{"StepLeft","왼쪽 기울이기"},{"LeanLockRight","오른쪽 기울이기 고정"},{"LeanLockLeft","왼쪽 기울이기 고정"},{"Shoot","사격"},{"Aim","조준"},{"ReloadWeapon","재장전"},{"QuickReloadWeapon","빠른 재장전"},{"ShootingMode","사격 모드"},{"CheckFireMode","사격 모드 확인"},{"NextMagazine","다음 탄창"},{"PreviousMagazine","이전 탄창"},{"UnloadMagazine","탄창 비우기"},{"CheckAmmo","탄약 확인"},{"CheckChamber","약실 확인"},{"ChamberUnload","약실 비우기"},{"ChangeAimScope","조준경 변경"},{"ChangeAimScopeMagnification","배율 변경"},{"ExamineWeapon","무기 살펴보기"},{"FoldStock","개머리판 접기"},{"PrimaryWeaponFirst","주무기 1"},{"PrimaryWeaponSecond","주무기 2"},{"Knife","칼"},{"SecondaryWeapon","권총"},{"QuickSecondaryWeapon","빠른 권총"},{"QuickKnife","빠른 칼"},{"ThrowGrenade","수류탄"},{"ToggleGoggles","고글"},{"ToggleVoip","음성 채팅"},{"PushToTalk","음성 채팅 말하기"},{"Tactical","전술 장비"},{"NextTacticalDevice","다음 전술 장비"},{"ToggleHeadLight","헤드라이트"},{"SwitchHeadLight","헤드라이트 모드"},{"Nidnod","고개 끄덕이기"},{"WatchTime","시간 확인"},{"Interact","상호작용"},{"ThrowItem","아이템 버리기"},{"DropBackpack","가방 내려놓기"},{"Breath","숨 참기"},{"Mumble","제스처"},{"WatchTimerAndExits","탈출구 확인"},{"Inventory","인벤토리"},{"Slot4","퀵슬롯 4"},{"Slot5","퀵슬롯 5"},{"Slot6","퀵슬롯 6"},{"Slot7","퀵슬롯 7"},{"Slot8","퀵슬롯 8"},{"Slot9","퀵슬롯 9"},{"Slot0","퀵슬롯 0"},{"MakeScreenshot","스크린샷"},{"ToggleInfo","정보 표시"},{"Console","콘솔"},{"ChangePointOfView","시점 변경"},{"TogglePinMode","고정 모드"},{"ToggleLockMode","잠금 모드"}};
  // A key mark on the empty space between the wiki picture's parts (flat dark grey all around): the data puts that door
  // off the map (tarkov.dev lists a Factory emergency exit door on Ground Zero there). Checked on all maps: only that one.
  static bool OffMap(Bitmap img,ModePulse.Pin p){if(img==null)return false;int W=img.Width,H=img.Height,cx=(int)(p.X*(W-1)),cy=(int)(p.Y*(H-1)),r=Math.Max(2,(int)(W*0.006));
   for(int dx=-r;dx<=r;dx+=r)for(int dy=-r;dy<=r;dy+=r){var c=img.GetPixel(Math.Min(W-1,Math.Max(0,cx+dx)),Math.Min(H-1,Math.Max(0,cy+dy)));int mx=Math.Max(c.R,Math.Max(c.G,c.B)),mn=Math.Min(c.R,Math.Min(c.G,c.B));if(mx>=75||mx-mn>=10)return false;}
   return true;}
  static string GameKeyName(string key){for(int i=0;i<gameKeyNameList.GetLength(0);i++)if(string.Equals(gameKeyNameList[i,0],key,StringComparison.OrdinalIgnoreCase))return T(gameKeyNameList[i,1]);return key;}
  // Unity key names offered as replacements, with what the player sees (in this order).
  static List<KeyValuePair<string,string>> GameKeyChoices(){
   var l=new List<KeyValuePair<string,string>>();foreach(var p in new[]{"Comma=,","Period=.","Slash=/","Semicolon=;","Quote='","LeftBracket=[","RightBracket=]","Minus=-","Equals==","BackQuote=`","Backslash=\\"}){int i=p.IndexOf('=');l.Add(new KeyValuePair<string,string>(p.Substring(0,i),p.Substring(i+1)));}
   for(int c=65;c<=90;c++)l.Add(new KeyValuePair<string,string>(((char)c).ToString(),((char)c).ToString()));for(int d=0;d<=9;d++)l.Add(new KeyValuePair<string,string>("Alpha"+d,d.ToString()));for(int f=1;f<=11;f++)l.Add(new KeyValuePair<string,string>("F"+f,"F"+f));
   for(int d=0;d<=9;d++)l.Add(new KeyValuePair<string,string>("Keypad"+d,T("숫자패드 ")+d));return l;
  }
  // Said on the map so a missing spot does not look broken: a map with no position data, or (first launch) the game was
  // running when BlueAsh wanted to add the map key to its screenshot key — that happens once the game is closed.
  // The detached map (second monitor) is not live: the spot moves when the game saves a screenshot (the map key does that),
  // so it says how to refresh and when the spot was last read.
  DateTime shotAt=DateTime.MinValue;
  // ---- a second monitor: asked once when Tarkov runs with two or more monitors (the same set is not asked again;
  // unplugging the second monitor forgets the answer, so plugging one in asks again). Yes puts the map on the other monitor.
  DateTime dualNext=DateTime.MinValue;Form dualCard;
  static string MonitorSet(){var s=Screen.AllScreens.Select(x=>x.DeviceName+"@"+x.Bounds.X+","+x.Bounds.Y+","+x.Bounds.Width+"x"+x.Bounds.Height).ToList();s.Sort(StringComparer.Ordinal);return string.Join(";",s);}
  void DualCheck(IntPtr game){
   if(Screen.AllScreens.Length<2){if(config.dualAsked.Length>0){config.dualAsked="";try{config.Save(settingsPath);}catch{}}return;}
   if(game==IntPtr.Zero||!mapsOn||config.mapDetached||raidPhase=="started"||dualCard!=null)return;
   var set=MonitorSet();if(config.dualAsked==set)return;
   var gameScreen=Screen.FromHandle(game);var other=Screen.AllScreens.FirstOrDefault(s=>s.DeviceName!=gameScreen.DeviceName);if(other==null)return;
   dualCard=DualPrompt(gameScreen,answer=>{dualCard=null;config.dualAsked=set;
    if(answer){var a=other.WorkingArea;int w=Math.Min(a.Width-Px(40),Math.Max(Px(900),(int)(a.Width*.8))),h=Math.Min(a.Height-Px(40),Math.Max(Px(640),(int)(a.Height*.85)));
     config.mapDetached=true;config.mapBounds=(a.X+(a.Width-w)/2)+","+(a.Y+(a.Height-h)/2)+","+w+","+h;map.SavedBounds=config.mapBounds;map.SetDetached(true);
     if(detachCheck!=null)detachCheck.Checked=true;if(map.Visible)map.HideMap();LoadMap();map.ShowOver(game);}
    try{config.Save(settingsPath);}catch{}},uiFont,fontName,k,appExe);
  }
  // The question as a BlueAsh card on the game's monitor (on top; the game keeps running behind it).
  public static Form DualPrompt(Screen at,Action<bool> done,Font uiFont,string fontName,float k,string appExe){Func<double,int> Px=v=>(int)Math.Round(v*k);
   var f=new Form{FormBorderStyle=FormBorderStyle.None,StartPosition=FormStartPosition.Manual,ShowInTaskbar=false,TopMost=true,BackColor=Theme.Panel,Font=uiFont,KeyPreview=true};Brand.Apply(f,appExe);Theme.RoundCorners(f);
   f.ClientSize=new Size(Px(520),Px(236));var a=at.WorkingArea;f.Location=new Point(a.X+(a.Width-f.Width)/2,a.Y+(a.Height-f.Height)/2);
   var titleFont=UiFont.New(fontName,15f,FontStyle.Bold);var bodyFont=UiFont.New(fontName,10f);bool answered=false;
   f.Paint+=(s,e)=>{var g=e.Graphics;g.SmoothingMode=System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
    using(var p=new Pen(Theme.Border,1f))g.DrawRectangle(p,0,0,f.ClientSize.Width-1,f.ClientSize.Height-1);
    // two monitors, the second one lit
    float x=Px(28),y=Px(30),mw=Px(34),mh=Px(24);
    Theme.Round(g,new RectangleF(x,y,mw,mh),Px(4),Theme.Field,Theme.Border,1.4f);Theme.Round(g,new RectangleF(x+mw+Px(6),y,mw,mh),Px(4),Color.FromArgb(60,Theme.Accent),Theme.Accent,1.6f);
    using(var p=new Pen(Theme.Border,2f)){g.DrawLine(p,x+mw/2,y+mh,x+mw/2,y+mh+Px(5));g.DrawLine(p,x+mw/2-Px(7),y+mh+Px(6),x+mw/2+Px(7),y+mh+Px(6));}
    using(var p=new Pen(Theme.Accent,2f)){float cx=x+mw*1.5f+Px(6);g.DrawLine(p,cx,y+mh,cx,y+mh+Px(5));g.DrawLine(p,cx-Px(7),y+mh+Px(6),cx+Px(7),y+mh+Px(6));}
    int tx=Px(28),tw=f.ClientSize.Width-Px(56);
    TextRenderer.DrawText(g,T("듀얼 모니터가 감지되었습니다"),titleFont,new Rectangle(tx,Px(76),tw,Px(30)),Theme.Ink,TextFormatFlags.Left|TextFormatFlags.NoPrefix);
    TextRenderer.DrawText(g,T("지도를 다른 모니터에 별도 창으로 띄울까요? 게임 화면을 가리지 않고, 지도 키를 누를 때마다 위치가 갱신됩니다."),bodyFont,new Rectangle(tx,Px(110),tw,Px(48)),Theme.Muted,TextFormatFlags.Left|TextFormatFlags.WordBreak|TextFormatFlags.NoPrefix);};
   var yes=new ThemeButton{Text=T("다른 모니터에 띄우기"),BackColor=Theme.Accent,ForeColor=Color.White};yes.SetBounds(f.ClientSize.Width-Px(28)-Px(200),f.ClientSize.Height-Px(62),Px(200),Px(38));
   var no=new ThemeButton{Text=T("나중에"),BackColor=Theme.Field,ForeColor=Theme.Ink};no.SetBounds(yes.Left-Px(12)-Px(110),yes.Top,Px(110),Px(38));
   Action<bool> close=v=>{if(answered)return;answered=true;f.Close();done(v);};
   yes.Click+=delegate{close(true);};no.Click+=delegate{close(false);};f.KeyDown+=(s,e)=>{if(e.KeyCode==Keys.Escape)close(false);};
   f.FormClosed+=delegate{if(!answered){answered=true;done(false);}titleFont.Dispose();bodyFont.Dispose();};
   f.Controls.Add(yes);f.Controls.Add(no);f.Show();f.Activate();return f;
  }
  string DetachedNote(){if(!map.Detached||!config.shotPos)return "";
   var key=EftControl.KeyLabel(config.mapKey);
   return map.Canvas.MeShown?T("마지막 위치")+"\t"+shotAt.ToLocalTime().ToString("HH:mm:ss")+"\n"+T("{0} 키를 누를 때마다 새 위치로 갱신됩니다",key):T("위치 대기 중")+"\n"+T("{0} 키를 누르면 현재 위치가 표시됩니다",key);}
  string PositionNote(string id){
   if(!config.shotPos)return "";
   if(FandomMarkers.Transform(id,markerShipped)==null)return T("이 지도는 아직 내 위치 표시를 지원하지 않습니다");
   if(Reg("MapScreenshotKey")==""||Reg("GameConfigConsent")=="0")return "";
   try{var f=ControlIni();var ini=File.Exists(f)?File.ReadAllText(f):"";var other=ini.Length>0?EftControl.OtherScreenshotKey(ini,config.mapKey):"";
    if(other.Length>0&&!EftControl.HasScreenshotKey(ini,config.mapKey))return "!"+T("아직 내 위치를 표시할 수 없습니다")+"\n"+T("게임 스크린샷 키의 두 번째 칸에 {0} 키가 있습니다. 그 칸을 {1} 키로 바꾸면 내 위치가 표시됩니다.",other,EftControl.KeyLabel(config.mapKey));
    if(ini.Length>0&&!EftControl.HasScreenshotKey(ini,config.mapKey))return "!"+T("아직 내 위치를 표시할 수 없습니다")+"\n"+T("게임 스크린샷 키의 두 번째 칸에 지도 키({0})가 아직 배치되지 않았습니다. 타르코프를 다시 켜면 BlueAsh가 자동으로 배치해 드립니다. 그 전에는 위치가 표시되지 않습니다.",EftControl.KeyLabel(config.mapKey));}catch{}
   return "";}
  static string ControlIni(){return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),"Battlestate Games","Escape from Tarkov","Settings","Control.ini");}
  // Keys on movement axes (W/A/S/D...) live in axisBindings, not keyBindings.
  static HashSet<string> GameAxisKeys(){
   var keys=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
   try{foreach(var a in Json.List(Json.Get(Json.Parse(File.ReadAllText(ControlIni(),Encoding.UTF8)),"axisBindings")))foreach(var pair in Json.List(Json.Get(a,"pairs")))foreach(var side in new[]{Json.Get(pair,"positive"),Json.Get(pair,"negative")})foreach(var k in Json.List(Json.Get(side,"keyCode")))keys.Add(Json.Str(k));}catch{}
   return keys;
  }
  static List<object> GameBindings(){var path=ControlIni();if(!File.Exists(path))return new List<object>();try{return Json.List(Json.Get(Json.Parse(File.ReadAllText(path,Encoding.UTF8)),"keyBindings"));}catch{return new List<object>();}}
  static List<string> SingleCodes(object variant){return Json.List(Json.Get(variant,"keyCode")).Select(x=>Json.Str(x)).ToList();}
  // Game bindings whose single key is the map key; ones with a move already queued are left out.
  List<string> MapKeyConflicts(List<object> bindings){
   var key=EftControl.GameName(config.mapKey);var pending=Reg("TarkovKeyMoves");var r=new List<string>();
   foreach(var b in bindings){var name=Json.Str(Json.Get(b,"keyName"));if(string.Equals(name,"MakeScreenshot",StringComparison.OrdinalIgnoreCase)||Regex.IsMatch(pending,"(^|;)"+Regex.Escape(name)+":",RegexOptions.IgnoreCase))continue;
    foreach(var v in Json.List(Json.Get(b,"variants"))){var codes=SingleCodes(v);if(codes.Count==1&&string.Equals(codes[0],key,StringComparison.OrdinalIgnoreCase)){r.Add(name);break;}}}
   return r;
  }
  void CheckMapKeyConflicts(bool asked){
   var bindings=GameBindings();var conflicts=MapKeyConflicts(bindings);var key=EftControl.GameName(config.mapKey);
   if(conflicts.Count==0||(!asked&&config.mapKeyIgnore==key))return;
   var names=string.Join(", ",conflicts.Select(GameKeyName));
   var answer=MessageBox.Show(mapForm,T("현재 지도 단축키 {0} 가 타르코프 안에서 '{1}'(으)로 지정되어 있습니다.\r\n그대로 두면 지도를 열 때 게임에서도 같이 동작합니다.\r\n\r\n타르코프 안에 지정되어 있는 키를 변경하시겠습니까?",EftControl.KeyLabel(config.mapKey),names),T("BlueAsh · 지도 키 충돌"),MessageBoxButtons.YesNo,MessageBoxIcon.Warning);
   if(answer!=DialogResult.Yes){config.mapKeyIgnore=key;try{config.Save(settingsPath);}catch{}return;}
   // Keys free in the game (no single-key binding uses them) and not BlueAsh's own keys.
   var used=GameAxisKeys();foreach(var b in bindings)foreach(var v in Json.List(Json.Get(b,"variants"))){var codes=SingleCodes(v);if(codes.Count==1)used.Add(codes[0]);}
   var choices=GameKeyChoices();var free=choices.Where(c=>!used.Contains(c.Key)&&!string.Equals(c.Key,key,StringComparison.OrdinalIgnoreCase)).ToList();
   using(var f=new Form()){
    f.Text=T("BlueAsh · 타르코프 키 변경");Brand.Apply(f,appExe);f.StartPosition=FormStartPosition.CenterParent;f.FormBorderStyle=FormBorderStyle.FixedDialog;f.MaximizeBox=false;f.MinimizeBox=false;f.Font=uiFont;f.TopMost=true;
    f.ClientSize=new Size(Px(620),Px(138+44*conflicts.Count));
    var l=new Label{Text=T("게임에서 쓰지 않는 키만 보입니다. 게임이 꺼져 있을 때 자동으로 바뀝니다.")};l.SetBounds(Px(18),Px(14),Px(584),Px(50));f.Controls.Add(l);
    var boxes=new Dictionary<string,ComboBox>();int y=76,i=0;
    foreach(var c in conflicts){var n=new Label{Text=GameKeyName(c)+"  ("+key+" →)"};n.SetBounds(Px(18),Px(y+4),Px(340),Px(26));f.Controls.Add(n);
     var box=new ComboBox{DropDownStyle=ComboBoxStyle.DropDownList};foreach(var k2 in free)box.Items.Add(k2.Value);box.SelectedIndex=Math.Min(i,box.Items.Count-1);box.SetBounds(Px(380),Px(y),Px(220),Px(30));f.Controls.Add(box);boxes[c]=box;y+=44;i++;}
    var ok=new ThemeButton{Text=T("변경"),DialogResult=DialogResult.OK};ok.SetBounds(Px(380),Px(y+8),Px(105),Px(34));f.Controls.Add(ok);f.AcceptButton=ok;
    var no=new ThemeButton{Text=T("취소"),DialogResult=DialogResult.Cancel};no.SetBounds(Px(495),Px(y+8),Px(105),Px(34));f.Controls.Add(no);f.CancelButton=no;
    Theme.Apply(f);var result=f.ShowDialog(mapForm);
    if(result==DialogResult.OK){
     var picked=new HashSet<string>(StringComparer.OrdinalIgnoreCase);var moves=new StringBuilder();
     foreach(var c in conflicts){var label=Convert.ToString(boxes[c].SelectedItem);var unity=choices.Where(x=>x.Value==label).Select(x=>x.Key).FirstOrDefault();
      if(unity==null||picked.Contains(unity)){MessageBox.Show(mapForm,T("기능마다 서로 다른 키를 골라 주세요."),"BlueAsh");return;}
      picked.Add(unity);moves.Append(c+":"+key+">"+unity+";");}
     SetReg("TarkovKeyMoves",Reg("TarkovKeyMoves")+moves);
     Status(T("타르코프 키 변경 예약: ")+string.Join(", ",conflicts.Select(c=>GameKeyName(c)+" → "+Convert.ToString(boxes[c].SelectedItem)))+T(" · 게임이 꺼져 있을 때 자동 적용"));
    }
   }
  }

  void OpenPage(string page){
   if(page=="discord"){discordForm.Show();discordForm.WindowState=FormWindowState.Normal;discordForm.Activate();return;}
   if(page=="hideout"){ShowHideoutLevels();return;}
   // The pairing window and the map window by request (same as the page buttons; used to check them).
   if(page=="phone"){StartPhone();return;}
   if(page=="mapview"){mapByHand=true;map.Canvas.FullscreenWarn=false;LoadMap();map.ShowOver(Desktop.Game());if(map.Detached){map.BringToFront();map.Activate();}return;}
   // discord@<main window> / map@<main window>: a page inside BlueAsh's main window, in the page box under its header.
   if(page.StartsWith("discord@")){if(!Embed.Attach(discordForm,Handle(page.Substring(8)),260,118,852,622))discordForm.Show();return;}
   if(page.StartsWith("map@")){if(!Embed.Attach(mapForm,Handle(page.Substring(4)),260,118,852,600))mapForm.Show();CheckMapKeyConflicts(false);return;}
   mapForm.Show();mapForm.WindowState=FormWindowState.Normal;mapForm.Activate();CheckMapKeyConflicts(false);
  }
  static IntPtr Handle(string text){long v;return long.TryParse(text,out v)?new IntPtr(v):IntPtr.Zero;}
  // Quest-card reward rounds get the price window's ammo tier (ModeSwitchPrice.Loot.AmmoTier) from the price cache the
 // price helper keeps (newest price-<mode>*.tsv), reloaded when that file changes; "" for anything that is not ammo.
 static readonly Dictionary<string,KeyValuePair<DateTime,ModeSwitchPrice.Catalog>> tierCatalogs=new Dictionary<string,KeyValuePair<DateTime,ModeSwitchPrice.Catalog>>();
 ModeSwitchPrice.Catalog PriceBook(string mode){var f=new DirectoryInfo(store).GetFiles("price-"+mode+"*.tsv").Where(x=>!x.Name.Contains(".tmp")).OrderByDescending(x=>x.LastWriteTimeUtc).FirstOrDefault();if(f==null)return null;
   KeyValuePair<DateTime,ModeSwitchPrice.Catalog> c;lock(tierCatalogs){if(!tierCatalogs.TryGetValue(mode,out c)||c.Key!=f.LastWriteTimeUtc){var rest=f.Name.Substring(("price-"+mode).Length);var loc=rest.Length>5?rest.Substring(1,rest.Length-5):"ko"; /* price-pve.tsv is Korean, price-pve.en.tsv has its locale */
    var cat=new ModeSwitchPrice.Catalog(mode,store,loc);cat.LoadCache();c=new KeyValuePair<DateTime,ModeSwitchPrice.Catalog>(f.LastWriteTimeUtc,cat);tierCatalogs[mode]=c;}}return c.Value;}
 // What one reward brings when sold: flea after the fee, or the best trader when that is more; money at its rate.
 // shortcut: the Intelligence Center fee discount is not counted, it moves every quest of a comparison alike.
 double ItemWorth(string mode,string id){try{var book=PriceBook(mode);var it=book==null?null:book.ById(id);if(it==null)return 0;return it.Category==ModeSwitchPrice.Catalog.CategoryKey("money")?it.Base:ModeSwitchPrice.Loot.Sell(it);}catch{return 0;}}
 string AmmoGrade(string mode,string id){
  try{var book=PriceBook(mode);if(book==null)return "";var it=book.ById(id);if(it==null||!(it.Box||it.Ammo)||it.Pen<=0&&it.Damage<=0)return "";return ModeSwitchPrice.Loot.AmmoTier(it,ModeSwitchPrice.Loot.BestOffer(it.Buy,null)).ToString();}
  catch{return "";}
 }
}
}
