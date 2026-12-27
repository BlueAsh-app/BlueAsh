using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;
namespace ModePulse {
 // Small JSON reader over JavaScriptSerializer output (Dictionary<string,object> / object[]), for files written by the
 // game and by PowerShell before: a key is matched exactly first, then without case (ConvertFrom-Json did that).
 public static class Json {
  public static object Parse(string text){return new JavaScriptSerializer{MaxJsonLength=int.MaxValue,RecursionLimit=256}.DeserializeObject(text);}
  public static string Write(object value){return new JavaScriptSerializer{MaxJsonLength=int.MaxValue,RecursionLimit=256}.Serialize(value);}
  public static object Get(object o,string key){var d=o as IDictionary<string,object>;if(d==null)return null;object v;if(d.TryGetValue(key,out v))return v;
   foreach(var p in d)if(string.Equals(p.Key,key,StringComparison.OrdinalIgnoreCase))return p.Value;return null;}
  // A JSON array, a single value (PowerShell often wrote one-element arrays as the value itself), or nothing.
  public static List<object> List(object o){var r=new List<object>();if(o==null)return r;var a=o as object[];if(a!=null){r.AddRange(a);return r;}var l=o as System.Collections.ArrayList;if(l!=null){foreach(var x in l)r.Add(x);return r;}r.Add(o);return r;}
  public static string Str(object o){return o==null?"":Convert.ToString(o,CultureInfo.InvariantCulture);}
  public static bool Bool(object o,bool fallback){if(o is bool)return (bool)o;if(o==null)return fallback;bool b;if(bool.TryParse(Str(o),out b))return b;double d;return double.TryParse(Str(o),NumberStyles.Float,CultureInfo.InvariantCulture,out d)?d!=0:fallback;}
  public static double Num(object o,double fallback){if(o==null)return fallback;double d;return double.TryParse(Str(o),NumberStyles.Float,CultureInfo.InvariantCulture,out d)?d:fallback;}
 }
 // Exit names read from the in-game exit list matched against the map's exits (was CompanionCore.ps1).
 public static class ExitMatch {
  // Exit names are English in the game's Korean locale, read by the Korean OCR engine: fold look-alike characters.
  public static string Normalize(string text){var t=Regex.Replace((text??"").ToLowerInvariant(),@"[\s\p{P}\p{S}]","");return t.Replace('0','o').Replace('1','l').Replace('i','l').Replace('|','l');}
  // Exits the Korean game lists under another name than the map's marker (tarkov.dev maps_ko against maps_en and the wiki, 2026-12-27;
  // report #69: a scav's "Factory Far Corner" is ZB-1011). Role "" = both.
  static readonly string[,] gameNames={{"ZB-1011","SCAV","Factory Far Corner"},{"Gate Near Medblock","SCAV","Warehouse 17"},{"Lighthouse","SCAV","등대"},{"The Way Up","","지상으로 향하는 길"},{"Ariadne's Path","","아리아드네의 길"},{"Helicopter","","헬리콥터"}};
  public static string GameName(string name,string role){for(int i=0;i<gameNames.GetLength(0);i++)if(gameNames[i,0]==name&&(gameNames[i,1]==""||gameNames[i,1]==role))return gameNames[i,2];return "";}
  // The row shows the other name of this marker.
  public static bool Renamed(string line,string name){for(int i=0;i<gameNames.GetLength(0);i++)if(gameNames[i,0]==name&&Normalize(line).Contains(Normalize(gameNames[i,2])))return true;return false;}
  // Fewest edits to turn name into some substring of line (approximate substring match).
  public static int Distance(string line,string name){
   int n=name.Length;var prev=new int[n+1];for(int j=0;j<=n;j++)prev[j]=j;int best=n;
   foreach(char ch in line){var cur=new int[n+1];cur[0]=0;
    for(int j=1;j<=n;j++){int cost=name[j-1]==ch?0:1;cur[j]=Math.Min(Math.Min(prev[j]+1,cur[j-1]+1),prev[j-1]+cost);}
    if(cur[n]<best)best=cur[n];prev=cur;}
   return best;
  }
  // In-game transit lines are Korean ("리저브로 이동"); Fandom names them "Transit to Reserve".
  static readonly string[,] transitMaps={{"리저브","reserve"},{"공장","factory"},{"팩토리","factory"},{"인터체인지","interchange"},{"해안선","shoreline"},{"쇼어라인","shoreline"},{"세관","customs"},{"커스텀","customs"},{"삼림","woods"},{"숲","woods"},{"등대","lighthouse"},{"라이트하우스","lighthouse"},{"연구소","lab"},{"렙","lab"},{"시내","streets"},{"스트리트","streets"},{"그라운드","ground zero"},{"터미널","terminal"},{"미궁","labyrinth"},{"아이스브레이커","icebreaker"}};
  // Each OCR row represents one destination. Prefer a full name to a substring, and an exact hit to a fuzzy one.
  public static List<string> Match(IEnumerable<string> lines,IEnumerable<Pin> pins){
   var result=new List<string>();var seen=new HashSet<string>();var list=new List<Pin>(pins);
   foreach(var line in lines){
    string text=Regex.Replace(line??"",@"\b\d{1,2}:\d{2}(?::\d{2})?\b"," ");
    string key=Normalize(text),best=null;int bestErrors=int.MaxValue,bestLength=0;
    if(key.Length==0)continue;
    // A performance overlay on screen (Afterburner, Steam, the game's own FPS line) is read with the exit list: its numbers
    // ("1012MHz") matched the code-locked ZB-1012 and marked it usable. Such a line is never an exit row.
    if(Regex.IsMatch(text,@"(?i)\b(fps|gpu|cpu|mhz|rpm)\b|\d\s*(mhz|rpm)\b|지연시간"))continue; /* not "ms": "Dorms" reads as "00「ms" */
    // An exit row: its "탈출지점 NN" prefix (also misread: 지검, 지 점) or the bunker code's ZB / 7+ form. A bare number
    // elsewhere on screen is not enough to light a numbered exit.
    bool row=Regex.IsMatch(text,@"(?i)지\s*[점검심]|exfil|z[b8]|[7z]\s*[+\-]");
    // Keep digit groups separate: row numbers and the raid timer must not combine into a bunker number.
    var folded=new List<string>();foreach(var w in Regex.Split(text,@"\s+")){
     var f=Regex.Replace(Regex.Replace(Regex.Replace(w.Replace("이","01"),"[oOㅇ]","0"),"[lI|]","1"),"[^0-9]","");
     if(f.Length>=3)folded.Add(f);}
    foreach(var pin in list){
     string raw=pin.Name??"",name=Normalize(Regex.Replace(raw,@"\s*\([^)]*\)",""));int errors=0;
     if(raw.StartsWith("Transit to",StringComparison.OrdinalIgnoreCase)){
      bool hit=key.Contains(name);
      if(!hit&&text.Contains("이동"))for(int i=0;i<transitMaps.GetLength(0);i++){
       if(text.Contains(transitMaps[i,0])&&Regex.IsMatch(raw,@"\b"+transitMaps[i,1]+@"\b",RegexOptions.IgnoreCase)){hit=true;break;}}
      if(!hit)continue;
     }else{
      if(key.Contains(Normalize("Transit to"))||text.Contains("이동"))continue;
      var code=Regex.Match(raw,@"\d{3,}");
      bool exactCode=row&&code.Success&&folded.Exists(f=>f==code.Value||f=="7"+code.Value);
      if(name=="d2"){if(!Regex.IsMatch(text,@"(?i)(?<![a-z])d[\s-]*2(?!\d)"))continue;}
      else if(name.Length<3)continue;
      else if(Renamed(text,raw)){}
      else if(!exactCode&&!(Regex.IsMatch(raw,@"\d\s*$")?Regex.IsMatch(key,Regex.Escape(name)+@"(?![\dol])"):key.Contains(name))){
       if(name.Length<7||Regex.IsMatch(name,@"\d"))continue;
       errors=Distance(key,name);if(errors>name.Length/4)continue;
      }
     }
     if(errors<bestErrors||(errors==bestErrors&&name.Length>bestLength)){best=raw;bestErrors=errors;bestLength=name.Length;}
     else if(errors==bestErrors&&name.Length==bestLength&&best!=raw)best=null;
    }
    if(best!=null&&seen.Add(best))result.Add(best);
   }
   return result;
  }
  // An exit is shown once its name is read in two frames of the same check (any two: a misread frame in between does not
  // reset it); seen keeps every name read in this check.
  public static void Confirm(ISet<string> seen,IEnumerable<string> hits,ICollection<string> available){var list=new List<string>(hits);foreach(var n in list)if(seen.Contains(n)&&!available.Contains(n))available.Add(n);foreach(var n in list)seen.Add(n);}
  public static string ClassifyNotice(string text){
   var t=(text??"").ToLowerInvariant();
   if(!Regex.IsMatch(t,"maintenance|installation|update|patch"))return "";
   if(Regex.IsMatch(t,"website|arena"))return "";
   if(Regex.IsMatch(t,"complete|completed|available again"))return "maintenance.completed";
   if(Regex.IsMatch(t,"extended|extension"))return "maintenance.extended";
   if(Regex.IsMatch(t,"have started|has started|we are installing|installation has begun"))return "maintenance.started";
   return "";
  }
  public static bool ValidWebhook(string url){return url!=null&&Regex.IsMatch(url,@"^https://discord\.com/api(?:/v[0-9]+)?/webhooks/[0-9]+/[A-Za-z0-9_-]+$");}
 }
 // Read-only parser for EFT's local Control.ini (was ControlBinding.ps1). Never writes game settings.
 public sealed class ExitVariant{public int[] Codes;public string Label;}
 public sealed class ExitBinding{public ExitVariant[] Variants;public string Type;public double TimeoutMs;public string Label;}
 public sealed class TriggerState{public bool Seen,Down;public double LastTap;}
 public static class EftControl {
  static readonly Dictionary<string,int> table=new Dictionary<string,int>{{"Mouse0",1},{"Mouse1",2},{"Mouse2",4},{"Mouse3",5},{"Mouse4",6},{"LeftShift",160},{"RightShift",161},{"LeftControl",162},{"RightControl",163},{"LeftAlt",164},{"RightAlt",165},{"Space",32},{"Tab",9},{"Return",13},{"Escape",27},{"Backspace",8},{"Insert",45},{"Delete",46},{"Home",36},{"End",35},{"PageUp",33},{"PageDown",34},{"UpArrow",38},{"DownArrow",40},{"LeftArrow",37},{"RightArrow",39},{"KeypadPlus",107},{"KeypadMinus",109},{"KeypadMultiply",106},{"KeypadDivide",111},{"KeypadPeriod",110},{"CapsLock",20},{"Numlock",144},{"ScrollLock",145},{"BackQuote",192},{"Comma",188},{"Period",190},{"Slash",191},{"Semicolon",186},{"Quote",222},{"LeftBracket",219},{"RightBracket",221},{"Backslash",220}};
  // Map keys: A-Z plus symbol keys (a user opens the map with ` in other tools). vk <-> Control.ini name <-> label on screen.
  public static readonly int[] MapKeys=Enumerable.Range(65,26).Concat(new[]{192,188,190,191,186,222,219,221,220}).ToArray();
  static readonly Dictionary<int,string> labels=new Dictionary<int,string>{{192,"`(~)"},{188,","},{190,"."},{191,"/"},{186,";"},{222,"'"},{219,"["},{221,"]"},{220,"\\"}};
  public static string GameName(int vk){if(vk>=65&&vk<=90)return ((char)vk).ToString();foreach(var p in table)if(p.Value==vk)return p.Key;return ((char)vk).ToString();}
  public static string KeyLabel(int vk){string l;return labels.TryGetValue(vk,out l)?l:((char)vk).ToString();}
  public static int ConvertKey(string name){
   if(Regex.IsMatch(name??"","^[A-Z]$"))return name[0];
   var m=Regex.Match(name??"","^F([1-9]|1[0-5])$",RegexOptions.IgnoreCase);if(m.Success)return 111+int.Parse(m.Groups[1].Value);
   m=Regex.Match(name??"","^Alpha([0-9])$",RegexOptions.IgnoreCase);if(m.Success)return 48+int.Parse(m.Groups[1].Value);
   m=Regex.Match(name??"","^Keypad([0-9])$",RegexOptions.IgnoreCase);if(m.Success)return 96+int.Parse(m.Groups[1].Value);
   foreach(var p in table)if(string.Equals(p.Key,name,StringComparison.OrdinalIgnoreCase))return p.Value;
   throw new Exception(I18n.Text("지원하지 않는 키: ")+name);
  }
  // Whether the game's MakeScreenshot binding already has the key alone (BlueAsh adds the map key there while the game is closed).
  public static bool HasScreenshotKey(string json,int vk){
   foreach(var b in Json.List(Json.Get(Json.Parse(json),"keyBindings"))){if(!string.Equals(Json.Str(Json.Get(b,"keyName")),"MakeScreenshot",StringComparison.OrdinalIgnoreCase))continue;
    foreach(var v in Json.List(Json.Get(b,"variants"))){var names=Json.List(Json.Get(v,"keyCode"));int code;try{code=names.Count==1?ConvertKey(Json.Str(names[0])):0;}catch{code=0;} /* keys BlueAsh has no name for (Print...) are not the map key */if(code==vk)return true;}}
   return false;}
  // The keys on MakeScreenshot's second line when they are not the map key alone ("" when empty): BlueAsh never overwrites the player's own key there.
  public static string OtherScreenshotKey(string json,int vk){
   foreach(var b in Json.List(Json.Get(Json.Parse(json),"keyBindings"))){if(!string.Equals(Json.Str(Json.Get(b,"keyName")),"MakeScreenshot",StringComparison.OrdinalIgnoreCase))continue;
    var v=Json.List(Json.Get(b,"variants"));if(v.Count<2)return "";var names=new List<string>();foreach(var n in Json.List(Json.Get(v[1],"keyCode")))names.Add(Json.Str(n));
    int code;try{code=names.Count==1?ConvertKey(names[0]):0;}catch{code=0;}return code==vk?"":string.Join("+",names);}
   return "";}
  public static ExitBinding ReadExitBinding(string json){
   var doc=Json.Parse(json);var rows=new List<object>();foreach(var b in Json.List(Json.Get(doc,"keyBindings")))if(string.Equals(Json.Str(Json.Get(b,"keyName")),"WatchTimerAndExits",StringComparison.OrdinalIgnoreCase))rows.Add(b);
   if(rows.Count!=1)throw new Exception(I18n.Text("탈출구 확인 항목이 없거나 중복됨"));
   var row=rows[0];string type=Json.Str(Json.Get(row,"pressType"));
   string canon=null;foreach(var t in new[]{"Press","Release","DoubleClick"})if(string.Equals(t,type,StringComparison.OrdinalIgnoreCase))canon=t;
   if(canon==null)throw new Exception(I18n.Text("지원하지 않는 입력 방식: ")+type+I18n.Text(" (자동 인식 중지)"));
   double timeout=0;
   if(canon=="DoubleClick"){timeout=Json.Num(Json.Get(doc,"DoubleClickTimeout"),0)*1000;if(timeout<10||timeout>2000)throw new Exception(I18n.Text("더블클릭 간격을 확인할 수 없음"));}
   var variants=new List<ExitVariant>();var labels=new List<string>();
   foreach(var v in Json.List(Json.Get(row,"variants"))){var names=new List<string>();foreach(var n in Json.List(Json.Get(v,"keyCode")))names.Add(Json.Str(n));if(names.Count==0)continue;
    var codes=new List<int>();foreach(var n in names)codes.Add(ConvertKey(n));var label=string.Join("+",names);variants.Add(new ExitVariant{Codes=codes.ToArray(),Label=label});labels.Add(label);}
   if(variants.Count==0)throw new Exception(I18n.Text("탈출구 확인 키가 지정되지 않음"));
   return new ExitBinding{Variants=variants.ToArray(),Type=canon,TimeoutMs=timeout,Label=string.Join(" / ",labels)+" · "+I18n.Text(canon)};
  }
  public static bool UpdateTrigger(TriggerState s,bool down,double now,ExitBinding binding){
   if(!s.Seen){s.Seen=true;s.Down=down;s.LastTap=-1000000000;return false;}
   bool pressed=down&&!s.Down,released=!down&&s.Down;s.Down=down;
   switch(binding.Type){
    case "Press":return pressed;
    case "Release":return released;
    case "DoubleClick":if(pressed){if(now-s.LastTap<=binding.TimeoutMs){s.LastTap=-1000000000;return true;}s.LastTap=now;}return false;
   }
   return false;
  }
  public static string FindControlFile(){
   var path=System.IO.Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),"Battlestate Games","Escape from Tarkov","Settings","Control.ini");
   if(System.IO.File.Exists(path))return path;
   throw new Exception(I18n.Text("Control.ini를 찾지 못함 · 타르코프 설정을 저장한 뒤 재확인하세요."));
  }
 }
 // The automatic exit-list read right after a raid starts (was ExitCapture.ps1 New-RaidExitSchedule).
 public sealed class ExitSchedule{public string Key;public long Until,Next,Legacy;}
 public static class RaidExits {
  public static ExitSchedule Schedule(string[] state,long tick,string previous){
   if(state==null||state.Length<8||state[4]!="started")return null;
   long start;if(!long.TryParse(state[7],out start)||start<=0)return null;
   var key=state[0]+":"+state[5]+":"+start;
   if(key==previous||tick<start||tick-start>2500)return null;
   return new ExitSchedule{Key=key,Until=tick+12000,Legacy=tick+4500,Next=tick+60} /* Legacy: Windows OCR, heavier per look, stops earlier */;
  }
 }
}
