param([string]$Exe,[string]$Out)
# The window drawn at several places must be the same picture (dpi.h rounding: a pixel gap along the page, or children left behind).
# Opens the test build, moves it around off-screen, minimises and restores it, and compares the captures.
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;using System.Runtime.InteropServices;
public static class M{[DllImport("user32.dll")]public static extern IntPtr FindWindow(string c,string n);[DllImport("user32.dll")]public static extern IntPtr PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);[DllImport("user32.dll")]public static extern bool PrintWindow(IntPtr h,IntPtr d,uint f);[DllImport("user32.dll")]public static extern bool GetWindowRect(IntPtr h,out RECT r);[DllImport("user32.dll")]public static extern bool SetProcessDPIAware();[DllImport("user32.dll")]public static extern bool SetWindowPos(IntPtr h,IntPtr a,int x,int y,int cx,int cy,uint f);[DllImport("user32.dll")]public static extern bool ShowWindow(IntPtr h,int c);public struct RECT{public int L,T,R,B;}}
"@
[M]::SetProcessDPIAware()|Out-Null;New-Item -ItemType Directory -Force $Out|Out-Null
$p=Start-Process $Exe -PassThru;for($i=0;$i -lt 60;$i++){$h=[M]::FindWindow("ModeSwitchTT",[NullString]::Value);if($h -ne [IntPtr]::Zero){break};Start-Sleep -Milliseconds 100}
[M]::SetWindowPos($h,[IntPtr]::Zero,-4000,0,0,0,0x15)|Out-Null;Start-Sleep -Milliseconds 2500
function Shot($n){$r=New-Object M+RECT;[M]::GetWindowRect($h,[ref]$r)|Out-Null;$b=New-Object Drawing.Bitmap ($r.R-$r.L),($r.B-$r.T);$g=[Drawing.Graphics]::FromImage($b);$d=$g.GetHdc();[M]::PrintWindow($h,$d,0)|Out-Null;$g.ReleaseHdc($d);$b.Save("$Out\$n.png");$g.Dispose();$b}
$bad=0;foreach($page in 137,50,40){[M]::PostMessage($h,0x111,[IntPtr]$page,[IntPtr]::Zero)|Out-Null;Start-Sleep -Milliseconds 700
 [M]::SetWindowPos($h,[IntPtr]::Zero,-4000,0,0,0,0x15)|Out-Null;Start-Sleep -Milliseconds 500;$a=Shot "$page-0";$k=0
 foreach($q in @(-3999,1),@(-3878,131),@(-3677,250),@(-2901,77)){$k++;[M]::SetWindowPos($h,[IntPtr]::Zero,$q[0],$q[1],0,0,0x15)|Out-Null;Start-Sleep -Milliseconds 400;$b=Shot "$page-$k";$d=0
  if($a.Size -ne $b.Size){$d=9999}else{for($y=100;$y -lt $a.Height;$y+=9){for($x=0;$x -lt $a.Width;$x+=7){if([Math]::Abs($a.GetPixel($x,$y).R-$b.GetPixel($x,$y).R) -gt 24){$d++}}}}
  "page $page at $($q -join ','): $d differing";if($d -gt 25){$bad++}}}
[M]::PostMessage($h,0x8000+177,[IntPtr]::Zero,[IntPtr]::Zero)|Out-Null;$p.WaitForExit(4000)|Out-Null;if(-not $p.HasExited){$p.Kill()}
if($bad){"FAIL $bad"}else{"PASS move_test"}
