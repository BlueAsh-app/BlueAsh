using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;
using Microsoft.Win32;
using ModePulse;
using Windows.Media.Ocr;
namespace ModeSwitchPrice {
 // Game-log helpers shared by the price worker and the hideout window (was price/PriceCore.ps1).
 public static class PriceLog {
  // Last "Session mode:" line in the game's application log. Each mode keeps its own endpoint.
  public static string LogMode(string text){
   var m=Regex.Matches(text??"",@"\|application\|Session mode: (\w+)");if(m.Count==0)return "";
   switch(m[m.Count-1].Groups[1].Value){case "Pve":return "pve";case "PvpSeason":return "pvp-season";case "Regular":return "regular";}return "";
  }
  public static string ReadLogMode(string root){
   if(string.IsNullOrEmpty(root)||!Directory.Exists(root))return "";
   var dir=new DirectoryInfo(root).GetDirectories("log_*").OrderByDescending(d=>d.LastWriteTimeUtc).FirstOrDefault();if(dir==null)return "";
   foreach(var f in dir.GetFiles("*application*.log").OrderByDescending(f=>f.Name,StringComparer.OrdinalIgnoreCase)){
    if(f.Length>16777216)continue;
    // The game keeps the log open for writing; share access instead of locking it.
    string text;using(var s=new FileStream(f.FullName,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete))using(var r=new StreamReader(s,Encoding.UTF8))text=r.ReadToEnd();
    var mode=LogMode(text);if(mode.Length>0)return mode;
   }
   return "";
  }
  // raid-state.txt from BlueAsh.exe: pid, map, role, raid id, phase, serial, tick. 'started' = inside a raid.
  public static string RaidPhase(string path,int parentId){
   try{var s=File.ReadAllLines(path,Encoding.UTF8);if(s.Length>=5&&s[0]==parentId.ToString(CultureInfo.InvariantCulture))return s[4];}catch{}return "unknown";
  }
  public static string PriceState(Item item,string mode){
   if(item==null||item.Mode!=mode)return "invalid";
   if(item.Banned)return "banned";
   if(item.Offers.HasValue&&item.Offers.Value==0)return "no-price";
   if(!item.Price.HasValue||item.Price.Value<=0)return "no-price";
   return "price";
  }
 }
 // The price worker (was price/PriceWorker.ps1): runs while Tarkov runs; after an inspect click it reads the inspect
 // window's title, finds the item and shows the flea price, quest and hideout tags beside it (up to three windows).
 public sealed class PriceApp {
  static string P(string s){return Language.T(s);}
  static string P(string s,params object[] v){return Language.T(s,v);}
  sealed class Hit{public Item Item;public string Mode;public int Th,Right,Left,Bottom,Top,Start,Cx,Cy,R,W;public bool FullOnly,Old;public int Pass;}
  sealed class Slot{public PriceTag Price,Quest,Hide,Grade;public KeyButton Key;public RecipeButton Recipe;public Hit Shown;public long At,Next;public int Z;public bool Covered;}
  sealed class Job{public long At;public string Kind;public int X,Y;public bool Dbl,Deep;public Slot Slot;}
  readonly int parentId;readonly Process parent;readonly string store,statusPath,missPath,levelsPath,keysPath,raidState,gameIni;string logRoot,gameLang,paddleModel;
  OcrEngine main,eng,alt;PaddleRec paddle;bool paddleOff;System.Threading.Tasks.Task<PaddleRec> paddleLoad;
  readonly Dictionary<string,Catalog> catalogs=new Dictionary<string,Catalog>();readonly Dictionary<string,TaskIndex> tasks=new Dictionary<string,TaskIndex>();readonly Dictionary<string,QuestHistory> histories=new Dictionary<string,QuestHistory>();readonly Dictionary<string,Recipes> recipes=new Dictionary<string,Recipes>();
  readonly TimeSpan refreshAge=TimeSpan.FromMinutes(10),taskAge=TimeSpan.FromHours(6);
  readonly List<Slot> slots=new List<Slot>();int zc;int lastBars;DateTime missFrameAt=DateTime.MinValue,editionAt=DateTime.MinValue;HashSet<string> editionSkip;
  readonly Dictionary<string,DateTime> wipeAt=new Dictionary<string,DateTime>();long levelsStamp=-1;readonly Dictionary<string,Dictionary<string,int>> levels=new Dictionary<string,Dictionary<string,int>>();
  readonly Dictionary<string,string> lastCatalogErrors=new Dictionary<string,string>();

  public PriceApp(int parentId){
   this.parentId=parentId;parent=Process.GetProcessById(parentId);
   store=DataDir.Folder;Directory.CreateDirectory(store);
   statusPath=Path.Combine(store,"price-status.txt");missPath=Path.Combine(store,"price-misses.log");levelsPath=Path.Combine(store,"hideout-levels.json");keysPath=Path.Combine(store,"my-keys.json");raidState=Path.Combine(store,"raid-state.txt");
   gameIni=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),"Battlestate Games","Escape from Tarkov","Settings","Game.ini");
  }
  void Status(string s){File.WriteAllText(statusPath,s,new UTF8Encoding(true));}
  // price-health.txt: one word for BlueAsh's start-up check (game_check.h), not shown as it is: starting, ok, ocr-wait (no reader
  // yet: the model is downloading), ocr-failed (model download failed and no Windows OCR for the game language), data (no price
  // table: download failed, no cache), error (the worker stopped).
  string lastHealth;bool gameOcr;
  void Health(string s){if(s==lastHealth)return;lastHealth=s;try{File.WriteAllText(Path.Combine(store,"price-health.txt"),s);}catch{}}
  void CheckHealth(){
   if(paddle==null&&!gameOcr){Health(paddleOff||string.IsNullOrEmpty(paddleModel)||OcrModels.Status!=null&&OcrModels.Status.StartsWith("failed")?"ocr-failed":"ocr-wait");return;}
   if(!catalogs.Values.Any(c=>c.Ready)){Health(catalogs.Values.Any(c=>!string.IsNullOrEmpty(c.Error))?"data":"starting");return;}
   Health("ok");}
  void Pump(){Application.DoEvents();if(parent.HasExited)throw new Exception(P("BlueAsh 종료"));}
  string Ocr(byte[] bytes,OcrEngine engine){if(engine==null)return "";return WinOcr.ReadPumping(engine,bytes,Pump,25).Text;}
  // Titles are read first by BlueAsh's own PaddleOCR model for this language (downloaded once in the background from
  // BlueAsh's server, nothing for the user to install); Windows OCR is the second reader and the fallback until then.
  PaddleRec Paddle(){
   if(paddle!=null||paddleOff||string.IsNullOrEmpty(paddleModel))return paddle;
   if(paddleLoad==null){var ocrRoot=OcrModels.Ready(store,paddleModel);if(string.IsNullOrEmpty(ocrRoot))return null;paddleLoad=PaddleRec.LoadAsync(ocrRoot,paddleModel);return null;}
   if(!paddleLoad.IsCompleted)return null;
   if(paddleLoad.IsFaulted){paddleOff=true;LogMiss("paddle-error",new[]{paddleLoad.Exception.GetBaseException().Message});}else paddle=paddleLoad.Result;return paddle;
  }
  // Titles read but not found, newest last (kept to 200 lines) so real misses can be diagnosed later.
  void LogMiss(string mode,IEnumerable<string> texts){
   var t=texts.Where(x=>x!=null&&Regex.IsMatch(x,"[A-Za-z가-힣]")).ToList();if(t.Count==0)return;
   try{var line=DateTime.Now.ToString("MM-dd HH:mm:ss")+"\t"+mode+"\t"+string.Join(" | ",t.Select(x=>Regex.Replace(x,@"\s+"," ")));
    var old=File.Exists(missPath)?File.ReadAllLines(missPath,Encoding.UTF8).ToList():new List<string>();if(old.Count>199)old=old.Skip(old.Count-199).ToList();old.Add(line);
    File.WriteAllLines(missPath,old.ToArray(),new UTF8Encoding(false));}catch{}
  }
  // Stash already maxed by the game edition (Unheard / Edge of Darkness): its upgrade items are not listed.
  HashSet<string> EditionSkip(){var now=DateTime.UtcNow;if(now>=editionAt){editionAt=now.AddMinutes(1);var set=new HashSet<string>();if(TaskIndex.StashMaxedByEdition(gameIni))set.Add(TaskIndex.StashId);if(TaskIndex.CultistByEdition(gameIni))set.Add(TaskIndex.CultistId);editionSkip=set;}return editionSkip;}
  // Every minute per mode: a prestige / season wipe in the logs after the levels were saved clears them (the file then changes and is read again).
  Dictionary<string,int> HideoutLevels(string mode){
   var now=DateTime.UtcNow;DateTime at;if(!wipeAt.TryGetValue(mode,out at)||now>=at){wipeAt[mode]=now.AddMinutes(1);try{TaskIndex.ClearIfOlder(levelsPath,mode,histories[mode].ResetAt);}catch{}}
   long t=File.Exists(levelsPath)?File.GetLastWriteTimeUtc(levelsPath).Ticks:0;if(t!=levelsStamp){levelsStamp=t;levels.Clear();}
   Dictionary<string,int> l;if(!levels.TryGetValue(mode,out l)){l=TaskIndex.ReadLevels(levelsPath,mode);levels[mode]=l;}return l;
  }
  static string N0(double v){return v.ToString("N0",Language.Culture);}
  // Yellow "현재 시세 : 8,500루블" in the bottom-right corner of the inspect window's picture panel.
  void ShowPrice(Hit hit,Slot slot){
   if(slot.Z!=0&&Covered(slot)){slot.Price.Hide();slot.Key.Hide();slot.Recipe.Hide();slot.Covered=true;return;}
   var item=hit.Item;var mode=hit.Mode;var state=PriceLog.PriceState(item,mode);
   if(state=="invalid")throw new Exception(P("가격 데이터 모드 불일치"));
   // Currencies: one plain sentence and nothing else (GP coin feeds ~400 barters; that list only cluttered the screen).
   string cur=item.Id=="5d235b4d86f7742e017bc88a"?P("GP 코인은 레프 상인의 특수 재화입니다."):item.Id=="69dd0de23dfe95d9e70b5ebb"?P("타르코인은 타르코프 캐시 크레딧입니다."):null;
   if(cur!=null){slot.Grade.Hide();slot.Key.Hide();slot.Quest.Hide();slot.Hide.Hide();slot.Recipe.ClearMaterial();slot.Recipe.ClearKey();slot.Recipe.ClearFlare();
    // The barter mark stays; its card only counts the barters (GP coin: 397) instead of listing them.
    var bar=recipes[mode].For(item.Id).Where(r=>!r.Craft).ToList();int nb=bar.Count;int th0=hit.Th;
    // The trader most of these barters belong to (GP coin: Ref), with the face cached from assets.tarkov.dev.
    string tid=bar.GroupBy(r=>r.Where??"").OrderByDescending(gr=>gr.Count()).Select(gr=>gr.Key).FirstOrDefault()??"";string tname=catalogs[mode].TraderName(tid);
    if(nb>0)slot.Recipe.ShowFor(true,false,(int)(hit.Right-th0*0.4),RowMid(hit.Top,th0)-(int)(th0*0.95+2)/2,(int)(th0*0.95),k=>tname.Length>0?RecipeButton.InfoCard(Face(tid),P("물물교환"),tname,P("{0}에게서 물물교환 {1}곳에서 사용됩니다",tname,nb),Color.FromArgb(236,168,84),th0):RecipeButton.Card(0,P("물물교환"),new RecipeButton.Row[0],null,P("총 {0}곳에서 물물교환 재료로 사용됩니다",nb),th0));else slot.Recipe.Hide();
    slot.Price.ShowAt(cur,Color.FromArgb(255,214,64),(int)(hit.Right-hit.Th*0.45),(int)(hit.Bottom-hit.Th*0.3),(int)(hit.Th*0.55));Status(catalogs[mode].DisplayName(item)+" · "+cur);return;}
   var modeLabel=mode=="pve"?"PvE":mode=="pvp-season"?P("PvP S · 시즌"):mode=="regular"?"PvP":null;string line;Color color;
   // A range appears only for several items sharing this exact name with clearly different prices.
   // One price: "시세 8,500 · 실수령 7,900루블" (what is left after the listing fee). A range never shows the fee.
   // The fee drops with the Intelligence Center level the player entered in the hideout window.
   double disc=Loot.Discount(HideoutLevels(mode));
   if(state=="price"){var value=N0(item.Price.Value);bool range=item.PriceMax.HasValue&&item.PriceMax.Value!=0;if(range)value+="~"+N0(item.PriceMax.Value);double net=range?0:Loot.Net(item,disc),tpv=item.TraderPrice??0;
    // A trader paying more than the flea leaves in hand: say so instead of the flea money.
    if(!range&&tpv>0&&tpv>net){var who=catalogs[mode].TraderName(item.TraderId);line=who.Length>0?P("시세 {0} · 상인 판매 {1}루블 ({2})",value,N0(tpv),who):P("시세 {0} · 상인 판매 {1}루블",value,N0(tpv));}
    else line=net>0&&net<item.Price.Value?P("시세 {0} · 실수령 {1}루블",value,N0(net)):P("현재 시세 : {0}루블",value);color=Color.FromArgb(255,214,64);}
   else if(state=="banned"){line=P("플리마켓 판매 금지");color=Color.FromArgb(235,96,80);}
   else{line=P("플리마켓 물량 없음");color=Color.FromArgb(205,205,205);}
   // No flea number (banned or no offers): the best trader buy-back price instead, so a number is always shown.
   if(state!="price"&&item.TraderPrice.HasValue&&item.TraderPrice.Value>0){var who=catalogs[mode].TraderName(item.TraderId);var tp=N0(item.TraderPrice.Value);
    line+=" · "+(!string.IsNullOrEmpty(who)?P("상인 {0}루블 ({1})",tp,who):P("상인 {0}루블",tp));}
   int th=hit.Th;var history=histories[mode];history.RefreshIfStale();var tq=tasks[mode];tq.RefreshIfStale(taskAge);
   var ids=!string.IsNullOrEmpty(item.Ids)?item.Ids:item.Id;
   var q=history.Ready?tq.For(ids,history.Completed):new string[0];var hz=history.Ready?tq.Hideout(ids,HideoutLevels(mode),EditionSkip()):new TaskIndex.HideLine[0];
   // Small line over the price, for rounds: can a trader sell them (or which quest opens the offer — gone once that quest is done).
   // Other items get the loot grade instead, in the picture's top-left under the category line (big letter, then what to do).
   string top=null;Color topColor=Color.White;bool isKey=MyKeys.IsKey(item);
   if(item.Ammo&&item.Pen<=0&&item.Damage<=0){var o=Loot.BestOffer(item.Buy,history.Ready?history.Completed:null);string who=o==null?"":catalogs[mode].TraderName(o.Trader);if(who.Length==0)who=P("상인");
    if(o==null){top=P("상인 판매 없음 · 귀한 탄");topColor=Color.FromArgb(196,140,255);}
    else if(o.Open){top=P("상인 구매 가능 · {0} Lv.{1}",who,o.Level);topColor=Color.FromArgb(128,214,140);}
    else{var quest=tq.Name(o.Quest);top=quest.Length>0?P("퀘스트 해금 필요 · {0} ({1} Lv.{2})",quest,who,o.Level):P("퀘스트 해금 필요 · {0} Lv.{1}",who,o.Level);topColor=Color.FromArgb(236,168,84);}}
   double ps=item.Ammo?0:Loot.PerSlot(item,disc);
   // Grenades and flea-banned weapons/keys are kept; other flea-banned items count if something needs them (quest, hideout,
   // barter, craft), else they are graded by the trader buy-back like anything else (cheap = 버려도 됨).
   bool used=q.Length>0||hz.Length>0||recipes[mode].For(ids).Count>0;string verdict=item.Ammo?"":Loot.Verdict(item,isKey,used);
   int gx0=(int)(hit.Left+th*0.4),gb0=RowMid(hit.Top,th); /* the grade where it always sat; the right-hand tiles are centred on the same line */var purple=Color.FromArgb(196,140,255);
   Flare fl;Flares.TryGetValue(item.Id,out fl);
   if(fl!=null&&fl.Rare)ShowGrade(slot,"SS",Color.FromArgb(255,214,64),P("꼭 챙기기"),P("매우 희귀한 신호탄"),gx0,gb0,th);
   else if(fl!=null&&(item.Ammo||item.Box))slot.Grade.Hide();
   else if(Loot.Weapon(item))slot.Grade.Hide(); /* guns: the data size is the stripped gun, a modded one is far bigger - money per slot is meaningless */ /* flare cartridges: the effect tile says what they are, not the ammo tier */
   else if(item.Id=="59faff1d86f7746c51718c9c")ShowGrade(slot,"S",Color.FromArgb(196,140,255),P("꼭 챙기기"),ps>0?P("칸당 {0}루블",N0(ps)):"",gx0,gb0,th); /* Physical Bitcoin: always S (flea-banned in PvE, its trader price undersells it) */
   else if((item.Box||item.Ammo)&&(item.Pen>0||item.Damage>0)){ /* rounds and ammo packs: their own tier (trader first, then penetration / hard-hitting), see Loot.AmmoTier */
    var o=Loot.BestOffer(item.Buy,history.Ready?history.Completed:null);char g=Loot.AmmoTier(item,o);string who=o==null?"":catalogs[mode].TraderName(o.Trader);if(who.Length==0)who=P("상인");
    string word=g=='S'?P("꼭 챙기기"):g=='A'?P("챙기기"):g=='B'?P("자리 있으면"):g=='C'?P("여유 있을 때만"):P("상인에게 쉽게 구함");
    var gc=g=='S'?Color.FromArgb(196,140,255):g=='A'?Color.FromArgb(104,176,255):g=='B'?Color.FromArgb(128,214,140):g=='C'?Color.FromArgb(205,205,205):Color.FromArgb(150,150,150);
    string power=Loot.HeavyHitter(item)?P("고데미지 {0}",item.Damage):item.Pen>=10?P("{0}클 확정 관통",item.Pen/10)+" ("+P("관통력 {0}",item.Pen)+")":P("관통력 {0}",item.Pen);string rank=item.CalCount>=3&&item.CalRank<=2?" · "+P("같은 구경 {0}위",item.CalRank):"";
    string quest=o==null||o.Open?"":tq.Name(o.Quest);string from=o==null?P("상인 판매 없음"):o.Open?P("{0} Lv.{1}",who,o.Level):quest.Length>0?P("퀘스트 해금 필요 · {0} ({1} Lv.{2})",quest,who,o.Level):P("퀘스트 해금 · {0} Lv.{1}",who,o.Level);
    // The barter/craft tiles sit at the right end of the same row: in a narrow inspect window a long line (German, Russian)
    // drops the calibre place, then the quest name, so it never runs under them.
    var uses0=recipes[mode].For(ids);int room=hit.Right-hit.Left-(int)(th*0.8)-(uses0.Any(r=>!r.Craft)?(int)(th*1.05):0)-(uses0.Any(r=>r.Craft)?(int)(th*1.05):0);
    string sub=power+rank+" · "+from;foreach(var alt in new[]{power+rank+" · "+from,power+" · "+from,power+" · "+(o==null?P("상인 판매 없음"):P("{0} Lv.{1}",who,o.Level))}){sub=alt;using(var t=RecipeButton.GradeBadge(g.ToString(),gc,word,alt,th))if(t.Width<=room)break;}
    ShowGrade(slot,g.ToString(),gc,word,sub,gx0,gb0,th);}
   else if(item.Banned&&item.Category==SpecialEquip)ShowGrade(slot,"!",purple,P("특수 아이템"),P("특수한 효과의 아이템"),gx0,gb0,th); /* Mark of The Unheard, jammers, radio transmitter... */
   else if(item.Capacity>0&&Armor.BagTier(item.Capacity,!string.IsNullOrEmpty(item.Buy))!='0'){char g=Armor.Better(Loot.Grade(ps),Armor.BagTier(item.Capacity,!string.IsNullOrEmpty(item.Buy)));ShowGrade(slot,g.ToString(),GradeColor(g),GradeWord(g),P("칸이 매우 많은 가방 ({0}칸) · 상인 판매 없음",item.Capacity),gx0,gb0,th);}
   else if(item.ArmorClass>=4&&!string.IsNullOrEmpty(item.Material)){bool buyable=!string.IsNullOrEmpty(item.Buy);char g=Armor.Better(ps>0?Loot.Grade(ps):'D',Armor.ClassTier(item.ArmorClass,buyable));
    string sub=P(buyable?"{0}클래스 · 상인 판매 있음":"{0}클래스 · 상인 판매 없음",item.ArmorClass)+(ps>0?" · "+P("칸당 {0}루블",N0(ps)):"");ShowGrade(slot,g.ToString(),GradeColor(g),GradeWord(g),sub,gx0,gb0,th);}
   else if(verdict=="grenade")ShowGrade(slot,"!",purple,P("비상용 물건"),P("수류탄 · 버리지 말고 챙기기"),gx0,gb0,th);
   else if(verdict=="gear")ShowGrade(slot,"!",purple,P("귀중한 장비"),P("플리마켓 판매 불가 · 버리지 말고 챙기기"),gx0,gb0,th);
   else if(verdict=="used")ShowGrade(slot,"!",Color.FromArgb(104,176,255),P("사용처 있음"),P("퀘스트·은신처·물물교환·제작에 쓰임"),gx0,gb0,th);
   else if(verdict=="grade"&&item.Banned&&ps<=0)ShowGrade(slot,"D",Color.FromArgb(150,150,150),P("버려도 됨"),P("플리마켓 판매 불가 · 상인 매입 없음"),gx0,gb0,th);
   else if(ps>0){char g=Loot.Grade(ps);string word=g=='S'?P("꼭 챙기기"):g=='A'?P("챙기기"):g=='B'?P("자리 있으면"):g=='C'?P("여유 있을 때만"):P("버려도 됨");
    var gc=g=='S'?Color.FromArgb(196,140,255):g=='A'?Color.FromArgb(104,176,255):g=='B'?Color.FromArgb(128,214,140):g=='C'?Color.FromArgb(205,205,205):Color.FromArgb(150,150,150);
    // Keys keep their map button in that corner: the grade goes under it.
    int gx=(int)(hit.Left+th*0.4),gb=gb0;
    ShowGrade(slot,g.ToString(),gc,word,item.Banned?P("상인가 칸당 {0}루블",N0(ps)):P("칸당 {0}루블",N0(ps)),gx,gb,th);}
   else slot.Grade.Hide();
   ShowMaterial(slot,item,gx0,gb0,th);
   int right=(int)(hit.Right-th*0.45),bottom=(int)(hit.Bottom-th*0.3);
   // The quest lines (left), hideout lines (middle) and price (right) share the bottom of the picture. On a narrow window they used
   // to run into each other: the price shrinks when it meets the others, the hideout lines move into the free gap and shrink when
   // they meet the quest lines (down to 70 %); a wide window keeps the full sizes.
   string[] ql=history.Ready?q:new string[0],hl=history.Ready&&hz!=null?hz.Select(h=>h.Text).ToArray():new string[0];
   int left=(int)(hit.Left+th*1.35);double pk,hs;int hx;PriceTag.FitBottom(top,line,ql,hl,th,left,right,(hit.Left+hit.Right)/2,out pk,out hs,out hx);
   if(top!=null)slot.Price.ShowStack(new[]{top,line},new[]{topColor,color},new[]{(int)(th*0.42*pk),(int)(th*0.55*pk)},right,bottom);else slot.Price.ShowAt(line,color,right,bottom,(int)(th*0.55*pk));
   // Keys and keycards: a button at the picture's top-left puts the key on the map (or takes it off): the green
   // "✓ 지도에 등록됨" shows at a glance that this key is already on the map.
   slot.Key.Hide();
   if(isKey){var kid=item.Id;var kname=item.Name;var info=KeyInfo(mode,kid);
    bool lab=kid=="5c94bbff86f7747ee735c08f";if(lab)info=new[]{"",P("랩 입장에 꼭 필요한 키카드입니다. 지도의 문을 여는 카드가 아니라, 랩에 들어갈 때 하나가 사용됩니다."),"","1"}; /* the Labs access card opens no lock: the tile only explains it, clicking registers nothing */
    slot.Recipe.SetKey(!lab&&MyKeys.Has(keysPath,mode,kid),(rect,on)=>KeyTip().ShowFor(rect,kid,kname,info[0],info[1],info[2],info[3]=="1",lab?"-":on?P("✓ 지도에 등록됨 · 클릭하면 등록이 풀립니다"):P("클릭하면 바로 지도에 등록됩니다"),on),
     ()=>{if(keyTip!=null)keyTip.HideTip();},
     ()=>{if(lab)return false;if(MyKeys.Has(keysPath,mode,kid))MyKeys.Remove(keysPath,mode,kid);else MyKeys.Add(keysPath,mode,kid,kname);return MyKeys.Has(keysPath,mode,kid);},lab);}
   else slot.Recipe.ClearKey();
   if(fl!=null){var f=fl;slot.Recipe.SetFlare(f.Color,f.Icon,()=>RecipeButton.FlareCard(f.Color,f.Icon,P(f.Title),P(f.Line),P(f.Gun?"SP-81 조명탄총에 넣어서 쏩니다":"손에 들고 바로 쏩니다"),f.Rare?"SS":"",th));}else slot.Recipe.ClearFlare();
   // Barter / craft icons under the weight line (top-right); the card is built only when hovered.
   var rc=recipes[mode];rc.RefreshIfStale(taskAge);var uses=rc.For(ids);
   bool hb=uses.Any(r=>!r.Craft),hc=uses.Any(r=>r.Craft);
   foreach(var r in uses.Take(24)){Icon(r.Output.Id);foreach(var p in r.Inputs)Icon(p.Id);} /* warm the first rows only */
   if(hb||hc||slot.Recipe.HasMaterial||slot.Recipe.HasKey||slot.Recipe.HasFlare)slot.Recipe.ShowFor(hb,hc,(int)(hit.Right-th*0.4),RowMid(hit.Top,th)-(int)(th*0.95+2)/2,(int)(th*0.95),k=>RecipeCard(k==1,uses,mode,disc,th));else slot.Recipe.Hide();
   if(isKey)LogMiss("key-tile",new[]{item.Name,"has="+slot.Recipe.HasKey,"visible="+slot.Recipe.Visible,"bounds="+slot.Recipe.Bounds});
   // Optional quest/hideout tags follow only after the background history snapshot is ready.
   if(history.Ready){
    // Quest use (left, orange): which quests need this item or key; nothing when none.
    if(q.Length>0)slot.Quest.ShowLines(q,Color.FromArgb(236,168,84),left,bottom,(int)(th*0.45));
    else{var d=tq.Done(ids,history.Completed);if(d.Length>0)slot.Quest.ShowLines(new[]{"✓ "+P("퀘스트 완료")+" · "+d[0]+(d.Length>1?" "+P("외 {0}개",d.Length-1):"")},Color.FromArgb(128,196,150),left,bottom,(int)(th*0.45));else slot.Quest.Hide();} /* only finished quests wanted it: say so (report #73) */
    // Hideout upgrades (centre, light blue): "발전기 V2 (3개 필요)".
    if(hz!=null&&hz.Length>0)slot.Hide.ShowLines(hz.Select(h=>h.Text).ToArray(),hz.Select(h=>h.Now?Color.FromArgb(130,192,236):Color.FromArgb(120,128,140)).ToArray(),hx,bottom,(int)(th*0.45*hs),true);else slot.Hide.Hide();
   }else{slot.Quest.Hide();slot.Hide.Hide();}
   Status(modeLabel+" · "+catalogs[mode].DisplayName(item)+" · "+line+" · tarkov.dev "+item.Updated);
  }
  // Item pictures for the barter / craft card: the map key list's cache (icons\<id>.jpg), else one background download;
  // when it lands the open card is drawn again. Nothing blocks the UI thread.
  readonly Dictionary<string,Image> icons=new Dictionary<string,Image>();readonly HashSet<string> fetching=new HashSet<string>();
  readonly Dictionary<string,int> iconTries=new Dictionary<string,int>();readonly Dictionary<string,DateTime> iconNext=new Dictionary<string,DateTime>();int iconLogged;
  Image Icon(string id){
   Image img;if(string.IsNullOrEmpty(id))return null;if(icons.TryGetValue(id,out img))return img;
   var dir=Path.Combine(store,"icons");var file=Path.Combine(dir,id+".jpg");
   if(File.Exists(file)){try{using(var ms=new MemoryStream(File.ReadAllBytes(file)))using(var raw=Image.FromStream(ms))img=new Bitmap(raw);icons[id]=img;return img;}catch{}}
   // A failed download is tried again 20 s later, three tries in all (the first request of a run can fail; before, one
   // failure left "?" for the whole run). While waiting it stays in fetching: no retry storm while a window is dragged.
   int tries=0;lock(iconTries){DateTime next;iconTries.TryGetValue(id,out tries);if(iconNext.TryGetValue(id,out next)&&DateTime.UtcNow>=next&&tries<3){fetching.Remove(id);iconNext.Remove(id);}}
   if(fetching.Add(id))System.Threading.Tasks.Task.Run(()=>{try{var bytes=ModePulse.FandomMarkers.ItemIcon(id);Directory.CreateDirectory(dir);File.WriteAllBytes(file,bytes);}
    catch(Exception e){lock(iconTries){iconTries[id]=tries+1;iconNext[id]=DateTime.UtcNow.AddSeconds(20);if(tries==0&&iconLogged++<5)Console.Error.WriteLine("item icon "+id+": "+(e.InnerException??e).Message);}return;}
    var host=slots.Select(x=>x.Recipe).FirstOrDefault(x=>x!=null&&x.IsHandleCreated);if(host!=null)try{host.BeginInvoke((Action)(()=>{fetching.Remove(id);foreach(var sl in slots)sl.Recipe.RefreshTip();}));}catch{}});
   return null;
  }
  // The grade mark in the picture's top-left (under the category line, or under the map button on keys), bottom-aligned at bottom.
  // Flares with an effect: the tile icon and its card (yellow and white flares have none and get no tile).
  sealed class Flare{public Color Color;public int Icon;public string Title,Line;public bool Rare,Gun;}
  static readonly Dictionary<string,Flare> Flares=new Dictionary<string,Flare>{
   {"6217726288ed9f0845317459",new Flare{Color=Color.FromArgb(108,230,146),Icon=0,Title="플레어 탈출",Line="플레어 탈출구에서 쏘면 탈출할 수 있습니다"}},
   {"62389aaba63f32501b1b444f",new Flare{Color=Color.FromArgb(108,230,146),Icon=0,Title="플레어 탈출",Line="플레어 탈출구에서 쏘면 탈출할 수 있습니다",Gun=true}},
   {"62389ba9a63f32501b1b4451",new Flare{Color=Color.FromArgb(255,96,96),Icon=1,Title="보급 호출",Line="하늘에 쏘면 보급품이 떨어집니다",Gun=true}},
   {"66d97834d2985e11480d5c1e",new Flare{Color=Color.FromArgb(96,168,255),Icon=2,Title="박격포 호출",Line="하늘에 쏘면 하늘에서 박격포가 떨어집니다",Gun=true}},
   {"62178c4d4ecf221597654e3d",new Flare{Color=Color.FromArgb(255,96,96),Icon=1,Title="보급 호출",Line="하늘에 쏘면 보급품이 떨어집니다"}},
   {"66d98233302686954b0c6f81",new Flare{Color=Color.FromArgb(96,168,255),Icon=2,Title="박격포 호출",Line="하늘에 쏘면 하늘에서 박격포가 떨어집니다"}},
   {"635267f063651329f75a4ee8",new Flare{Color=Color.FromArgb(255,214,64),Icon=3,Title="아군 신호",Line="하늘에 쏘면 주변의 보스와 경호원·스캐브가 아군이 됩니다",Rare=true,Gun=true}}};
  // The map key list's data for one key (quest-places cache): [where it opens, description, wiki page, keycard 1/0].
  string[] KeyInfo(string mode,string id){
   try{var root=ModePulse.FandomMarkers.Parsed(ModePulse.Quests.CachePath(store,mode));var keys=root!=null&&root.Contains("keys")?root["keys"] as System.Collections.IDictionary:null;
    var d=keys!=null&&keys.Contains(id)?keys[id] as System.Collections.IDictionary:null;if(d==null)return new[]{"","","","0"};
    var names=root.Contains("mapNames")?root["mapNames"] as System.Collections.IDictionary:null;var where=new List<string>();
    foreach(System.Collections.DictionaryEntry m in (System.Collections.IDictionary)d["maps"]){var n=names!=null&&names.Contains(m.Key)?Convert.ToString(names[m.Key]):Convert.ToString(m.Key);where.Add(n+" "+P("{0}곳",Convert.ToInt32(m.Value)));}
    return new[]{string.Join(" · ",where),d.Contains("description")?Convert.ToString(d["description"]):"",d.Contains("wiki")?Convert.ToString(d["wiki"]):"",Convert.ToBoolean(d["card"])?"1":"0"};}
   catch{return new[]{"","","","0"};}
  }
  PriceKeyTip keyTip;PriceKeyTip KeyTip(){if(keyTip==null)keyTip=new PriceKeyTip(store);return keyTip;}
  // The line the grade mark (left) and the hover tiles (right) share: the grade badge middle at its old spot (bottom th*2.95, ~th*1.2 tall).
  static int RowMid(int top,int th){return (int)(top+th*2.95-(th*1.2f+4)/2);}
  static Color GradeColor(char g){return g=='S'?Color.FromArgb(196,140,255):g=='A'?Color.FromArgb(104,176,255):g=='B'?Color.FromArgb(128,214,140):g=='C'?Color.FromArgb(205,205,205):Color.FromArgb(150,150,150);}
  static string GradeWord(char g){return g=='S'?P("꼭 챙기기"):g=='A'?P("챙기기"):g=='B'?P("자리 있으면"):g=='C'?P("여유 있을 때만"):P("버려도 됨");}
  static readonly Dictionary<string,string> MatNames=new Dictionary<string,string>{{"Aramid","아라미드"},{"UHMWPE","초고분자량 폴리에틸렌"},{"Titan","티타늄"},{"Combined","복합 재료"},{"Aluminium","알루미늄"},{"ArmoredSteel","강철"},{"Ceramic","세라믹"},{"Glass","유리"}};
  static string MatName(string id){string k;return MatNames.TryGetValue(id??"",out k)?P(k):id;}
  // Under the grade: a shield in the material's tier colour; hovering lists all 8 materials best first (this one green).
  void ShowMaterial(Slot slot,Item item,int left,int gradeBottom,int th){
   int rank=Armor.Rank(item.Material);if(rank<0){slot.Recipe.ClearMaterial();return;}
   char tier=Armor.Tier(rank);var c=GradeColor(tier);int n=Armor.Ranked.Length;
   string sub=rank==0?P("8가지 재질 중 가장 좋습니다"):rank<=2?P("8가지 재질 중 좋은 편입니다"):rank<=4?P("8가지 재질 중 중간입니다"):rank==5?P("8가지 재질 중 좋지 않은 편입니다"):P("8가지 재질 중 가장 좋지 않은 편입니다");
   var names=new string[n];var wear=new string[n];var rep=new string[n];var wl=new int[n];var rl=new int[n];
   for(int i=0;i<n;i++){var m=Armor.Ranked[i];names[i]=MatName(m.Id);wear[i]=P(Armor.WearWord(m.Wear));rep[i]=P(Armor.RepairWord(m.Repair));wl[i]=6-Armor.WearLevel(m.Wear);rl[i]=6-Armor.RepairLevel(m.Repair); /* fuller = sturdier / repairs better */}
   string title=P("{0} 재질 · {1}티어",MatName(item.Material),tier);
   slot.Recipe.SetMaterial(c,tier.ToString(),()=>RecipeButton.MaterialCard(c,tier.ToString(),title,sub,P("재질 순위"),P("내구성 · 소모 속도"),P("수리 효율 · 최대 내구도 감소"),names,wear,wl,rep,rl,rank,P("아이콘이 많이 찰수록 단단하고 수리해도 덜 줄어듭니다"),th));
  }
  // Trader faces (icons\trader-<id>.png, the restock card's cache), else one background download.
  readonly Dictionary<string,Image> faces=new Dictionary<string,Image>();
  Image Face(string id){
   Image img;if(string.IsNullOrEmpty(id))return null;if(faces.TryGetValue(id,out img))return img;var file=Path.Combine(store,"icons","trader-"+id+".png");
   if(File.Exists(file)){try{using(var ms=new MemoryStream(File.ReadAllBytes(file)))using(var raw=Image.FromStream(ms))img=new Bitmap(raw);faces[id]=img;return img;}catch{}}
   if(fetching.Add("trader-"+id))System.Threading.Tasks.Task.Run(()=>{try{var png=ModePulse.FandomMarkers.Webp("https://assets.tarkov.dev/"+id+".webp");Directory.CreateDirectory(Path.GetDirectoryName(file));File.WriteAllBytes(file+".tmp",png);File.Move(file+".tmp",file);}catch{return;}
    var host=slots.Select(x=>x.Recipe).FirstOrDefault(x=>x!=null&&x.IsHandleCreated);if(host!=null)try{host.BeginInvoke((Action)(()=>{foreach(var sl in slots)sl.Recipe.RefreshTip();}));}catch{}});
   return null;
  }
  void ShowGrade(Slot slot,string mark,Color c,string word,string sub,int left,int middle,int th){using(var b=RecipeButton.GradeBadge(mark,c,word,sub,th))slot.Grade.ShowBitmap(b,left,middle-b.Height/2);} /* centred on the tile row so both read as one line */
  // The hover card for one kind: best deals first (what comes out minus what goes in, both valued at what the player would get
  // selling them: flea money in hand after the fee, or the trader buy-back when higher). Unknown prices go last.
  static readonly string SpecialEquip=Catalog.CategoryKey("special-equipment");
  static readonly string SpecialSights=Catalog.CategoryKey("special-purpose-sights"); /* thermal and night-vision scopes */
  Bitmap RecipeCard(bool craft,List<Recipes.Recipe> all,string mode,double disc,int th){
   var cat=catalogs[mode];var tq=tasks[mode];var history=histories[mode];var done=history.Ready?history.Completed:null;
   var stations=new Dictionary<string,string>();foreach(var s in tq.Stations)stations[s.Id]=s.Name;
   var rows=new List<KeyValuePair<double,RecipeButton.Row>>();
   foreach(var r in all){if(r.Craft!=craft)continue;string name=cat.NameOf(r.Output.Id);if(name.Length==0)continue;
    // A flea-banned part is worth more than its trader price (secure containers, marked keys...): no rouble verdict then.
    bool known=true,banned=false;double cost=0;var ins=new List<string>();var cnt=new List<int>();
    foreach(var p in r.Inputs){var pi=cat.ById(p.Id);double v=Loot.Sell(pi,disc);if(v<=0)known=false;if(pi!=null&&pi.Banned)banned=true;cost+=v*p.Count;ins.Add(p.Id);cnt.Add(p.Count);}
    var oi=cat.ById(r.Output.Id);double gain=Loot.Sell(oi,disc)*r.Output.Count;if(gain<=0)known=false;if(oi!=null&&oi.Banned)banned=true;
    string where;if(craft){if(!stations.TryGetValue(r.Where,out where))where="";}else where=cat.TraderName(r.Where);
    var detail=(where.Length>0?where+" ":"")+"Lv."+r.Level;
    if(craft&&r.Seconds>0){int h=r.Seconds/3600,m=r.Seconds%3600/60;detail+=" · "+(h>0?P("{0}시간 {1}분",h,m):P("{0}분",Math.Max(1,m)));}
    if(r.Quest.Length>0&&(done==null||!done.Contains(r.Quest))){var qn=tq.Name(r.Quest);if(qn.Length>0)detail+=" · "+P("퀘스트 {0} 완료 시",qn);}
    double profit=gain-cost;string verdict;Color vc;
    // Flea-banned parts are valued at their trader price (Loot.Sell). A flea-banned barter result cannot be bought on the
    // flea at all: it is a rare item, so the row says so instead of a rouble verdict (its trader price undervalues it).
    bool rare=!craft&&oi!=null&&oi.Banned;
    // Not on the flea and no trader sells it for money: this barter is the only way to buy it. A modded weapon (preset)
    // never counts: the same gun can be built from its parts, so it says which rare scope it carries instead, if any.
    bool preset=oi!=null&&!string.IsNullOrEmpty(oi.Parts);bool only=rare&&!preset&&string.IsNullOrEmpty(oi.Buy);
    string scope=null;if(preset)foreach(var pid in oi.Parts.Split(',')){var pi=cat.ById(pid);if(pi!=null&&pi.Category==SpecialSights){scope=cat.NameOf(pid);break;}}
    if(scope!=null)detail=P("희귀 스코프 장착 · {0}",scope)+(detail.Length>0?" · "+detail:"");
    if(only){verdict=P("물물교환으로만 구매 가능 · 상점·플리마켓 구매 불가");vc=Color.FromArgb(255,204,92);}
    else if(rare){verdict=P("플리마켓에서 못 사는 희귀 아이템 · 물물교환으로 획득");vc=Color.FromArgb(196,140,255);}
    else if(!known){verdict=P("가격 정보 없음");vc=Color.FromArgb(140,148,164);}
    else if(profit>0){verdict=craft?P("만들면 {0}루블 이득",N0(profit)):P("교환하면 {0}루블 이득",N0(profit));vc=Color.FromArgb(128,214,140);}
    else{verdict=P("재료가 {0}루블 더 비쌈 · 재료를 파세요",N0(-profit));vc=Color.FromArgb(236,140,96);}
    string sum=rare?(cost>0?P("재료 합계 {0}루블",N0(cost)):null):known?P("재료 합계 {0} → 결과물 {1}루블",N0(cost),N0(gain)):null;if(sum!=null&&banned&&!rare)sum+=" · "+P("플리마켓 금지 물건은 상인 매입가로 계산");
    rows.Add(new KeyValuePair<double,RecipeButton.Row>(only?double.MaxValue:rare?double.MaxValue/2:known?profit:double.MinValue,new RecipeButton.Row{Only=only,Name=name,Detail=detail,Verdict=verdict,VerdictColor=vc,Sum=sum,InIds=ins.Take(8).ToArray(),InCounts=cnt.Take(8).ToArray(),MoreInputs=Math.Max(0,ins.Count-8),OutId=r.Output.Id,OutCount=r.Output.Count}));}
   if(rows.Count==0)return null;
   // Every recipe; only when the card would not fit the screen's height are the last ones folded into "외 N개".
   var sorted=rows.OrderByDescending(x=>x.Key).Select(x=>x.Value).ToArray();int maxH=(int)(System.Windows.Forms.Screen.PrimaryScreen.Bounds.Height*0.94);
   // GP coin feeds 397 barters: how many rows fit is worked out from the card's layout (no trial bitmaps), and only the
   // rows shown ask for their icons.
   bool sums=sorted.Any(x=>!string.IsNullOrEmpty(x.Sum));int n=RecipeButton.FitRows(sorted.Length,sums,craft,th,maxH);var shown=sorted.Take(n).ToArray();
   foreach(var row in shown){row.Inputs=row.InIds.Select(Icon).ToArray();row.Output=Icon(row.OutId);}
   return RecipeButton.Card(craft?1:0,craft?P("제작 {0}개",rows.Count):P("물물교환 {0}개",rows.Count),shown,n<sorted.Length?P("외 {0}개",sorted.Length-n):null,craft?P("시세 기준 · 연료 제외"):null,th);
  }
  // Name lookup; the magnifier icon left of the title often reads as a stray letter ("P Military cable ...").
  static Item FindTitle(Catalog catalog,string text){var item=catalog.Find(text);if(item==null){var m=Regex.Match(text??"",@"^\S{1,2}\s+(.+)$");if(m.Success)item=catalog.Find(m.Groups[1].Value);}return item;}
  // One capture: find inspect title bars, read the one nearest the click first, stop at the first catalog hit.
  // deep: the costly second chances (category line, binarized re-read, English OCR) only on the later attempts;
  // the early ones are quick so a slowly drawn window is caught as soon as it is readable.
  Hit Scan(IntPtr game,int clickX,int clickY,List<Hit> skip,bool deep){
   Bitmap frame=null;Hit old=null;
   try{
    // Re-read: the main app moves RaidLogs to the running game's install (Steam vs BSG launcher) after this worker started.
    try{var lr=Convert.ToString(Registry.GetValue(@"HKEY_CURRENT_USER\Software\ModeSwitch","RaidLogs",""));if(!string.IsNullOrEmpty(lr)&&lr!=logRoot){logRoot=lr;foreach(var qh in histories.Values)qh.Use(lr);}}catch{}
    var mode="";try{mode=PriceLog.ReadLogMode(logRoot);}catch{}
    frame=Desktop.Grab(game);
    if(mode.Length==0){
     // Mode footer: lower-left 40% width / 4% height, enlarged for small grey text.
     var modeBytes=Desktop.CropPng(frame,0,(int)(frame.Height*.96),(int)(frame.Width*.40),(int)(frame.Height*.04),2);
     mode=Core.Mode(Ocr(modeBytes,eng));
    }
    if(string.IsNullOrEmpty(mode)){Status(P("게임 모드(PvE·PvP)를 알 수 없습니다 · 레이드 시작 알림 설정에서 로그 폴더를 확인하세요."));return null;}
    var catalog=catalogs[mode];catalog.RefreshIfStale(refreshAge);
    int w,h;var pixels=Desktop.Sample(frame,2048,out w,out h);
    var bars=Core.TitleBars(pixels,w,h).ToList();int pass=Core.Found;pixels=null;lastBars=bars.Count;
    if(bars.Count==0)return null;
    if(!catalog.Ready){Status(P("{0} · 시세 데이터를 받는 중입니다. 잠시 뒤 다시 조사해 주세요.",mode));return null;}
    double f=(double)frame.Width/w;var bounds=Desktop.Bounds(game);double cx=(clickX-bounds.X)/f,cy=(clickY-bounds.Y)/f;
    bars=bars.OrderBy(b=>Math.Pow(b.X+b.W/2.0-cx,2)+Math.Pow(b.Y+b.H/2.0-cy,2)).ToList();
    var texts=new List<string>();
    foreach(var bar in bars){
     // Only the grey title strip (about 2/3 of the detected band); the line below it confuses OCR.
     var png=Desktop.TitlePng(frame,(int)(bar.X*f),(int)(bar.Y*f),(int)(bar.W*f),(int)(bar.H*f*0.67));
     Item item=null;string text="";var pr=Paddle();
     if(pr!=null){try{double conf;text=pr.Recognize(frame,new Rectangle((int)(bar.X*f),(int)(bar.Y*f),(int)(bar.W*f),(int)(bar.H*f*0.67)),out conf);if(!string.IsNullOrEmpty(text)){texts.Add("["+paddleModel.Split('_')[0]+"] "+text);item=FindTitle(catalog,text);}}catch(Exception ex){LogMiss("paddle-error",new[]{ex.Message});}}
     if(item==null&&(deep||pr==null)){var w2=Ocr(png,main);if(!string.IsNullOrEmpty(w2)){texts.Add(w2);item=FindTitle(catalog,w2);text=w2;}}
     if(string.IsNullOrEmpty(text))continue;
     if(item==null&&deep&&alt!=null){var t2=Ocr(png,alt);if(!string.IsNullOrEmpty(t2)){texts.Add(t2);item=FindTitle(catalog,t2);}}
     // Any reading with a letter or digit gets the second chance: garbled titles like '入 타 p F-I 丁五' have no two in a row.
     bool readable=Regex.IsMatch(text,"[A-Za-z가-힣0-9]",RegexOptions.IgnoreCase);
     // Only digits, slashes and spaces ("440/440 100/100": the raid inventory health readout has a red mark like the close button) is never an item name: no second chance, next bar.
     if(item==null&&Regex.IsMatch(text,"^[0-9/ .,:%]+$")){texts.Add("(digits only, not a title)");continue;}
     if(item==null&&!readable)texts.Add(P("(2차 건너뜀)"));
     if(item==null&&deep&&readable){
      // Second chance, only on a miss (costs one or two more OCR passes, ~20-100 ms each): read the category
      // line under the title ("Weapons > Throwables") and match within that category; then a binarized re-read.
      int bx=(int)(bar.X*f),by=(int)(bar.Y*f),bw=(int)(bar.W*f),bh=(int)(bar.H*f);string category="",again="";
      try{
       category=Ocr(Desktop.TextPng(frame,bx,by+(int)(bh*0.8),(int)(bw*0.6),(int)(bh*0.75),330,2,true),eng);
       item=catalog.FindInCategory(text,category);
       if(item==null){again=Ocr(Desktop.TextPng(frame,bx,by,bw,(int)(bh*0.67),450,3,true),main);
        if(!string.IsNullOrEmpty(again)){texts.Add(again);item=FindTitle(catalog,again);if(item==null)item=catalog.FindInCategory(again,category);}}
      }catch(Exception ex){LogMiss("ocr-error",new[]{ex.Message});texts.Add(P("2차 오류: {0}",Language.Error(ex)));}
      if(item==null){texts.Add("["+(category??"").Trim()+"] bar "+bx+","+by+" "+bw+"x"+bh);
       // Keep what was actually read (title + category line, game pixels) for diagnosing misses: price-miss-debug.png.
       try{var dbg=Desktop.CropPng(frame,bx-(int)(bh*0.8),by-(int)(bh*0.3),bw+(int)(bh*2.5),(int)(bh*2.4),1);File.WriteAllBytes(Path.Combine(store,"price-miss-debug.png"),dbg);}catch{}}
     }
     if(item!=null){
      // Window geometry in frame pixels: right edge = title text end + close button; panel bottom = top of the button row.
      int th=(int)(bar.H*f),top=(int)(bar.Y*f),right=(int)((bar.X+bar.W)*f+th*1.07);
      int bottom=Desktop.PanelBottom(frame,right,top+th,th);
      // A bag/rig/case opened with 열기 has the same title bar but no inspect button row: only the inspect window gets a price.
      if(item.Grid&&(bottom<top+th*6||bottom>top+th*16))continue;
      if(bottom<0)bottom=top+(int)(th*10.8);
      // Close button: TitleBars ends the title 5 sampled px before the red button starts; centre is ~1/3 bar height in.
      int start=bounds.X+(int)((bar.X+bar.W+5)*f);
      var hit=new Hit{Item=item,Mode=mode,Th=th,Right=bounds.X+right,Left=bounds.X+(int)(bar.X*f),Bottom=bounds.Y+bottom,Top=bounds.Y+top,Start=start,
       Cx=start+(int)(th*0.33),Cy=bounds.Y+top+(int)(th*0.33),R=Math.Max(6,(int)(th*0.2)),W=(int)(bar.W*f),Pass=pass};
      // A window whose price is already shown (same item, same place): look for the newly opened one first.
      bool isOld=false;if(skip!=null)foreach(var o in skip)if(o!=null&&item.Id==o.Item.Id&&Math.Abs(hit.Top-o.Top)<=o.Th&&Math.Abs(start-o.Start)<=o.Th)isOld=true;
      if(isOld){hit.Old=true;old=hit;continue;}
      return hit;}
    }
    if(old!=null)return old;
    // Early quick attempts often see a window still being drawn: only the later (deep) ones report a miss.
    if(deep){Status(P("{0} · 이름을 읽지 못했습니다 (조사 창이 아니었다면 괜찮습니다): {1}",mode,string.Join(" / ",texts))+" · "+frame.Width+"x"+frame.Height); /* the captured size: misses differ by screen shape */if(texts.Count>0)LogMiss(mode,texts);}return null;
   }finally{if(frame!=null)frame.Dispose();}
  }
  // Full search: is an inspect title bar still at the shown window's place (within one bar height)?
  // Returns the close-button centre there, or a drag offset (Moved) for the same title elsewhere, or null.
  sealed class Found{public int Cx,Cy,Dx,Dy;public bool Moved;}
  Found FindWindow(IntPtr game,Hit shown,out int count){
   Bitmap frame=null;count=0;
   try{
    frame=Desktop.Grab(game);int w,h;var px=Desktop.Sample(frame,2048,out w,out h);double f=(double)frame.Width/w;var bounds=Desktop.Bounds(game);
    var bars=Core.TitleBars(px,w,h,shown!=null?shown.Pass:0).ToList();count=bars.Count;Found moved=null;
    foreach(var bar in bars){
     int th=(int)(bar.H*f),top=bounds.Y+(int)(bar.Y*f),start=bounds.X+(int)((bar.X+bar.W+5)*f);
     if(Math.Abs(top-shown.Top)<=shown.Th&&Math.Abs(start-shown.Start)<=shown.Th)return new Found{Cx=start+(int)(th*0.33),Cy=top+(int)(th*0.33)};
     // Dragged window: the same title (same bar width and height) elsewhere. No OCR needed, the tags just move.
     if(moved==null&&shown.W!=0&&Math.Abs((int)(bar.W*f)-shown.W)<=(int)(f*1.5)+1&&Math.Abs(th-shown.Th)<=(int)f+1)moved=new Found{Moved=true,Dx=start-shown.Start,Dy=top-shown.Top};
    }
    return moved;
   }finally{if(frame!=null)frame.Dispose();}
  }
  // Nothing recognised after an inspect click: the screen (reduced to 1600 px) goes to price-miss-frame.jpg, with a
  // log line, at most every 20 s. Local only; it shows what the title-bar search or OCR missed.
  // Today's inspect outcomes for the owner's usage stats (the main app sends one flag per kind per day, no item names):
  // price-day.txt "yyyy-MM-dd shown nowindow unread". 0 = price shown, 1 = no inspect window found, 2 = name not read.
  void Outcome(int k){try{var p=Path.Combine(store,"price-day.txt");var d=DateTime.UtcNow.ToString("yyyy-MM-dd");var n=new int[3];
    var t=File.Exists(p)?File.ReadAllText(p).Split(' '):new string[0];if(t.Length==4&&t[0]==d)for(int i=0;i<3;i++)int.TryParse(t[i+1],out n[i]);
    n[k]++;File.WriteAllText(p,d+" "+n[0]+" "+n[1]+" "+n[2]);}catch{}}
  void SaveMissFrame(IntPtr game,string why){
   var now=DateTime.UtcNow;if(now<missFrameAt)return;missFrameAt=now.AddSeconds(20);
   Bitmap frame=null,small=null;
   try{frame=Desktop.Grab(game);double kk=Math.Min(1.0,1600.0/frame.Width);small=new Bitmap(frame,(int)(frame.Width*kk),(int)(frame.Height*kk));
    small.Save(Path.Combine(store,"price-miss-frame.jpg"),System.Drawing.Imaging.ImageFormat.Jpeg);LogMiss("inspect",new[]{why});}catch{}finally{if(small!=null)small.Dispose();if(frame!=null)frame.Dispose();}
  }
  // The quick close check misjudged an open window: keep the evidence (grab around the button) for diagnosis.
  void LogCloseMiss(Hit shown,Found again){
   try{Desktop.SaveGrab(shown.Cx-4*shown.R,shown.Cy-2*shown.R,6*shown.R,4*shown.R,Path.Combine(store,"price-close-debug.png"));
    LogMiss("close-check",new[]{P("{0} 기대 위치 {1},{2} → 실제 {3},{4}",shown.Item.Name,shown.Cx,shown.Cy,again.Cx,again.Cy)});}catch{}
  }
  // Overlapping inspect windows: the one opened or clicked last is on top (the game raises a clicked window).
  // A window under another one that overlaps it shows no tags (they would sit on top of the upper window) until it is uncovered.
  static Rectangle WindowRect(Hit h){return Rectangle.FromLTRB(h.Left-(int)(h.Th*0.3),h.Top,h.Right,h.Bottom+(int)(h.Th*1.2));}
  bool Covered(Slot s){if(s.Shown==null)return false;var a=WindowRect(s.Shown);foreach(var o in slots)if(o!=s&&o.Shown!=null&&o.Z>s.Z&&a.IntersectsWith(WindowRect(o.Shown)))return true;return false;}
  void UpdateCovers(){foreach(var s in slots){if(s.Shown==null)continue;bool c=Covered(s);if(c!=s.Covered){if(c){s.Price.Hide();s.Key.Hide();s.Recipe.Hide();s.Covered=true;}else{s.Covered=false;ShowPrice(s.Shown,s);}}}}
  void RaiseAt(int x,int y){Slot best=null;foreach(var s in slots)if(s.Shown!=null&&WindowRect(s.Shown).Contains(x,y)&&(best==null||s.Z>best.Z))best=s;
   if(best!=null){int top=0;foreach(var s in slots)if(s.Shown!=null&&s.Z>top)top=s.Z;if(best.Z<top){zc++;best.Z=zc;UpdateCovers();}}}
  static bool SamePlace(Hit a,Hit b){return Math.Abs(a.Top-b.Top)<=a.Th&&Math.Abs(a.Start-b.Start)<=a.Th;}
  void HideSlot(Slot s){s.Price.Hide();s.Key.Hide();s.Recipe.Hide();s.Shown=null;s.Covered=false;if(zc!=0)UpdateCovers();}
  List<Hit> ShownHits(){return slots.Where(s=>s.Shown!=null).Select(s=>s.Shown).ToList();}
  // The window's own slot (same place: a new window opened over an old one replaces it), else a free one, else the oldest.
  void Place(Hit hit,long now){
   Slot target=slots.FirstOrDefault(s=>s.Shown!=null&&SamePlace(s.Shown,hit))??slots.FirstOrDefault(s=>s.Shown==null)??slots.OrderBy(s=>s.At).First();
   zc++;target.Z=zc;target.Covered=false;target.Shown=hit;target.At=now;target.Next=now+400;ShowPrice(hit,target);UpdateCovers();
  }

  public int Run(){
   try{
    Language.Reload();
    Health("starting");Status(P("켜는 중 · 글자 인식(OCR)을 준비하고 있습니다."));
    // Titles are read in the game's own text language (Game.ini "Language"), matched against names in that language.
    gameLang=GameLanguage.Api(gameIni);
    main=WinOcr.Engine(GameLanguage.OcrTag(gameLang));eng=WinOcr.Engine("en");gameOcr=main!=null;
    paddleModel=OcrModels.ModelFor(gameLang);
    OcrModels.Ready(store,paddleModel);
    // Only a language with no BlueAsh model and no Windows OCR is offered for install (ocr-missing.txt -> BlueAsh's one-click
    // install); a missing English pack is no longer asked for.
    var missing=new List<string>();if(main==null&&string.IsNullOrEmpty(paddleModel))missing.Add(GameLanguage.Capability(gameLang)+"\t"+gameLang);
    try{File.WriteAllLines(Path.Combine(store,"ocr-missing.txt"),missing.ToArray(),new UTF8Encoding(false));}catch{}
    if(main==null)main=eng;if(main==null)main=OcrEngine.TryCreateFromUserProfileLanguages();
    if(main==null&&string.IsNullOrEmpty(paddleModel))throw new Exception(P("Windows 글자 인식(OCR) 언어가 없습니다. BlueAsh 알림을 눌러 설치하세요."));
    if(eng==null)eng=main;
    // Second reader for titles the game-language OCR misses (English model names inside Korean titles, etc.).
    alt=ReferenceEquals(eng,main)?null:eng;
    logRoot=Convert.ToString(Registry.GetValue(@"HKEY_CURRENT_USER\Software\ModeSwitch","RaidLogs",""))??"";
    // Price tables: disk cache is usable at once; downloads run on a background thread every 10 minutes.
    foreach(var m in Catalog.Modes){var c=new Catalog(m,store,gameLang);c.LoadCache();catalogs[m]=c;}
    var mode="";try{mode=PriceLog.ReadLogMode(logRoot);}catch{}if(mode.Length>0)catalogs[mode].RefreshIfStale(refreshAge);
    // Quest needs per item: cached, refreshed every 6 h in the background.
    foreach(var m in Catalog.Modes){var t=new TaskIndex(m,store);t.LoadCache();tasks[m]=t;var rc=new Recipes(m,store);rc.LoadCache();recipes[m]=rc;}if(mode.Length>0)tasks[mode].RefreshIfStale(taskAge);
    // Completed quests/reset history is read in the background, at most every 30 s per mode.
    Quests.CacheFile=Path.Combine(store,"quest-log-index.json");
    foreach(var m in Catalog.Modes)histories[m]=new QuestHistory(logRoot,m);
    if(mode.Length>0)histories[mode].RefreshIfStale();
    // Up to three inspect windows at once (compare two items side by side): each slot has its own price / quest /
    // hideout tags, close check and drag follow. A new inspect click keeps the others and looks for the new window.
    for(int i=0;i<3;i++){var p=new PriceTag();var qt=new PriceTag();var ht=new PriceTag();var gt=new PriceTag();p.Linked.Add(qt);p.Linked.Add(ht);p.Linked.Add(gt);slots.Add(new Slot{Price=p,Quest=qt,Hide=ht,Grade=gt,Key=new KeyButton(),Recipe=new RecipeButton()});}
    Loop();
    return 0;
   }catch(Exception ex){if(!parent.HasExited){try{Console.Error.WriteLine(ex);Console.Error.WriteLine(ex.GetType().Name+": "+ex.Message);Console.Error.Flush();}catch{} /* into price-error.log (last line = what the report quotes): the price-crash report said only "exit 1" */
     LogMiss("error",new[]{ex.Message});Status(P("시세 인식 오류: {0}",Language.Error(ex)));Health("error");}return parent.HasExited?0:1;}
   finally{foreach(var s in slots)foreach(var t in new Form[]{s.Price,s.Quest,s.Hide,s.Grade,s.Key,s.Recipe})if(t!=null)t.Dispose();}
  }
  void Loop(){
   var trigger=new ClickTrigger();trigger.Reset();
   var clock=trigger.Clock;var game=IntPtr.Zero;long nextGame=0,nextPhase=0;var phase="unknown";
   // Scheduled captures: inspect (find the newly opened window), relocate (a slot's window moved or was covered), restore (after Alt+Tab).
   var jobs=new List<Job>();var lost=new List<Hit>();long lostUntil=0;
   Status(P("켜짐 · 아이템을 우클릭 → 조사하면 시세를 띄웁니다."));
   while(true){
    // This loop wakes about 4x/s; the 20 ms mouse sampling happens inside ClickTrigger.Wait.
    Pump();long now=clock.ElapsedMilliseconds;if(paddle==null)Paddle();CheckHealth();
    var historyChanged=new HashSet<string>();foreach(var p in histories)if(p.Value.Poll())historyChanged.Add(p.Key);
    if(now>=nextGame){nextGame=now+250;var was=game;game=Desktop.Game();
     if(game==IntPtr.Zero){var hits=ShownHits();if(hits.Count>0){lost=hits;lostUntil=now+600000;}foreach(var s in slots)if(s.Shown!=null)HideSlot(s);jobs.Clear();trigger.Reset();}
     else if(was==IntPtr.Zero&&lost.Count>0){if(now<lostUntil)foreach(var l in lost)foreach(var d in new[]{400,1000})jobs.Add(new Job{At=now+d,Kind="restore",X=(l.Left+l.Right)/2,Y=l.Top});lost=new List<Hit>();}}
    if(game==IntPtr.Zero){System.Threading.Thread.Sleep(250);continue;}
    if(now>=nextPhase){nextPhase=now+1000;phase=PriceLog.RaidPhase(raidState,parentId);}
    // Closing the inventory (Tab) or a window gives no click to react to: watch each window's close button.
    // A failed quick check is confirmed with a full title-bar search: a moved window is followed, a covered or
    // replaced one is read again where it was, and only when no title bar is left is the slot hidden.
    foreach(var s in slots){var shown=s.Shown;if(shown==null||now<s.Next)continue;
     s.Next=now+(shown.FullOnly?600:250);
     if(!shown.FullOnly&&Desktop.StillOpen(shown.Cx,shown.Cy,shown.R))continue;
     Found again=null;int bars=0;try{again=FindWindow(game,shown,out bars);}catch{}
     if(again!=null&&again.Moved){
      shown.Left+=again.Dx;shown.Right+=again.Dx;shown.Start+=again.Dx;shown.Cx+=again.Dx;shown.Top+=again.Dy;shown.Bottom+=again.Dy;shown.Cy+=again.Dy;
      shown.FullOnly=false;ShowPrice(shown,s);UpdateCovers();
     }else if(again!=null){
      if(!shown.FullOnly)LogCloseMiss(shown,again);
      shown.Cx=again.Cx;shown.Cy=again.Cy;shown.FullOnly=!Desktop.StillOpen(shown.Cx,shown.Cy,shown.R);
     }else if(bars>0){
      // The close button is gone: hide at once (a slow re-read must not leave the tag over the game); the relocate shows it again if the window only moved.
      s.Price.Hide();s.Key.Hide();s.Recipe.Hide();
      jobs.Add(new Job{At=now,Kind="relocate",Slot=s,X=(shown.Left+shown.Right)/2,Y=shown.Top});s.Next=now+600;}
     else HideSlot(s);}
    foreach(var s in slots)if(s.Shown!=null&&historyChanged.Contains(s.Shown.Mode))ShowPrice(s.Shown,s);
    // Wait for a click no longer than the next job or close check (at most 250 ms).
    long wait=250;foreach(var j in jobs)wait=Math.Min(wait,j.At-now);foreach(var s in slots)if(s.Shown!=null)wait=Math.Min(wait,s.Next-now);
    int ev=trigger.Wait(phase=="started",(int)Math.Max(0,wait));now=clock.ElapsedMilliseconds;
    if(ev==ClickTrigger.Inspect){
     // Inspect window appears a few frames after the menu click; slow first-time model loads can delay it:
     // keep trying up to 2.8 s, stopping at the first window that is not already shown.
     jobs.RemoveAll(j=>j.Kind=="inspect");
     bool dbl=trigger.Double;foreach(var d in new[]{90,150,300,450,650,900,1200,1600,2200,2800})jobs.Add(new Job{At=now+d,Kind="inspect",X=trigger.X,Y=trigger.Y,Dbl=dbl,Deep=d>=900});
    }else if(ev==ClickTrigger.Click){
     // A click may have closed a window: check every shown one soon. It also brings the clicked window to the front.
     RaiseAt(trigger.X,trigger.Y);
     foreach(var s in slots)if(s.Shown!=null)s.Next=Math.Min(s.Next,now+250);
    }else if(ev==ClickTrigger.Escape){foreach(var s in slots)if(s.Shown!=null)HideSlot(s);jobs.Clear();}
    Job due=null;foreach(var j in jobs)if(j.At<=now&&(due==null||j.At<due.At))due=j;if(due==null)continue;
    jobs.Remove(due);
    try{
     if(due.Kind=="relocate"){
      var hit=Scan(game,due.X,due.Y,null,true);
      if(Desktop.Game()!=game)continue;
      var s=due.Slot;if(s.Shown==null)continue;
      // The window there now belongs to another slot (this one was covered): drop this slot; otherwise follow.
      bool other=hit!=null&&slots.Any(o=>o!=s&&o.Shown!=null&&SamePlace(o.Shown,hit));
      if(hit==null||other)HideSlot(s);else{s.Shown=hit;s.Next=now+400;ShowPrice(hit,s);}
      continue;
     }
     var found=Scan(game,due.X,due.Y,ShownHits(),due.Kind!="inspect"||due.Deep);
     if(Desktop.Game()!=game){jobs.Clear();continue;}
     // A double-click on a rig, backpack or case (items with their own grid) opens that container's window, which has
     // the same title bar: no price for it.
     if(found!=null&&!found.Old&&due.Dbl&&found.Item.Grid){jobs.RemoveAll(j=>j.Kind==due.Kind);continue;}
     if(found!=null&&!found.Old){if(due.Kind=="inspect")Outcome(0);jobs.RemoveAll(j=>j.Kind==due.Kind);Place(found,now);}
     else if(due.Kind=="inspect"&&!jobs.Any(j=>j.Kind=="inspect")){Outcome(lastBars==0?1:2);SaveMissFrame(game,lastBars==0?P("조사 후 상세보기 제목줄을 찾지 못함"):P("조사 후 아이템 이름 인식 실패"));}
    }catch(Exception ex){if(parent.HasExited)throw;LogMiss("error",new[]{ex.Message});Status(P("시세 인식 오류: {0}",Language.Error(ex)));jobs.Clear();}
    foreach(var c in catalogs.Values)if(!string.IsNullOrEmpty(c.Error)){string last;lastCatalogErrors.TryGetValue(c.Mode,out last);if(last!=c.ErrorDetail){LogMiss("refresh-error",new[]{c.ErrorDetail});lastCatalogErrors[c.Mode]=c.ErrorDetail;}Status(c.Error);}
   }
  }
 }
}
