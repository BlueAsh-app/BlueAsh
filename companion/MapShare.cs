using System;
using System.Collections;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Linq;
using System.Net.Http;
using System.Net.WebSockets;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Web.Script.Serialization;
using System.Windows.Forms;
using Timer=System.Windows.Forms.Timer;
namespace ModePulse {
 // 지도 같이 그리기: draw on the Tarkov map with friends (relay/mapshare.js). A room is made with "초대 코드 만들기" and joined
 // with the 6-letter code; the app remembers the room (the secret DPAPI-protected) so the friends' drawings are there the next
 // time the map opens. Only the chosen name and colour, the map being looked at and the drawing points are sent.
 // Strokes are in map-picture coordinates (0..10000), so they stay put when zooming and are kept per map id; floors
 // drawn side by side on one picture (Reserve, Interchange's mall, Factory) are told apart by where they are drawn.
 public class SketchStroke{public string Id="",By="",Map="",Kind="pen";public int Color,Width=2;public int[] P=new int[0];}
 public class ShareMember{public string Id="",Name="",Map="";public int Color;public bool Online;public string DrawMap="";public DateTime DrawAt=DateTime.MinValue,JoinedAt=DateTime.MinValue;public string PosMap="";public int PosX,PosY,PosH;public DateTime PosAt=DateTime.MinValue;}
 public static class ShareColors{
  public static readonly Color[] All={Color.FromArgb(77,124,255),Color.FromArgb(46,214,150),Color.FromArgb(255,190,60),Color.FromArgb(255,92,120),Color.FromArgb(178,120,255),Color.FromArgb(240,244,250)};
  public static Color Of(int i){return i>=0&&i<All.Length?All[i]:All[0];}
 }
 public class MapShareClient{
  public string Room="",Member="",Secret="",Name="",Code="",Error="",Status="";public int Color;public bool TipsDone,SharePos;public DateTime CodeUntil;public bool Busy;
  public readonly List<ShareMember> Members=new List<ShareMember>();public readonly List<SketchStroke> Strokes=new List<SketchStroke>();
  public event EventHandler Changed;
  // The relay (companion/relay.txt); tests point it at `wrangler dev`.
  public string Server=Relay;
  public static string Relay{get{var r=QuestWiki.Relay;if(string.IsNullOrEmpty(r))try{var f=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"relay.txt");if(File.Exists(f))r=File.ReadAllText(f).Trim().TrimEnd('/');}catch{}return r!=null&&r.StartsWith("https://")?r:"";}}
  public static readonly TimeSpan JustJoined=TimeSpan.FromSeconds(6);public static readonly TimeSpan DrawingFor=TimeSpan.FromSeconds(20);
  string map="",sentMap="";ClientWebSocket ws;CancellationTokenSource stop;bool wanted,visible,pumping,profileDirty;int gen,running=-1;
  readonly Queue<KeyValuePair<string,string>> outq=new Queue<KeyValuePair<string,string>>();readonly HashSet<string> unsent=new HashSet<string>();
  readonly System.Windows.Forms.Timer idle=new System.Windows.Forms.Timer{Interval=60000};
  static readonly JavaScriptSerializer Js=new JavaScriptSerializer{MaxJsonLength=64<<20};
  static readonly HttpClient Http=new HttpClient{Timeout=TimeSpan.FromSeconds(15)};
  readonly string file,soloFile;
  // BLUEASH_SHARE_FILE / BLUEASH_SHARE_SERVER: only for source/mapshare-try.ps1 (two windows on a local relay, no game, nothing deployed).
  public MapShareClient():this(Env("BLUEASH_SHARE_FILE",Path.Combine(DataDir.Folder,"map-share.json"))){var s=Env("BLUEASH_SHARE_SERVER","");if(s.Length>0)Server=s.TrimEnd('/');}
  static string Env(string name,string or){var v=Environment.GetEnvironmentVariable(name);return string.IsNullOrEmpty(v)?or:v;}
  public MapShareClient(string path){file=path;soloFile=Path.Combine(Path.GetDirectoryName(path),Path.GetFileNameWithoutExtension(path)+"-solo.json");idle.Tick+=delegate{idle.Stop();if(!visible)Disconnect();};Load();if(!InRoom)LoadSolo();}
  // Lines drawn alone (no room) stay on this PC until the player erases them (user request 2026-12-11: notes for raids were lost
  // when the game or BlueAsh closed). A room's lines live on the relay; these come back after leaving it.
  void LoadSolo(){try{if(!File.Exists(soloFile))return;foreach(var o in Js.Deserialize<ArrayList>(File.ReadAllText(soloFile,Encoding.UTF8))){var st=ReadStroke(o);if(st==null)continue;st.By=Member;if(!Strokes.Any(x=>x.Id==st.Id))Strokes.Add(st);}}catch{}}
  void SaveSolo(){if(InRoom)return;try{var list=Strokes.Where(x=>x.By==Member).Select(x=>new Dictionary<string,object>{{"id",x.Id},{"map",x.Map},{"k",x.Kind},{"c",x.Color},{"w",x.Width},{"p",x.P}}).ToList();
    Directory.CreateDirectory(Path.GetDirectoryName(soloFile));var tmp=soloFile+".tmp";File.WriteAllText(tmp,Js.Serialize(list),new UTF8Encoding(false));if(File.Exists(soloFile))File.Replace(tmp,soloFile,null);else File.Move(tmp,soloFile);}catch{}}
  public bool InRoom{get{return Room.Length>0;}}public bool Online{get{var s=ws;return s!=null&&s.State==WebSocketState.Open;}}
  // Members whose drawings this PC does not show (the eye in the team list). Local only: nothing is sent, others still see them.
  public readonly HashSet<string> Muted=new HashSet<string>();
  public bool IsHidden(string member){return member!=Member&&Muted.Contains(member);}
  public void ToggleHidden(string member){if(member==Member)return;if(!Muted.Remove(member))Muted.Add(member);Save();Fire();}
  // The helper pumps with DoEvents instead of Application.Run, so outside of it the window's thread has no synchronization context
  // and an await would go on in the thread pool: the room's messages then changed these lists while the map was being painted
  // (a white box with a red X until BlueAsh restarts). Everything that awaits starts here, so it always comes back to the window's thread.
  public SynchronizationContext Ui;
  T OnUi<T>(Func<T> start){if(Ui==null)return start();var was=SynchronizationContext.Current;SynchronizationContext.SetSynchronizationContext(Ui);try{return start();}finally{SynchronizationContext.SetSynchronizationContext(was);}}
  void Fire(){var h=Changed;if(h!=null)h(this,EventArgs.Empty);}
  // ---- saved room ----
  static string S(IDictionary d,string k){return d!=null&&d.Contains(k)&&d[k]!=null?Convert.ToString(d[k]):"";}
  static int I(IDictionary d,string k){try{return d!=null&&d.Contains(k)&&d[k]!=null?Convert.ToInt32(d[k]):0;}catch{return 0;}}
  static IEnumerable L(IDictionary d,string k){var l=d!=null&&d.Contains(k)?d[k] as IEnumerable:null;return l is string||l==null?new object[0]:l;}
  static string Protect(string s){if(string.IsNullOrEmpty(s))return "";var blob=System.Security.Cryptography.ProtectedData.Protect(Encoding.Unicode.GetBytes(s),null,System.Security.Cryptography.DataProtectionScope.CurrentUser);var b=new StringBuilder(blob.Length*2);foreach(var x in blob)b.Append(x.ToString("x2"));return b.ToString();}
  static string Unprotect(string s){if(string.IsNullOrEmpty(s))return "";try{var blob=new byte[s.Length/2];for(int i=0;i<blob.Length;i++)blob[i]=Convert.ToByte(s.Substring(i*2,2),16);return Encoding.Unicode.GetString(System.Security.Cryptography.ProtectedData.Unprotect(blob,null,System.Security.Cryptography.DataProtectionScope.CurrentUser));}catch{return "";}}
  void Load(){try{if(!File.Exists(file))return;var d=Js.Deserialize<Dictionary<string,object>>(File.ReadAllText(file,Encoding.UTF8));TipsDone=S(d,"tips")=="1";SharePos=S(d,"pos")=="1";Name=S(d,"name");Color=Math.Max(0,Math.Min(ShareColors.All.Length-1,I(d,"color")));
    string room=S(d,"room"),member=S(d,"member"),secret=Unprotect(S(d,"secret"));if(room.Length==22&&member.Length==12&&secret.Length==32){Room=room;Member=member;Secret=secret;foreach(var x in S(d,"hidden").Split(','))if(x.Length==12)Muted.Add(x);}}catch{}}
  void Save(){try{Directory.CreateDirectory(Path.GetDirectoryName(file));var d=new Dictionary<string,object>{{"name",Name},{"color",Color},{"room",Room},{"member",Member},{"secret",Protect(Secret)},{"tips",TipsDone?"1":"0"},{"pos",SharePos?"1":"0"},{"hidden",string.Join(",",Muted)}};
    var tmp=file+".tmp";File.WriteAllText(tmp,Js.Serialize(d),new UTF8Encoding(false));if(File.Exists(file))File.Replace(tmp,file,null);else File.Move(tmp,file);}catch{}}
  // ---- room actions (HTTP) ----
  class ShareError:Exception{public readonly string Code;public ShareError(string c):base(c){Code=c;}}
  async Task<Dictionary<string,object>> Post(string path,Dictionary<string,object> body){
   if(Server.Length==0)throw new ShareError("relay");HttpResponseMessage r;
   try{r=await Http.PostAsync(Server+path,new StringContent(Js.Serialize(body),Encoding.UTF8,"application/json"));}catch{throw new ShareError("network");}
   string text="";try{text=await r.Content.ReadAsStringAsync();}catch{}Dictionary<string,object> d=null;try{d=Js.Deserialize<Dictionary<string,object>>(text);}catch{}
   if(!r.IsSuccessStatusCode)throw new ShareError(d!=null&&d.ContainsKey("error")?Convert.ToString(d["error"]):((int)r.StatusCode).ToString());return d??new Dictionary<string,object>();}
  Task Run(Func<Task> work){return OnUi(()=>RunCore(work));}
  async Task RunCore(Func<Task> work){if(Busy)return;Busy=true;Error="";Fire();try{await work();}catch(ShareError e){Error=e.Code;}catch(Exception){Error="network";}Busy=false;Fire();}
  public Task Create(){return Run(async()=>{var d=await Post("/map/room",new Dictionary<string,object>{{"name",Name},{"color",Color}});Enter(d);await InviteCore();});}
  public Task Invite(){return Run(InviteCore);}
  async Task InviteCore(){var d=await Post("/map/invite",new Dictionary<string,object>{{"room",Room},{"member",Member},{"secret",Secret}});Code=S(d,"code");CodeUntil=DateTime.UtcNow.AddMinutes(10);
   try{CodeUntil=new DateTime(1970,1,1,0,0,0,DateTimeKind.Utc).AddMilliseconds(Convert.ToDouble(d["exp"]));}catch{}}
  public static string NormCode(string c){var s=new string((c??"").ToUpperInvariant().Where(ch=>(ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')).ToArray());return s.Length>6?s.Substring(0,6):s;}
  public Task Join(string code){return Run(async()=>{var c=NormCode(code);if(c.Length!=6)throw new ShareError("code");
   var d=await Post("/map/join",new Dictionary<string,object>{{"code",c},{"name",Name},{"color",Color}});if(InRoom&&Online)await SendNow("{\"t\":\"leave\"}");Enter(d);});}
  void Enter(Dictionary<string,object> d){Disconnect();Room=S(d,"room");Member=S(d,"member");Secret=S(d,"secret");Color=I(d,"color");Code="";Muted.Clear();Strokes.Clear();Members.Clear();outq.Clear();unsent.Clear();
   ReadMembers(L(d,"members"));Save();if(visible)Open(map);}
  // Leaving tells the room (only while connected: the map is open whenever this is pressed); the drawings stay for the others.
  public Task Leave(){return Run(async()=>{if(Online)try{await SendNow("{\"t\":\"leave\"}");}catch{}Forget("");});}
  void Forget(string why){Disconnect();Room=Member=Secret=Code="";Muted.Clear();Members.Clear();Strokes.Clear();outq.Clear();unsent.Clear();Error=why;Save();LoadSolo();Fire();}
  // ---- connection: open while the map window is shown, and a minute after ----
  public void Open(string mapId){visible=true;idle.Stop();SetMap(mapId);if(!InRoom||Server.Length==0)return;wanted=true;if(running!=gen)Loop();}
  public void Hidden(){visible=false;idle.Stop();idle.Start();}
  public void SetMap(string mapId){mapId=mapId??"";if(mapId==map)return;map=mapId;if(Online){sentMap=map;Send("",Js.Serialize(new Dictionary<string,object>{{"t","map"},{"map",map}}),false);}}
  public void Disconnect(){wanted=false;gen++;idle.Stop();var c=stop;stop=null;if(c!=null)try{c.Cancel();}catch{}var s=ws;ws=null;if(s!=null)try{s.Abort();s.Dispose();}catch{}Status="";}
  static string E(string s){return Uri.EscapeDataString(s??"");}
  void Loop(){OnUi(()=>LoopCore());}
  async Task LoopCore(){int g=gen;running=g;int wait=1000;
   try{while(g==gen&&wanted&&InRoom){bool ok=false;try{ok=await RunOnce(g);}catch{}if(g!=gen||!wanted||!InRoom)break;
     if(ok)wait=1000;Status="offline";Fire();await Task.Delay(wait);wait=Math.Min(wait*2,30000);}}
   finally{if(running==g)running=-1;}}
  async Task<bool> RunOnce(int g){
   var s=new ClientWebSocket();s.Options.KeepAliveInterval=TimeSpan.FromSeconds(30);var cts=new CancellationTokenSource();stop=cts;sentMap=map;
   var baseUrl=Server.StartsWith("https://")?"wss://"+Server.Substring(8):"ws://"+Server.Substring(Server.IndexOf("://")+3);
   var uri=new Uri(baseUrl+"/map/ws?room="+E(Room)+"&member="+E(Member)+"&secret="+E(Secret)+"&map="+E(map));
   Status="connecting";Fire();
   try{await s.ConnectAsync(uri,cts.Token);}catch{s.Dispose();return false;}
   if(g!=gen){try{s.Abort();s.Dispose();}catch{}return false;}
   ws=s;Status="online";if(Error=="network")Error="";Fire();
   if(sentMap!=map){sentMap=map;Send("",Js.Serialize(new Dictionary<string,object>{{"t","map"},{"map",map}}),false);}
   if(profileDirty){profileDirty=false;SendProfile();}Pump();
   var buf=new byte[65536];var got=new MemoryStream();
   try{while(s.State==WebSocketState.Open){var r=await s.ReceiveAsync(new ArraySegment<byte>(buf),cts.Token);
     if(r.MessageType==WebSocketMessageType.Close){int code=s.CloseStatus.HasValue?(int)s.CloseStatus.Value:0;if(g==gen&&(code==4000||code==4001))Forget(code==4000?"gone":"auth");break;}
     got.Write(buf,0,r.Count);if(got.Length>(48<<20))break;if(r.EndOfMessage){var text=Encoding.UTF8.GetString(got.ToArray());got.SetLength(0);if(g==gen)Handle(text);}}}
   finally{if(ws==s)ws=null;try{s.Dispose();}catch{}}
   return true;}
  // ---- messages from the room ----
  public static readonly string[] Kinds={"pen","arrow","zone","star"};
  // The colour a line shows: its author's colour now (changing colour recolours all my lines), the stored one if the author left.
  public Color ColorOf(SketchStroke s){if(s.By==Member)return ShareColors.Of(Color);foreach(var m in Members)if(m.Id==s.By)return ShareColors.Of(m.Color);return ShareColors.Of(s.Color);}
  // A right-drag in "auto": an open line is a route (arrow), a closed loop a danger zone, a loop with four or more sharp tips a star (important place).
  public static string Shape(IList<PointF> pts,float aspect){if(pts.Count<3)return "pen";var q=pts.Select(p=>new PointF(p.X*aspect,p.Y)).ToList();
   float len=0;for(int i=1;i<q.Count;i++)len+=Dist(q[i-1],q[i]);float minX=q.Min(p=>p.X),maxX=q.Max(p=>p.X),minY=q.Min(p=>p.Y),maxY=q.Max(p=>p.Y);float diag=(float)Math.Sqrt((maxX-minX)*(maxX-minX)+(maxY-minY)*(maxY-minY));
   if(len<=0||diag<=0)return "pen";int part=Math.Max(2,q.Count*3/10);float gap=Dist(q[0],q[q.Count-1]);int cutHead=0,cutTail=0;for(int i=1;i<part;i++){float h=Dist(q[q.Count-1],q[i]),t=Dist(q[0],q[q.Count-1-i]);if(h<gap){gap=h;cutHead=i;cutTail=0;}if(t<gap){gap=t;cutTail=i;cutHead=0;}}
   // closed when the ends meet, also when the pen overshoots the start a little (a circle drawn past its beginning)
   bool closed=gap<=0.22f*diag&&len>=1.9f*diag&&Math.Min(maxX-minX,maxY-minY)>=0.3f*Math.Max(maxX-minX,maxY-minY);if(!closed)return "arrow";
   // drop the overshoot so the overlapping bit is not read as the star's crossings
   if(cutHead+cutTail>0){q=q.Skip(cutHead).Take(q.Count-cutHead-cutTail).ToList();len=0;for(int i=1;i<q.Count;i++)len+=Dist(q[i-1],q[i]);if(len<=0)return "zone";}
   // Even spacing, then three signs of a star: the line crosses itself (a star in one stroke crosses 5 times), sharp tips,
   // and a body much thinner than its outline (a star's points leave big gaps in its convex hull; a circle fills it).
   int n=96;var r=new List<PointF>{q[0]};float step=len/n,acc=0;for(int i=1;i<q.Count;i++){float d=Dist(q[i-1],q[i]);var a=q[i-1];while(acc+d>=step&&d>0){float t=(step-acc)/d;a=new PointF(a.X+(q[i].X-a.X)*t,a.Y+(q[i].Y-a.Y)*t);r.Add(a);d=Dist(a,q[i]);acc=0;}acc+=d;}
   int cross=0;for(int i=0;i+1<r.Count;i++)for(int j=i+3;j+1<r.Count;j++){if(i==0&&j+2>=r.Count)continue;if(Crosses(r[i],r[i+1],r[j],r[j+1]))cross++;}
   int tips=0,last=-10;for(int i=3;i<r.Count-3;i++){float ax=r[i].X-r[i-3].X,ay=r[i].Y-r[i-3].Y,bx=r[i+3].X-r[i].X,by=r[i+3].Y-r[i].Y;double turn=Math.Abs(Math.Atan2(ax*by-ay*bx,ax*bx+ay*by))*180/Math.PI;if(turn>100&&i-last>=5){tips++;last=i;}}
   float fill=Area(r)/Math.Max(1e-9f,Area(Hull(r)));
   return cross>=3||tips>=4||(fill<0.72f&&tips>=3)?"star":"zone";}
  static bool Crosses(PointF a,PointF b,PointF c,PointF d){Func<PointF,PointF,PointF,float> o=(p,q2,r2)=>(q2.X-p.X)*(r2.Y-p.Y)-(q2.Y-p.Y)*(r2.X-p.X);float d1=o(c,d,a),d2=o(c,d,b),d3=o(a,b,c),d4=o(a,b,d);return d1*d2<0&&d3*d4<0;}
  static float Area(IList<PointF> p){double s=0;for(int i=0;i<p.Count;i++){var a=p[i];var b=p[(i+1)%p.Count];s+=a.X*b.Y-b.X*a.Y;}return (float)Math.Abs(s/2);}
  static List<PointF> Hull(List<PointF> pts){var p=pts.OrderBy(x=>x.X).ThenBy(x=>x.Y).ToList();if(p.Count<3)return p;var h=new List<PointF>();
   Func<PointF,PointF,PointF,float> cr=(o2,a,b)=>(a.X-o2.X)*(b.Y-o2.Y)-(a.Y-o2.Y)*(b.X-o2.X);
   foreach(var x in p){while(h.Count>=2&&cr(h[h.Count-2],h[h.Count-1],x)<=0)h.RemoveAt(h.Count-1);h.Add(x);}int lower=h.Count+1;
   for(int i=p.Count-2;i>=0;i--){var x=p[i];while(h.Count>=lower&&cr(h[h.Count-2],h[h.Count-1],x)<=0)h.RemoveAt(h.Count-1);h.Add(x);}h.RemoveAt(h.Count-1);return h;}
  static float Dist(PointF a,PointF b){float x=a.X-b.X,y=a.Y-b.Y;return (float)Math.Sqrt(x*x+y*y);}
  public static SketchStroke ReadStroke(object o){var d=o as IDictionary;if(d==null)return null;var s=new SketchStroke{Id=S(d,"id"),By=S(d,"by"),Map=S(d,"map"),Kind=Kinds.Contains(S(d,"k"))?S(d,"k"):"pen",Color=I(d,"c"),Width=Math.Max(1,Math.Min(3,I(d,"w")))};
   var p=new List<int>();foreach(var v in L(d,"p"))try{p.Add(Math.Max(0,Math.Min(10000,Convert.ToInt32(v))));}catch{return null;}
   if(s.Id.Length==0||p.Count<4||p.Count%2!=0)return null;s.P=p.ToArray();return s;}
  void ReadMembers(IEnumerable list){var old=new Dictionary<string,ShareMember>();foreach(var m in Members)old[m.Id]=m;Members.Clear();
   foreach(var o in list){var d=o as IDictionary;if(d==null)continue;var m=new ShareMember{Id=S(d,"id"),Name=S(d,"name"),Map=S(d,"map"),Color=I(d,"color"),Online=d.Contains("online")&&Convert.ToBoolean(d["online"])};
    ShareMember was;if(old.TryGetValue(m.Id,out was)){m.DrawMap=was.DrawMap;m.DrawAt=was.DrawAt;m.JoinedAt=was.Online||!m.Online?was.JoinedAt:DateTime.UtcNow;}else if(old.Count>0&&m.Id!=Member)m.JoinedAt=DateTime.UtcNow;var drawing=S(d,"drawing");if(drawing.Length>0&&m.Id!=Member&&(m.DrawMap!=drawing||DateTime.UtcNow-m.DrawAt>DrawingFor)){m.DrawMap=drawing;m.DrawAt=DateTime.UtcNow;}
    if(d.Contains("pos"))ReadPos(m,d["pos"]);else if(was!=null){m.PosMap=was.PosMap;m.PosX=was.PosX;m.PosY=was.PosY;m.PosH=was.PosH;m.PosAt=was.PosAt;}
    if(m.Id==Member&&!profileDirty){Color=m.Color;if(m.Name.Length>0&&Name.Length==0)Name=m.Name;}Members.Add(m);}}
  public void Handle(string text){Dictionary<string,object> m;try{m=Js.Deserialize<Dictionary<string,object>>(text);}catch{return;}if(m==null)return;var t=S(m,"t");
   if(t=="state"||t=="members")ReadMembers(L(m,"members"));
   if(t=="state"){var keep=Strokes.Where(x=>unsent.Contains(x.Id)).ToList();Strokes.Clear();foreach(var o in L(m,"strokes")){var s=ReadStroke(o);if(s!=null)Strokes.Add(s);}foreach(var s in keep)if(!Strokes.Any(x=>x.Id==s.Id))Strokes.Add(s);}
   else if(t=="add"){var s=ReadStroke(m.ContainsKey("s")?m["s"]:null);if(s==null)return;Strokes.RemoveAll(x=>x.Id==s.Id);Strokes.Add(s);
    if(s.By!=Member)foreach(var w in Members)if(w.Id==s.By){w.DrawMap=s.Map;w.DrawAt=DateTime.UtcNow;}}
   else if(t=="del"||t=="clear"){var ids=new HashSet<string>();foreach(var x in L(m,"ids"))ids.Add(Convert.ToString(x));Strokes.RemoveAll(x=>ids.Contains(x.Id));}
   else if(t=="pos"){var who=S(m,"member");foreach(var w in Members)if(w.Id==who&&who!=Member)ReadPos(w,m);}
   else if(t=="left"){if(S(m,"member")==Member){Forget("");return;}Members.RemoveAll(x=>x.Id==S(m,"member"));}
   else if(t=="error"){var c=S(m,"code");Error=c=="full"?"strokes":c;}
   else if(t!="members")return;Fire();}
  // ---- sending: strokes and erasing wait in a queue while the line is down; the rest only goes when connected ----
  void Send(string strokeId,string text,bool keep){if(!InRoom)return;if(keep){if(outq.Count>=300)return;outq.Enqueue(new KeyValuePair<string,string>(strokeId,text));if(strokeId.Length>0)unsent.Add(strokeId);}else if(Online)outq.Enqueue(new KeyValuePair<string,string>("",text));else return;Pump();}
  async Task SendNow(string text){var s=ws;if(s==null||s.State!=WebSocketState.Open)return;await s.SendAsync(new ArraySegment<byte>(Encoding.UTF8.GetBytes(text)),WebSocketMessageType.Text,true,CancellationToken.None);}
  void Pump(){OnUi(()=>PumpCore());}
  async Task PumpCore(){if(pumping)return;pumping=true;
   try{while(outq.Count>0){var s=ws;if(s==null||s.State!=WebSocketState.Open)break;var next=outq.Peek();await s.SendAsync(new ArraySegment<byte>(Encoding.UTF8.GetBytes(next.Value)),WebSocketMessageType.Text,true,CancellationToken.None);outq.Dequeue();if(next.Key.Length>0)unsent.Remove(next.Key);}}
   catch{}finally{pumping=false;}}
  // Normalised points (0..1) → whole numbers 0..10000 without repeats; a click becomes a short dot.
  public static int[] Pack(IList<PointF> pts){var p=new List<int>();int lx=-1,ly=-1;foreach(var q in pts){int x=(int)Math.Round(Math.Max(0,Math.Min(1,q.X))*10000),y=(int)Math.Round(Math.Max(0,Math.Min(1,q.Y))*10000);if(x==lx&&y==ly)continue;p.Add(x);p.Add(y);lx=x;ly=y;if(p.Count>=1600)break;}
   if(p.Count==2){p.Add(Math.Min(10000,p[0]+4));p.Add(p[1]);}return p.ToArray();}
  public SketchStroke Add(string mapId,string kind,IList<PointF> pts){if(mapId.Length==0)return null;var p=Pack(pts);if(p.Length<4)return null;
   var s=new SketchStroke{Id=Guid.NewGuid().ToString("N").Substring(0,16),By=Member,Map=mapId,Kind=kind,Color=Color,Width=2,P=p};Strokes.Add(s);
   Send(s.Id,Js.Serialize(new Dictionary<string,object>{{"t","add"},{"s",new Dictionary<string,object>{{"id",s.Id},{"map",mapId},{"k",kind},{"w",2},{"p",p}}}}),true);SaveSolo();Fire();return s;}
  public void Delete(IEnumerable<string> ids){var mine=new HashSet<string>(Strokes.Where(x=>x.By==Member).Select(x=>x.Id));var list=ids.Where(mine.Contains).Distinct().ToList();if(list.Count==0)return;
   Strokes.RemoveAll(x=>list.Contains(x.Id));Send("",Js.Serialize(new Dictionary<string,object>{{"t","del"},{"ids",list}}),true);SaveSolo();Fire();}
  public void Undo(string mapId){for(int i=Strokes.Count-1;i>=0;i--)if(Strokes[i].By==Member&&Strokes[i].Map==mapId){Delete(new[]{Strokes[i].Id});return;}}
  public void Clear(string mapId,bool all){if(mapId.Length==0)return;Strokes.RemoveAll(x=>x.Map==mapId&&(all||x.By==Member));Send("",Js.Serialize(new Dictionary<string,object>{{"t","clear"},{"map",mapId},{"all",all}}),true);SaveSolo();Fire();}
  public bool Taken(int color){return Members.Any(m=>m.Id!=Member&&m.Color==color);}
  void SendProfile(){Send("",Js.Serialize(new Dictionary<string,object>{{"t","profile"},{"name",Name},{"color",Color}}),false);}
  public void SetColor(int c){if(c<0||c>=ShareColors.All.Length||c==Color||Taken(c))return;Color=c;foreach(var m in Members)if(m.Id==Member)m.Color=c;Save();if(Online)SendProfile();else if(InRoom)profileDirty=true;Fire();}
  // My screenshot position (0..1 of the map picture, heading in degrees) to the team, only while 내 위치 공유 is on; nothing is kept on the server.
  public void SendPos(string mapId,float x,float y,float deg){if(!SharePos||!Online||mapId.Length==0)return;int h=((int)Math.Round(deg)%360+360)%360;
   Send("",Js.Serialize(new Dictionary<string,object>{{"t","pos"},{"map",mapId},{"x",(int)Math.Round(Math.Max(0,Math.Min(1,x))*10000)},{"y",(int)Math.Round(Math.Max(0,Math.Min(1,y))*10000)},{"h",h}}),false);}
  public void SetSharePos(bool on){if(SharePos==on)return;SharePos=on;Save();Fire();}
  public static readonly TimeSpan PosFor=TimeSpan.FromMinutes(10);
  static void ReadPos(ShareMember m,object o){var p=o as IDictionary;if(p==null)return;m.PosMap=S(p,"map");m.PosX=I(p,"x");m.PosY=I(p,"y");m.PosH=I(p,"h");m.PosAt=DateTime.UtcNow-TimeSpan.FromMilliseconds(Math.Max(0,I(p,"age")));}
  // A name as shown: mine always carries (본인), since friends may pick the same name.
  public static string Shown(ShareMember m,bool me){var n=m.Name.Length>0?m.Name:"?";return me?I18n.Format("{0} (본인)",n):n;}
  public void FinishTips(){if(TipsDone)return;TipsDone=true;Save();}
  public void SetName(string n){n=(n??"").Trim();if(n.Length>16)n=n.Substring(0,16);if(n==Name)return;Name=n;foreach(var m in Members)if(m.Id==Member&&n.Length>0)m.Name=n;Save();if(Online&&n.Length>0)SendProfile();else if(InRoom)profileDirty=true;Fire();}
  // The friend who drew last within the last 20 seconds (preferring one on another map), for the banner.
  public ShareMember Drawer(string here){ShareMember who=null;var now=DateTime.UtcNow;foreach(var m in Members){if(m.Id==Member||Muted.Contains(m.Id)||m.DrawMap.Length==0||now-m.DrawAt>=DrawingFor)continue;
    bool away=m.DrawMap!=here;if(who==null||(away&&who.DrawMap==here)||(away==(who.DrawMap!=here)&&m.DrawAt>who.DrawAt))who=m;}return who;}
  public static string ErrorText(string code){switch(code){
   case "":return "";case "network":return I18n.Text("서버에 연결하지 못했습니다. 인터넷 연결을 확인해 주세요.");case "code":return I18n.Text("코드가 틀렸거나 만료됐습니다. 친구에게 새 코드를 받아 주세요.");
   case "busy":return I18n.Text("잠시 뒤에 다시 시도해 주세요.");case "full":return I18n.Text("공유방이 가득 찼습니다 (최대 8명).");case "gone":return I18n.Text("공유방이 없어졌습니다. 새로 만들어 주세요.");
   case "auth":return I18n.Text("공유방에서 나왔습니다. 다시 초대받아 주세요.");case "relay":return I18n.Text("이 빌드에는 서버 주소가 없습니다.");case "strokes":return I18n.Text("그림이 너무 많습니다. 지우고 다시 그려 주세요.");
   default:return I18n.Format("문제가 생겼습니다 ({0}).",code);}}
 }

 // ---- the map canvas: strokes, the pen, the eraser and the "a friend is drawing" banner ----
 public partial class MapCanvas{
  public MapShareClient Share;public string ShareMapId="";public bool DrawMode;public string Tool="auto";public int BottomReserve;public Func<string,string> ShareMapName;
  public event EventHandler<KeyLocationEventArgs> ShareBannerClicked;
  List<PointF> ink;Point inkLast;bool erasing;string eraseHot="";readonly List<string> erased=new List<string>();
  Rectangle bannerRect,bannerBtn;string bannerMap="",bannerKey="";Font bannerFont;
  float SK{get{return DeviceDpi/96f;}}
  PointF Norm(Point p){var o=Origin;float s=Scale;return new PointF((p.X-o.X)/(MapImage.Width*s),(p.Y-o.Y)/(MapImage.Height*s));}
  PointF[] ScreenOf(int[] p){var o=Origin;float s=Scale,w=MapImage.Width*s/10000f,h=MapImage.Height*s/10000f;var r=new PointF[p.Length/2];for(int i=0;i<r.Length;i++)r[i]=new PointF(o.X+p[2*i]*w,o.Y+p[2*i+1]*h);return r;}
  float InkWidth(int w){return (2.4f+1.2f*w)*SK;}
  void PaintSketch(Graphics g){if(Share==null||MapImage==null||ShareMapId.Length==0)return;
   foreach(var s in Share.Strokes)if(s.Map==ShareMapId&&!erased.Contains(s.Id)&&!Share.IsHidden(s.By)){var c=Share.ColorOf(s);var pts=ScreenOf(s.P);if(s.Kind=="zone"||s.Kind=="star")DrawMark(g,pts,s.Kind,c,InkWidth(s.Width),s.Id==eraseHot);else DrawInk(g,pts,s.Kind,c,InkWidth(s.Width),s.Id==eraseHot);}
   if(ink!=null&&ink.Count>0){var o=Origin;float sc=Scale;var pts=ink.Select(q=>new PointF(o.X+q.X*MapImage.Width*sc,o.Y+q.Y*MapImage.Height*sc)).ToArray();DrawInk(g,pts,ActiveTool=="arrow"?"arrow":"pen",ShareColors.Of(Share.Color),InkWidth(2),false);}}
  Font markFont;
  // A zone or star: the loop as drawn, a light fill, and a hand-drawn-looking sign over it (a thick "!" for danger) with a short label.
  void DrawMark(Graphics g,PointF[] pts,string kind,Color c,float width,bool fading){if(pts.Length<3)return;int a=fading?90:255;float k=SK;
   using(var fill=new SolidBrush(Color.FromArgb(fading?14:kind=="zone"?44:36,c)))g.FillPolygon(fill,pts);
   using(var glow=new Pen(Color.FromArgb(fading?20:70,c),width+11f){LineJoin=LineJoin.Round})using(var halo=new Pen(Color.FromArgb(fading?50:170,6,10,22),width+6.4f){LineJoin=LineJoin.Round,StartCap=LineCap.Round,EndCap=LineCap.Round})using(var rim=new Pen(Color.FromArgb(fading?70:245,255,255,255),width+3.6f){LineJoin=LineJoin.Round})using(var pen=new Pen(Color.FromArgb(a,c),width){LineJoin=LineJoin.Round,StartCap=LineCap.Round,EndCap=LineCap.Round}){var loop=pts.Concat(new[]{pts[0]}).ToArray();var old=g.SmoothingMode;g.SmoothingMode=SmoothingMode.AntiAlias;g.DrawLines(glow,loop);g.DrawLines(halo,loop);g.DrawLines(rim,loop);g.DrawLines(pen,loop);g.SmoothingMode=old;}
   float cx=pts.Average(p=>p.X),cy=pts.Average(p=>p.Y),bottom=pts.Max(p=>p.Y);if(markFont==null)markFont=BlueAshUi.UiFont.New(I18n.FontName,10.5f,FontStyle.Bold);
   string label;float ly;
   if(kind=="zone"){float h=34*k,w=7f*k;
    using(var halo=new Pen(Color.FromArgb(fading?60:170,6,10,22),w+4*k){StartCap=LineCap.Round,EndCap=LineCap.Round})using(var pen=new Pen(Color.FromArgb(a,c),w){StartCap=LineCap.Round,EndCap=LineCap.Round}){g.DrawLine(halo,cx,cy-h/2,cx+0.8f*k,cy+h*0.18f);g.DrawLine(pen,cx,cy-h/2,cx+0.8f*k,cy+h*0.18f);}
    float d=w*1.25f;using(var hb=new SolidBrush(Color.FromArgb(fading?60:170,6,10,22)))g.FillEllipse(hb,cx-d/2-2*k,cy+h*0.36f-d/2-2*k,d+4*k,d+4*k);using(var b=new SolidBrush(Color.FromArgb(a,c)))g.FillEllipse(b,cx-d/2,cy+h*0.36f-d/2,d,d);
    label=I18n.Text("적 주의");ly=cy+h*0.36f+w*1.25f/2+5*k;}
   else{label=I18n.Text("중요 지역");ly=bottom+6*k;}
   var sz=TextRenderer.MeasureText(g,label,markFont);var at=new Point((int)(cx-sz.Width/2f),(int)ly);
   // text with a dark outline, no box: it reads on any part of the map without looking like an app panel
   foreach(var o in new[]{new Point(-2,0),new Point(2,0),new Point(0,-2),new Point(0,2),new Point(-1,-1),new Point(1,1),new Point(-1,1),new Point(1,-1)})TextRenderer.DrawText(g,label,markFont,new Point(at.X+o.X,at.Y+o.Y),Color.FromArgb(6,10,22),TextFormatFlags.NoPrefix|TextFormatFlags.NoPadding);
   TextRenderer.DrawText(g,label,markFont,at,fading?Color.FromArgb(150,c):Color.FromArgb(Math.Min(255,c.R+40),Math.Min(255,c.G+40),Math.Min(255,c.B+40)),TextFormatFlags.NoPrefix|TextFormatFlags.NoPadding);}
  // A small mouse with the right button (or the wheel) lit.
  public static void DrawMouse(Graphics g,Rectangle r,bool right){using(var path=new GraphicsPath()){float d=r.Width*0.9f;path.AddArc(r.X,r.Y,d,d,180,90);path.AddArc(r.Right-d,r.Y,d,d,270,90);path.AddArc(r.Right-d,r.Bottom-d,d,d,0,90);path.AddArc(r.X,r.Bottom-d,d,d,90,90);path.CloseFigure();
    var old=g.Clip;g.SetClip(path);using(var lit=new SolidBrush(Theme.Accent)){if(right)g.FillRectangle(lit,r.X+r.Width/2f,r.Y,r.Width/2f,r.Height*0.42f);}g.Clip=old;
    using(var pen=new Pen(Theme.Ink,1.4f))g.DrawPath(pen,path);using(var pen=new Pen(Theme.Ink,1.2f)){g.DrawLine(pen,r.X+r.Width/2f,r.Y,r.X+r.Width/2f,r.Y+r.Height*0.42f);g.DrawLine(pen,r.X,r.Y+r.Height*0.42f,r.Right,r.Y+r.Height*0.42f);}
    if(!right){float ww=r.Width*0.26f;using(var b=new SolidBrush(Theme.Accent))g.FillRectangle(b,r.X+r.Width/2f-ww/2,r.Y+r.Height*0.1f,ww,r.Height*0.24f);}}}
  // Friends' last screenshot positions on this map: their colour, a heading wedge and the name; faint after 2 minutes, gone after 10.
  void DrawFriends(Graphics g){if(Share==null||!Share.InRoom||MapImage==null)return;var now=DateTime.UtcNow;float k=SK;var o=Origin;float sc=Scale;
   foreach(var m in Share.Members){if(m.Id==Share.Member||m.PosMap!=ShareMapId||now-m.PosAt>MapShareClient.PosFor)continue;var age=now-m.PosAt;bool old=age>TimeSpan.FromMinutes(2);int a=old?120:255;var c=ShareColors.Of(m.Color);
    float x=o.X+m.PosX/10000f*MapImage.Width*sc,y=o.Y+m.PosY/10000f*MapImage.Height*sc,r=8*k;double ang=m.PosH*Math.PI/180;float dx=(float)Math.Cos(ang),dy=(float)Math.Sin(ang);
    var tip=new PointF(x+dx*r*3.1f,y+dy*r*3.1f);var l=new PointF(x-dy*r*0.95f,y+dx*r*0.95f);var rt=new PointF(x+dy*r*0.95f,y-dx*r*0.95f);var cone=new[]{l,tip,rt};
    using(var edge=new Pen(Color.FromArgb(a*2/3,6,10,22),3.2f*k){LineJoin=LineJoin.Round})g.DrawPolygon(edge,cone);using(var b=new SolidBrush(Color.FromArgb(a,c)))g.FillPolygon(b,cone);
    using(var halo=new SolidBrush(Color.FromArgb(a*2/3,6,10,22)))g.FillEllipse(halo,x-r-2.5f*k,y-r-2.5f*k,2*r+5*k,2*r+5*k);
    using(var b=new SolidBrush(Color.FromArgb(a,c)))g.FillEllipse(b,x-r,y-r,2*r,2*r);using(var ring=new Pen(Color.FromArgb(a,Color.White),1.8f*k))g.DrawEllipse(ring,x-r,y-r,2*r,2*r);
    if(markFont==null)markFont=BlueAshUi.UiFont.New(I18n.FontName,10.5f,FontStyle.Bold);
    var label=m.Name+(old?" · "+I18n.Format("{0}분 전",(int)age.TotalMinutes):"");var lsz=TextRenderer.MeasureText(g,label,markFont);var at=new Point((int)(x-lsz.Width/2f),(int)(y+r+5*k));
    foreach(var d in new[]{new Point(-2,0),new Point(2,0),new Point(0,-2),new Point(0,2),new Point(-1,-1),new Point(1,1),new Point(-1,1),new Point(1,-1)})TextRenderer.DrawText(g,label,markFont,new Point(at.X+d.X,at.Y+d.Y),Color.FromArgb(6,10,22),TextFormatFlags.NoPrefix|TextFormatFlags.NoPadding);
    TextRenderer.DrawText(g,label,markFont,at,old?Color.FromArgb(170,c):c,TextFormatFlags.NoPrefix|TextFormatFlags.NoPadding);}}
  // Middle button: a short press on one of my lines takes that line; held for HoldClear a ring fills round the cursor and then all my lines on this map go.
  public static readonly TimeSpan HoldClear=TimeSpan.FromSeconds(1.0),HoldShow=TimeSpan.FromSeconds(0.18);
  DateTime midAt=DateTime.MinValue;Point midPos;bool midDone;Timer midTimer;
  float MidProgress{get{if(midAt==DateTime.MinValue||midDone)return 0;double t=(DateTime.Now-midAt-HoldShow).TotalMilliseconds/(HoldClear-HoldShow).TotalMilliseconds;return (float)Math.Max(0,Math.Min(1,t));}}
  Rectangle MidArea{get{int r=(int)(30*SK);return new Rectangle(midPos.X-r,midPos.Y-r,2*r,2*r);}}
  void MidDown(Point at){midAt=DateTime.Now;midPos=at;midDone=false;if(midTimer==null){midTimer=new Timer{Interval=15};midTimer.Tick+=delegate{MidTick();};}midTimer.Start();}
  void MidTick(){if(midAt==DateTime.MinValue){midTimer.Stop();return;}Invalidate(MidArea);if(!midDone&&DateTime.Now-midAt>=HoldClear){midDone=true;CancelInk();Share.Clear(ShareMapId,false);flashUntil=DateTime.Now.AddMilliseconds(260);}
   if(midDone&&DateTime.Now>flashUntil){midAt=DateTime.MinValue;midTimer.Stop();Invalidate(MidArea);}}
  DateTime flashUntil;
  void MidUp(Point at){if(midAt==DateTime.MinValue)return;bool tap=!midDone&&DateTime.Now-midAt<HoldShow+TimeSpan.FromMilliseconds(120);var where=midPos;
   if(!midDone){midAt=DateTime.MinValue;if(midTimer!=null)midTimer.Stop();Invalidate(MidArea);}if(tap){var id=OwnStrokeAt(where);if(id.Length>0)Share.Delete(new[]{id});}}
  void DrawMidRing(Graphics g){if(midAt==DateTime.MinValue)return;float k=SK,p=MidProgress;bool flash=midDone;if(!flash&&p<=0)return;float r=17*k,cx=midPos.X,cy=midPos.Y;var c=ShareColors.Of(Share.Color);
   using(var bg=new SolidBrush(Color.FromArgb(200,13,22,44)))g.FillEllipse(bg,cx-r-6*k,cy-r-6*k,2*r+12*k,2*r+12*k);
   using(var track=new Pen(Color.FromArgb(70,255,255,255),4*k))g.DrawEllipse(track,cx-r,cy-r,2*r,2*r);
   using(var pen=new Pen(flash?Color.FromArgb(255,130,150):c,4*k){StartCap=LineCap.Round,EndCap=LineCap.Round}){if(flash)g.DrawEllipse(pen,cx-r,cy-r,2*r,2*r);else g.DrawArc(pen,cx-r,cy-r,2*r,2*r,-90,360*p);}
   using(var pen=new Pen(Color.FromArgb(230,255,255,255),2f*k){StartCap=LineCap.Round,EndCap=LineCap.Round}){float s=6*k;g.DrawLine(pen,cx-s,cy-s,cx+s,cy+s);g.DrawLine(pen,cx-s,cy+s,cx+s,cy-s);}}
  public static void DrawInk(Graphics g,PointF[] pts,string kind,Color color,float width,bool fading){
   if(pts.Length==0)return;if(pts.Length==1)pts=new[]{pts[0],new PointF(pts[0].X+0.5f,pts[0].Y)};int a=fading?90:255;
   // A marker-pen look no map line has (the user, 2026-12-15: on the new map the dark-cased lines read as roads): a soft
   // glow in the player's colour, a thin dark edge, a white rim, then the colour; a white-rimmed dot where it starts.
   var oldMode=g.SmoothingMode;g.SmoothingMode=SmoothingMode.AntiAlias;
   using(var glow=new Pen(Color.FromArgb(fading?20:70,color),width+11f){StartCap=LineCap.Round,EndCap=LineCap.Round,LineJoin=LineJoin.Round})
   using(var halo=new Pen(Color.FromArgb(fading?50:170,6,10,22),width+6.4f){StartCap=LineCap.Round,EndCap=LineCap.Round,LineJoin=LineJoin.Round})
   using(var rim=new Pen(Color.FromArgb(fading?70:245,255,255,255),width+3.6f){StartCap=LineCap.Round,EndCap=LineCap.Round,LineJoin=LineJoin.Round})
   using(var pen=new Pen(Color.FromArgb(a,color),width){StartCap=LineCap.Round,EndCap=LineCap.Round,LineJoin=LineJoin.Round}){
    g.DrawLines(glow,pts);g.DrawLines(halo,pts);g.DrawLines(rim,pts);g.DrawLines(pen,pts);
    {float d=width*1.1f+3f;var p0=pts[0];using(var b=new SolidBrush(Color.FromArgb(fading?60:240,255,255,255)))g.FillEllipse(b,p0.X-d,p0.Y-d,2*d,2*d);using(var b=new SolidBrush(Color.FromArgb(a,color)))g.FillEllipse(b,p0.X-d+2.2f,p0.Y-d+2.2f,2*d-4.4f,2*d-4.4f);}
    if(kind!="arrow"){g.SmoothingMode=oldMode;return;}
    // Arrow head at the end, pointing along the last stretch of the line.
    var tip=pts[pts.Length-1];PointF back=pts[0];float need=width*4;for(int i=pts.Length-2;i>=0;i--){float dx=tip.X-pts[i].X,dy=tip.Y-pts[i].Y;back=pts[i];if(dx*dx+dy*dy>=need*need)break;}
    float vx=tip.X-back.X,vy=tip.Y-back.Y,len=(float)Math.Sqrt(vx*vx+vy*vy);if(len<0.5f)return;vx/=len;vy/=len;float head=width*3.2f+5,wide=head*0.62f;
    var tipOut=new PointF(tip.X+vx*width*0.6f,tip.Y+vy*width*0.6f);var tri=new[]{tipOut,new PointF(tipOut.X-vx*head-vy*wide,tipOut.Y-vy*head+vx*wide),new PointF(tipOut.X-vx*head+vy*wide,tipOut.Y-vy*head-vx*wide)};
    using(var edge=new Pen(Color.FromArgb(fading?50:170,6,10,22),6.4f){LineJoin=LineJoin.Round})g.DrawPolygon(edge,tri);using(var rimTri=new Pen(Color.FromArgb(fading?70:245,255,255,255),3.4f){LineJoin=LineJoin.Round})g.DrawPolygon(rimTri,tri);using(var fill=new SolidBrush(Color.FromArgb(a,color)))g.FillPolygon(fill,tri);g.SmoothingMode=oldMode;}}
  // A friend drawing: on another map "○○ is explaining a route on Shoreline [Show]", on this one "○○ is drawing on this map".
  // ---- where the sharing pieces sit: around the map picture (banner above, bar below, team at the top right, guide below left);
  // when the map is zoomed to fill the window and there is no room around it, they fall back to the window's edges.
  public Rectangle BarRect;public event EventHandler MapRectChanged;Rectangle lastMapRect;
  public Rectangle MapRect{get{if(MapImage==null)return Rectangle.Empty;var o=Origin;float sc=Scale;return Rectangle.Round(new RectangleF(o.X,o.Y,MapImage.Width*sc,MapImage.Height*sc));}}
  int Gap{get{return (int)(10*SK);}}int Edge{get{return (int)(10*SK);}}
  int ClampX(int x,int w){return Math.Max(Edge,Math.Min(x,Width-w-Edge));}
  void CheckMapRect(){var r=MapRect;if(r==lastMapRect)return;lastMapRect=r;var h=MapRectChanged;if(h!=null)h(this,EventArgs.Empty);}
  public Point BarSpot(Size s){var m=MapRect;if(!m.IsEmpty&&Height-m.Bottom-Edge>=s.Height+Gap)return new Point(ClampX(m.X+(m.Width-s.Width)/2,s.Width),m.Bottom+Gap);return new Point(Math.Max(0,(Width-s.Width)/2),Math.Max(0,Height-s.Height-(int)(16*SK)));}
  bool BarBelowMap{get{var m=MapRect;return !BarRect.IsEmpty&&!m.IsEmpty&&BarRect.Top>=m.Bottom;}}
  Point RosterSpot(Size s){var m=MapRect;if(!m.IsEmpty){if(m.Top-Edge>=s.Height+Gap)return new Point(ClampX(m.Right-s.Width,s.Width),m.Top-Gap-s.Height);if(Width-m.Right-Edge>=s.Width+Gap)return new Point(m.Right+Gap,Math.Max(Edge,m.Top));}return new Point(Width-s.Width-(int)(12*SK),(int)(12*SK));}
  Point GuideSpot(Size s){var m=MapRect;if(!m.IsEmpty){int y0=BarBelowMap?BarRect.Bottom+Gap:m.Bottom+Gap;if(Height-y0-Edge>=s.Height)return new Point(ClampX(m.X,s.Width),y0);if(m.X-Edge>=s.Width+Gap)return new Point(m.X-Gap-s.Width,Math.Max(Edge,m.Bottom-s.Height));}
   int bottom=BarRect.IsEmpty||BarBelowMap?Height:BarRect.Top;return new Point((int)(12*SK),bottom-s.Height-(int)(12*SK));}
  Point BannerSpot(Size s){var m=MapRect;if(!m.IsEmpty&&m.Top-Edge>=s.Height+Gap){int y=m.Top-Gap-s.Height,x=ClampX(m.X+(m.Width-s.Width)/2,s.Width);
    // keep clear of the team list when it sits above the map too
    if(!rosterRect.IsEmpty&&rosterRect.Bottom>y&&rosterRect.Top<y+s.Height&&x+s.Width>rosterRect.X-Gap)x=ClampX(rosterRect.X-Gap-s.Width,s.Width);return new Point(x,y);}
   int bottom=BarRect.IsEmpty||BarBelowMap?Height:BarRect.Top;return new Point(Math.Max(0,(Width-s.Width)/2),bottom-s.Height-(int)(20*SK));}
  public bool RosterHidden;public event EventHandler RosterClicked;Rectangle rosterRect;readonly List<KeyValuePair<Rectangle,string>> eyes=new List<KeyValuePair<Rectangle,string>>();string eyeHot="";Font rosterBold,rosterSmall;
  // Top right while in a room: one row per member (colour dot, nickname, where they are); a friend who just joined glows in their colour.
  void DrawRoster(Graphics g){rosterRect=Rectangle.Empty;eyes.Clear();if(Share==null||!Share.InRoom||RosterHidden||Share.Members.Count==0)return;float k=SK;
   if(rosterBold==null){rosterBold=BlueAshUi.UiFont.New(I18n.FontName,9.5f,FontStyle.Bold);rosterSmall=BlueAshUi.UiFont.New(I18n.FontName,8.5f);}
   var now=DateTime.UtcNow;var rows=Share.Members.OrderBy(m=>m.Id==Share.Member?0:m.Online?1:2).ToList();int online=rows.Count(m=>m.Online||m.Id==Share.Member);
   string head=I18n.Format("팀원 {0} / {1}",online,rows.Count);int pad=(int)(10*k),rowH=(int)(36*k),headH=(int)(32*k),w=(int)(252*k);
   var box=new Rectangle(Point.Empty,new Size(w,headH+rows.Count*rowH+pad));box.Location=RosterSpot(box.Size);
   Theme.Round(g,box,12*k,Color.FromArgb(232,13,22,44),Theme.Border,1f);
   TextRenderer.DrawText(g,head,rosterSmall,new Rectangle(box.X+(int)(16*k),box.Y+(int)(8*k),box.Width-(int)(32*k),headH-(int)(8*k)),Theme.Muted,TextFormatFlags.Left|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.NoPrefix);
   int y=box.Y+headH;foreach(var m in rows){bool me=m.Id==Share.Member,on=m.Online||me,fresh=!me&&on&&now-m.JoinedAt<MapShareClient.JustJoined;var c=ShareColors.Of(m.Color);
    var row=new Rectangle(box.X+(int)(6*k),y,box.Width-(int)(12*k),rowH-(int)(4*k));
    if(fresh)Theme.Round(g,row,8*k,Color.FromArgb(46,c),Color.FromArgb(220,c),1.4f*k);
    float d=13*k;using(var b=new SolidBrush(on?c:Color.FromArgb(90,c)))g.FillEllipse(b,row.X+10*k,row.Y+(row.Height-d)/2f,d,d);
    string state;Color sc=Theme.Muted;if(fresh){state=I18n.Text("방금 참가");sc=c;}else if(me)state="";else if(!m.Online)state=I18n.Text("오프라인");
    else if(m.DrawMap.Length>0&&now-m.DrawAt<MapShareClient.DrawingFor){state=I18n.Text("그리는 중");sc=Theme.AccentText;}
    else if(m.Map==ShareMapId)state=I18n.Text("같은 지도");else state=ShareMapName!=null&&m.Map.Length>0?ShareMapName(m.Map):"";
    bool off=!me&&Share.IsHidden(m.Id);int eyeW=me?0:(int)(26*k);if(off){state=I18n.Text("그림 숨김");sc=Theme.Muted;}
    if(!me){var er=new Rectangle(row.Right-eyeW,row.Y+(row.Height-(int)(22*k))/2,(int)(22*k),(int)(22*k));DrawEye(g,er,!off,m.Id==eyeHot);eyes.Add(new KeyValuePair<Rectangle,string>(er,m.Id));}
    int sw=TextRenderer.MeasureText(g,state,rosterSmall).Width;var sr=new Rectangle(row.Right-eyeW-sw-(int)(8*k),row.Y,sw+(int)(4*k),row.Height);
    TextRenderer.DrawText(g,state,rosterSmall,sr,sc,TextFormatFlags.Left|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.NoPrefix);
    var name=MapShareClient.Shown(m,me);TextRenderer.DrawText(g,name,rosterBold,new Rectangle((int)(row.X+28*k),row.Y,Math.Max(10,sr.X-(int)(row.X+34*k)),row.Height),on&&!off?c:Theme.Muted,TextFormatFlags.Left|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.EndEllipsis|TextFormatFlags.NoPrefix);
    y+=rowH;}
   rosterRect=box;}
  // Open eye = their drawings show; closed eye (lid and lashes) = hidden on this PC.
  void DrawEye(Graphics g,Rectangle r,bool open,bool hot){float k=SK;var old=g.SmoothingMode;g.SmoothingMode=System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
   if(hot)using(var b=new SolidBrush(Color.FromArgb(40,255,255,255)))g.FillEllipse(b,r);
   var col=hot?Theme.Ink:open?Color.FromArgb(200,214,226,255):Color.FromArgb(150,Theme.Muted);float cx=r.X+r.Width/2f,cy=r.Y+r.Height/2f,w=r.Width*0.62f,h=r.Height*0.36f;
   using(var p=new Pen(col,1.6f*k){StartCap=System.Drawing.Drawing2D.LineCap.Round,EndCap=System.Drawing.Drawing2D.LineCap.Round}){
    if(open){using(var path=new System.Drawing.Drawing2D.GraphicsPath()){path.AddBezier(cx-w/2,cy,cx-w/4,cy-h,cx+w/4,cy-h,cx+w/2,cy);path.AddBezier(cx+w/2,cy,cx+w/4,cy+h,cx-w/4,cy+h,cx-w/2,cy);g.DrawPath(p,path);}
     float d=h*0.95f;using(var b=new SolidBrush(col))g.FillEllipse(b,cx-d/2,cy-d/2,d,d);}
    else{float y0=cy-h*0.15f;g.DrawBezier(p,cx-w/2,y0,cx-w/4,y0+h*0.9f,cx+w/4,y0+h*0.9f,cx+w/2,y0);
     for(int i=-1;i<=1;i++){float t=0.5f+i*0.28f,x=cx-w/2+w*t,yy=y0+h*0.68f*(1-(float)Math.Pow(2*t-1,2))+h*0.1f;g.DrawLine(p,x,yy,x+i*w*0.08f,yy+h*0.5f);}}}
   g.SmoothingMode=old;}
  public bool RosterStale(){if(Share==null||!Share.InRoom)return false;var now=DateTime.UtcNow;return Share.Members.Any(m=>m.JoinedAt>DateTime.MinValue&&now-m.JoinedAt<MapShareClient.JustJoined+TimeSpan.FromSeconds(1.2));}
  void DrawShareBanner(Graphics g){CheckMapRect();DrawFriends(g);DrawRoster(g);DrawMidRing(g);bannerRect=bannerBtn=Rectangle.Empty;bannerMap="";if(Share==null||!Share.InRoom)return;var who=Share.Drawer(ShareMapId);if(who==null)return;
   float k=SK;bool here=who.DrawMap==ShareMapId;var mapName=ShareMapName!=null?ShareMapName(who.DrawMap):who.DrawMap;
   var text=here?I18n.Format("{0}님이 이 지도에 그리고 있습니다",who.Name):I18n.Format("{0}님이 {1}에서 루트를 설명하고 있습니다",who.Name,mapName);var btn=here?"":I18n.Text("보기");
   if(bannerFont==null)bannerFont=BlueAshUi.UiFont.New(I18n.FontName,11f,FontStyle.Bold);
   int tw=TextRenderer.MeasureText(g,text,bannerFont).Width,bw=btn.Length>0?TextRenderer.MeasureText(g,btn,bannerFont).Width+(int)(26*k):0,h=(int)(44*k),pad=(int)(18*k),dot=(int)(12*k);
   int w=Math.Min(Width-(int)(24*k),pad+dot+(int)(10*k)+tw+(bw>0?(int)(12*k)+bw:0)+(int)(6*k)+pad/2);var box=new Rectangle(BannerSpot(new Size(w,h)),new Size(w,h));var c=ShareColors.Of(who.Color);
   Theme.Round(g,box,h/2f,Color.FromArgb(238,13,22,44),Color.FromArgb(210,c),1.5f);using(var b=new SolidBrush(c))g.FillEllipse(b,box.X+pad,box.Y+(h-dot)/2f,dot,dot);
   var textBox=new Rectangle(box.X+pad+dot+(int)(10*k),box.Y,Math.Max(10,box.Width-pad-dot-(int)(10*k)-(bw>0?bw+(int)(12*k):0)-pad/2),h);
   TextRenderer.DrawText(g,text,bannerFont,textBox,Theme.Ink,TextFormatFlags.Left|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.EndEllipsis|TextFormatFlags.NoPrefix);
   if(bw>0){bannerBtn=new Rectangle(box.Right-bw-(int)(6*k),box.Y+(int)(5*k),bw,h-(int)(10*k));Theme.Round(g,bannerBtn,bannerBtn.Height/2f,Theme.Accent,Theme.Accent,1f);
    TextRenderer.DrawText(g,btn,bannerFont,bannerBtn,Color.White,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.NoPrefix);bannerMap=who.DrawMap;}
   bannerRect=box;}
  // Tarkov in true fullscreen: this window cannot appear over the game, so the map says why (seen after Alt+Tab) and
  // offers the fix: the main window switches Graphics.ini to borderless once the game closes (전체창모드 자동 맞춤).
  // Why my spot cannot show (a map without position data, or the screenshot key not in the game yet): one quiet line under the banners.
  public string PositionNote="";
  // A two-line note "title\ttime\nhow to refresh" is a status card: a location mark, the title in bold with the time in
  // the accent colour, the hint below in muted text. One-line notes keep the plain banner.
  Font noteSub;
  void DrawPositionNote(Graphics g){alertBox=alertX=Rectangle.Empty;if(string.IsNullOrEmpty(PositionNote)||MapImage==null)return;float k=SK;
   if(PositionNote[0]=='!'){if(PositionNote!=alertClosed)DrawAlertCard(g,k);return;}
   if(PositionNote.IndexOf('\n')>=0){DrawPositionCard(g,k);return;}
   if(bannerFont==null)bannerFont=BlueAshUi.UiFont.New(I18n.FontName,11f,FontStyle.Bold);
   int h=(int)(44*k),pad=(int)(18*k),dot=(int)(12*k),w=Math.Min(Width-(int)(24*k),pad+dot+(int)(10*k)+TextRenderer.MeasureText(g,PositionNote,bannerFont).Width+pad);
   var at=BannerSpot(new Size(w,h));int below=Math.Max(bannerRect.IsEmpty?0:bannerRect.Bottom,fsBox.IsEmpty?0:fsBox.Bottom);if(below>0)at.Y=below+(int)(8*k);
   var box=new Rectangle(at,new Size(w,h));var blue=Color.FromArgb(110,160,255);
   Theme.Round(g,box,h/2f,Color.FromArgb(238,13,22,44),Color.FromArgb(200,blue),1.5f);using(var b=new SolidBrush(blue))g.FillEllipse(b,box.X+pad,box.Y+(h-dot)/2f,dot,dot);
   TextRenderer.DrawText(g,PositionNote,bannerFont,new Rectangle(box.X+pad+dot+(int)(10*k),box.Y,box.Width-pad*2-dot-(int)(10*k),h),Theme.Ink,TextFormatFlags.Left|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.EndEllipsis|TextFormatFlags.NoPrefix);}
  // "!title\nbody": my spot cannot show yet (the game's screenshot key has no map key): an amber card in the top right
  // with a "!" mark, the reason and what happens next, closable with its x (until the note changes).
  Rectangle alertBox,alertX;string alertClosed="";bool alertXHot;
  void DrawAlertCard(Graphics g,float k){
   var parts=PositionNote.Substring(1).Split(new[]{'\n'},2);string title=parts[0],body=parts.Length>1?parts[1]:"";
   if(bannerFont==null)bannerFont=BlueAshUi.UiFont.New(I18n.FontName,11f,FontStyle.Bold);if(noteSub==null)noteSub=BlueAshUi.UiFont.New(I18n.FontName,9.5f);
   int pad=(int)(16*k),icon=(int)(34*k),gap=(int)(12*k),xs=(int)(24*k),w=Math.Min(Width-(int)(24*k),(int)(400*k)),tx=pad+icon+gap,textW=w-tx-pad;
   var tl=Lines(g,title,bannerFont,textW-xs-(int)(4*k));var bl=Lines(g,body,noteSub,textW);
   int tlh=TextRenderer.MeasureText(g,"Ag",bannerFont,Size.Empty,TextFormatFlags.NoPadding).Height,blh=TextRenderer.MeasureText(g,"Ag",noteSub,Size.Empty,TextFormatFlags.NoPadding).Height+(int)(3*k);
   int th=tl.Count*tlh,bh=bl.Count*blh,h=pad+th+(int)(7*k)+bh+pad;
   int x=Width-w-(int)(12*k),y=(int)(12*k);if(!rosterRect.IsEmpty&&rosterRect.Right>x&&rosterRect.Top<y+h)y=rosterRect.Bottom+Gap;
   var box=new Rectangle(x,y,w,h);var amber=Color.FromArgb(255,176,64);
   Theme.Round(g,box,14*k,Color.FromArgb(246,14,21,42),Color.FromArgb(150,amber),1.4f*k);
   // the mark: a soft amber disc with a solid ring and a "!" drawn as a bar and a dot (font glyphs sit off-centre)
   var c=new RectangleF(box.X+pad,box.Y+pad-(int)(2*k),icon,icon);
   using(var b=new SolidBrush(Color.FromArgb(46,amber)))g.FillEllipse(b,c);
   using(var p=new Pen(amber,2f*k))g.DrawEllipse(p,c.X+1.5f*k,c.Y+1.5f*k,icon-3f*k,icon-3f*k);
   float cx=c.X+icon/2f,bw=3.4f*k;using(var b=new SolidBrush(amber)){Theme.Round(g,new RectangleF(cx-bw/2,c.Y+icon*.24f,bw,icon*.34f),bw/2,amber,amber,0.1f);g.FillEllipse(b,cx-bw*.62f,c.Y+icon*.66f,bw*1.24f,bw*1.24f);}
   var one=TextFormatFlags.Left|TextFormatFlags.Top|TextFormatFlags.SingleLine|TextFormatFlags.NoPrefix|TextFormatFlags.NoPadding;
   for(int i=0;i<tl.Count;i++)TextRenderer.DrawText(g,tl[i],bannerFont,new Point(box.X+tx,box.Y+pad+i*tlh),Theme.Ink,one);
   for(int i=0;i<bl.Count;i++)TextRenderer.DrawText(g,bl[i],noteSub,new Point(box.X+tx,box.Y+pad+th+(int)(7*k)+i*blh),Theme.Muted,one);
   alertX=new Rectangle(box.Right-pad-xs+(int)(6*k),box.Y+(int)(10*k),xs,xs);
   if(alertXHot)using(var b=new SolidBrush(Color.FromArgb(40,255,255,255)))g.FillEllipse(b,alertX);
   float m=7.5f*k;using(var p=new Pen(alertXHot?Theme.Ink:Theme.Muted,1.6f*k)){p.StartCap=p.EndCap=System.Drawing.Drawing2D.LineCap.Round;g.DrawLine(p,alertX.X+m,alertX.Y+m,alertX.Right-m,alertX.Bottom-m);g.DrawLine(p,alertX.Right-m,alertX.Y+m,alertX.X+m,alertX.Bottom-m);}
   alertBox=box;}
  // Word wrap that keeps words whole (GDI breaks Korean words mid-word); a word wider than the line (Chinese, Japanese) breaks by letters.
  static List<string> Lines(Graphics g,string text,Font f,int width){var lines=new List<string>();var line="";var flags=TextFormatFlags.NoPadding|TextFormatFlags.NoPrefix;
   Func<string,bool> fits=t=>TextRenderer.MeasureText(g,t,f,Size.Empty,flags).Width<=width;
   foreach(var word in text.Split(' ')){var next=line.Length>0?line+" "+word:word;if(fits(next)){line=next;continue;}
    if(line.Length>0&&fits(word)){lines.Add(line);line=word;continue;}
    var rest=line.Length>0?line+" "+word:word;line="";foreach(var ch in rest){if(line.Length>0&&!fits(line+ch)){lines.Add(line.TrimEnd());line="";}line+=ch;}}
   if(line.Length>0)lines.Add(line);return lines;}
  void DrawPositionCard(Graphics g,float k){
   var parts=PositionNote.Split('\n');var head=parts[0].Split('\t');string title=head[0],time=head.Length>1?head[1]:"",hint=parts[1];bool live=time.Length>0;
   if(bannerFont==null)bannerFont=BlueAshUi.UiFont.New(I18n.FontName,11f,FontStyle.Bold);if(noteSub==null)noteSub=BlueAshUi.UiFont.New(I18n.FontName,9.5f);
   int icon=(int)(34*k),pad=(int)(14*k),gap=(int)(12*k),h=(int)(62*k);
   int tw=TextRenderer.MeasureText(g,title,bannerFont,Size.Empty,TextFormatFlags.NoPadding).Width,timeW=live?TextRenderer.MeasureText(g,time,bannerFont,Size.Empty,TextFormatFlags.NoPadding).Width+(int)(8*k):0;
   int text=Math.Max(tw+timeW,TextRenderer.MeasureText(g,hint,noteSub,Size.Empty,TextFormatFlags.NoPadding).Width);
   int w=Math.Min(Width-(int)(24*k),pad+icon+gap+text+pad+(int)(6*k));
   var at=BannerSpot(new Size(w,h));int below=Math.Max(bannerRect.IsEmpty?0:bannerRect.Bottom,fsBox.IsEmpty?0:fsBox.Bottom);if(below>0)at.Y=below+(int)(8*k);
   var box=new Rectangle(at,new Size(w,h));var accent=live?Color.FromArgb(72,214,150):Color.FromArgb(110,160,255);
   Theme.Round(g,box,12*k,Color.FromArgb(240,12,20,40),Color.FromArgb(90,accent),1.2f);
   // the mark: a soft disc, a ring and a solid centre (a "position" target)
   var c=new RectangleF(box.X+pad,box.Y+(h-icon)/2f,icon,icon);
   using(var b=new SolidBrush(Color.FromArgb(40,accent)))g.FillEllipse(b,c);
   float r=icon*.28f;using(var p=new Pen(accent,2f*k))g.DrawEllipse(p,c.X+icon/2f-r,c.Y+icon/2f-r,r*2,r*2);
   float d=icon*.12f;using(var b=new SolidBrush(accent))g.FillEllipse(b,c.X+icon/2f-d,c.Y+icon/2f-d,d*2,d*2);
   int tx=box.X+pad+icon+gap,top=box.Y+(int)(11*k);var flags=TextFormatFlags.Left|TextFormatFlags.Top|TextFormatFlags.SingleLine|TextFormatFlags.EndEllipsis|TextFormatFlags.NoPrefix|TextFormatFlags.NoPadding;
   TextRenderer.DrawText(g,title,bannerFont,new Rectangle(tx,top,box.Right-pad-tx,(int)(22*k)),Theme.Ink,flags);
   if(live)TextRenderer.DrawText(g,time,bannerFont,new Rectangle(tx+tw+(int)(8*k),top,box.Right-pad-tx-tw,(int)(22*k)),accent,flags);
   TextRenderer.DrawText(g,hint,noteSub,new Rectangle(tx,top+(int)(23*k),box.Right-pad-tx,(int)(20*k)),Theme.Muted,flags);}
  public bool FullscreenWarn,FullscreenAuto;public event EventHandler FullscreenFix;Rectangle fsBox,fsBtn;
  void DrawFullscreen(Graphics g){fsBox=fsBtn=Rectangle.Empty;if(!FullscreenWarn)return;float k=SK;
   var text=I18n.Text("전체화면이라 지도가 게임 위에 안 보입니다");var btn=FullscreenAuto?"":I18n.Text("게임을 끄면 전체창모드로 바꾸기");var after=FullscreenAuto?I18n.Text("게임을 끄면 전체창모드로 바뀝니다"):"";
   if(bannerFont==null)bannerFont=BlueAshUi.UiFont.New(I18n.FontName,11f,FontStyle.Bold);
   int tw=TextRenderer.MeasureText(g,text+(after.Length>0?" · "+after:""),bannerFont).Width,bw=btn.Length>0?TextRenderer.MeasureText(g,btn,bannerFont).Width+(int)(26*k):0,h=(int)(44*k),pad=(int)(18*k),dot=(int)(12*k);
   int w=Math.Min(Width-(int)(24*k),pad+dot+(int)(10*k)+tw+(bw>0?(int)(12*k)+bw:0)+(int)(6*k)+pad/2);var at=BannerSpot(new Size(w,h));if(!bannerRect.IsEmpty)at.Y=bannerRect.Bottom+(int)(8*k);
   var box=new Rectangle(at,new Size(w,h));var amber=Color.FromArgb(255,176,64);
   Theme.Round(g,box,h/2f,Color.FromArgb(238,13,22,44),Color.FromArgb(220,amber),1.5f);using(var b=new SolidBrush(amber))g.FillEllipse(b,box.X+pad,box.Y+(h-dot)/2f,dot,dot);
   var textBox=new Rectangle(box.X+pad+dot+(int)(10*k),box.Y,Math.Max(10,box.Width-pad-dot-(int)(10*k)-(bw>0?bw+(int)(12*k):0)-pad/2),h);
   TextRenderer.DrawText(g,text+(after.Length>0?" · "+after:""),bannerFont,textBox,Theme.Ink,TextFormatFlags.Left|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.EndEllipsis|TextFormatFlags.NoPrefix);
   if(bw>0){fsBtn=new Rectangle(box.Right-bw-(int)(6*k),box.Y+(int)(5*k),bw,h-(int)(10*k));Theme.Round(g,fsBtn,fsBtn.Height/2f,Theme.Accent,Theme.Accent,1f);
    TextRenderer.DrawText(g,btn,bannerFont,fsBtn,Color.White,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.NoPrefix);}
   fsBox=box;}
  // Whether the banner would read differently now (the 20-second window ran out, someone else started): the window repaints.
  public bool ShareBannerStale(){var who=Share==null||!Share.InRoom?null:Share.Drawer(ShareMapId);var key=who==null?"":who.Id+"|"+who.DrawMap+"|"+who.Name;if(key==bannerKey)return false;bannerKey=key;return true;}
  // 동선 짜기: right-drag draws (pen, or the bar's tool while it is open), a middle click clears my own lines on this map; left stays the map's own.
  string ActiveTool{get{return DrawMode?Tool:"auto";}}
  bool ShareDown(MouseEventArgs e){
   if(e.Button==MouseButtons.Left&&alertBox.Contains(e.Location)){if(alertX.Contains(e.Location)){alertClosed=PositionNote;alertXHot=false;Invalidate();}return true;}
   if(e.Button==MouseButtons.Left&&fsBox.Contains(e.Location)){if(fsBtn.Contains(e.Location)){FullscreenAuto=true;var h=FullscreenFix;if(h!=null)h(this,EventArgs.Empty);Invalidate();}return true;}
   if(e.Button==MouseButtons.Left&&bannerMap.Length>0&&bannerRect.Contains(e.Location)){var h=ShareBannerClicked;if(h!=null)h(this,new KeyLocationEventArgs("",bannerMap));return true;}
   if(e.Button==MouseButtons.Left)foreach(var ey in eyes)if(ey.Key.Contains(e.Location)){Share.ToggleHidden(ey.Value);Invalidate();return true;}
   if(e.Button==MouseButtons.Left&&rosterRect.Contains(e.Location)){var h=RosterClicked;if(h!=null)h(this,EventArgs.Empty);return true;}
   if(Share==null||MapImage==null||EditMode||ShareMapId.Length==0)return false;
   if(e.Button==MouseButtons.Middle){CancelInk();MidDown(e.Location);return true;}
   if(e.Button!=MouseButtons.Right)return false;
   if(ActiveTool=="erase"){erasing=true;erased.Clear();EraseAt(e.Location);Capture=true;return true;}
   var n=Norm(e.Location);if(n.X<0||n.X>1||n.Y<0||n.Y>1)return true;ink=new List<PointF>{n};inkLast=e.Location;Capture=true;Invalidate();return true;}
  bool ShareMove(MouseEventArgs e){
   {bool hot=!alertX.IsEmpty&&alertX.Contains(e.Location);if(hot!=alertXHot){alertXHot=hot;Invalidate(alertBox);}if(!drag&&ink==null&&!erasing&&alertBox.Contains(e.Location)){Cursor=hot?Cursors.Hand:Cursors.Default;return true;}}
   if(!drag&&ink==null&&!erasing&&fsBox.Contains(e.Location)){Cursor=fsBtn.Contains(e.Location)?Cursors.Hand:Cursors.Default;return true;}
   if(!drag&&ink==null&&!erasing&&bannerRect.Contains(e.Location)){Cursor=bannerMap.Length>0?Cursors.Hand:Cursors.Default;return true;}
   if(!drag&&ink==null&&!erasing&&rosterRect.Contains(e.Location)){Cursor=Cursors.Hand;var hot="";foreach(var ey in eyes)if(ey.Key.Contains(e.Location))hot=ey.Value;if(hot!=eyeHot){eyeHot=hot;Invalidate(rosterRect);}return true;}
   if(eyeHot.Length>0){eyeHot="";Invalidate(rosterRect);}
   if(Share==null||MapImage==null)return false;
   if(erasing){EraseAt(e.Location);return true;}
   if(ink!=null){float dx=e.X-inkLast.X,dy=e.Y-inkLast.Y;if(dx*dx+dy*dy>=9*SK*SK&&ink.Count<800){var n=Norm(e.Location);ink.Add(new PointF(Math.Max(0,Math.Min(1,n.X)),Math.Max(0,Math.Min(1,n.Y))));inkLast=e.Location;Invalidate();}return true;}
   if(DrawMode&&Tool=="erase"){var id=OwnStrokeAt(e.Location);if(id!=eraseHot){eraseHot=id;Invalidate();}}else if(eraseHot.Length>0){eraseHot="";Invalidate();}
   return false;}
  bool ShareUp(MouseEventArgs e){if(Share==null)return false;if(e.Button==MouseButtons.Middle){MidUp(e.Location);return true;}if(e.Button!=MouseButtons.Right)return false;
   if(erasing){erasing=false;Capture=false;if(erased.Count>0){Share.Delete(erased.ToList());erased.Clear();}eraseHot="";Invalidate();return true;}
   if(ink!=null){var pts=ink;ink=null;Capture=false;string kind=ActiveTool;float len=ScreenLength(pts);
    // auto: a short scribble stays a plain line, otherwise the shape decides (route arrow, danger zone, star)
    if(kind=="auto")kind=len<40*SK?"pen":MapShareClient.Shape(pts,MapImage.Width/(float)MapImage.Height);
    // A plain right click (no drag) draws nothing; an arrow needs a bit more length.
    if(len>=(kind=="arrow"?12:4)*SK&&Share.Add(ShareMapId,kind,pts)!=null)Share.FinishTips();Invalidate();return true;}
   return true;}
  float ScreenLength(List<PointF> pts){if(MapImage==null)return 0;float s=Scale,w=MapImage.Width*s,h=MapImage.Height*s,len=0;for(int i=1;i<pts.Count;i++){float dx=(pts[i].X-pts[i-1].X)*w,dy=(pts[i].Y-pts[i-1].Y)*h;len+=(float)Math.Sqrt(dx*dx+dy*dy);}return len;}
  // The eraser takes my own lines only; everyone's go with "모두 지우기".
  string OwnStrokeAt(Point at){if(Share==null||MapImage==null)return "";for(int i=Share.Strokes.Count-1;i>=0;i--){var s=Share.Strokes[i];if(s.Map!=ShareMapId||s.By!=Share.Member||erased.Contains(s.Id))continue;
    var pts=ScreenOf(s.P);if(Near(pts,at,InkWidth(s.Width)/2+7*SK)||((s.Kind=="zone"||s.Kind=="star")&&Inside(pts,at)))return s.Id;}return "";}
  // inside a zone or star (winding fill, so a star drawn in one stroke counts its middle too)
  static bool Inside(PointF[] pts,Point at){if(pts.Length<3)return false;using(var p=new GraphicsPath(FillMode.Winding)){p.AddPolygon(pts);return p.IsVisible(at);}}
  public static bool Near(PointF[] pts,PointF at,float tol){for(int i=0;i<pts.Length;i++){var a=pts[i];var b=i+1<pts.Length?pts[i+1]:a;float vx=b.X-a.X,vy=b.Y-a.Y,l2=vx*vx+vy*vy;float t=l2<=0?0:Math.Max(0,Math.Min(1,((at.X-a.X)*vx+(at.Y-a.Y)*vy)/l2));
    float dx=a.X+t*vx-at.X,dy=a.Y+t*vy-at.Y;if(dx*dx+dy*dy<=tol*tol)return true;}return false;}
  void EraseAt(Point at){var id=OwnStrokeAt(at);if(id.Length==0)return;erased.Add(id);eraseHot="";Invalidate();}
  public void CancelInk(){ink=null;erasing=false;erased.Clear();eraseHot="";if(IsHandleCreated)Capture=false;Invalidate();}
 }

 // ---- the floating drawing bar (bottom of the map): tools, colours, undo, clear, done; the team's colours above ----
 public class SketchBar:Control{
  public MapShareClient Share;public MapCanvas Canvas;public Func<string,string> MapName;public event EventHandler Done;
  class Item{public string Id="",Text="",Glyph="",Tip="";public int Color=-1;public RectangleF Box;}
  readonly List<Item> items=new List<Item>();int hot=-1;Font font,small,glyph;readonly ToolTip tip=new ToolTip();string tipShown="";bool allArmed;readonly Timer disarm=new Timer{Interval=3000};float teamTop,teamH,hintY;
  float K{get{return DeviceDpi/96f;}}
  public SketchBar(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);BackColor=Theme.Panel;ForeColor=Theme.Ink;TabStop=false;
   disarm.Tick+=delegate{disarm.Stop();allArmed=false;Rebuild();};}
  protected override void Dispose(bool d){if(d){disarm.Dispose();tip.Dispose();foreach(var f in new[]{font,small,glyph})if(f!=null)f.Dispose();}base.Dispose(d);}
  void Fonts(){if(font!=null)return;font=BlueAshUi.UiFont.New(I18n.FontName,9.5f);small=BlueAshUi.UiFont.New(I18n.FontName,8.5f);glyph=new Font("Segoe MDL2 Assets",11f);}
  public void Rebuild(){if(Share==null)return;Fonts();items.Clear();float k=K,h=34*k,x=8*k;bool team=Share.InRoom&&Share.Members.Count>0;teamH=team?24*k:0;teamTop=8*k;float top=teamTop+teamH+(team?4*k:0);
   using(var g=CreateGraphics()){
    Func<string,string,string,Item> add=(id,gl,text)=>{var it=new Item{Id=id,Glyph=gl,Text=text};float w=(gl.Length>0?20*k:0)+(text.Length>0?TextRenderer.MeasureText(g,text,font).Width+(gl.Length>0?6*k:0):0)+20*k;it.Box=new RectangleF(x,top,w,h);x+=w+4*k;items.Add(it);return it;};
    add("auto","",I18n.Text("자동")).Tip=I18n.Text("선은 화살표 · 동그라미는 적 주의 · 별은 중요 지역");add("pen","",I18n.Text("펜"));add("arrow","",I18n.Text("화살표"));add("erase","",I18n.Text("지우개")).Tip=I18n.Text("내 그림만 지워집니다");x+=10*k;
    for(int i=0;i<ShareColors.All.Length;i++){items.Add(new Item{Id="color",Color=i,Box=new RectangleF(x,top,28*k,h)});x+=28*k;}x+=12*k;
    add("undo","","").Tip=I18n.Text("되돌리기 (Ctrl+Z)");add("mine","",I18n.Text("내 그림 지우기"));add("all","",I18n.Text(allArmed?"한 번 더 누르면 모두 지움":"모두 지우기")).Tip=I18n.Text("친구들이 그린 것도 함께 지워집니다");x+=8*k;add("done","",I18n.Text("완료"));}
   hintY=top+h+8*k;int hw;using(var g=CreateGraphics()){hw=0;foreach(var p in HowTo())hw+=(int)(16*k+6*k)+TextRenderer.MeasureText(g,p[1],small).Width+(int)(4*k)+TextRenderer.MeasureText(g,p[2],small).Width+(int)(20*k);hw=Math.Max(hw,TextRenderer.MeasureText(g,I18n.Text("선은 화살표 · 동그라미는 적 주의 · 별은 중요 지역"),small).Width)+(int)(32*k);}
   var size=new Size((int)Math.Ceiling(Math.Max(x+4*k,hw)),(int)Math.Ceiling(hintY+52*k));if(Size!=size)Size=size;
   using(var path=RoundPath(new RectangleF(0,0,Width,Height),14*k)){var old=Region;Region=new Region(path);if(old!=null)old.Dispose();}
   Invalidate();}
  static GraphicsPath RoundPath(RectangleF r,float rad){var p=new GraphicsPath();float d=rad*2;p.AddArc(r.Left,r.Top,d,d,180,90);p.AddArc(r.Right-d,r.Top,d,d,270,90);p.AddArc(r.Right-d,r.Bottom-d,d,d,0,90);p.AddArc(r.Left,r.Bottom-d,d,d,90,90);p.CloseFigure();return p;}
  protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;Fonts();float k=K;g.SmoothingMode=SmoothingMode.AntiAlias;g.Clear(Theme.Panel);
   Theme.Round(g,new RectangleF(0.75f,0.75f,Width-1.5f,Height-1.5f),14*k,Theme.Panel,Theme.Border,1f);if(Share==null)return;
   if(teamH>0){float x=14*k,cy=teamTop+teamH/2;foreach(var m in Share.Members){bool me=m.Id==Share.Member;var name=MapShareClient.Shown(m,me);if(!me&&m.Online&&m.Map.Length>0&&Canvas!=null&&m.Map!=Canvas.ShareMapId&&MapName!=null)name+=" · "+MapName(m.Map);
     int tw=TextRenderer.MeasureText(g,name,small).Width;if(x+14*k+tw>Width-10*k)break;float d=9*k;using(var b=new SolidBrush(m.Online||me?ShareColors.Of(m.Color):Color.FromArgb(110,ShareColors.Of(m.Color))))g.FillEllipse(b,x,cy-d/2,d,d);
     TextRenderer.DrawText(g,name,small,new Point((int)(x+d+5*k),(int)(cy-small.Height/2f)),m.Online||me?Theme.Ink:Theme.Muted,TextFormatFlags.NoPrefix|TextFormatFlags.SingleLine);x+=d+5*k+tw+14*k;}}
   {var parts=HowTo();int tw=0;foreach(var p in parts)tw+=(int)(22*k)+TextRenderer.MeasureText(g,p[1],small).Width+(int)(4*k)+TextRenderer.MeasureText(g,p[2],small).Width+(int)(20*k);tw-=(int)(20*k);
    int hx=Math.Max((int)(12*k),(Width-tw)/2),hy=(int)hintY,lh=(int)(22*k);
    foreach(var p in parts){MapCanvas.DrawMouse(g,new Rectangle(hx,hy+(int)(2*k),(int)(13*k),(int)(18*k)),p[0]=="R");hx+=(int)(22*k);
     int w1=TextRenderer.MeasureText(g,p[1],small).Width;TextRenderer.DrawText(g,p[1],small,new Rectangle(hx,hy,w1+2,lh),Theme.Ink,TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.NoPrefix);hx+=w1+(int)(4*k);
     int w2=TextRenderer.MeasureText(g,p[2],small).Width;TextRenderer.DrawText(g,p[2],small,new Rectangle(hx,hy,w2+2,lh),Theme.Muted,TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.NoPrefix);hx+=w2+(int)(20*k);}
    TextRenderer.DrawText(g,I18n.Text("선은 화살표 · 동그라미는 적 주의 · 별은 중요 지역"),small,new Rectangle(0,hy+lh+(int)(2*k),Width,lh),Theme.AccentText,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.NoPrefix);}
   for(int i=0;i<items.Count;i++){var it=items[i];var box=it.Box;bool on=hot==i;
    if(it.Id=="color"){float d=18*k,cx=box.X+box.Width/2,cy=box.Y+box.Height/2;bool taken=Share.Taken(it.Color),mine=Share.Color==it.Color;var c=ShareColors.Of(it.Color);
     if(mine)using(var ring=new Pen(Color.White,2*k))g.DrawEllipse(ring,cx-d/2-3*k,cy-d/2-3*k,d+6*k,d+6*k);else if(on&&!taken)using(var ring=new Pen(Theme.Muted,1.2f*k))g.DrawEllipse(ring,cx-d/2-3*k,cy-d/2-3*k,d+6*k,d+6*k);
     using(var b=new SolidBrush(taken?Color.FromArgb(70,c):c))g.FillEllipse(b,cx-d/2,cy-d/2,d,d);
     if(taken)using(var slash=new Pen(Color.FromArgb(150,Theme.Muted),1.4f*k))g.DrawLine(slash,cx-d/2+3*k,cy+d/2-3*k,cx+d/2-3*k,cy-d/2+3*k);continue;}
    bool selected=(it.Id=="auto"||it.Id=="pen"||it.Id=="arrow"||it.Id=="erase")&&Canvas!=null&&Canvas.Tool==it.Id,primary=it.Id=="done",danger=it.Id=="all"&&allArmed;
    var fill=selected||primary?(on?Theme.AccentHover:Theme.Accent):danger?Color.FromArgb(190,40,64):on?Theme.Hover:Theme.Panel;
    if(fill!=Theme.Panel)Theme.Round(g,RectangleF.Inflate(box,-1,-1),9*k,fill,fill,1f);
    var ink=it.Id=="all"&&!allArmed?Color.FromArgb(255,130,150):Theme.Ink;float x=box.X+10*k;
    if(it.Glyph.Length>0){TextRenderer.DrawText(g,it.Glyph,glyph,new Rectangle((int)x,(int)box.Y,(int)(20*k),(int)box.Height),ink,TextFormatFlags.HorizontalCenter|TextFormatFlags.VerticalCenter|TextFormatFlags.NoPadding);x+=26*k;}
    if(it.Text.Length>0)TextRenderer.DrawText(g,it.Text,font,new Rectangle((int)x,(int)box.Y,(int)(box.Right-x),(int)box.Height),ink,TextFormatFlags.Left|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.NoPrefix);}}
  static string[][] HowTo(){return new[]{new[]{"R",I18n.Text("우클릭 누른 채 끌기"),I18n.Text("동선 그리기")},new[]{"M",I18n.Text("가운데 버튼 짧게"),I18n.Text("누른 선 지우기")},new[]{"M",I18n.Text("가운데 버튼 꾹 (1초)"),I18n.Text("내 동선 모두 지우기")}};}
  int ItemAt(Point p){for(int i=0;i<items.Count;i++)if(items[i].Box.Contains(p))return i;return -1;}
  protected override void OnMouseMove(MouseEventArgs e){base.OnMouseMove(e);int h=ItemAt(e.Location);if(h!=hot){hot=h;Invalidate();}
   var it=h<0?null:items[h];bool taken=it!=null&&it.Id=="color"&&Share!=null&&Share.Taken(it.Color);Cursor=it==null||taken?Cursors.Default:Cursors.Hand;
   var text=it==null?"":taken?I18n.Format("{0}님이 쓰는 색입니다",Share.Members.First(m=>m.Id!=Share.Member&&m.Color==it.Color).Name):it.Tip;if(text!=tipShown){tipShown=text;tip.SetToolTip(this,text);}}
  protected override void OnMouseLeave(EventArgs e){base.OnMouseLeave(e);if(hot>=0){hot=-1;Invalidate();}}
  protected override void OnMouseUp(MouseEventArgs e){base.OnMouseUp(e);if(e.Button!=MouseButtons.Left||Share==null||Canvas==null)return;int i=ItemAt(e.Location);if(i<0)return;var it=items[i];var map=Canvas.ShareMapId;
   switch(it.Id){
    case "auto":case "pen":case "arrow":case "erase":Canvas.Tool=it.Id;Canvas.CancelInk();Invalidate();break;
    case "color":Share.SetColor(it.Color);break;
    case "undo":Share.Undo(map);break;
    case "mine":Share.Clear(map,false);break;
    case "all":if(!allArmed){allArmed=true;disarm.Stop();disarm.Start();Rebuild();}else{allArmed=false;disarm.Stop();Share.Clear(map,true);Rebuild();}break;
    case "done":var h=Done;if(h!=null)h(this,EventArgs.Empty);break;}
   Canvas.Invalidate();}
 }

 // A row of the six colours: mine ringed, a friend's crossed out.
 public class SwatchRow:Control{
  public MapShareClient Share;int hot=-1;float K{get{return DeviceDpi/96f;}}
  public SwatchRow(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);TabStop=false;BackColor=Theme.Panel;}
  RectangleF Box(int i){float s=32*K;return new RectangleF(i*s,0,s,Height);}
  protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.Clear(Theme.Panel);g.SmoothingMode=SmoothingMode.AntiAlias;if(Share==null)return;float k=K;
   for(int i=0;i<ShareColors.All.Length;i++){var b=Box(i);float d=20*k,cx=b.X+b.Width/2,cy=b.Y+b.Height/2;bool taken=Share.Taken(i),mine=Share.Color==i;var c=ShareColors.Of(i);
    if(mine)using(var ring=new Pen(Color.White,2*k))g.DrawEllipse(ring,cx-d/2-3*k,cy-d/2-3*k,d+6*k,d+6*k);else if(hot==i&&!taken)using(var ring=new Pen(Theme.Muted,1.2f*k))g.DrawEllipse(ring,cx-d/2-3*k,cy-d/2-3*k,d+6*k,d+6*k);
    using(var br=new SolidBrush(taken?Color.FromArgb(70,c):c))g.FillEllipse(br,cx-d/2,cy-d/2,d,d);if(taken)using(var slash=new Pen(Color.FromArgb(150,Theme.Muted),1.4f*k))g.DrawLine(slash,cx-d/2+3*k,cy+d/2-3*k,cx+d/2-3*k,cy-d/2+3*k);}}
  int At(Point p){for(int i=0;i<ShareColors.All.Length;i++)if(Box(i).Contains(p))return i;return -1;}
  protected override void OnMouseMove(MouseEventArgs e){base.OnMouseMove(e);int h=At(e.Location);if(h!=hot){hot=h;Invalidate();}Cursor=h>=0&&Share!=null&&!Share.Taken(h)?Cursors.Hand:Cursors.Default;}
  protected override void OnMouseLeave(EventArgs e){base.OnMouseLeave(e);hot=-1;Invalidate();}
  protected override void OnMouseUp(MouseEventArgs e){base.OnMouseUp(e);int i=At(e.Location);if(i>=0&&Share!=null)Share.SetColor(i);}
 }

 // The team: colour, name, where each one is and who is drawing.
 public class MemberList:Control{
  public MapShareClient Share;public Func<string,string> MapName;public string Here="";Font bold,small;float K{get{return DeviceDpi/96f;}}
  public MemberList(){SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);TabStop=false;BackColor=Theme.Panel;}
  public int RowHeight{get{return (int)(36*K);}}
  protected override void Dispose(bool d){if(d){if(bold!=null)bold.Dispose();if(small!=null)small.Dispose();}base.Dispose(d);}
  protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.Clear(Theme.Panel);g.SmoothingMode=SmoothingMode.AntiAlias;if(Share==null)return;float k=K;
   if(bold==null){bold=BlueAshUi.UiFont.New(I18n.FontName,9.5f,FontStyle.Bold);small=BlueAshUi.UiFont.New(I18n.FontName,8.5f);}
   int y=0;var now=DateTime.UtcNow;foreach(var m in Share.Members){bool me=m.Id==Share.Member;var row=new Rectangle(0,y,Width,RowHeight-(int)(4*k));Theme.Round(g,row,8*k,Theme.Field,Theme.Field,1f);
    float d=12*k;using(var b=new SolidBrush(m.Online||me?ShareColors.Of(m.Color):Color.FromArgb(110,ShareColors.Of(m.Color))))g.FillEllipse(b,row.X+12*k,row.Y+(row.Height-d)/2,d,d);
    string state;Color sc=Theme.Muted;if(!me&&m.DrawMap.Length>0&&now-m.DrawAt<MapShareClient.DrawingFor){state=I18n.Text("그리는 중");sc=Theme.AccentText;}else if(!m.Online&&!me)state=I18n.Text("오프라인");else if(me||m.Map==Here)state=I18n.Text("같은 지도");else state=MapName!=null&&m.Map.Length>0?MapName(m.Map):"";
    int sw=TextRenderer.MeasureText(g,state,small).Width;var right=new Rectangle(row.Right-sw-(int)(12*k),row.Y,sw+(int)(4*k),row.Height);
    TextRenderer.DrawText(g,state,small,right,sc,TextFormatFlags.Left|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.NoPrefix);
    TextRenderer.DrawText(g,MapShareClient.Shown(m,me),bold,new Rectangle((int)(row.X+32*k),row.Y,Math.Max(10,right.X-(int)(row.X+40*k)),row.Height),m.Online||me?Theme.Ink:Theme.Muted,TextFormatFlags.Left|TextFormatFlags.VerticalCenter|TextFormatFlags.SingleLine|TextFormatFlags.EndEllipsis|TextFormatFlags.NoPrefix);
    y+=RowHeight;}}
 }

 // The "친구와 같이 그리기" card on the right of the map: make or enter a code, the team, my name and colour, leave.
 public class SharePanel:Control{
  readonly MapWindow win;MapShareClient S{get{return win.Share;}}
  readonly Label title=new Label(),intro=new Label(),nameCap=new Label(),colorCap=new Label(),joinCap=new Label(),codeBig=new Label(),codeNote=new Label(),teamCap=new Label(),error=new Label();
  readonly TextBox name=new TextBox{MaxLength=16},code=new TextBox{MaxLength=7,CharacterCasing=CharacterCasing.Upper};
  readonly ThemeButton close=new ThemeButton{Text="✕"},create=new ThemeButton(),join=new ThemeButton(),copy=new ThemeButton(),leave=new ThemeButton();
  readonly ThemeSwitch posSwitch=new ThemeSwitch();readonly Label posNote=new Label();readonly StatusPill pill=new StatusPill();readonly SwatchRow swatches=new SwatchRow();readonly MemberList team=new MemberList();
  bool leaveArmed;readonly Timer disarm=new Timer{Interval=3000},copied=new Timer{Interval=1500};
  float K{get{return DeviceDpi/96f;}}
  public event EventHandler Placed;
  public SharePanel(MapWindow w){win=w;SetStyle(ControlStyles.UserPaint|ControlStyles.AllPaintingInWmPaint|ControlStyles.OptimizedDoubleBuffer|ControlStyles.ResizeRedraw,true);BackColor=Theme.Panel;ForeColor=Theme.Ink;
   Font=BlueAshUi.UiFont.New(I18n.FontName,9.5f);title.Font=BlueAshUi.UiFont.New(I18n.FontName,12f,FontStyle.Bold);codeBig.Font=BlueAshUi.UiFont.New(I18n.FontName,20f,FontStyle.Bold);
   foreach(var l in new[]{title,intro,nameCap,colorCap,joinCap,codeBig,codeNote,teamCap,error}){l.AutoSize=false;l.BackColor=Theme.Panel;l.ForeColor=Theme.Ink;l.UseMnemonic=false;}
   foreach(var l in new[]{intro,nameCap,colorCap,joinCap,codeNote,teamCap})l.ForeColor=Theme.Muted;error.ForeColor=Color.FromArgb(255,130,150);codeBig.TextAlign=ContentAlignment.MiddleLeft;
   title.Text=I18n.Text("친구와 같이 그리기");intro.Text=I18n.Text("같은 지도를 보면서 조심할 곳과 이동 경로를 함께 그립니다. 초대 코드를 만들어 친구에게 알려 주세요.");
   nameCap.Text=I18n.Text("내 이름");colorCap.Text=I18n.Text("내 색");joinCap.Text=I18n.Text("친구에게 받은 코드");join.Text=I18n.Text("참가");copy.Text=I18n.Text("복사");
   foreach(var t in new[]{name,code}){t.BackColor=Theme.Field;t.ForeColor=Theme.Ink;t.BorderStyle=BorderStyle.FixedSingle;}code.Font=BlueAshUi.UiFont.New(I18n.FontName,11f,FontStyle.Bold);
   foreach(var b in new[]{close,join,copy,leave}){b.BackColor=Theme.Field;b.ForeColor=Theme.Ink;b.TabStop=false;}create.BackColor=Theme.Accent;create.ForeColor=Color.White;create.TabStop=false;
   pill.BackColor=Theme.Panel;pill.ForeColor=Theme.Ink;pill.Font=Font;swatches.Share=w.Share;team.Share=w.Share;team.MapName=w.MapName;
   posSwitch.Text=I18n.Text("내 위치 공유");posSwitch.BackColor=Theme.Panel;posSwitch.ForeColor=Theme.Ink;posSwitch.TabStop=false;posSwitch.Checked=w.Share.SharePos;posSwitch.CheckedChanged+=delegate{S.SetSharePos(posSwitch.Checked);};
   posNote.Text=I18n.Text("지도 키로 내 위치를 찍을 때(스크린샷 좌표) 팀원 지도에 내 색으로 표시됩니다. 게임 메모리는 읽지 않습니다.");posNote.AutoSize=false;posNote.BackColor=Theme.Panel;posNote.ForeColor=Theme.Muted;posNote.UseMnemonic=false;
   Controls.AddRange(new Control[]{posSwitch,posNote,title,close,intro,codeBig,copy,codeNote,create,teamCap,team,nameCap,name,colorCap,swatches,joinCap,code,join,pill,error,leave});
   close.Click+=delegate{win.ShowSharePanel(false);};
   create.Click+=async delegate{CommitName();if(S.InRoom)await S.Invite();else await S.Create();};
   join.Click+=async delegate{CommitName();await S.Join(code.Text);if(S.InRoom&&S.Error.Length==0)code.Text="";};
   code.KeyDown+=(s,e)=>{if(e.KeyCode==Keys.Enter){e.SuppressKeyPress=true;join.PerformClick();}};
   name.KeyDown+=(s,e)=>{if(e.KeyCode==Keys.Enter){e.SuppressKeyPress=true;CommitName();win.Canvas.Focus();}};name.Leave+=delegate{CommitName();};
   copy.Click+=delegate{try{Clipboard.SetText(S.Code);copy.Text=I18n.Text("복사됨");copied.Stop();copied.Start();}catch{}};copied.Tick+=delegate{copied.Stop();copy.Text=I18n.Text("복사");};
   leave.Click+=async delegate{if(!leaveArmed){leaveArmed=true;disarm.Stop();disarm.Start();Refresh_();return;}leaveArmed=false;disarm.Stop();await S.Leave();};disarm.Tick+=delegate{disarm.Stop();leaveArmed=false;Refresh_();};
   VisibleChanged+=delegate{if(Visible){name.Text=S.Name;Refresh_();}};}
  void CommitName(){if(S.Name!=name.Text.Trim())S.SetName(name.Text);}
  protected override void Dispose(bool d){if(d){disarm.Dispose();copied.Dispose();}base.Dispose(d);}
  protected override void OnPaint(PaintEventArgs e){var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;g.Clear(Theme.Panel);Theme.Round(g,new RectangleF(0.75f,0.75f,Width-1.5f,Height-1.5f),12*K,Theme.Panel,Theme.Border,1f);}
  // Called on every change (and each second for the code's countdown): texts, what shows, and the layout.
  public void Refresh_(){if(S==null)return;bool room=S.InRoom,codeLive=room&&S.Code.Length==6&&DateTime.UtcNow<S.CodeUntil;
   if(!name.Focused&&name.Text!=S.Name)name.Text=S.Name;if(posSwitch.Checked!=S.SharePos)posSwitch.Checked=S.SharePos;
   create.Text=I18n.Text(room?"새 초대 코드 만들기":"초대 코드 만들기");create.Enabled=!S.Busy;join.Enabled=!S.Busy;leave.Enabled=!S.Busy;
   codeBig.Text=codeLive?S.Code:"";
   if(codeLive){var left=S.CodeUntil-DateTime.UtcNow;codeNote.Text=I18n.Format("{0} 남음 · 친구 {1}명까지 참가할 수 있습니다",((int)left.TotalMinutes)+":"+left.Seconds.ToString("00"),4);}
   teamCap.Text=I18n.Format("팀원 {0} / {1}",S.Members.Count,8);leave.Text=I18n.Text(leaveArmed?"한 번 더 누르면 나갑니다":"공유방 나가기");leave.BackColor=leaveArmed?Color.FromArgb(190,40,64):Theme.Field;
   var why=MapShareClient.ErrorText(S.Error);error.Text=why;
   if(room){if(S.Status=="online")pill.Set(I18n.Text("연결됨"),Color.FromArgb(46,214,150));else if(S.Status=="connecting")pill.Set(I18n.Text("연결 중…"),Color.FromArgb(255,190,60));else pill.Set(I18n.Text("연결 끊김 · 다시 연결하는 중"),Theme.Muted);}
   intro.Visible=!room;foreach(var c in new Control[]{codeBig,copy,codeNote})c.Visible=codeLive;foreach(var c in new Control[]{teamCap,team,pill,leave})c.Visible=room;foreach(var c in new Control[]{joinCap,code,join})c.Visible=!room;error.Visible=why.Length>0;
   team.Here=win.MapId;Arrange();team.Invalidate();swatches.Invalidate();}
  int TextH(Label l,int w){return TextRenderer.MeasureText(l.Text.Length>0?l.Text:" ",l.Font,new Size(w,0),TextFormatFlags.WordBreak|TextFormatFlags.NoPrefix).Height;}
  void Cap(Label l,int inner,ref int y){int pad=(int)(18*K);l.Bounds=new Rectangle(pad,y,inner,TextH(l,inner)+(int)(2*K));y+=l.Height+(int)(6*K);}
  void Arrange(){float k=K;int pad=(int)(18*k),w=(int)(372*k),inner=w-2*pad,y=pad,gap=(int)(14*k),bh=(int)(36*k);
   int titleW=inner-(int)(40*k);title.Bounds=new Rectangle(pad,y,titleW,Math.Max((int)(28*k),TextH(title,titleW)));close.Bounds=new Rectangle(w-pad-(int)(32*k),y-(int)(2*k),(int)(32*k),(int)(32*k));y+=title.Height+(int)(8*k);
   if(intro.Visible){intro.Bounds=new Rectangle(pad,y,inner,TextH(intro,inner));y+=intro.Height+gap;}
   if(codeBig.Visible){int cw=(int)(84*k);codeBig.Bounds=new Rectangle(pad,y,inner-cw-(int)(8*k),(int)(50*k));copy.Bounds=new Rectangle(w-pad-cw,y+(int)(9*k),cw,(int)(32*k));y+=codeBig.Height+(int)(2*k);
    codeNote.Bounds=new Rectangle(pad,y,inner,TextH(codeNote,inner));y+=codeNote.Height+(int)(12*k);}
   create.Bounds=new Rectangle(pad,y,inner,bh);y+=bh+gap+(int)(4*k);
   if(team.Visible){Cap(teamCap,inner,ref y);team.Bounds=new Rectangle(pad,y,inner,Math.Max(1,S.Members.Count)*team.RowHeight);y+=team.Height+gap;}
   Cap(nameCap,inner,ref y);name.Bounds=new Rectangle(pad,y,inner,name.PreferredHeight);y+=name.Height+gap;
   Cap(colorCap,inner,ref y);swatches.Bounds=new Rectangle(pad,y,(int)(32*k)*ShareColors.All.Length,(int)(32*k));y+=swatches.Height+gap;
   posSwitch.Bounds=new Rectangle(pad,y,inner,(int)(30*k));y+=posSwitch.Height+(int)(2*k);posNote.Bounds=new Rectangle(pad,y,inner,TextH(posNote,inner));y+=posNote.Height+gap;
   if(joinCap.Visible){Cap(joinCap,inner,ref y);join.Bounds=new Rectangle(w-pad-(int)(84*k),y,(int)(84*k),Math.Max(bh,code.PreferredHeight));code.Bounds=new Rectangle(pad,y+(join.Height-code.PreferredHeight)/2,inner-(int)(92*k),code.PreferredHeight);y+=join.Height+gap;}
   if(pill.Visible){pill.Height=(int)(28*k);pill.Location=new Point(pad,y);y+=pill.Height+gap;}
   if(error.Visible){error.Bounds=new Rectangle(pad,y,inner,TextH(error,inner));y+=error.Height+gap;}
   if(leave.Visible){leave.Bounds=new Rectangle(pad,y,inner,bh);y+=bh+gap;}
   var size=new Size(w,y+pad-gap);if(Size!=size)Size=size;
   using(var path=new GraphicsPath()){float d=24*k;path.AddArc(0,0,d,d,180,90);path.AddArc(Width-d,0,d,d,270,90);path.AddArc(Width-d,Height-d,d,d,0,90);path.AddArc(0,Height-d,d,d,90,90);path.CloseFigure();var old=Region;Region=new Region(path);if(old!=null)old.Dispose();}
   var h=Placed;if(h!=null)h(this,EventArgs.Empty);Invalidate();}
  public void FocusCode(){if(code.Visible)code.Focus();else if(name.Visible)name.Focus();}
 }

 // ---- the map window: 동선 짜기 / 같이 그리기 buttons in the header, the bar, the card, the banner ----
 public partial class MapWindow{
  public MapShareClient Share;public event EventHandler<KeyLocationEventArgs> ShareMapRequested;
  SketchBar sketchBar;SharePanel sharePanel;Button drawBtn,shareBtn;readonly Timer shareTick=new Timer{Interval=1000};
  public const string DrawHint="우클릭을 누른 채 끌면 그려지고, 가운데 버튼을 짧게 누르면 그 선, 꾹 누르면 내 동선이 모두 지워집니다";readonly ToolTip Tips=new ToolTip();
  // Button.PreferredSize never drops below the current size (GrowOnly), so it grew on every refresh: measure the text.
  static int FitWidth(Control c,float k){return Math.Max((int)(64*k),TextRenderer.MeasureText(c.Text,c.Font).Width+(int)(24*k));}
  Control[] ShareButtons(){drawBtn=Flat(I18n.Text("동선 짜기"));Tips.SetToolTip(drawBtn,I18n.Text(DrawHint));shareBtn=Flat(I18n.Text("같이 그리기"));drawBtn.Click+=delegate{SetDraw(!Canvas.DrawMode);};shareBtn.Click+=delegate{ShowSharePanel(!sharePanel.Visible);};return new Control[]{drawBtn,shareBtn};}
  void InitShare(){
   Share=new MapShareClient{Ui=new System.Windows.Forms.WindowsFormsSynchronizationContext()};Canvas.Share=Share;Canvas.ShareMapName=MapName;
   sketchBar=new SketchBar{Share=Share,Canvas=Canvas,MapName=MapName,Visible=false};sharePanel=new SharePanel(this){Visible=false};Canvas.Controls.Add(sketchBar);Canvas.Controls.Add(sharePanel);
   sketchBar.Done+=delegate{SetDraw(false);};sharePanel.Placed+=delegate{PlaceShare();};
   Share.Changed+=delegate{ShareRefresh();};Canvas.Resize+=delegate{PlaceShare();};
   Canvas.RosterClicked+=delegate{ShowSharePanel(true);};Canvas.MapRectChanged+=delegate{PlaceShare();};Canvas.ShareBannerClicked+=(s,e)=>{var h=ShareMapRequested;if(h!=null)h(this,e);};
   VisibleChanged+=delegate{if(Visible){Share.Open(MapId);shareTick.Start();if(!Share.TipsDone)SetDraw(true);}else{Share.Hidden();SetDraw(false);shareTick.Stop();}};
   shareTick.Interval=500;shareTick.Tick+=delegate{if(Canvas.ShareBannerStale()|Canvas.RosterStale())Canvas.Invalidate();if(sharePanel.Visible)sharePanel.Refresh_();};
   ShareRefresh();}
  // The helper's LoadMap: drawings follow the map shown.
  // From the helper when a screenshot gives my position (pixels of the map picture and a direction vector).
  public void SharePosition(float px,float py,float dx,float dy){if(Share==null||Canvas.MapImage==null)return;Share.SendPos(MapId,px/Canvas.MapImage.Width,py/Canvas.MapImage.Height,(float)(Math.Atan2(dy,dx)*180/Math.PI));}
  public void ShareMapChanged(){if(Share==null)return;Canvas.ShareMapId=MapId;Canvas.CancelInk();if(Visible)Share.Open(MapId);else Share.SetMap(MapId);ShareRefresh();}
  void ShareRefresh(){if(Share==null)return;int online=Share.Members.Count(m=>m.Online||m.Id==Share.Member);
   shareBtn.Text=Share.InRoom?I18n.Format("같이 그리기 · {0}명",online):I18n.Text("같이 그리기");Tips.SetToolTip(shareBtn,I18n.Text("초대 코드로 친구와 같은 지도에 함께 그립니다"));shareBtn.BackColor=sharePanel.Visible?Theme.Accent:Theme.Field;
   float k=DeviceDpi/96f;shareBtn.Width=FitWidth(shareBtn,k);
   sketchBar.Rebuild();if(sharePanel.Visible)sharePanel.Refresh_();PlaceShare();Canvas.Invalidate();}
  void PlaceShare(){if(sketchBar==null)return;float k=DeviceDpi/96f;Canvas.BottomReserve=sketchBar.Visible?sketchBar.Height+(int)(16*k):0;var at=Canvas.BarSpot(sketchBar.Size);if(sketchBar.Location!=at){sketchBar.Location=at;Canvas.Invalidate();}Canvas.BarRect=sketchBar.Visible?sketchBar.Bounds:Rectangle.Empty;
   sharePanel.Location=new Point(Math.Max(0,Canvas.Width-sharePanel.Width-(int)(12*k)),(int)(12*k));}
  public void SetDraw(bool on){if(Canvas==null||sketchBar==null)return;
   Canvas.DrawMode=on;Canvas.CancelInk();sketchBar.Visible=on;PlaceShare();if(on){if(Canvas.EditMode)SetEditMode(false);sketchBar.Rebuild();PlaceShare();sketchBar.BringToFront();}
   drawBtn.BackColor=on?Theme.Accent:Theme.Field;Canvas.Cursor=Cursors.Default;Canvas.Focus();Canvas.Invalidate();}
  public void ShowSharePanel(bool on){Canvas.RosterHidden=on;if(on){CloseCard();sharePanel.Visible=true;sharePanel.BringToFront();sharePanel.Refresh_();PlaceShare();if(!Share.InRoom)sharePanel.FocusCode();}else{sharePanel.Visible=false;Canvas.Focus();}ShareRefresh();}
  // Esc steps out of the card, then drawing; Ctrl+Z takes back my last line (right-drag draws without the bar open, so not only in DrawMode).
  bool ShareKey(KeyEventArgs e){if(Share==null)return false;
   if(e.Control&&e.KeyCode==Keys.Z&&!Typing&&Visible){Share.Undo(MapId);e.Handled=true;e.SuppressKeyPress=true;return true;}
   if(e.KeyCode!=Keys.Escape)return false;
   if(sharePanel.Visible)ShowSharePanel(false);else if(Canvas.DrawMode)SetDraw(false);else return false;
   e.Handled=true;e.SuppressKeyPress=true;return true;}
 }
}
