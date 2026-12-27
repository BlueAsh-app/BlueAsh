param([string]$New)
# Swap this PC's BlueAsh.exe: refuse while a game runs, ask the running app to quit, back up, copy, start via explorer (real registry).
if(Get-Process TslGame,EscapeFromTarkov -ErrorAction SilentlyContinue){"game running - not swapping";exit 1}
Add-Type @"
using System;using System.Runtime.InteropServices;
public static class Q{[DllImport("user32.dll")]public static extern IntPtr FindWindow(string c,string n);
[DllImport("user32.dll")]public static extern IntPtr PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);}
"@
$dst="C:\Users\서기원\Desktop\ModePulse\BlueAsh.exe"
$h=[Q]::FindWindow("ModeSwitch",[NullString]::Value)
if($h -ne [IntPtr]::Zero){[Q]::PostMessage($h,0x8000+177,[IntPtr]::Zero,[IntPtr]::Zero)|Out-Null}
for($i=0;$i -lt 40;$i++){if(-not (Get-Process BlueAsh -ErrorAction SilentlyContinue | Where-Object {$_.Path -eq $dst})){break};Start-Sleep -Milliseconds 250}
if(Get-Process BlueAsh -ErrorAction SilentlyContinue | Where-Object {$_.Path -eq $dst}){"still running";exit 1}
Copy-Item $dst "C:\Users\서기원\Desktop\ModePulse\source\bench\BlueAsh-before-swap-$(Get-Date -Format yyyyMMdd-HHmm).exe" -Force
# The closing app (Path reads empty while it is elevated) or a virus scan can hold the file a moment longer: wait, and never claim a swap that did not happen.
$done=$false;for($i=0;$i -lt 60 -and -not $done;$i++){try{Copy-Item $New $dst -Force -ErrorAction Stop;$done=$true}catch{Start-Sleep -Milliseconds 500}}
if(-not $done){Start-Process explorer.exe $dst;"NOT swapped: the file stayed in use";exit 1}
Start-Process explorer.exe $dst
Start-Sleep 4
if(Get-Process BlueAsh -ErrorAction SilentlyContinue){"swapped and running"}else{"swapped, not running"}
