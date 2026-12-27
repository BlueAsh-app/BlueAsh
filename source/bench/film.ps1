param(
[string]$Exe,[string]$Steps,[string]$Out,[double]$Scale=2.6,[int]$Fps=60)
# Films the test build (FILM=1) at 60 frames a second behind every other window and plays a pointer on it: Out.mp4 and Out.track.json (where the pointer was).
# Steps: JSON list in design units of the window (1160x780): {"cmd":88} main button, {"page":424} page button, {"wait":ms}, {"move":[x,y],"ms":600}, {"click":1}, {"drag":[x,y],"ms":900}, {"wheel":-120}, {"mark":"name"}, {"rec":1} starts filming.
Add-Type -ReferencedAssemblies System.Web.Extensions @"
using System;using System.Text;using System.Collections.Generic;using System.Diagnostics;using System.Threading;using System.Runtime.InteropServices;
public static class Film{
[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern IntPtr FindWindow(string c,string n);
[DllImport("user32.dll",CharSet=CharSet.Unicode)]static extern IntPtr FindWindowEx(IntPtr p,IntPtr a,string c,string n);
[DllImport("user32.dll")]static extern IntPtr GetDlgItem(IntPtr h,int id);
[DllImport("user32.dll")]public static extern bool SetWindowPos(IntPtr h,IntPtr a,int x,int y,int w,int g,uint f);
[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
[DllImport("user32.dll",CharSet=CharSet.Unicode)]static extern bool SetProp(IntPtr h,string n,IntPtr v);
[DllImport("user32.dll")]static extern IntPtr ChildWindowFromPointEx(IntPtr p,POINT q,uint f);
[DllImport("user32.dll")]static extern int MapWindowPoints(IntPtr a,IntPtr b,ref POINT q,int n);
[DllImport("user32.dll")]static extern bool GetWindowRect(IntPtr h,out RECT r);
[DllImport("user32.dll")]public static extern bool SetProcessDPIAware();
[DllImport("user32.dll")]public static extern bool InvalidateRect(IntPtr h,IntPtr r,bool e);
[DllImport("winmm.dll")]public static extern uint timeBeginPeriod(uint m);
public struct POINT{public int X,Y;}public struct RECT{public int L,T,R,B;}
public static Stopwatch clock=new Stopwatch();public static double k;public static IntPtr top;static double px=580,py=700;static bool down;static IntPtr held,over;
public static List<string> track=new List<string>(),marks=new List<string>();
public static double Now(){return clock.Elapsed.TotalMilliseconds;}
static void Note(){track.Add(string.Format(System.Globalization.CultureInfo.InvariantCulture,"[{0:0.0},{1:0.0},{2:0.0},{3}]",Now(),px,py,down?1:0));}
static IntPtr At(ref POINT q){var h=top;for(;;){var c=ChildWindowFromPointEx(h,q,3);if(c==IntPtr.Zero||c==h)break;MapWindowPoints(h,c,ref q,1);h=c;}return h;}
static void Send(uint m,int w){var q=new POINT{X=(int)(px*k),Y=(int)(py*k)};var s=q;MapWindowPoints(top,IntPtr.Zero,ref s,1);SetProp(top,"FilmX",(IntPtr)s.X);SetProp(top,"FilmY",(IntPtr)s.Y);IntPtr h;if(held!=IntPtr.Zero){h=held;MapWindowPoints(top,h,ref q,1);}else h=At(ref q);
 if(h!=over){if(over!=IntPtr.Zero&&held==IntPtr.Zero)PostMessage(over,0x2A3,IntPtr.Zero,IntPtr.Zero);over=h;}
 if(m==0x201)held=h;PostMessage(h,m,(IntPtr)w,m==0x20A?(IntPtr)((s.Y<<16)|(s.X&0xffff)):(IntPtr)((q.Y<<16)|(q.X&0xffff)));if(m==0x202)held=IntPtr.Zero;}
public static void Move(double x,double y,double ms,bool drag){double x0=px,y0=py,t0=Now();if(drag){down=true;Send(0x201,1);Note();}for(;;){double t=ms<=0?1:Math.Min(1,(Now()-t0)/ms),e=t<.5?4*t*t*t:1-Math.Pow(-2*t+2,3)/2;double bow=Math.Sin(Math.PI*e)*.03*(drag?0:1);px=x0+(x-x0)*e-(y-y0)*bow;py=y0+(y-y0)*e+(x-x0)*bow;Send(0x200,down?1:0);Note();if(t>=1)break;Thread.Sleep(7);}if(drag){down=false;Send(0x202,0);Note();}}
public static void Click(){down=true;Note();Send(0x201,1);Thread.Sleep(90);down=false;Note();Send(0x202,0);}
public static void Wheel(int d){int n=Math.Abs(d)/40;for(int i=0;i<n;i++){Send(0x20A,(d>0?40:-40)<<16);Thread.Sleep(16);}}
public static void Cmd(int id){PostMessage(top,0x111,(IntPtr)id,GetDlgItem(top,id));}
public static void Page(int id){IntPtr c=IntPtr.Zero,t=IntPtr.Zero;while((t=FindWindowEx(top,t,null,null))!=IntPtr.Zero)if(GetDlgItem(t,id)!=IntPtr.Zero)c=t;PostMessage(c,0x111,(IntPtr)id,GetDlgItem(c,id));}
public static IntPtr Child(string c){return FindWindowEx(top,IntPtr.Zero,c,null);}public static IntPtr Item(IntPtr h,int id){return GetDlgItem(h,id);}
public static double Width(){RECT r;GetWindowRect(top,out r);return r.R-r.L;}
public static double offset=-1;
public static Process Record(string exe,string args){var p=new Process();p.StartInfo=new ProcessStartInfo(exe,args){UseShellExecute=false,RedirectStandardInput=true,RedirectStandardOutput=true,CreateNoWindow=true};
 p.OutputDataReceived+=(o,e)=>{if(e.Data==null)return;if(e.Data.StartsWith("out_time_us=")){long v;if(long.TryParse(e.Data.Substring(12),out v)&&v>0&&offset<0){offset=Now()-v/1000.0;}}};p.Start();p.BeginOutputReadLine();return p;}
}
"@
[void][Film]::SetProcessDPIAware();[void][Film]::timeBeginPeriod(1);$env:BLUEASH_TT_SCALE="$Scale";$key='HKCU:\Software\ModeSwitch';$old=(Get-ItemProperty $key).UpdateChannel;Set-ItemProperty $key UpdateChannel ''  # this session's own copy of the registry: no developer card in the picture
$ff=(Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\Gyan.FFmpeg*\ffmpeg-*\bin\ffmpeg.exe"|Select-Object -First 1).FullName
$p=Start-Process $Exe -PassThru;$rec=$null
try{$h=[IntPtr]::Zero;for($i=0;$i -lt 80 -and $h -eq [IntPtr]::Zero;$i++){Start-Sleep -Milliseconds 100;$h=[Film]::FindWindow("ModeSwitchTT",[NullString]::Value)}
 [Film]::top=$h;[void][Film]::SetWindowPos($h,[IntPtr]1,30,10,0,0,0x11);Start-Sleep -Milliseconds 2600;[Film]::k=[Film]::Width()/1160.0;[Film]::clock.Start()
 foreach($s in (Get-Content $Steps -Raw -Encoding UTF8|ConvertFrom-Json|ForEach-Object{$_})){
  if($s.rec){$rec=[Film]::Record($ff,"-y -v error -progress pipe:1 -stats_period 0.03 -f lavfi -i gfxcapture=hwnd=$([long]$h):capture_cursor=0:max_framerate=$Fps -t 90 -fps_mode cfr -r $Fps -c:v hevc_nvenc -preset p4 -rc constqp -qp 14 -g 30 `"$Out.mp4`"");$until=[Film]::Now()+4000;while([Film]::offset -lt 0 -and -not $rec.HasExited -and [Film]::Now() -lt $until){[void][Film]::InvalidateRect($h,[IntPtr]::Zero,$false);Start-Sleep -Milliseconds 12}}
  elseif($s.child){$c=[IntPtr]::Zero;$c=[Film]::Child($s.child);[void][Film]::PostMessage($c,0x111,[IntPtr]$s.id,[Film]::Item($c,$s.id))}
  elseif($s.look){$w=[Film]::FindWindow($s.look,[NullString]::Value);[void][Film]::SetWindowPos($w,[IntPtr]1,60,20,0,0,0x11);$h=$w;"looking at $($s.look): $w"}
  elseif($s.type){$ed=[Film]::Item($h,$s.id);foreach($ch in $s.type.ToCharArray()){[void][Film]::PostMessage($ed,0x102,[IntPtr][int]$ch,[IntPtr]1);Start-Sleep -Milliseconds 55}}
  elseif($s.cmd){[Film]::Cmd($s.cmd)}elseif($s.page){[Film]::Page($s.page)}elseif($s.wait){Start-Sleep -Milliseconds $s.wait}
  elseif($s.move){[Film]::Move($s.move[0],$s.move[1],$(if($null -ne $s.ms){$s.ms}else{600}),$false)}elseif($s.drag){[Film]::Move($s.drag[0],$s.drag[1],$s.ms,$true)}elseif($s.click){[Film]::Click()}elseif($s.wheel){[Film]::Wheel($s.wheel)}
  elseif($s.mark){[Film]::marks.Add(('"{0}":{1}' -f $s.mark,[int]([Film]::Now())))}}
 if($rec){$rec.StandardInput.Write('q');for($i=0;$i -lt 200 -and -not $rec.WaitForExit(30);$i++){[void][Film]::InvalidateRect($h,[IntPtr]::Zero,$false)};if(-not $rec.HasExited){$rec.Kill()}}
 "{`"offset`":$([int][Film]::offset),`"marks`":{$([Film]::marks -join ',')},`"track`":[$([Film]::track -join ',')]}"|Set-Content "$Out.track.json" -Encoding ascii
 "k=$([Film]::k) offset=$([Film]::offset)"
}finally{[void][Film]::PostMessage([Film]::top,0x8000+177,[IntPtr]::Zero,[IntPtr]::Zero);if(-not $p.WaitForExit(5000)){$p.Kill()};Set-ItemProperty $key UpdateChannel $old}
