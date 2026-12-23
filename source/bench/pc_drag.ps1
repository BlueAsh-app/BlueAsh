# Drags the opened PC of 내 PC 성능 체크 in the test build with posted mouse messages: turned, let go, and a part under the pointer.
param([string]$Exe,[string]$Out)
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;using System.Runtime.InteropServices;
public static class D{
[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern IntPtr FindWindow(string c,string t);
[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern IntPtr FindWindowEx(IntPtr p,IntPtr a,string c,string t);
[DllImport("user32.dll")]public static extern IntPtr GetDlgItem(IntPtr h,int i);
[DllImport("user32.dll")]public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
[DllImport("user32.dll")]public static extern bool SetWindowPos(IntPtr h,IntPtr a,int x,int y,int w,int g,uint f);
[DllImport("user32.dll")]public static extern bool GetClientRect(IntPtr h,out R r);
[DllImport("user32.dll")]public static extern bool PrintWindow(IntPtr h,IntPtr d,uint f);
[DllImport("user32.dll")]public static extern bool SetProcessDPIAware();
public struct R{public int L,T,Rt,B;}}
"@
[D]::SetProcessDPIAware()|Out-Null;[void](New-Item -ItemType Directory -Force $Out);$p=Start-Process $Exe -PassThru
$h=[IntPtr]::Zero;for($i=0;$i -lt 60 -and $h -eq [IntPtr]::Zero;$i++){Start-Sleep -Milliseconds 100;$h=[D]::FindWindow('ModeSwitchTT',[NullString]::Value)}
[D]::SetWindowPos($h,[IntPtr]::Zero,-4000,0,0,0,0x15)|Out-Null;Start-Sleep 2
[D]::PostMessage($h,0x111,[IntPtr]88,[D]::GetDlgItem($h,88))|Out-Null;Start-Sleep 1
$c=[IntPtr]::Zero;$t=[IntPtr]::Zero;while(($t=[D]::FindWindowEx($h,$t,[NullString]::Value,[NullString]::Value)) -ne [IntPtr]::Zero){if([D]::GetDlgItem($t,404) -ne [IntPtr]::Zero){$c=$t}}
$r=New-Object D+R;[D]::GetClientRect($c,[ref]$r)|Out-Null;$w=$r.Rt;$g=$r.B
function Send($m,$x,$y,$k=0){[D]::PostMessage($c,$m,[IntPtr]$k,[IntPtr](([int]($y*$g) -shl 16) -bor [int]($x*$w)))|Out-Null;Start-Sleep -Milliseconds 30}
function Shot($n){$b=New-Object Drawing.Bitmap $w,$g;$q=[Drawing.Graphics]::FromImage($b);$d=$q.GetHdc();[D]::PrintWindow($c,$d,0)|Out-Null;$q.ReleaseHdc($d);$b.Save("$Out\$n.png");$q.Dispose();$b.Dispose()}
Shot 'd-card';Start-Sleep 4;Shot 'd-card2'
[D]::PostMessage($c,0x111,[IntPtr]404,[D]::GetDlgItem($c,404))|Out-Null;Start-Sleep -Milliseconds 5500
Shot 'd0-open';Start-Sleep 5;Shot 'd1-turning';Send 0x201 .2 .5 1;for($i=0;$i -lt 12;$i++){Send 0x200 (.2+$i*.012) (.5+$i*.01) 1};Shot 'd2-dragged';Send 0x202 .34 .62;Start-Sleep -Milliseconds 700;Shot 'd3-swing'
Send 0x200 .75 .2;Start-Sleep -Milliseconds 1800;Shot 'd4-row'
$cpu=$p.TotalProcessorTime.TotalMilliseconds;Start-Sleep 3;$p.Refresh();"idle CPU over 3 s: $([Math]::Round($p.TotalProcessorTime.TotalMilliseconds-$cpu)) ms, memory $([Math]::Round($p.PrivateMemorySize64/1MB)) MB"
[D]::PostMessage($h,0x8000+177,[IntPtr]::Zero,[IntPtr]::Zero)|Out-Null;if(-not $p.WaitForExit(4000)){$p.Kill();'killed'}else{"exit $($p.ExitCode)"}
