param([string]$Repo,[string]$W)
$ErrorActionPreference='Stop'
$env:LOCALAPPDATA=Join-Path $W 'local';[void][IO.Directory]::CreateDirectory($env:LOCALAPPDATA)
$u=Join-Path $W 'updater';[void][IO.Directory]::CreateDirectory($u);Copy-Item "$Repo\updater\*.ps1" $u -Force
$t=[IO.File]::ReadAllText("$u\Update.ps1").Replace("FindWindow('ModeSwitch'","FindWindow('ModeSwitchTT'").Replace('Local\ModeSwitch-Updater','Local\ModeSwitchTT-Updater');[IO.File]::WriteAllText("$u\Update.ps1",$t,(New-Object Text.UTF8Encoding($true)))
Add-Type -TypeDefinition 'using System;using System.Runtime.InteropServices;public static class N{[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern IntPtr FindWindow(string c,string t);[DllImport("user32.dll")]public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);[DllImport("user32.dll")]public static extern uint GetWindowThreadProcessId(IntPtr h,out uint p);}'
Add-Type -Name ModeSwitchVis -Namespace U -MemberDefinition '[DllImport("user32.dll")]public static extern bool IsWindowVisible(IntPtr h);'
function Win{[N]::FindWindow('ModeSwitchTT',[NullString]::Value)}
function PidOf($h){$x=[uint32]0;[void][N]::GetWindowThreadProcessId($h,[ref]$x);$x}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip=Join-Path $W 'new.zip';if(Test-Path $zip){[IO.File]::Delete($zip)};$z=[IO.Compression.ZipFile]::Open($zip,'Create');[void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($z,"$Repo\source\bench\BlueAsh-tt.exe",'BlueAsh/BlueAsh.exe');$z.Dispose()
$newHash=(Get-FileHash "$Repo\source\bench\BlueAsh-tt.exe").Hash
foreach($case in 'normal','locked','quit','killed'){
 $d=Join-Path $W ("i-$case");[void][IO.Directory]::CreateDirectory($d);$exe="$d\BlueAsh.exe";Copy-Item "$Repo\source\bench\BlueAsh-tt.exe" $exe -Force
 $fs=[IO.File]::Open($exe,'Append');$fs.WriteByte(1);$fs.Dispose() # the "old" exe differs by one byte
 $p=Start-Process $exe -ArgumentList '--tray' -PassThru;for($i=0;$i -lt 60 -and (Win) -eq [IntPtr]::Zero;$i++){Start-Sleep -Milliseconds 250};$h=Win
 $lock=$null;if($case -eq 'locked'){$lock=[IO.File]::Open($exe,'Open','Read',([IO.FileShare]'Read,Delete'))}
 $sw=[Diagnostics.Stopwatch]::StartNew()
 $r=Start-Process powershell.exe -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$u\Update.ps1`" -ParentId $($p.Id) -Window $h -Install `"$d`" -CurrentVersion 2.38.0 -Mode zip -Zip `"$zip`"" -WindowStyle Hidden -PassThru;$null=$r.Handle
 if($case -in 'quit','killed'){for($i=0;$i -lt 200;$i++){Start-Sleep -Milliseconds 100;$n=Win;if($n -ne [IntPtr]::Zero -and (PidOf $n) -ne $p.Id){Start-Sleep -Milliseconds 700;$q=PidOf $n;if($case -eq 'quit'){[void][N]::PostMessage($n,32945,[IntPtr]::Zero,[IntPtr]::Zero)}else{Stop-Process -Id $q -Force};break}}}
 [void]$r.WaitForExit(60000);if($lock){$lock.Dispose()}
 $pf=[IO.File]::ReadAllText("$env:LOCALAPPDATA\BlueAsh\update-progress.txt");$state=($pf -split "`n")[0..1] -join ' '
 $ok=(Get-FileHash $exe).Hash -eq $newHash;$w2=Win
 "$case : $state | new exe=$ok running=$($w2 -ne [IntPtr]::Zero) visible=$([U.ModeSwitchVis]::IsWindowVisible($w2)) files=$((Get-ChildItem $d -Force).Name -join ',') $([int]$sw.Elapsed.TotalSeconds)s"
 if($w2 -ne [IntPtr]::Zero){[void][N]::PostMessage($w2,32945,[IntPtr]::Zero,[IntPtr]::Zero);for($i=0;$i -lt 40 -and (Win) -ne [IntPtr]::Zero;$i++){Start-Sleep -Milliseconds 200}}
}
