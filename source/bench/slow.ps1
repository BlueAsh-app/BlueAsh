param([string]$Exe,[string]$Log,[string]$Only="")
# Where Windows optimisation keeps its window waiting: opens the test copy behind every other window, walks through the page and its tabs, and sums what bench/slow_mark.h wrote per step.
Add-Type @"
using System;using System.Runtime.InteropServices;
public static class S{
[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern IntPtr FindWindow(string c,string n);
[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern IntPtr FindWindowEx(IntPtr p,IntPtr a,string c,string n);
[DllImport("user32.dll")]public static extern IntPtr GetDlgItem(IntPtr h,int id);
[DllImport("user32.dll")]public static extern bool SetWindowPos(IntPtr h,IntPtr a,int x,int y,int cx,int cy,uint f);
[DllImport("user32.dll")]public static extern IntPtr PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
[DllImport("user32.dll")]public static extern IntPtr SendMessage(IntPtr h,uint m,IntPtr w,IntPtr l);}
"@
Set-Content $Log "" -Encoding ascii;$env:BLUEASH_SLOW_LOG=$Log
$p=Start-Process $Exe -PassThru
$h=[IntPtr]::Zero;for($i=0;$i -lt 60 -and $h -eq [IntPtr]::Zero;$i++){Start-Sleep -Milliseconds 100;$h=[S]::FindWindow("ModeSwitchTT",[NullString]::Value)}
[S]::SetWindowPos($h,[IntPtr]1,60,60,0,0,0x11)|Out-Null;Start-Sleep -Milliseconds 3000
$steps=New-Object Collections.ArrayList
function Step($n,$ms,[scriptblock]$do){$t=[Environment]::TickCount;& $do;Start-Sleep -Milliseconds $ms;[void]$steps.Add(@($n,$t,[Environment]::TickCount))}
Step 'open' 2500 {[S]::PostMessage($h,0x111,[IntPtr]88,[S]::GetDlgItem($h,88))|Out-Null}
$script:pg=[IntPtr]::Zero;$c=[IntPtr]::Zero;while(($c=[S]::FindWindowEx($h,$c,[NullString]::Value,[NullString]::Value)) -ne [IntPtr]::Zero){if([S]::GetDlgItem($c,420) -ne [IntPtr]::Zero){$pg=$c}}
Step 'idle' 2000 {}
if($Only -ne 'check'){foreach($tb in 1,2,3,4,5,0){Step "tab $tb" 1800 {[S]::PostMessage($pg,0x111,[IntPtr](420+$tb),[S]::GetDlgItem($pg,420+$tb))|Out-Null}
 if($tb -in 1,3,4){Step "wheel $tb" 900 {for($k=0;$k -lt 6;$k++){[S]::PostMessage($pg,0x20A,[IntPtr](-120*65536),[IntPtr]0)|Out-Null;Start-Sleep -Milliseconds 60}}}}}
Step 'check' 4000 {[S]::PostMessage($pg,0x111,[IntPtr]404,[S]::GetDlgItem($pg,404))|Out-Null}
Step 'close' 1500 {[S]::PostMessage($pg,0x111,[IntPtr]401,[S]::GetDlgItem($pg,401))|Out-Null}
if($Only -ne 'check'){Step 'switch' 3500 {[S]::PostMessage($pg,0x111,[IntPtr]414,[S]::GetDlgItem($pg,414))|Out-Null}
Step 'leave' 1200 {[S]::PostMessage($h,0x111,[IntPtr]41,[S]::GetDlgItem($h,41))|Out-Null}
Step 'back' 2000 {[S]::PostMessage($h,0x111,[IntPtr]88,[S]::GetDlgItem($h,88))|Out-Null}}
[S]::PostMessage($h,0x8000+177,[IntPtr]::Zero,[IntPtr]::Zero)|Out-Null;$p.WaitForExit(4000)|Out-Null;if(-not $p.HasExited){$p.Kill()}
$rows=Get-Content $Log|Where-Object{$_ -match '^(\d+)\s+(.+) (\S+)$'}|ForEach-Object{[pscustomobject]@{t=[long]$Matches[1];n=$Matches[2];ms=[double]$Matches[3]}}
foreach($s in $steps){$in=@($rows|Where-Object{$_.t -ge $s[1] -and $_.t -lt $s[2]});$m=@($in|Where-Object{$_.n -like 'msg*'});if(!$m.Count){"{0,-8} -" -f $s[0];continue}
 $sum=($m|Measure-Object ms -Sum).Sum;$max=($m|Measure-Object ms -Maximum).Maximum
 $why=($in|Where-Object{$_.n -notlike 'msg*' -and $_.n -notlike 'gap*'}|Group-Object n|ForEach-Object{$x=$_.Group|Measure-Object ms -Sum -Maximum;"$($_.Name) x$($_.Count) max $($x.Maximum)"}) -join '; '
 $top=($m|Sort-Object ms -Descending|Select-Object -First 3|ForEach-Object{"$($_.n)=$($_.ms)"}) -join ', '
 $g=@($in|Where-Object{$_.n -like 'gap-*'}|ForEach-Object ms|Sort-Object);if($g.Count){"{0,-8} frames {1,3}  every {2:n1} ms, 95 % under {3:n1}, longest {4:n1}, over 25 ms: {5}" -f $s[0],$g.Count,(($g|Measure-Object -Average).Average),$g[[int](.95*($g.Count-1))],$g[-1],@($g|Where-Object{$_ -gt 25}).Count}
 "{0,-8} pauses {1,3}  longest {2,6:n1}  total {3,6:n0} ms | {4} | {5}" -f $s[0],$m.Count,$max,$sum,$top,$why}
