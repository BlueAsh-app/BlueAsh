# Clicks the bell (87) or language (82) button of the test copy many times quickly and checks every frame of its popup:
# always full size, never a bright row before it is painted, and no window left behind. Off-screen.
param([string]$Exe,[string]$Shot)
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing @"
using System;using System.Text;using System.Drawing;using System.Drawing.Imaging;using System.Threading;using System.Runtime.InteropServices;
public static class P{
[DllImport("user32.dll")]public static extern IntPtr FindWindow(string c,string n);[DllImport("user32.dll")]public static extern bool SetWindowPos(IntPtr h,IntPtr a,int x,int y,int cx,int cy,uint f);
[DllImport("user32.dll")]public static extern IntPtr PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);[DllImport("user32.dll")]public static extern IntPtr GetDlgItem(IntPtr h,int id);
[DllImport("user32.dll")]static extern bool GetWindowRect(IntPtr h,out R r);[DllImport("user32.dll")]static extern bool GetLayeredWindowAttributes(IntPtr h,out uint k,out byte a,out uint f);
[DllImport("user32.dll")]static extern IntPtr GetWindowDC(IntPtr h);[DllImport("user32.dll")]static extern int ReleaseDC(IntPtr h,IntPtr d);[DllImport("gdi32.dll")]static extern bool BitBlt(IntPtr d,int x,int y,int w,int g,IntPtr s,int a,int b,int r);
[DllImport("user32.dll")]public static extern bool SetProcessDPIAware();struct R{public int L,T,Rr,B;}
static string N(string c){return c;}
public static string Run(IntPtr top,string cls,int id,int clicks,int gap,string shot){
 var s=new StringBuilder();int frames=0,sizes=0,white=0,lw=0,lh=0,steps=0;int last=-1;double maxStep=0;var sw=System.Diagnostics.Stopwatch.StartNew();
 for(int c=0;c<clicks;c++){PostMessage(top,0x111,(IntPtr)id,GetDlgItem(top,id));long end=sw.ElapsedMilliseconds+gap;
  while(sw.ElapsedMilliseconds<end){var h=FindWindow(cls,null);if(h==IntPtr.Zero){last=-1;Thread.Sleep(4);continue;}R r;uint k,f;byte a;if(!GetWindowRect(h,out r)||!GetLayeredWindowAttributes(h,out k,out a,out f)){continue;}
   int w=r.Rr-r.L,g=r.B-r.T;if(w<=0)continue;frames++;if(lw!=0&&(w!=lw||g!=lh))sizes++;lw=w;lh=g;if(last>=0&&a!=last){steps++;maxStep=Math.Max(maxStep,Math.Abs(a-last));}last=a;
   if(a>0){using(var b=new Bitmap(w,g)){using(var q=Graphics.FromImage(b)){var d=q.GetHdc();var src=GetWindowDC(h);BitBlt(d,0,0,w,g,src,0,0,0xCC0020);ReleaseDC(h,src);q.ReleaseHdc(d);}
     for(int y=2;y<g-2;y+=2){int n=0;for(int x=4;x<w-4;x+=8){var p=b.GetPixel(x,y);if(p.R>235&&p.G>235&&p.B>235)n++;}if(n>w/8*0.8){white++;break;}}
     if(a==255&&shot!=null){b.Save(shot,ImageFormat.Png);shot=null;}}}
   Thread.Sleep(3);}}
 Thread.Sleep(600);return cls+" clicks "+clicks+" every "+gap+" ms: frames "+frames+", size changes "+sizes+", white rows "+white+", fade steps "+steps+", largest step "+maxStep+", open after "+(FindWindow(cls,null)!=IntPtr.Zero);}
}
"@
[P]::SetProcessDPIAware()|Out-Null;$p=Start-Process $Exe -PassThru;$h=[IntPtr]::Zero
for($i=0;$i -lt 60 -and $h -eq [IntPtr]::Zero;$i++){Start-Sleep -Milliseconds 100;$h=[P]::FindWindow("ModeSwitchTT",[NullString]::Value)}
[P]::SetWindowPos($h,[IntPtr]::Zero,-4000,0,0,0,0x15)|Out-Null;Start-Sleep -Milliseconds 2500
foreach($t in @('BlueAshMaintenance',87),@('BlueAshLanguage',82)){foreach($g in 60,140,500){[P]::Run($h,$t[0],$t[1],8,$g,"$Shot-$($t[1]).png")}}
[P]::PostMessage($h,0x8177,[IntPtr]::Zero,[IntPtr]::Zero)|Out-Null;[P]::PostMessage($h,0x8000+177,[IntPtr]::Zero,[IntPtr]::Zero)|Out-Null
if(-not $p.WaitForExit(4000)){$p.Kill()}
