using System;
using System.Collections;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using System.Windows.Forms;
using Windows.Media.Ocr;
using ModeSwitchPrice;
using BlueAshUi;
namespace ModePulse {
 // The game's map selection screen, read from two small strips of the screen: its title and the big map name on the right.
 public static class MapSelect {
  // Both titles the game uses for the screen and its map names, in every game language (folded: letters and digits only).
  static readonly string[] Titles=Fold("选择地点|地图选择|ZVOLTELOKACI|VYBERMAPY|SELECTLOCATION|MAPSELECTION|SELECCIONALAUBICACION|SELECCIONDELMAPA|SELECTIONNEZLAZONE|SELECTIONDELALOCALISATION|EINSATZORTAUSWAHLEN|KARTENAUSWAHL|VALASZDKIAHELYSZINT|TERKEPVALASZTAS|SELEZIONALUOGO|SELEZIONEDELLAMAPPA|マッフを選択|マッフ選択|맵선택|WYBIERZLOKALIZACJE|WYBORMAPY|SELECIONEOLOCAL|SELECAODEMAPA|ALEGELOCATIA|ALEGEREHARTA|ВЫБЕРИТЕМЕСТОДИСЛОКАЦИИ|ВЫБОРКАРТЫ|KONUMSECIN|HARITASECIMI".Split('|'));
  static readonly string[] CharacterTitles=Fold("选择角色|选择你的角色|角色选择|VYBERPOSTAVY|ZVOLTESIPOSTAVU|CHARACTERSELECTION|SELECTYOURCHARACTER|SELECCIONDEPERSONAJE|SELECCIONATUPERSONAJE|CHOIXDUPERSONNAGE|SELECTIONNEZVOTREPERSONNAGE|CHARAKTERAUSWAHL|WAHLEDEINENCHARAKTER|KARAKTERVALASZTAS|VALASZDKIAKARAKTEREDET|SELEZIONEDELPERSONAGGIO|SELEZIONAILTUOPERSONAGGIO|キャラクター選択|キャラクターを選択|キャラクターの選択|캐릭터선택|WYBORPOSTACI|WYBIERZSWOJAPOSTAC|SELECAODEPERSONAGENS|SELECIONEOSEUPERSONAGEM|SELECIONESEUPERSONAGEM|SELECTIEPERSONAJ|ALEGETIPERSONAJUL|SELECTIECARACTER|ВЫБОРПЕРСОНАЖА|ВЫБЕРИТЕПЕРСОНАЖА|KARAKTERSECIMI|KARAKTERINISEC".Split('|')); // the screen before it: SCAV or PMC
  static readonly Dictionary<string,string[]> Names=new Dictionary<string,string>{
   {"factory4_day","工厂|FACTORY|FABRICA|USINE|공장|FABRYKA|UZINA|ЗАВОД|FABRIKA|야간공장"},
   {"bigmap","海关|CUSTOMS|ADUANAS|DOUANES|세관|SKŁADCELNY|VAMA|ТАМОЖНЯ|GUMRUK"},
   {"woods","森林|WOODS|BOSQUE|BOIS|삼림|LAS|PADUREA|ЛЕС|ORMANLIK"},
   {"lighthouse","灯塔|LIGHTHOUSE|FARO|PHARE|등대|LATARNIAMORSKA|FARUL|МАЯК|DENIZFENERI"},
   {"shoreline","海岸线|SHORELINE|COSTA|LITTORAL|해안가|WYBRZEZE|LITORAL|БЕРЕГ|KIYISERIDI|해안선"},
   {"rezervbase","储备站|RESERVE|RESERVA|BASEMILITAIRE|리저브|REZERWY|REZERVA|РЕЗЕРВ|REZERV"},
   {"interchange","立交桥|INTERCHANGE|INTERCAMBIO|ECHANGEUR|인터체인지|WEZEŁTRANSPORTOWY|INTERSECTIA|РАЗВЯЗКА|DEGISIM"},
   {"tarkovstreets","塔科夫街区|STREETSOFTARKOV|CALLESDETARKOV|RUESDETARKOV|타르코프시내|ULICETARKOWA|CENTRULTARKOV|УЛИЦЫТАРКОВА|TARKOVUNSOKAKLARI"},
   {"laboratory","实验室|THELAB|LABORATORIO|LELABO|연구소|LABORATORIUM|LABORATOARELE|ЛАБОРАТОРИЯ|LABORATUVAR|연구소DARK"},
   {"sandbox","中心区|GROUNDZERO|ZONACERO|POINTZERO|그라운드제로|STREFAZERO|ЭПИЦЕНТР|그라운드제로21"},
   {"terminal","터미널"},
   {"labyrinth","미궁"},
   {"icebreaker","쇄빙선"}
  }.ToDictionary(p=>p.Key,p=>Fold(p.Value.Split('|')));
  static string[] Fold(string[] all){return all.Select(Fold).ToArray();}
  static string Fold(string s){var b=new StringBuilder();foreach(char c in (s??"").Normalize(NormalizationForm.FormD))if(char.IsLetterOrDigit(c))b.Append(char.ToUpperInvariant(c));return b.ToString();}
  // Edit distance on the folded text; one wrong letter in five is accepted (a Hangul syllable is two or three jamo here).
  static int Distance(string a,string b){var d=new int[b.Length+1];for(int j=0;j<=b.Length;j++)d[j]=j;for(int i=1;i<=a.Length;i++){int p=d[0];d[0]=i;for(int j=1;j<=b.Length;j++){int t=d[j];d[j]=Math.Min(Math.Min(d[j],d[j-1])+1,p+(a[i-1]==b[j-1]?0:1));p=t;}}return d[b.Length];}
  static bool Same(string read,string want){return want.Length>0&&Math.Abs(read.Length-want.Length)<=want.Length/5&&Distance(read,want)<=want.Length/5;}
  public static bool IsTitle(string text){var t=Fold(text);return Titles.Any(x=>Same(t,x));}
  public static bool IsCharacterTitle(string text){var t=Fold(text);return CharacterTitles.Any(x=>Same(t,x));}
  public static string MapOf(IEnumerable<string> lines){foreach(var l in lines){var t=Fold(l);string best=null;int least=99;foreach(var p in Names)foreach(var n in p.Value)if(Same(t,n)){int d=Distance(t,n);if(d<least){least=d;best=p.Key;}}if(best!=null)return best;}return "";}
  // The strips, in game-window pixels: the screen's layout follows the height and is centred, so wide monitors match too.
  public static Rectangle TitleArea(Size s){return new Rectangle(s.Width/2-(int)(s.Height*.2f),(int)(s.Height*.012f),(int)(s.Height*.4f),(int)(s.Height*.063f));}
  public static Rectangle NameArea(Size s){int x=s.Width/2+(int)(s.Height*.2f);return new Rectangle(x,(int)(s.Height*.36f),Math.Min(s.Width-x,(int)(s.Height*.42f)),(int)(s.Height*.066f));}
  // The two names on the character screen; the picked one lies on a light plate.
  public static Rectangle SideArea(Size s,bool pmc){int h=s.Height;return new Rectangle(s.Width/2+(int)(h*(pmc?.209f:-.208f))-(int)(h*.055f),(int)(h*.622f),(int)(h*.11f),(int)(h*.028f));}
  static float Plate(Bitmap b){int light=0,all=0;for(int y=0;y<b.Height;y+=2)for(int x=0;x<b.Width;x+=2){var c=b.GetPixel(x,y);all++;if(Math.Min(c.R,Math.Min(c.G,c.B))>95)light++;}return light/(float)Math.Max(1,all);}
  // How white each pixel is (0-255); the letters are white, the moving background is dark.
  public static byte[] White(Bitmap b){var m=new byte[b.Width*b.Height];var d=b.LockBits(new Rectangle(0,0,b.Width,b.Height),System.Drawing.Imaging.ImageLockMode.ReadOnly,System.Drawing.Imaging.PixelFormat.Format32bppArgb);
   try{var row=new int[b.Width];for(int y=0;y<b.Height;y++){System.Runtime.InteropServices.Marshal.Copy(IntPtr.Add(d.Scan0,y*d.Stride),row,0,b.Width);for(int x=0;x<b.Width;x++){int c=row[x],r=c>>16&255,g=c>>8&255,l=c&255;m[y*b.Width+x]=(byte)Math.Min(r,Math.Min(g,l));}}}finally{b.UnlockBits(d);}return m;}
  // The same letters as last time (whatever moved behind them): no need to read them again.
  public static bool Alike(byte[] a,byte[] b){if(a==null||b==null||a.Length!=b.Length)return false;int on=0,diff=0;for(int i=0;i<a.Length;i++){if(b[i]>140)on++;if(a[i]>140!=b[i]>140)diff++;}return diff<=on/20;}
  static byte[] Picture(byte[] m,int w,int h,int tall){using(var b=new Bitmap(w,h,System.Drawing.Imaging.PixelFormat.Format32bppRgb)){var d=b.LockBits(new Rectangle(0,0,w,h),System.Drawing.Imaging.ImageLockMode.WriteOnly,System.Drawing.Imaging.PixelFormat.Format32bppRgb);
    var px=new int[w*h];for(int i=0;i<px.Length;i++)px[i]=Math.Max(0,Math.Min(255,(200-m[i])*2))*0x10101; /* black letters on white, soft edges kept */for(int y=0;y<h;y++)System.Runtime.InteropServices.Marshal.Copy(px,y*w,IntPtr.Add(d.Scan0,y*d.Stride),w);b.UnlockBits(d);
    // With a margin: Windows OCR drops words that touch the edge.
    float k=tall/(float)h;using(var big=new Bitmap((int)(w*k)+40,(int)(h*k)+40))using(var g=Graphics.FromImage(big))using(var o=new MemoryStream()){g.Clear(Color.White);g.InterpolationMode=InterpolationMode.HighQualityBicubic;g.DrawImage(b,20,20,w*k,h*k);big.Save(o,System.Drawing.Imaging.ImageFormat.Png);return o.ToArray();}}}
  // Windows OCR splits thin letters into strokes when they are large: small first, other sizes until the text is one we know.
  static bool Read(OcrEngine e,byte[] m,int w,int h,Func<string[],bool> known){int on=m.Count(x=>x>140);if(on<m.Length/400||on>m.Length/3)return false;
   foreach(int tall in new[]{32,40,90,48})if(known(WinOcr.Read(e,Picture(m,w,h,tall)).GetAwaiter().GetResult().Lines.Select(l=>l.Text).ToArray()))return true;return false;}
  public sealed class State{public byte[] Title,Name;public bool Open,Character;public string Map="",Side="";public int TitleTries,NameTries;}
  // One look at the screen; strip(area) copies that part. Text is recognised only when the letters changed since they were last
  // read (not since the last look: a slow fade never differs much from one look to the next). Unknown text is read twice more,
  // as it may have been caught half faded in.
  public static State Look(OcrEngine e,Size size,Func<Rectangle,Bitmap> strip,State last){
   var r=new State();var a=TitleArea(size);using(var b=strip(a))r.Title=White(b);
   if(last!=null)r.Side=last.Side; /* PMC or SCAV as last picked; "" until that screen was seen */
   bool same=last!=null&&Alike(last.Title,r.Title);
   if(same&&(last.Open||last.Character||last.TitleTries>=2)){r.Title=last.Title;r.Open=last.Open;r.Character=last.Character;r.TitleTries=last.TitleTries;}else if(!Read(e,r.Title,a.Width,a.Height,t=>(r.Open=t.Any(IsTitle))||(r.Character=t.Any(IsCharacterTitle))))r.TitleTries=same?last.TitleTries+1:0;
   if(r.Character){float pmc,scav;using(var b=strip(SideArea(size,true)))pmc=Plate(b);using(var b=strip(SideArea(size,false)))scav=Plate(b);if(pmc>.5f&&scav<.35f)r.Side="PMC";else if(scav>.5f&&pmc<.35f)r.Side="SCAV";}
   if(!r.Open)return r;
   a=NameArea(size);using(var b=strip(a))r.Name=White(b);
   same=last!=null&&last.Open&&Alike(last.Name,r.Name);
   if(same&&(last.Map.Length>0||last.NameTries>=2)){r.Name=last.Name;r.Map=last.Map;r.NameTries=last.NameTries;}else if(!Read(e,r.Name,a.Width,a.Height,t=>(r.Map=MapOf(t)).Length>0))r.NameTries=same?last.NameTries+1:0;return r;}
 }
 // "What to bring" for the map picked on that screen: the player's accepted quests with something to pack for it.
 public sealed class PrepItem{public string Id,Name,Sub="",Unlock="" /* a reward that opens something: buy, barter or craft */;public int Count=1;public bool Gun;}
 // Packed: ticked by the player, shown folded to its name. Box: where it was drawn on the card (clicked to tick).
 public sealed class PrepQuest{public string Id,Name;public int Pick;public bool Event;/* Pick: how many quests this one competes with, itself included (0 = none) */public bool Packed,Hidden,Footer;public Rectangle Box,Eye,Tick;/* Hidden: hidden from the map too, listed only when asked for. Footer: the "N hidden" line. */public List<PrepItem> Items=new List<PrepItem>();}
 public static class MapPrep {
  static IEnumerable Seq(IDictionary d,string k){return d.Contains(k)?d[k] as IEnumerable??new object[0]:new object[0];}
  static bool On(object map,string id){return FandomMarkers.CanonicalMapId(Convert.ToString(map))==id;}
  // Quests hidden on the map and objectives ticked on the quest card are left out. Quests with the most to pack come first.
  public static List<PrepQuest> For(string map,IDictionary quests,IEnumerable<string> tracked,bool all=false){
   var list=new List<PrepQuest>();foreach(var q in tracked){bool hidden=Story.HiddenQuests.Contains(q);if(hidden&&!all||!quests.Contains(q))continue;var data=(IDictionary)quests[q];var pq=new PrepQuest{Id=q,Name=Convert.ToString(data["name"]),Hidden=hidden,Pick=Quests.Group(quests,q).Count,Event=Quests.IsEvent(data)};
    foreach(IDictionary b in Seq(data,"bring")){if(!Seq(b,"maps").Cast<object>().Any(m=>On(m,map))||Story.DoneSteps.Contains(Story.StepKey(q,Convert.ToString(b["text"]))))continue;
     var id=Convert.ToString(b["id"]);var sub=Convert.ToString(b["sub"]);int n=Convert.ToInt32(b["n"]);var name=Convert.ToString(b["name"]);
     var had=pq.Items.FirstOrDefault(i=>i.Id==id&&i.Name==name&&i.Sub==sub);if(had==null)pq.Items.Add(new PrepItem{Id=id,Name=name,Sub=sub,Count=n,Gun=Convert.ToString(b["kind"])=="gun"});else if(Convert.ToString(b["kind"])=="item")had.Count+=n;}
    // Every objective on this map ticked: its keys are not needed any more either.
    var here=Seq(data,"steps").Cast<IDictionary>().Where(s=>Seq(s,"maps").Cast<object>().Any(m=>On(m,map))).ToList();bool done=here.Count>0&&here.All(s=>Story.DoneSteps.Contains(Story.StepKey(q,Convert.ToString(s["text"]))));
    if(!done)foreach(IDictionary k in Seq(data,"needed"))if(On(k["map"],map))foreach(IDictionary key in Seq(k,"keys")){if(Convert.ToString(key["need"])=="optional")continue;var id=Convert.ToString(key["id"]);if(pq.Items.Any(i=>i.Id==id))continue;
      pq.Items.Add(new PrepItem{Id=id,Name=KeyName(Convert.ToString(key["name"]))});}
    if(pq.Items.Count>0)list.Add(pq);}
   var sorted=list.OrderBy(p=>p.Hidden).ThenByDescending(p=>p.Items.Count).ThenBy(p=>p.Items.All(i=>i.Sub.Length>0)).ThenBy(p=>p.Name,StringComparer.CurrentCulture).ToList();
   // Quests of which only one can be finished stand together.
   for(int i=0;i<sorted.Count;i++){if(sorted[i].Pick<2)continue;var group=Quests.Group(quests,sorted[i].Id);int at=i+1;for(int j=at;j<sorted.Count;j++)if(sorted[j].Hidden==sorted[i].Hidden&&group.Contains(sorted[j].Id)){var m=sorted[j];sorted.RemoveAt(j);sorted.Insert(at++,m);}i=at-1;}
   return sorted;}
  // "기숙사 303호실 열쇠 (Dorm room 303 key)" -> the part in the player's language.
  static string KeyName(string s){int i=s.IndexOf(" (");return i>0&&s.EndsWith(")")&&s.Take(i).Any(c=>c>0x2ff)?s.Substring(0,i):s;}
  public static string Signature(string map,List<PrepQuest> l){return map+"|"+string.Join("|",l.Select(q=>q.Name+(q.Packed?"+":"")+(q.Hidden?"-":"")+q.Pick+(q.Event?"e":"")+":"+string.Join(",",q.Items.Select(i=>i.Id+"x"+i.Count))));}

  // What finishing the quest gives (Quests.Rewards rows): money first, then items, then what it unlocks.
  static readonly string[] money={"5449016a4bdc2d6f028b456f","5696686a4bdc2da3298b456a","569668774bdc2da2298b4568"};
  public static List<PrepItem> Rewards(List<Dictionary<string,object>> rows){return rows.Select(r=>{Func<string,string> s=n=>r.ContainsKey(n)?Convert.ToString(r[n]):"";var kind=s("kind");var unlock="";var sub=new List<string>();
    if(kind!="item"){var pay=r.ContainsKey("inputs")?(r["inputs"] as IEnumerable??new object[0]).Cast<IDictionary>().ToList():new List<IDictionary>();unlock=kind=="craft"?"craft":pay.Count==1&&pay[0].Contains("money")?"buy":"barter";sub.Add(I18n.Text(unlock=="craft"?"제작 해금":unlock=="buy"?"상인 판매 해금":"물물교환 해금"));
     var where=s(kind=="craft"?"station":"traderName");if(where.Length>0)sub.Add(where+(s("level").Length>0&&s("level")!="0"?" Lv."+s("level"):""));}
    if(s("tier").Length>0)sub.Add(I18n.Format("탄 티어 {0}",s("tier")));
    return new PrepItem{Id=s("id"),Name=KeyName(s("name")),Sub=string.Join(" · ",sub),Unlock=unlock,Count=kind=="item"?Convert.ToInt32(r["n"]):0 /* an unlock is not handed out */};})
    .GroupBy(i=>i.Id+"|"+i.Sub).Select(g=>{var i=g.First();i.Count=g.Sum(x=>x.Count);return i;}).OrderBy(i=>money.Contains(i.Id)?0:1).ToList();}
  public static IEnumerable<PrepItem> RewardIcons(IDictionary quests,string id){return quests.Contains(id)?Seq((IDictionary)quests[id],"rewards").Cast<IDictionary>().Select(r=>new PrepItem{Id=Convert.ToString(r["id"])}):new PrepItem[0];}
  static string IconFile(PrepItem i){return Path.Combine(DataDir.Folder,"icons",i.Gun?i.Id+"-grid.png":i.Id+".jpg");}
  public static bool Missing(PrepItem i){return !File.Exists(IconFile(i));}
  public static void Fetch(PrepItem i){var f=IconFile(i);try{var bytes=i.Gun?FandomMarkers.Webp("https://assets.tarkov.dev/"+i.Id+"-grid-image.webp"):FandomMarkers.ItemIcon(i.Id);Directory.CreateDirectory(Path.GetDirectoryName(f));File.WriteAllBytes(f+".prep",bytes);if(File.Exists(f))File.Delete(f+".prep");else File.Move(f+".prep",f);}catch{}}
  static readonly Dictionary<string,Image> icons=new Dictionary<string,Image>();
  static Image Icon(PrepItem i){var f=IconFile(i);Image img;if(icons.TryGetValue(f,out img))return img;try{img=Image.FromStream(new MemoryStream(File.ReadAllBytes(f)));if(icons.Count>200)icons.Clear();icons[f]=img;return img;}catch{return null;}}

  // The picture at its drawn size, kept: scaling a dozen of them again took most of every redraw.
  static readonly Dictionary<string,Bitmap> tiles=new Dictionary<string,Bitmap>();
  internal static Bitmap Tile(PrepItem i,int w,int h){var key=IconFile(i)+"|"+w+"|"+h;Bitmap t;if(tiles.TryGetValue(key,out t))return t;var img=Icon(i);if(img==null)return null;t=new Bitmap(w,h,System.Drawing.Imaging.PixelFormat.Format32bppPArgb);
   using(var g=Graphics.FromImage(t))using(var a=new System.Drawing.Imaging.ImageAttributes()){g.InterpolationMode=InterpolationMode.HighQualityBicubic;g.PixelOffsetMode=PixelOffsetMode.HighQuality;a.SetGamma(i.Gun?.62f:.85f);a.SetWrapMode(WrapMode.TileFlipXY);float z=i.Gun?Math.Min((float)w/img.Width,(float)h/img.Height):Math.Max((float)w/img.Width,(float)h/img.Height),dw=img.Width*z,dh=img.Height*z,x=(w-dw)/2,y=(h-dh)/2;
    g.DrawImage(img,new[]{new PointF(x,y),new PointF(x+dw,y),new PointF(x,y+dh)},new RectangleF(0,0,img.Width,img.Height),GraphicsUnit.Pixel,a);}
   if(tiles.Count>300){foreach(var o in tiles.Values)o.Dispose();tiles.Clear();}tiles[key]=t;return t;}
  internal static GraphicsPath Round(RectangleF r,float rad){var p=new GraphicsPath();float d=rad*2;p.AddArc(r.X,r.Y,d,d,180,90);p.AddArc(r.Right-d,r.Y,d,d,270,90);p.AddArc(r.Right-d,r.Bottom-d,d,d,0,90);p.AddArc(r.X,r.Bottom-d,d,d,90,90);p.CloseFigure();return p;}
  internal static float Wide(Graphics g,string s,Font f){return g.MeasureString(s,f,int.MaxValue,StringFormat.GenericTypographic).Width;}
  // Whole words per line; a longer text ends with "…".
  internal static List<string> Wrap(Graphics g,string s,Font f,float w,int max){var r=new List<string>();var line="";
   foreach(var whole in (s??"").Split(new[]{' ','\r','\n'},StringSplitOptions.RemoveEmptyEntries)){var word=whole;
    while(word.Length>1&&Wide(g,word,f)>w){int n=1;var had=line.Length==0?"":line+" ";while(n<word.Length&&Wide(g,had+word.Substring(0,n+1),f)<=w)n++;if(line.Length>0&&Wide(g,had+word.Substring(0,n),f)>w){r.Add(line);line="";continue;}r.Add(had+word.Substring(0,n));line="";word=word.Substring(n);} /* no spaces: Chinese, Japanese */
    var next=line.Length==0?word:line+" "+word;if(line.Length>0&&Wide(g,next,f)>w){r.Add(line);line=word;}else line=next;}if(line.Length>0)r.Add(line);
   bool cut=r.Count>max;if(cut)r.RemoveRange(max,r.Count-max);for(int i=0;i<r.Count;i++){var t=r[i]+(cut&&i==max-1?"…":"");while(t.Length>2&&Wide(g,t,f)>w)t=t.TrimEnd('…').Substring(0,t.TrimEnd('…').Length-1)+"…";r[i]=t;}return r;}

  // The card: one block per quest with its name as the heading, what to pack under it. k = game height / 1080. When it would
  // not fit maxH, the spacing and pictures get smaller (tight), then everything a little; only then the last quests are left
  // out with a count, and they come back as soon as ticked quests fold.
  // The size is chosen with every quest open, so ticking one never resizes the rest under the mouse.
  static string fitKey="",fitTicks="";static float fitScale;static int fitTight,fitDrop;
  public static Bitmap Card(string title,List<PrepQuest> quests,float k,int maxH,int hot=-1,bool hotEye=false){
   // The fit is kept while the list is the same: pointing from quest to quest only redraws.
   var key=title+"|"+k+"|"+maxH+"|"+string.Join("|",quests.Select(q=>q.Name+(q.Footer||q.Hidden?"-":"")+q.Pick+q.Event+string.Join(",",q.Items.Select(i=>i.Name+i.Sub+i.Count+i.Gun))));bool kept=key==fitKey;
   float scale=.75f;int tight=2;bool found=kept;var was=quests.Select(q=>q.Packed).ToArray();if(kept){scale=fitScale;tight=fitTight;}else foreach(var q in quests)if(!q.Footer)q.Packed=false;
   foreach(var t in new[]{0,1,2}){if(found)break;for(float s=1f;!found&&s>=(t==0?.96f:t==1?.96f:.74f);s-=.04f)if(Height(title,quests,k*s,0,t)<=maxH){found=true;scale=s;tight=t;}if(found)break;}fitKey=key;fitScale=scale;fitTight=tight;
   for(int i=0;i<was.Length;i++)quests[i].Packed=was[i];
   var ticks=new string(was.Select(x=>x?'1':'0').ToArray());if(kept&&ticks==fitTicks){float h;return Draw(title,quests,k*scale,true,fitDrop,tight,hot,hotEye,out h);}
   for(int drop=0;drop<Math.Max(1,quests.Count(q=>!q.Footer&&!q.Hidden));drop++)if(Height(title,quests,k*scale,drop,tight)<=maxH){float h;fitDrop=drop;fitTicks=ticks;return Draw(title,quests,k*scale,true,drop,tight,hot,hotEye,out h);}fitTicks="";return null;}
  static float Height(string title,List<PrepQuest> quests,float k,int drop,int tight){float h;Draw(title,quests,k,false,drop,tight,-1,false,out h);return h;}
  internal static void Panel(Graphics g,float w,float hgt,int sh,float k,float rad=14){g.SmoothingMode=SmoothingMode.AntiAlias;g.TextRenderingHint=TextRenderingHint.AntiAlias;g.InterpolationMode=InterpolationMode.HighQualityBicubic;g.PixelOffsetMode=PixelOffsetMode.HighQuality;g.TranslateTransform(sh,sh);
   for(int i=sh;i>0;i-=2)using(var p=Round(new RectangleF(-i,-i+2*k,w+2*i,hgt+2*i),rad*k+i))using(var b=new SolidBrush(Color.FromArgb(9,0,0,0)))g.FillPath(b,p);
   using(var p=Round(new RectangleF(0,0,w,hgt),rad*k)){using(var b=new SolidBrush(Color.FromArgb(242,9,16,35)))g.FillPath(b,p);using(var pen=new Pen(Color.FromArgb(70,150,176,232),1f*k))g.DrawPath(pen,p);}}
  static void Tick(Graphics g,RectangleF r,bool on,bool over,float k){using(var p=Round(r,5*k)){using(var b=new SolidBrush(on?Color.FromArgb(255,58,168,108):over?Color.FromArgb(60,170,196,255):Color.FromArgb(0,0,0,0)))g.FillPath(b,p);using(var pen=new Pen(on?Color.FromArgb(255,58,168,108):over?Color.FromArgb(255,190,212,255):Color.FromArgb(120,160,180,220),1.2f*k))g.DrawPath(pen,p);}
   if(on)using(var pen=new Pen(Color.White,2f*k){StartCap=LineCap.Round,EndCap=LineCap.Round,LineJoin=LineJoin.Round})g.DrawLines(pen,new[]{new PointF(r.X+r.Width*.26f,r.Y+r.Height*.52f),new PointF(r.X+r.Width*.43f,r.Y+r.Height*.69f),new PointF(r.X+r.Width*.75f,r.Y+r.Height*.33f)});}
  static Bitmap Draw(string title,List<PrepQuest> quests,float k,bool paint,int drop,int tight,int hot,bool hotEye,out float height){
   var px=GraphicsUnit.Pixel;var typo=StringFormat.GenericTypographic;
   using(var tf=UiFont.New(I18n.FontName,17.5f*k,FontStyle.Bold,px))using(var qf=UiFont.New(I18n.FontName,13f*k,FontStyle.Bold,px))using(var nf=UiFont.New(I18n.FontName,14f*k,FontStyle.Regular,px))using(var sf=UiFont.New(I18n.FontName,11.5f*k,FontStyle.Regular,px))using(var cf=UiFont.New(I18n.FontName,13.5f*k,FontStyle.Bold,px))
   using(var probe=new Bitmap(1,1))using(var m=Graphics.FromImage(probe)){m.TextRenderingHint=TextRenderingHint.AntiAlias;
    float w=292*k,pad=12*k,inX=pad+13*k,icon=(36-3*tight)*k,gunW=icon*1.76f,y=50*k;foreach(var q in quests)q.Box=q.Eye=q.Tick=Rectangle.Empty;var main=quests.Where(q=>!q.Footer&&!q.Hidden).ToList();var show=main.Take(main.Count-drop).Concat(quests.Where(q=>q.Footer||q.Hidden)).ToList();
    var rows=new List<Action<Graphics>>();
    Action more=()=>{if(drop==0)return;float ny=y+2*k;rows.Add(g=>{using(var b=new SolidBrush(Color.FromArgb(172,188,218)))g.DrawString(I18n.Format("외 퀘스트 {0}개",drop),sf,b,inX,ny,typo);});y+=18*k;};bool tail=false;
    for(int qi=0;qi<show.Count;qi++){var q=show[qi];bool over=hot>=0&&hot<quests.Count&&quests[hot]==q,packed=q.Packed||q.Hidden;if(!tail&&(q.Footer||q.Hidden)){tail=true;more();}
     if(q.Footer){float fy=y;q.Box=Rectangle.Round(new RectangleF(pad+(int)(12*k),fy+(int)(12*k),w-pad*2,24*k));rows.Add(g=>{EyeIcon.Draw(g,Rectangle.Round(new RectangleF(inX-3*k,fy+2*k,20*k,20*k)),q.Packed,false,k);using(var b=new SolidBrush(over?Color.FromArgb(236,240,248):Color.FromArgb(138,150,174)))g.DrawString(q.Name,sf,b,inX+24*k,fy+4*k,typo);});y+=26*k;continue;}
     float top=y;var name=Wrap(m,q.Name,qf,w-inX-pad-(q.Hidden?38:62)*k,packed||tight>0?1:2);y+=(packed||tight==0?9:6)*k;float ny=y;y+=name.Count*17.5f*k+(tight==0?4:2)*k;
     // Tags beside the name when they fit there, else on their own line.
     var tags=new List<KeyValuePair<string,Color>>();if(!q.Hidden){if(q.Event)tags.Add(new KeyValuePair<string,Color>(I18n.Text("이벤트 퀘스트"),PrepTip.EventColor));if(q.Pick>1)tags.Add(new KeyValuePair<string,Color>(I18n.Format("{0}개 중 1개",q.Pick),PrepTip.PickColor));}
     float gx=inX,gy=0;if(tags.Count>0){float all=tags.Sum(t=>Wide(m,t.Key,sf)+17*k);bool beside=Wide(m,name[name.Count-1],qf)+8*k+all<=w-inX-pad-62*k;if(beside){gx=inX+Wide(m,name[name.Count-1],qf)+8*k;gy=ny+(name.Count-1)*17.5f*k;}else{gy=y-1*k;y+=20*k;}}
     int body=0;if(!packed)foreach(var it in q.Items){body++;var item=it;float iw=item.Gun?gunW:icon,tx=inX+iw+12*k;var count=item.Count>1?"×"+item.Count:"";float cw=(count.Length>0?Wide(m,count,cf)+10*k:0)+0;
      var lines=Wrap(m,item.Name,nf,w-pad-10*k-tx-cw,2);var sub=Wrap(m,item.Sub,sf,w-pad-10*k-tx,3-tight);float th=lines.Count*18*k+sub.Count*15*k,h=Math.Max(icon,th)+(tight==0?6:3)*k,ry=y;
      rows.Add(g=>{var box=new RectangleF(inX,ry+(h-icon)/2f,iw,icon);using(var p=Round(box,7*k)){using(var b=new SolidBrush(Color.FromArgb(255,14,23,50)))g.FillPath(b,p);
         var img=Tile(item,(int)Math.Ceiling(box.Width),(int)Math.Ceiling(box.Height));if(img!=null){var clip=g.Save();g.SetClip(p);g.DrawImageUnscaled(img,(int)Math.Round(box.X),(int)Math.Round(box.Y));g.Restore(clip);}
         using(var pen=new Pen(Color.FromArgb(38,190,206,240),1f*k))g.DrawPath(pen,p);}
        float ty=ry+(h-th)/2f;using(var b=new SolidBrush(Color.FromArgb(236,240,248)))foreach(var l in lines){g.DrawString(l,nf,b,tx,ty,typo);ty+=18*k;}
        using(var b=new SolidBrush(Color.FromArgb(138,150,174)))foreach(var l in sub){g.DrawString(l,sf,b,tx,ty,typo);ty+=15*k;}
        if(count.Length>0)using(var b=new SolidBrush(Color.FromArgb(240,204,128)))g.DrawString(count,cf,b,w-pad-10*k-Wide(g,count,cf),ry+(h-17*k)/2f,typo);});
      y+=h;}
     y+=(packed?4:tight==0?5:3)*k;float bottom=y;
     q.Box=Rectangle.Round(new RectangleF(pad+(int)(12*k),top+(int)(12*k),w-pad*2,bottom-top));float cx=w-pad-27*k,cy=packed?top+(bottom-top-17*k)/2f:top+(tight==0?8:5)*k;
     var eye=q.Hidden?new RectangleF(cx-2*k,cy-2*k,21*k,21*k):new RectangleF(cx-27*k,cy-2*k,21*k,21*k);q.Eye=q.Hidden?q.Box:Rectangle.Round(new RectangleF(eye.X-3*k+(int)(12*k),eye.Y-4*k+(int)(12*k),27*k,29*k)); /* a hidden row comes back wherever it is clicked */
     if(!q.Hidden)q.Tick=Rectangle.Round(new RectangleF(cx-3*k+(int)(12*k),cy-4*k+(int)(12*k),25*k,25*k));
     rows.Insert(rows.Count-body,g=>{var r=new RectangleF(pad,top,w-pad*2,bottom-top);using(var p=Round(r,9*k)){using(var b=new SolidBrush(over?Color.FromArgb(26,170,196,255):packed?Color.FromArgb(7,170,196,255):Color.FromArgb(15,170,196,255)))g.FillPath(b,p);using(var pen=new Pen(Color.FromArgb(over?70:packed?16:30,170,196,255),1f*k))g.DrawPath(pen,p);}
      using(var b=new SolidBrush(packed?Color.FromArgb(112,124,148):Color.FromArgb(139,176,246)))for(int i=0;i<name.Count;i++)g.DrawString(name[i],qf,b,inX,ny+i*17.5f*k,typo);
      float px0=gx;foreach(var t in tags){PrepTip.Tag(g,t.Key,sf,px0,gy,t.Value,packed,k);px0+=Wide(g,t.Key,sf)+17*k;}
      if(over||q.Hidden)EyeIcon.Draw(g,Rectangle.Round(eye),!q.Hidden,over&&hotEye,k);if(!q.Hidden)Tick(g,new RectangleF(cx,cy,17*k,17*k),packed,over&&!hotEye,k);});
     y+=(tight==0?7:5)*k;}
    if(!tail)more();
    float hgt=y+5*k;int sh=(int)(12*k);height=hgt+sh*2;if(!paint)return null;
    var bmp=new Bitmap((int)Math.Ceiling(w)+sh*2,(int)Math.Ceiling(hgt)+sh*2,System.Drawing.Imaging.PixelFormat.Format32bppPArgb);
    using(var g=Graphics.FromImage(bmp)){Panel(g,w,hgt,sh,k);
     int got=main.Count(q=>q.Packed);var sum=got+"/"+main.Count;float sw=Wide(g,sum,qf);using(var b=new SolidBrush(got==main.Count&&got>0?Color.FromArgb(96,214,146):Color.FromArgb(128,146,180)))g.DrawString(sum,qf,b,w-pad-10*k-sw,20*k,typo);
     var head=Wrap(g,title,tf,w-inX-pad-sw-10*k,1);using(var b=new SolidBrush(Color.White))g.DrawString(head[0],tf,b,inX-9*k,16*k,typo);
     foreach(var r in rows)r(g);}
    return bmp;}}
 }
 // Pointed at: what this quest was about — its trader and what to do on the picked map (done ones ticked), beside the card.
 public static class PrepTip {
  internal static readonly Color PickColor=Color.FromArgb(255,190,92),EventColor=Color.FromArgb(214,150,255);
  internal static void Tag(Graphics g,string text,Font f,float x,float y,Color c,bool dim,float k){float w=MapPrep.Wide(g,text,f)+12*k,h=f.Size+6*k;using(var p=MapPrep.Round(new RectangleF(x,y,w,h),h/2)){using(var b=new SolidBrush(Color.FromArgb(dim?14:30,c)))g.FillPath(b,p);using(var pen=new Pen(Color.FromArgb(dim?50:120,c),1f*k))g.DrawPath(pen,p);}
   using(var b=new SolidBrush(Color.FromArgb(dim?110:255,c)))g.DrawString(text,f,b,x+6*k,y+(h-f.GetHeight(g))/2f,StringFormat.GenericTypographic);}
  static readonly Dictionary<string,Image> faces=new Dictionary<string,Image>();
  static Image Face(string id){Image i;if(faces.TryGetValue(id,out i))return i;try{return faces[id]=Image.FromStream(new MemoryStream(File.ReadAllBytes(Path.Combine(DataDir.Folder,"icons","trader-"+id+".png"))));}catch{return null;}}
  // The map's quest card uses the same marks and colours (.rwt in CompanionUI.cs): on sale green, barter orange, craft blue.
  static Color UnlockColor(string kind){return kind=="buy"?Color.FromArgb(47,174,107):kind=="barter"?Color.FromArgb(255,154,61):Color.FromArgb(74,141,255);}
  static void Badge(Graphics g,string kind,float cx,float cy,float d,float k){
   using(var b=new SolidBrush(Color.FromArgb(255,10,17,38)))g.FillEllipse(b,cx-d/2-2*k,cy-d/2-2*k,d+4*k,d+4*k);using(var b=new SolidBrush(UnlockColor(kind)))g.FillEllipse(b,cx-d/2,cy-d/2,d,d);
   var st=g.Save();g.TranslateTransform(cx,cy);float u=d*.64f/24f;
   if(kind=="craft")using(var p=ModeSwitchPrice.RecipeButton.WrenchPath()){var r=p.GetBounds();float z=d*.62f/Math.Max(r.Width,r.Height);g.ScaleTransform(z,z);g.TranslateTransform(-r.X-r.Width/2,-r.Y-r.Height/2);g.FillPath(Brushes.White,p);}
   else using(var pen=new Pen(Color.White,3f){StartCap=LineCap.Round,EndCap=LineCap.Round,LineJoin=LineJoin.Round}){g.ScaleTransform(u,u);g.TranslateTransform(-12,-12);
    if(kind=="barter"){g.DrawLines(pen,new[]{new PointF(4,8),new PointF(18,8),new PointF(14,4)});g.DrawLines(pen,new[]{new PointF(20,16),new PointF(6,16),new PointF(10,20)});}
    else using(var p=new GraphicsPath()){p.AddLine(9,21,9,3);p.AddLine(9,3,13.5f,3);p.AddArc(8.5f,3,10,10,270,180);p.AddLine(13.5f,13,5.5f,13);g.DrawPath(pen,p);g.DrawLine(pen,5.5f,17.2f,14,17.2f);}}
   g.Restore(st);}
  // A small label beside the card: what the eye does.
  public static Bitmap Note(string text,float k){var lines=text.Split('\n');using(var f=UiFont.New(I18n.FontName,13f*k,FontStyle.Regular,GraphicsUnit.Pixel))using(var probe=new Bitmap(1,1))using(var m=Graphics.FromImage(probe)){m.TextRenderingHint=TextRenderingHint.AntiAlias;float w=lines.Max(l=>MapPrep.Wide(m,l,f))+28*k,h=(15+19*lines.Length)*k;int sh=(int)(12*k);
   var b=new Bitmap((int)Math.Ceiling(w)+sh*2,(int)Math.Ceiling(h)+sh*2,System.Drawing.Imaging.PixelFormat.Format32bppPArgb);using(var g=Graphics.FromImage(b)){MapPrep.Panel(g,w,h,sh,k,9);using(var i=new SolidBrush(Color.FromArgb(236,240,248)))for(int n=0;n<lines.Length;n++)g.DrawString(lines[n],f,i,14*k,(8.5f+19*n)*k,StringFormat.GenericTypographic);}return b;}}
  public static Bitmap Draw(IDictionary quest,string trader,Image face,string map,string id,float k,int maxH,List<PrepItem> rewards=null,Quests.ChoiceSet choice=null){rewards=rewards??new List<PrepItem>();
   var here=new List<KeyValuePair<string,bool>>();int other=0;
   foreach(IDictionary s in quest["steps"] as IEnumerable??new object[0]){var text=Convert.ToString(s["text"]);var maps=(s["maps"] as IEnumerable??new object[0]).Cast<object>().ToList();
    if(maps.Any(m=>FandomMarkers.CanonicalMapId(Convert.ToString(m))==map))here.Add(new KeyValuePair<string,bool>(text+(s.Contains("optional")&&Convert.ToBoolean(s["optional"])?" "+I18n.Text("(선택)"):""),Story.DoneSteps.Contains(Story.StepKey(id,text))));else other++;}
   var brief=quest.Contains("brief")?Convert.ToString(quest["brief"]):"";
   foreach(var fit in new[]{new[]{4,6},new[]{2,6},new[]{0,6},new[]{0,3}}){var b=One(Convert.ToString(quest["name"]),trader,face,here,other,brief,fit[0],rewards,fit[1],k,choice,Quests.IsEvent(quest));if(b.Height<=maxH||fit[1]==3)return b;b.Dispose();}return null;}
  static Bitmap One(string name,string trader,Image face,List<KeyValuePair<string,bool>> here,int other,string brief,int briefLines,List<PrepItem> rewards,int most,float k,Quests.ChoiceSet choice,bool isEvent){
   var px=GraphicsUnit.Pixel;var typo=StringFormat.GenericTypographic;Color blue=Color.FromArgb(139,176,246),ink=Color.FromArgb(236,240,248),soft=Color.FromArgb(138,150,174),gold=Color.FromArgb(240,204,128),green=Color.FromArgb(96,214,146);
   using(var qf=UiFont.New(I18n.FontName,16f*k,FontStyle.Bold,px))using(var nf=UiFont.New(I18n.FontName,14f*k,FontStyle.Regular,px))using(var hf=UiFont.New(I18n.FontName,12f*k,FontStyle.Bold,px))using(var sf=UiFont.New(I18n.FontName,12.5f*k,FontStyle.Regular,px))using(var nb=UiFont.New(I18n.FontName,14f*k,FontStyle.Bold,px))
   using(var probe=new Bitmap(1,1))using(var m=Graphics.FromImage(probe)){m.TextRenderingHint=TextRenderingHint.AntiAlias;
    float w=350*k,pad=18*k,f=face==null?0:44*k,tx=pad+(f>0?f+12*k:0),y=pad;var rows=new List<Action<Graphics>>();
    var title=MapPrep.Wrap(m,name,qf,w-pad-tx,2);float th=title.Count*20*k+(trader.Length>0||isEvent?17*k:0),ty=pad+Math.Max(0,(f-th)/2);
    rows.Add(g=>{if(face!=null){var r=new RectangleF(pad,pad,f,f);using(var p=MapPrep.Round(r,9*k)){var clip=g.Save();g.SetClip(p);g.DrawImage(face,r);g.Restore(clip);using(var pen=new Pen(Color.FromArgb(60,190,206,240),1f*k))g.DrawPath(pen,p);}}
     float yy=ty;using(var b=new SolidBrush(Color.White))foreach(var l in title){g.DrawString(l,qf,b,tx,yy,typo);yy+=20*k;}using(var b=new SolidBrush(soft))g.DrawString(trader,sf,b,tx,yy+1*k,typo);if(isEvent)using(var ef=UiFont.New(I18n.FontName,11f*k,FontStyle.Bold,px))Tag(g,I18n.Text("이벤트 퀘스트"),ef,tx+(trader.Length>0?MapPrep.Wide(g,trader,sf)+8*k:0),yy+1*k,EventColor,false,k);});
    y+=Math.Max(f,th)+14*k;float line=y;rows.Add(g=>{using(var pen=new Pen(Color.FromArgb(34,170,196,255),1f*k))g.DrawLine(pen,pad,line,w-pad,line);});y+=13*k;
    // Only one of these can be finished: each with its trader and what its reward sells for, the dearest first.
    if(choice!=null){float bx=pad-7*k,bw=w-2*bx,top=y-3*k,cy=y+7*k;int slot=rows.Count;var ct=MapPrep.Wrap(m,choice.Title,hf,bw-20*k,2);float cty=cy;rows.Add(g=>{using(var b=new SolidBrush(PickColor))for(int i=0;i<ct.Count;i++)g.DrawString(ct[i],hf,b,bx+10*k,cty+i*16*k,typo);});cy+=ct.Count*16*k+6*k;
     foreach(var o in choice.Rows){var c=o;var val=c.Value>0?I18n.Format("약 {0}루블",Quests.Round(c.Value)):"";var win=choice.Win;float vw=Math.Max(val.Length>0?MapPrep.Wide(m,val,hf):0,c.Best?MapPrep.Wide(m,win,sf)+12*k:0),cx=bx+10*k,d=30*k,nx0=cx+d+9*k,nw=bx+bw-10*k-nx0-(vw>0?vw+8*k:0);
      var cn=MapPrep.Wrap(m,c.Name,hf,nw,2);var ce=MapPrep.Wrap(m,c.TraderName+(c.Extra.Length>0?" · "+c.Extra:""),sf,nw,3);float tall=cn.Count*16*k+ce.Count*15.5f*k,h=Math.Max(d,Math.Max(tall,c.Best?34*k:0))+10*k,ry=cy;
      rows.Add(g=>{if(c.Me)using(var p=MapPrep.Round(new RectangleF(bx+4*k,ry,bw-8*k,h),7*k)){using(var b=new SolidBrush(Color.FromArgb(24,190,212,255)))g.FillPath(b,p);using(var pen=new Pen(Color.FromArgb(70,190,212,255),1f*k))g.DrawPath(pen,p);}
       var fr=new RectangleF(cx,ry+(h-d)/2,d,d);var img=Face(c.Trader);using(var p=MapPrep.Round(fr,7*k)){using(var b=new SolidBrush(Color.FromArgb(255,20,32,66)))g.FillPath(b,p);if(img!=null){var clip=g.Save();g.SetClip(p);g.DrawImage(img,fr);g.Restore(clip);}else if(c.TraderName.Length>0){var ch=c.TraderName.Substring(0,1);using(var b=new SolidBrush(soft))g.DrawString(ch,nb,b,fr.X+(d-MapPrep.Wide(g,ch,nb))/2,fr.Y+(d-nb.GetHeight(g))/2,typo);}}
       float yy=ry+(h-tall)/2;using(var b=new SolidBrush(ink))foreach(var l in cn){g.DrawString(l,hf,b,nx0,yy,typo);yy+=16*k;}using(var b=new SolidBrush(soft))foreach(var l in ce){g.DrawString(l,sf,b,nx0,yy,typo);yy+=15.5f*k;}
       float rx=bx+bw-10*k,vy=ry+(h-(c.Best?34*k:15*k))/2;if(val.Length>0)using(var b=new SolidBrush(c.Best?green:gold))g.DrawString(val,hf,b,rx-MapPrep.Wide(g,val,hf),vy,typo);
       if(c.Best){float tw=MapPrep.Wide(g,win,sf)+12*k;var pr=new RectangleF(rx-tw,vy+17*k,tw,17*k);using(var p=MapPrep.Round(pr,8.5f*k))using(var b=new SolidBrush(Color.FromArgb(47,174,107)))g.FillPath(b,p);using(var b=new SolidBrush(Color.White))g.DrawString(win,sf,b,pr.X+6*k,pr.Y+(pr.Height-sf.GetHeight(g))/2,typo);}});cy+=h+2*k;}
     var note=MapPrep.Wrap(m,choice.Note,sf,bw-20*k,4);float noteY=cy+3*k;rows.Add(g=>{using(var b=new SolidBrush(soft))for(int i=0;i<note.Count;i++)g.DrawString(note[i],sf,b,bx+10*k,noteY+i*16*k,typo);});cy=noteY+note.Count*16*k+7*k;float bottom=cy;
     rows.Insert(slot,g=>{using(var p=MapPrep.Round(new RectangleF(bx,top,bw,bottom-top),9*k)){using(var b=new SolidBrush(Color.FromArgb(14,PickColor)))g.FillPath(b,p);using(var pen=new Pen(Color.FromArgb(80,PickColor),1f*k))g.DrawPath(pen,p);}});y=cy+12*k;}
    if(here.Count>0){float hy=y;rows.Add(g=>{using(var b=new SolidBrush(blue))g.DrawString(I18n.Text("이 맵에서 할 일"),hf,b,pad,hy,typo);});y+=22*k;
     foreach(var s in here){var done=s.Value;var text=MapPrep.Wrap(m,s.Key,nf,w-pad*2-18*k,5);float sy=y;rows.Add(g=>{
       if(done)using(var pen=new Pen(green,1.8f*k){StartCap=LineCap.Round,EndCap=LineCap.Round,LineJoin=LineJoin.Round})g.DrawLines(pen,new[]{new PointF(pad,sy+9*k),new PointF(pad+3.5f*k,sy+12.5f*k),new PointF(pad+10*k,sy+5*k)});
       else using(var b=new SolidBrush(blue))g.FillEllipse(b,pad+2.5f*k,sy+7*k,5*k,5*k);
       using(var b=new SolidBrush(done?soft:ink))for(int i=0;i<text.Count;i++)g.DrawString(text[i],nf,b,pad+18*k,sy+i*19*k,typo);});y+=text.Count*19*k+7*k;}}
    if(other>0){float oy=y;rows.Add(g=>{using(var b=new SolidBrush(soft))g.DrawString(I18n.Format("이 퀘스트의 다른 목표 {0}개",other),sf,b,pad,oy,typo);});y+=22*k;}
    if(rewards.Count>0){y+=3*k;float ly=y,hy=y+12*k;rows.Add(g=>{using(var pen=new Pen(Color.FromArgb(34,170,196,255),1f*k))g.DrawLine(pen,pad,ly,w-pad,ly);using(var b=new SolidBrush(gold))g.DrawString(I18n.Text("완료 보상"),hf,b,pad,hy,typo);});y=hy+22*k;
     float icon=32*k,nx=pad+icon+11*k;foreach(var it in rewards.Take(most)){var item=it;var count=item.Count>=1000?item.Count.ToString("N0"):item.Count>1?"×"+item.Count:"";float cw=count.Length>0?MapPrep.Wide(m,count,nb)+10*k:0;
      var text=MapPrep.Wrap(m,item.Name,nf,w-pad-nx-cw,2);var sub=MapPrep.Wrap(m,item.Sub,sf,w-pad-nx,1);float rh=text.Count*18*k+sub.Count*16*k,h=Math.Max(icon,rh),ry=y;
      rows.Add(g=>{var box=new RectangleF(pad,ry+(h-icon)/2f,icon,icon);using(var p=MapPrep.Round(box,7*k)){using(var b=new SolidBrush(Color.FromArgb(255,14,23,50)))g.FillPath(b,p);var img=MapPrep.Tile(item,(int)Math.Ceiling(icon),(int)Math.Ceiling(icon));if(img!=null){var clip=g.Save();g.SetClip(p);g.DrawImageUnscaled(img,(int)Math.Round(box.X),(int)Math.Round(box.Y));g.Restore(clip);}using(var pen=new Pen(Color.FromArgb(38,190,206,240),1f*k))g.DrawPath(pen,p);}if(item.Unlock.Length>0)Badge(g,item.Unlock,box.X+2*k,box.Y+3*k,18*k,k);
       float yy=ry+(h-rh)/2f;if(count.Length>0)using(var b=new SolidBrush(gold))g.DrawString(count,nb,b,w-pad-MapPrep.Wide(g,count,nb),sub.Count>0?yy:ry+(h-18*k)/2f,typo);
       using(var b=new SolidBrush(ink))foreach(var l in text){g.DrawString(l,nf,b,nx,yy,typo);yy+=18*k;}using(var b=new SolidBrush(soft))foreach(var l in sub){int cut=item.Unlock.Length>0?l.IndexOf(" · ",StringComparison.Ordinal):-1;var head=item.Unlock.Length==0?"":cut<0?l:l.Substring(0,cut);if(head.Length>0)using(var c=new SolidBrush(ControlPaint.Light(UnlockColor(item.Unlock),.35f)))g.DrawString(head,sf,c,nx,yy,typo);g.DrawString(l.Substring(head.Length),sf,b,nx+(head.Length>0?MapPrep.Wide(g,head,sf):0),yy,typo);yy+=16*k;}});y+=h+6*k;}
     if(rewards.Count>most){float my=y;rows.Add(g=>{using(var b=new SolidBrush(soft))g.DrawString(I18n.Format("외 {0}개",rewards.Count-most),sf,b,pad,my,typo);});y+=20*k;}}
    if(brief.Length>0&&briefLines>0){y+=3*k;float ly=y;rows.Add(g=>{using(var pen=new Pen(Color.FromArgb(34,170,196,255),1f*k))g.DrawLine(pen,pad,ly,w-pad,ly);});y+=12*k;var bl=MapPrep.Wrap(m,brief,sf,w-pad*2,briefLines);float by=y;rows.Add(g=>{using(var b=new SolidBrush(soft))for(int i=0;i<bl.Count;i++)g.DrawString(bl[i],sf,b,pad,by+i*17.5f*k,typo);});y+=bl.Count*17.5f*k;}
    float hgt=y+pad-6*k;int sh=(int)(12*k);var bmp=new Bitmap((int)Math.Ceiling(w)+sh*2,(int)Math.Ceiling(hgt)+sh*2,System.Drawing.Imaging.PixelFormat.Format32bppPArgb);
    using(var g=Graphics.FromImage(bmp)){MapPrep.Panel(g,w,hgt,sh,k);foreach(var r in rows)r(g);}return bmp;}}
 }
 // Quests ticked as packed (prep-packed.json: "mode|map|quest"). They stay ticked until a PMC raid is played, since the gear goes with it.
 public sealed class PackedQuests{
  readonly string file;string raid="";readonly HashSet<string> set=new HashSet<string>();
  public PackedQuests(string path){file=path;try{var o=Json.Parse(File.ReadAllText(path));raid=Json.Str(Json.Get(o,"raid"));foreach(var x in Json.List(Json.Get(o,"packed")))set.Add(Json.Str(x));}catch{}}
  public static string Key(string mode,string map,string quest){return mode+"|"+map+"|"+quest;}
  public bool Has(string key){return set.Contains(key);}
  public void Toggle(string key){if(!set.Remove(key))set.Add(key);Save();}
  // A raid began: everything opens again, once per raid. As a Scav the PMC's gear stays in the stash, so the ticks stay too.
  public void Raid(string id,bool scav){if(scav||id==raid)return;raid=id;set.Clear();Save();}
  void Save(){try{File.WriteAllText(file+".tmp",Json.Write(new Dictionary<string,object>{{"raid",raid},{"packed",set.ToArray()}}),new UTF8Encoding(false));if(File.Exists(file))File.Replace(file+".tmp",file,null);else File.Move(file+".tmp",file);}catch{}}
 }
 // The card's window: takes clicks on a quest without taking the focus from the game.
 public sealed class PrepWindow:PriceTag{
  public List<PrepQuest> Quests=new List<PrepQuest>();public int Hot=-1;public bool HotEye,HotTick;public event Action<PrepQuest> Picked,EyePicked;public event Action HotChanged;
  [System.Runtime.InteropServices.StructLayout(System.Runtime.InteropServices.LayoutKind.Sequential)] struct TRACK{public int Size,Flags;public IntPtr Window;public int Hover;}
  [System.Runtime.InteropServices.DllImport("user32.dll")] static extern bool TrackMouseEvent(ref TRACK t);
  protected override CreateParams CreateParams{get{var c=base.CreateParams;c.ExStyle&=~0x20;return c;}}
  public PrepWindow(){Cursor=Cursors.Hand;}
  // The rows moved under a still mouse (a quest hidden, ticked, brought back): point at what is there now. True when that changed.
  IntPtr at;public bool Recheck(){if(Hot<0)return false;int i=At(at);bool eye=OnEye(i,at),tick=OnTick(i,at);if(i==Hot&&eye==HotEye&&tick==HotTick)return false;Hot=i;HotEye=eye;HotTick=tick;return true;}
  bool OnTick(int i,IntPtr l){int v=unchecked((int)l.ToInt64());return i>=0&&Quests[i].Tick.Contains((short)(v&0xffff),(short)(v>>16));}
  int At(IntPtr l){int v=unchecked((int)l.ToInt64());var p=new Point((short)(v&0xffff),(short)(v>>16));return Quests.FindIndex(q=>q.Box.Contains(p));}
  bool OnEye(int i,IntPtr l){int v=unchecked((int)l.ToInt64());return i>=0&&Quests[i].Eye.Contains((short)(v&0xffff),(short)(v>>16));}
  void SetHot(int i,bool eye,bool tick){if(i==Hot&&eye==HotEye&&tick==HotTick)return;Hot=i;HotEye=eye;HotTick=tick;var h=HotChanged;if(h!=null&&Visible)h();}
  protected override void OnVisibleChanged(EventArgs e){if(!Visible){Hot=-1;HotEye=HotTick=false;}base.OnVisibleChanged(e);}
  protected override void WndProc(ref Message m){
   if(m.Msg==0x21){m.Result=new IntPtr(3);return;} /* MA_NOACTIVATE */
   if(m.Msg==0x200){var t=new TRACK{Size=System.Runtime.InteropServices.Marshal.SizeOf(typeof(TRACK)),Flags=2,Window=Handle};TrackMouseEvent(ref t);at=m.LParam;int i=At(at);SetHot(i,OnEye(i,m.LParam),OnTick(i,m.LParam));}
   else if(m.Msg==0x2A3)SetHot(-1,false,false);
   else if(m.Msg==0x201||m.Msg==0x203){int i=At(m.LParam);bool eye=OnEye(i,m.LParam);if(eye&&m.Msg==0x203)return; /* a double click must not hide the next quest too, which has just moved up */var h=eye?EyePicked:Picked;if(i>=0&&h!=null)h(Quests[i]);return;}
   base.WndProc(ref m);}
 }
 public sealed partial class CompanionApp {
  PackedQuests packed;string prepSide="";PackedQuests Packed{get{return packed??(packed=new PackedQuests(Path.Combine(store,"prep-packed.json")));}}
  PrepWindow prepTag;bool prepFaces;Task<MapSelect.State> prepTask;MapSelect.State prepState;Task prepIcons;DateTime prepNext=DateTime.MinValue;string prepShown="";IntPtr prepGame;Rectangle prepAt;
  void HidePrep(){prepShown="";HidePrepTip();if(prepTag!=null&&prepTag.Visible)prepTag.Hide();}
  // The quest under the mouse, explained beside the card (click-through, so the map under it stays usable).
  PriceTag prepTip;void HidePrepTip(){if(prepTip!=null&&prepTip.Visible)prepTip.Hide();}
  string prepOpenHidden="",prepUndo=""; // maps: hidden quests listed / something hidden from this card, so its "N hidden" line stays even when nothing else is left
  void ShowPrepTip(PrepQuest q,bool eye,IDictionary root,float k){
   if(prepTag.HotTick){using(var b=PrepTip.Note(I18n.Text("준비물을 모두 챙겼다면 체크하세요")+"\n"+I18n.Text("다음 PMC 레이드가 시작되면 체크가 모두 풀립니다"),k)){if(prepTip==null)prepTip=new PriceTag();prepTip.ShowBitmap(b,prepTag.Right-(int)(12*k)*2+(int)(8*k),prepTag.Top+q.Box.Y-(int)(12*k));}return;}
   if(eye||q.Footer){if(q.Footer&&!eye&&prepOpenHidden==prepState.Map){HidePrepTip();return;}using(var b=PrepTip.Note(I18n.Text(q.Footer?"숨긴 퀘스트 보기":q.Hidden?"지도에 다시 보이기":"퀘스트 숨기기 · 지도에서도 숨겨집니다"),k)){if(prepTip==null)prepTip=new PriceTag();prepTip.ShowBitmap(b,prepTag.Right-(int)(12*k)*2+(int)(8*k),prepTag.Top+q.Box.Y-(int)(12*k)*2+(q.Footer?0:(int)(6*k)));}return;}
   var data=(IDictionary)((IDictionary)root["quests"])[q.Id];var id=data.Contains("trader")?Convert.ToString(data["trader"]):"";var names=root.Contains("traders")?root["traders"] as IDictionary:null;
   int sh=(int)(12*k),max=(int)(prepAt.Height*.95f);using(var face=id.Length>0?TraderFace(id):null)using(var b=PrepTip.Draw(data,names!=null&&names.Contains(id)?Convert.ToString(names[id]):"",face,prepState.Map,q.Id,k,max,MapPrep.Rewards(Quests.Rewards(data,questLogs,store)),q.Pick>1?Quests.ChoicesNow(questLogs,store,q.Id):null)){
    if(prepTip==null)prepTip=new PriceTag();int y=prepTag.Top+q.Box.Y-sh-(int)(4*k);y=Math.Max(prepAt.Y,Math.Min(y,prepAt.Bottom-b.Height));prepTip.ShowBitmap(b,prepTag.Right-sh*2+(int)(8*k),y);}}
  // Menus only: two small strips every 0.4 s, copied and read off this thread. On the character and map screens the loop keeps
  // pace (PrepBusy), so the card follows the picked map within about 0.1 s.
  bool PrepBusy{get{return prepTask!=null||prepState!=null&&(prepState.Open||prepState.Character);}}
  DateTime prepUnread=DateTime.MinValue,prepListed=DateTime.MinValue,prepRefresh=DateTime.MinValue;string prepMap="";
  void PollPrep(IntPtr game,DateTime now){
   if(!config.prep||game==IntPtr.Zero||raidPhase=="loading"||raidPhase=="started"){HidePrep();if(raidPhase=="loading"||raidPhase=="started")prepState=null;if(prepTask!=null&&prepTask.IsCompleted)prepTask=null;return;}
   if(prepTask!=null){if(!prepTask.IsCompleted)return;var t=prepTask;prepTask=null;prepNext=now.AddMilliseconds(400);
    if(t.Status!=TaskStatus.RanToCompletion||game!=prepGame){HidePrep();return;}
    prepState=t.Result;if(prepState.Side.Length>0)prepSide=prepState.Side;if(prepState.Open||prepState.Character)prepNext=now.AddMilliseconds(40);
    // The big name fades while the map changes: keep the card for a moment instead of blinking.
    if(prepState.Open&&prepState.Map.Length==0&&prepShown.Length>0){if(prepUnread==DateTime.MinValue)prepUnread=now;if((now-prepUnread).TotalMilliseconds<500)return;}else prepUnread=DateTime.MinValue;
    // Same map: hidden quests and ticked objectives are looked up again once a second.
    if(prepShown.Length>0&&prepState.Open&&prepState.Side!="SCAV"&&prepState.Map==prepMap&&(now-prepListed).TotalSeconds<1)return;
    ShowPrep();return;}
   if(now<prepNext)return;
   var b=Desktop.Bounds(game);if(b.Width<800||b.Height<600)return;InitMapOcr();var e=mapEngine;if(e==null)return;var last=prepAt==b||prepState==null?prepState:new MapSelect.State{Side=prepState.Side}; /* window moved or resized: read again, but the side is still known */prepGame=game;prepAt=b;
   prepTask=Task.Run(()=>MapSelect.Look(e,b.Size,r=>{var s=new Bitmap(r.Width,r.Height,System.Drawing.Imaging.PixelFormat.Format32bppArgb);using(var g=Graphics.FromImage(s))g.CopyFromScreen(b.X+r.X,b.Y+r.Y,0,0,s.Size,CopyPixelOperation.SourceCopy);return s;},last));}
  void ShowPrep(){
   prepListed=DateTime.UtcNow;prepMap=prepState.Map;
   if(!prepState.Open||prepState.Map.Length==0||prepState.Side=="SCAV"){ /* a Scav takes nothing along and has no PMC quests */HidePrep();return;}
   Story.Use(Path.Combine(store,"story-progress.json"));var mode=Quests.CurrentMode(questLogs);if(DateTime.UtcNow>=prepRefresh){prepRefresh=DateTime.UtcNow.AddMinutes(5);Quests.RefreshIfStale(store,mode,TimeSpan.FromHours(24));} /* offline: not a new download every second */
   var root=FandomMarkers.Parsed(Quests.CachePath(store,mode));if(root==null||!root.Contains("quests")){HidePrep();return;}
   var list=MapPrep.For(prepState.Map,(IDictionary)root["quests"],Quests.Tracked(questLogs,mode),true);
   int off=list.Count(q=>q.Hidden);if(off==0&&prepOpenHidden==prepState.Map)prepOpenHidden=""; /* the next hidden quest starts folded away again */bool open=prepOpenHidden==prepState.Map&&off>0;if(!open)list.RemoveAll(q=>q.Hidden);if(list.Count==0&&(off==0||prepUndo!=prepState.Map)){HidePrep();return;}
   if(off>0)list.Insert(list.Count(q=>!q.Hidden),new PrepQuest{Id="",Name=I18n.Format("숨김 {0}개",off),Footer=true,Packed=open});
   foreach(var q in list)if(!q.Footer)q.Packed=Packed.Has(PackedQuests.Key(mode,prepState.Map,q.Id));int hot=prepTag!=null&&prepTag.Visible?prepTag.Hot:-1;bool eye=hot>=0&&prepTag.HotEye;
   var missing=list.SelectMany(q=>q.Items).Concat(list.SelectMany(q=>MapPrep.RewardIcons((IDictionary)root["quests"],q.Id))).Where(MapPrep.Missing).GroupBy(i=>i.Id+i.Gun).Select(g=>g.First()).ToList(); /* rewards too, so they are there when a quest is pointed at */
   var sign=MapPrep.Signature(prepState.Map,list)+"|"+missing.Count+"|"+prepAt+"|"+hot+eye+(prepTag!=null&&prepTag.HotTick);if(sign==prepShown)return;
   if(!prepFaces){prepFaces=true;var all=root.Contains("traders")?((IDictionary)root["traders"]).Keys.Cast<object>().Select(Convert.ToString).ToList():new List<string>();Task.Run(()=>FetchTraderFaces(all));} /* the comparison also shows Lightkeeper, the BTR driver, Ref */
   if(missing.Count>0&&(prepIcons==null||prepIcons.IsCompleted))prepIcons=Task.Run(()=>{foreach(var i in missing)MapPrep.Fetch(i);});
   var names=root.Contains("mapNames")?root["mapNames"] as IDictionary:null;var name=names!=null&&names.Contains(prepState.Map)?Convert.ToString(names[prepState.Map]):"";
   float k=prepAt.Height/1080f;int top=(int)(prepAt.Height*.006f);
   using(var card=MapPrep.Card(I18n.Format("{0} 준비물",name),list,k,(int)(prepAt.Height*.95f)-top,hot,eye)){if(card==null){if(open){prepOpenHidden="";ShowPrep();}else HidePrep();return;}
    if(prepTag==null){prepTag=new PrepWindow();prepTag.HotChanged+=()=>{if(prepShown.Length>0&&prepState!=null&&prepState.Map==prepMap)ShowPrep();else HidePrepTip();};prepTag.EyePicked+=q=>{if(!Story.HiddenQuests.Remove(q.Id)){Story.HiddenQuests.Add(q.Id);prepUndo=prepMap;}Story.Save();if(map!=null&&map.Visible)map.StoryUpdated();if(prepState!=null&&prepState.Map==prepMap)ShowPrep();};prepTag.Picked+=q=>{if(q.Footer){prepOpenHidden=prepOpenHidden==prepMap?"":prepMap;if(prepState!=null&&prepState.Map==prepMap)ShowPrep();return;}Packed.Toggle(PackedQuests.Key(Quests.CurrentMode(questLogs),prepMap,q.Id));if(prepState!=null&&prepState.Map==prepMap)ShowPrep();else prepListed=DateTime.MinValue;};}prepTag.Quests=list;prepTag.ShowBitmap(card,prepAt.X+Math.Max((int)(10*k),(prepAt.Width-(int)(prepAt.Height*16/9f))/2+(int)(10*k)),prepAt.Y+top);}
   prepShown=sign;if(prepTag.Recheck()){ShowPrep();return;}if(hot>=0&&hot<list.Count&&!list[hot].Box.IsEmpty)ShowPrepTip(list[hot],eye,root,k);else HidePrepTip();}
 }
}
