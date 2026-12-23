param([string]$Exe,[string]$Out,[string]$Pages="",[string]$Lang="",[switch]$Release,[switch]$Screen)
# Opens the test copy off-screen and captures many pages in one run: -Pages "name=41;42,name2=88" (command ids in order; c300:200 clicks that design point, w500 waits, name@Class captures a popup). -Screen copies what the window really shows instead of asking it to paint again (tears and leftovers are visible only so).
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;using System.Runtime.InteropServices;
public static class W{
[DllImport("user32.dll")]public static extern IntPtr FindWindow(string c,string n);
[DllImport("user32.dll")]public static extern bool SetWindowPos(IntPtr h,IntPtr a,int x,int y,int cx,int cy,uint f);
[DllImport("user32.dll")]public static extern IntPtr GetWindowDC(IntPtr h);[DllImport("user32.dll")]public static extern int ReleaseDC(IntPtr h,IntPtr d);[DllImport("gdi32.dll")]public static extern bool BitBlt(IntPtr d,int x,int y,int w,int g,IntPtr s,int a,int b,uint r);
[DllImport("user32.dll")]public static extern bool PrintWindow(IntPtr h,IntPtr dc,uint f);
[DllImport("user32.dll")]public static extern bool GetWindowRect(IntPtr h,out RECT r);
[DllImport("user32.dll")]public static extern bool SetProcessDPIAware();
[DllImport("user32.dll")]public static extern IntPtr PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
[DllImport("user32.dll")]public static extern IntPtr GetDlgItem(IntPtr h,int id);
[DllImport("user32.dll")]public static extern IntPtr FindWindowEx(IntPtr p,IntPtr a,string c,string n);
[DllImport("user32.dll")]public static extern bool IsWindowVisible(IntPtr h);
[DllImport("user32.dll")]public static extern IntPtr ChildWindowFromPointEx(IntPtr p,POINT q,uint f);
[DllImport("user32.dll")]public static extern int MapWindowPoints(IntPtr a,IntPtr b,ref POINT q,int n);
public static void Click(IntPtr top,int x,int y){var q=new POINT{X=x,Y=y};var h=top;for(;;){var c=ChildWindowFromPointEx(h,q,1);if(c==IntPtr.Zero||c==h)break;MapWindowPoints(h,c,ref q,1);h=c;}
 var l=(IntPtr)((q.Y<<16)|(q.X&0xffff));PostMessage(h,0x200,IntPtr.Zero,l);PostMessage(h,0x201,(IntPtr)1,l);PostMessage(h,0x202,IntPtr.Zero,l);}
public struct POINT{public int X,Y;}
public struct RECT{public int L,T,R,B;}}
"@
[W]::SetProcessDPIAware()|Out-Null
$key='HKCU:\Software\ModeSwitch';$old=Get-ItemProperty $key
if($Lang){Set-ItemProperty $key Language $Lang}
if($Release){Set-ItemProperty $key UpdateChannel ''}
New-Item -ItemType Directory -Force $Out|Out-Null
$p=Start-Process $Exe -PassThru
try{
$h=[IntPtr]::Zero;for($i=0;$i -lt 60 -and $h -eq [IntPtr]::Zero;$i++){Start-Sleep -Milliseconds 100;$h=[W]::FindWindow("ModeSwitchTT",[NullString]::Value)}
if($Screen){[W]::SetWindowPos($h,[IntPtr]1,60,60,0,0,0x11)|Out-Null}else{[W]::SetWindowPos($h,[IntPtr]::Zero,-4000,0,0,0,0x15)|Out-Null} # -Screen: behind every other window (Windows paints nothing off screen)
Start-Sleep -Milliseconds 2500
$r=New-Object W+RECT;[W]::GetWindowRect($h,[ref]$r)|Out-Null;$k=($r.R-$r.L)/1160.0
foreach($e in $Pages.Split(',')){$n,$ids=$e.Split('=');$n,$cls=$n.Split('@')
 foreach($id in $ids.Split(';')){ if($id -match '^w(\d+)$'){Start-Sleep -Milliseconds ([int]$Matches[1]);continue}
  if($id -match '^c(\d+):(\d+)$'){[W]::Click($h,[int]([int]$Matches[1]*$k),[int]([int]$Matches[2]*$k));Start-Sleep -Milliseconds 350;continue}
  if($id -match '^p(\d+)$'){$c=[IntPtr]::Zero;$t=[IntPtr]::Zero;while(($t=[W]::FindWindowEx($h,$t,[NullString]::Value,[NullString]::Value)) -ne [IntPtr]::Zero){if([W]::GetDlgItem($t,[int]$Matches[1]) -ne [IntPtr]::Zero){$c=$t}};[W]::PostMessage($c,0x111,[IntPtr][int]$Matches[1],[W]::GetDlgItem($c,[int]$Matches[1]))|Out-Null}
  else{[W]::PostMessage($h,0x111,[IntPtr][int]$id,[W]::GetDlgItem($h,[int]$id))|Out-Null}
  Start-Sleep -Milliseconds 300}
 Start-Sleep -Milliseconds 900
 $t=$h;if($cls){$t=[W]::FindWindow($cls,[NullString]::Value);if($t -eq [IntPtr]::Zero){"no window $cls";continue}}
 $r=New-Object W+RECT;[W]::GetWindowRect($t,[ref]$r)|Out-Null
 $b=New-Object Drawing.Bitmap ($r.R-$r.L),($r.B-$r.T);$g=[Drawing.Graphics]::FromImage($b);for($try=0;$try -lt 5;$try++){$dc=$g.GetHdc();if($Screen){$q=[W]::GetWindowDC($t);[W]::BitBlt($dc,0,0,$b.Width,$b.Height,$q,0,0,0xCC0020)|Out-Null;[W]::ReleaseDC($t,$q)|Out-Null}else{[W]::PrintWindow($t,$dc,0)|Out-Null};$g.ReleaseHdc($dc);if($cls -or ($b.GetPixel([int]($b.Width/2),4).GetBrightness() -lt 0.5)){break};Start-Sleep -Milliseconds 400} <# now and then Windows prints its classic frame over the page: take it again #>;$b.Save("$Out\$n.png");$g.Dispose();$b.Dispose()}
[W]::PostMessage($h,0x8000+177,[IntPtr]::Zero,[IntPtr]::Zero)|Out-Null
$p.WaitForExit(4000)|Out-Null;if(-not $p.HasExited){"killed";$p.Kill()}else{"exit "+$p.ExitCode}
}finally{Set-ItemProperty $key Language $old.Language;Set-ItemProperty $key UpdateChannel $old.UpdateChannel}
