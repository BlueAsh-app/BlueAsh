using System;
using System.Linq;
using System.Collections.Generic;
using System.Text.RegularExpressions;
namespace ModeSwitchPrice {
 public struct Box { public int X,Y,W,H; public Box(int x,int y,int w,int h){X=x;Y=y;W=w;H=h;} }
 public static class Core {
  // × counts as x (PaddleOCR reads "5.56x45" as "5.56×45").
  public static string Normalize(string s){return Regex.Replace((s??"").Normalize().Replace('×','x').ToLowerInvariant(),@"[^\p{L}\p{Nd}]","");}
  // OCR-tolerant key: x read as ")(", and I/l/|/! vs 1, O vs 0 collapse to one symbol.
  public static string Fold(string s){
   var n=Normalize((s??"").Replace(")(","x").Replace("|","1").Replace("!","1"));
   var c=n.ToCharArray();for(int i=0;i<c.Length;i++){if(c[i]=='l'||c[i]=='i')c[i]='1';else if(c[i]=='o')c[i]='0';}return new string(c);
  }
  static int Distance(string a,string b,int limit){
   if(Math.Abs(a.Length-b.Length)>limit)return limit+1;
   var prev=new int[b.Length+1];var cur=new int[b.Length+1];for(int j=0;j<=b.Length;j++)prev[j]=j;
   for(int i=1;i<=a.Length;i++){cur[0]=i;int low=cur[0];
    for(int j=1;j<=b.Length;j++){cur[j]=Math.Min(Math.Min(cur[j-1]+1,prev[j]+1),prev[j-1]+(a[i-1]==b[j-1]?0:1));if(cur[j]<low)low=cur[j];}
    if(low>limit)return limit+1;var t=prev;prev=cur;cur=t;}
   return prev[b.Length];
  }
  // Longest common subsequence length: how many of b's characters appear in a, in order.
  public static int CommonInOrder(string a,string b){
   var prev=new int[b.Length+1];var cur=new int[b.Length+1];
   for(int i=1;i<=a.Length;i++){for(int j=1;j<=b.Length;j++)cur[j]=a[i-1]==b[j-1]?prev[j-1]+1:Math.Max(prev[j],cur[j-1]);var t=prev;prev=cur;cur=t;}
   return prev[b.Length];
  }
  // Index of the single closest folded key, or -1 when nothing is close or the best is ambiguous.
  public static int Closest(string text,string[] folded){
   var f=Fold(text);if(f.Length<4)return -1;int limit=Math.Max(1,f.Length/6),best=-1,bestD=limit+1,second=limit+1;
   for(int i=0;i<folded.Length;i++){var k=folded[i];if(k==null)continue;int d=Distance(f,k,limit);
    if(d<bestD){second=bestD;bestD=d;best=i;}else if(d<second)second=d;}
   return bestD<=limit&&second>bestD?best:-1;
  }
  // Last resort for a title read with several wrong characters ("P TriJicon ACOG TAQ 4x꾜 스코프 parts mods 〉 Functional mods" for
  // "Trijicon ACOG TA02 4x32 스코프"): the name sharing the most characters, in order, with the reading, scored both ways (most of
  // the name was read, little else was) so short names do not win by being contained. The category line read into the title is
  // cut at its first ">", and Latin words after the last Hangul of a Korean reading are tried without. Only a clear winner counts.
  public static int Likeliest(string text,string[] folded){
   var cut=Regex.Split(text??"","[>〉›»]")[0];var reads=new List<string>{Fold(cut)};
   var m=Regex.Match(cut,@"^(.*[가-힣])[^가-힣]+$");if(m.Success)reads.Add(Fold(m.Groups[1].Value));
   int best=-1;double bestF=0,second=0;
   for(int i=0;i<folded.Length;i++){var name=folded[i];if(string.IsNullOrEmpty(name))continue;double f=0;
    foreach(var r in reads){if(r.Length<6)continue;if(2.0*Math.Min(r.Length,name.Length)/(r.Length+name.Length)<=Math.Max(f,second))continue; /* cannot beat the best so far: skip the costly part */int common=CommonInOrder(r,name);if(common<8)continue;double cov=(double)common/name.Length,prec=(double)common/r.Length,x=2*cov*prec/(cov+prec);if(x>f)f=x;}
    if(f>bestF){second=bestF;bestF=f;best=i;}else if(f>second)second=f;}
   return best>=0&&bestF>=0.74&&bestF-second>=0.09?best:-1;
  }
  public static string Mode(string s){
   s=(s??"").ToUpperInvariant();
   bool e=Regex.IsMatch(s,@"\bPV\s*E\b");
   bool p=Regex.IsMatch(s,@"\bPV\s*P\s*S\b");
   if(e==p)return "";return e?"pve":"pvp-season";
  }
  static bool Red(byte[] b,int p){return b[p+2]>=40&&b[p+2]>b[p+1]*2&&b[p+2]>b[p]*2&&b[p+1]<65&&b[p]<65;}
  // Windows HDR captures SDR games washed out (dark greys lifted, red less saturated): the strict red and dark-bar tests then
  // find nothing, or only some other red at the screen's bottom. Tried only when the strict pass finds no bar.
  static bool loose;
  static bool RedAt(byte[] b,int p){if(!loose)return Red(b,p);int r=b[p+2],g=b[p+1],bl=b[p];return r>=90&&r*10>=g*17&&r*10>=bl*17&&g<135&&bl<135;}
  static int Dark{get{return loose?125:65;}}
  static bool Similar(byte[] b,int p,int q){return Math.Abs(b[p]-b[q])<9&&Math.Abs(b[p+1]-b[q+1])<9&&Math.Abs(b[p+2]-b[q+2])<9;}
  // Input is a tightly packed BGRA frame, scaled to <=2048px. Locate the red
  // close button and the flat title bar to its left; no fixed window position.
  // Strict first; then the frame with its levels stretched back (HDR lifts black and dims white, so the measured darkest and
  // brightest pixels go back to 0 and 255); then the looser colour tests on the frame as captured.
  // Found = which pass found the bars (0 strict, 1 stretched, 2 loose, -1 none): a shown window is tracked with that pass only,
  // so the extra passes run on a new inspect only, not every 0.25 s while a price is up.
  [ThreadStatic] public static int Found;
  public static Box[] TitleBars(byte[] b,int w,int h){for(int pass=0;pass<3;pass++){var bars=TitleBars(b,w,h,pass);if(bars.Length>0){Found=pass;return bars;}}Found=-1;return new Box[0];}
  public static Box[] TitleBars(byte[] b,int w,int h,int pass){if(pass<=0)return Bars(b,w,h,false);if(pass==2)return Bars(b,w,h,true);var s=Stretched(b);return s==null?new Box[0]:Bars(s,w,h,false);}
  // The frame mapped so its 0.5% darkest pixel is black and its 0.5% brightest is white; null when it already spans most of 0..255.
  public static byte[] Stretched(byte[] b){if(b==null||b.Length<4)return null;var hist=new int[256];int n=0;
   for(int p=0;p+3<b.Length;p+=4*7){hist[(b[p]*29+b[p+1]*150+b[p+2]*77)>>8]++;n++;}
   int lo=0,hi=255,acc=0;for(;lo<255;lo++){acc+=hist[lo];if(acc>n/200)break;}acc=0;for(;hi>0;hi--){acc+=hist[hi];if(acc>n/200)break;}
   if(lo<12&&hi>230||hi-lo<40)return null;var lut=new byte[256];for(int v=0;v<256;v++)lut[v]=(byte)Math.Max(0,Math.Min(255,(v-lo)*255/(hi-lo)));
   var o=new byte[b.Length];for(int p=0;p+3<b.Length;p+=4){o[p]=lut[b[p]];o[p+1]=lut[b[p+1]];o[p+2]=lut[b[p+2]];o[p+3]=b[p+3];}return o;}
  static Box[] Bars(byte[] b,int w,int h,bool washed){lock(typeof(Core)){loose=washed;try{return Scan(b,w,h);}finally{loose=false;}}}
  static Box[] Scan(byte[] b,int w,int h){
   var result=new List<Box>();if(w<100||h<100||b.Length!=w*h*4)return result.ToArray();
   for(int y=60;y<h-80;y+=2){
    for(int x=120;x<w-5;x++){
     if(!RedAt(b,(y*w+x)*4))continue;int start=x;
     while(x<w&&RedAt(b,(y*w+x)*4))x++;
     int rw=x-start;if(rw<9||rw>55)continue;
     bool seen=false;foreach(var r in result)if(Math.Abs(r.Y-y)<24&&Math.Abs(r.X+r.W-start)<12)seen=true;
     if(seen)continue;
     int anchor=(y*w+start-5)*4;
     if(b[anchor]>Dark||b[anchor+1]>Dark||b[anchor+2]>Dark)continue;
     // The title text can cross this row: step over short breaks (glyphs, up to 22 sampled px) and stop at a
     // long one (the window edge). Stopping at the first glyph used to keep only the last word ("Commando").
     // The window's edge is a column unlike the bar over the bar's whole height (its border and the black line inside it);
     // glyphs cover only part of it. Since 1.3.5 the title glyphs are as tall as the close button, so a glyph's vertical stroke
     // (the ㅣ of 기) covered every row too and cut the title there: an edge is a column with nothing brighter than the bar
     // (the window's black line); a glyph is brighter. Without this stop the walk ran on into a dark inventory panel left of the window, whose
     // colour is within the bar's tolerance (4K frames sampled at 2048 make the edge only ~3 px wide).
     int rh=0;while(rh<40&&y+rh<h&&RedAt(b,((y+rh)*w+start+1)*4))rh++; /* left side of the button: its middle has the white X */
     int left=start-5,gap=0;
     for(int xx=start-5;xx>0;xx--){if(Similar(b,(y*w+xx)*4,anchor)){left=xx;gap=0;continue;}
      bool edge=rh>=4;for(int yy=y+1;edge&&yy<y+rh-1;yy++){int q=(yy*w+xx)*4;if(Similar(b,q,anchor)||b[q]+b[q+1]+b[q+2]>b[anchor]+b[anchor+1]+b[anchor+2]+30)edge=false;}if(edge)break;
      if(++gap>22)break;}
     left--;
     int width=start-left-8;if(width<180||width>w*0.85)continue;
     int top=Math.Max(0,y-3),height=Math.Min(32,h-top);
     result.Add(new Box(left+3,top,width,height));
     if(result.Count>=6)return result.ToArray();
    }
   }
   return result.ToArray();
  }
 }
 // What an item is worth to carry out: flea fee and money in hand, roubles per grid slot and a loot grade.
 // Armour materials (tarkov.dev armorMaterials, 2026-12): Wear = destructibility (how fast hits eat durability), Repair = the
 // middle of min/max repair degradation (max durability lost per repair). Ranked best first by Wear + Repair, both lower = better.
 public static class Armor {
  public sealed class Mat{public string Id;public double Wear,Repair;}
  public static readonly Mat[] Ranked={
   new Mat{Id="Aramid",Wear=0.1875,Repair=0.05},new Mat{Id="UHMWPE",Wear=0.3375,Repair=0.02},new Mat{Id="Titan",Wear=0.4125,Repair=0.08},new Mat{Id="Combined",Wear=0.375,Repair=0.125},
   new Mat{Id="Aluminium",Wear=0.45,Repair=0.08},new Mat{Id="ArmoredSteel",Wear=0.525,Repair=0.02},new Mat{Id="Ceramic",Wear=0.6,Repair=0.195},new Mat{Id="Glass",Wear=0.6,Repair=0.325}};
  public static int Rank(string id){for(int i=0;i<Ranked.Length;i++)if(Ranked[i].Id==id)return i;return -1;}
  // 1-2 S, 3-4 A, 5-6 B, 7 C, 8 D
  public static char Tier(int rank){return rank<0?'?':"SSAABBCD"[Math.Min(7,rank)];}
  public static string WearWord(double w){return w<=0.25?"매우 느림":w<=0.4?"느림":w<=0.5?"보통":w<=0.55?"빠름":"매우 빠름";}
  // Five-step meters for the card (fuller = worse), the same cut-offs as the words.
  public static int WearLevel(double w){return w<=0.25?1:w<=0.4?2:w<=0.5?3:w<=0.55?4:5;}
  public static int RepairLevel(double r){return r<=0.03?1:r<=0.08?2:r<=0.13?3:r<=0.2?4:5;}
  public static string RepairWord(double r){return r<=0.03?"거의 없음":r<=0.08?"작음":r<=0.13?"보통":r<=0.2?"큼":"매우 큼";}
  // Armour worth keeping by protection: class 6 S (A when a trader sells it), class 5 A (B), class 4 C; 0 below.
  public static char ClassTier(int cls,bool buyable){return cls>=6?(buyable?'A':'S'):cls==5?(buyable?'B':'A'):cls==4?'C':'0';}
  // Backpacks: 40+ slots S, 30+ A when no trader sells one (a big bag you cannot just buy); 0 otherwise.
  public static char BagTier(int capacity,bool buyable){return buyable?'0':capacity>=40?'S':capacity>=30?'A':'0';}
  public static char Better(char a,char b){const string o="SABCD";int x=o.IndexOf(a),y=o.IndexOf(b);if(x<0)return b;if(y<0)return a;return x<=y?a:b;}
 }
 public static class Loot {
  // The game's listing fee (tarkov.dev fleaMarket sellOfferFeeRate = sellRequirementFeeRate = 0.05), for one item listed
  // at price: VO = base value, VR = asking price. shortcut: no Intelligence Center / Hideout Management discount.
  // discount: share of the fee taken off (Intelligence Center level 3 = 0.3, tarkov.dev hideout bonus RagfairCommission).
  public static double Fee(double basePrice,double price,double discount=0){
   if(basePrice<=0||price<=0)return 0;const double t=0.05;double po=Math.Log10(basePrice/price),pr=Math.Log10(price/basePrice);
   if(price<basePrice)po=Math.Pow(po,1.08);else pr=Math.Pow(pr,1.08);
   return Math.Round((basePrice*t*Math.Pow(4,po)+price*t*Math.Pow(4,pr))*(1-discount));
  }
  public const string IntelCenterId="5d484fdf654e7600691aadf8";
  // The fee discount from the hideout levels the player entered (shortcut: the Hideout Management skill is not known, so not counted).
  public static double Discount(IDictionary<string,int> levels){int l;return levels!=null&&levels.TryGetValue(IntelCenterId,out l)&&l>=3?0.3:0;}
  // Roubles in hand for listing at the lowest offer (0 when it cannot be listed or the fee eats it).
  public static double Net(Item i,double discount=0){if(i==null||i.Banned||!i.Price.HasValue||i.Price.Value<=0||(i.Offers.HasValue&&i.Offers.Value==0)||i.Base<=0)return 0;return Math.Max(0,i.Price.Value-Fee(i.Base,i.Price.Value,discount));}
  // What one item is worth to the player: the better of flea money in hand and the trader buy-back (0 = unknown).
  public static double Sell(Item i,double discount=0){return i==null?0:Math.Max(Net(i,discount),i.TraderPrice??0);}
  // Throwables are kept as emergency tools, not graded by their (often flea-banned) price.
  static readonly string Throwables=Catalog.CategoryKey("throwables");
  // Flashbangs (Zarya, M7290) are not "keep for emergencies": they are graded like any other loot.
  static readonly HashSet<string> Flashbangs=new HashSet<string>{"5a0c27731526d80618476ac4","619256e5f8af2c1a4e1f5d92"};
  public static bool Grenade(Item i){return i!=null&&i.Category==Throwables&&!Flashbangs.Contains(i.Id);}
  // Weapon handbook categories (leaf names): flea-banned weapons are still worth keeping.
  static readonly HashSet<string> Weapons=new HashSet<string>(new[]{"assault-rifles","assault-carbines","marksman-rifles","bolt-action-rifles","machine-guns","smgs","shotguns","handguns","grenade-launchers","melee-weapons","special-weapons"}.Select(Catalog.CategoryKey));
  public static bool Weapon(Item i){return i!=null&&i.Category!=null&&Weapons.Contains(i.Category);}
  // What the badge says for an item that is not ammo: grenade, "gear" (flea-banned weapon or key: keep it), "used"
  // (flea-banned but needed by a quest, the hideout, a barter or a craft), or "grade" (by money per slot; for flea-banned
  // items that is the trader buy-back, so a cheap one with no use reads as "버려도 됨").
  public static string Verdict(Item i,bool isKey,bool used){if(Grenade(i))return "grenade";if(i!=null&&i.Banned){if(isKey||Weapon(i))return "gear";if(used)return "used";}return "grade";}
  // Best of flea money in hand and the trader buy-back, per slot; 0 for ammo, grenades, stacks and unknown sizes (a slot holds many).
  public static double PerSlot(Item i,double discount=0){if(i==null||i.Ammo||Grenade(i)||i.Stack>1||i.Slots<=0)return 0;return Sell(i,discount)/i.Slots;}
  // S ≥ 60k, A ≥ 30k, B ≥ 15k, C ≥ 7k roubles per slot, else D (PvE prices, 2026-12: median ~10k).
  public static char Grade(double perSlot){return perSlot>=60000?'S':perSlot>=30000?'A':perSlot>=15000?'B':perSlot>=7000?'C':'D';}
  // Ammo packs get their own tier, not money per slot (that made every pack look like junk). First whether a trader sells the
  // round, then how good it is: class = penetration / 10 (armour classes), 6+ S, 5 A, 4 B, and a low-penetration round that hits
  // very hard (all pellets 150+, e.g. RIP, leg meta) A; class 3 or less C. A trader offer behind a quest or loyalty 3+ drops it one
  // tier, an open one at loyalty 1-2 two tiers (D at the bottom).
  public static bool HeavyHitter(Item i){return i!=null&&i.Pen<30&&i.Damage>=150;}
  // Penetration class first (pen 40 = class 4 for sure); a round 5+ past its class also gets through some of the next one.
  // The best rounds of a calibre are its end-game ammo that BSG balanced the calibre around: the top one moves up a tier,
  // the second half a tier. Rounds a trader sells openly at loyalty 1-2 are easy to restock (down a tier, loyalty 3 half).
  public static char AmmoTier(Item i,Offer o){int c=i.Pen/10;bool heavy=HeavyHitter(i);double s=c>=6?0:c==5?1:heavy?1:c==4?2:c==3?3:4;
   if(c<6&&!heavy&&i.Pen%10>=5)s-=0.5;if(i.CalCount>=3){if(i.CalRank==1)s-=1;else if(i.CalRank==2)s-=0.5;}
   if(o!=null&&o.Open)s+=o.Level<=2?1:o.Level==3?0.5:0;return "SABCD"[Math.Max(0,Math.Min(4,(int)Math.Round(s,MidpointRounding.AwayFromZero)))];}
  // Trader offers of a round: the open one with the lowest loyalty level, else the quest-locked one; done = completed quests.
  public sealed class Offer{public string Trader,Quest;public int Level;public bool Open;}
  public static Offer BestOffer(string buy,ICollection<string> done){
   Offer best=null;foreach(var part in (buy??"").Split(';')){var f=part.Split('|');if(f.Length<3||f[0].Length==0)continue;int lv;int.TryParse(f[1],out lv);
    var o=new Offer{Trader=f[0],Level=lv,Quest=f[2],Open=f[2].Length==0||(done!=null&&done.Contains(f[2]))};
    if(best==null||(o.Open&&!best.Open)||(o.Open==best.Open&&o.Level<best.Level))best=o;}
   return best;
  }
 }
}
