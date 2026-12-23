param($exe)
Add-Type -TypeDefinition @'
using System;using System.Runtime.InteropServices;
public static class M{[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern IntPtr FindWindow(string c,string t);[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern IntPtr FindWindowEx(IntPtr p,IntPtr a,string c,string t);
[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern IntPtr SendMessage(IntPtr h,uint m,IntPtr w,IntPtr l);[DllImport("user32.dll",CharSet=CharSet.Unicode,EntryPoint="SendMessageW")]public static extern IntPtr SendText(IntPtr h,uint m,IntPtr w,string l);[DllImport("user32.dll")]public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);[DllImport("user32.dll")]public static extern IntPtr GetDlgItem(IntPtr h,int i);
[DllImport("user32.dll")]public static extern IntPtr GetDC(IntPtr h);[DllImport("user32.dll")]public static extern int ReleaseDC(IntPtr h,IntPtr d);[DllImport("gdi32.dll")]public static extern bool GetDeviceGammaRamp(IntPtr d,[Out]ushort[] r);[DllImport("gdi32.dll")]public static extern bool SetDeviceGammaRamp(IntPtr d,ushort[] r);
public static ushort[] Ramp(){var r=new ushort[768];var d=GetDC(IntPtr.Zero);GetDeviceGammaRamp(d,r);ReleaseDC(IntPtr.Zero,d);return r;}public static void Put(ushort[] r){var d=GetDC(IntPtr.Zero);SetDeviceGammaRamp(d,r);ReleaseDC(IntPtr.Zero,d);}
public static bool Same(ushort[] a,ushort[] b){for(int i=0;i<768;i++)if(Math.Abs(a[i]-b[i])>2)return false;return true;}}
'@
$reg='HKCU:\Software\ModeSwitch';$b0=(Get-ItemProperty $reg).Browser;Set-ItemProperty $reg Browser 'firefox.exe'
$mark="$env:LOCALAPPDATA\BlueAsh\normal-screen-test.bin";$env:BLUEASH_TT_GENERIC='1';$orig=[M]::Ramp()
function Go{$script:p=Start-Process $exe -ArgumentList '--tray' -PassThru;$null=$p.Handle;for($i=0;$i -lt 80;$i++){$script:h=[M]::FindWindow('ModeSwitchTT',[NullString]::Value);if($h -ne [IntPtr]::Zero){break};Start-Sleep -Milliseconds 150};Start-Sleep -Milliseconds 700}
function Cmd($i){[void][M]::SendMessage($h,0x111,[IntPtr]$i,[IntPtr]::Zero);Start-Sleep -Milliseconds 300}
function S($n){"{0,-46} screen={1} mark={2}" -f $n,$(if([M]::Same($orig,[M]::Ramp())){'original'}else{'changed'}),(Test-Path $mark)}
try{
 Go;S 'start';Cmd 2;S 'game mode';$p.Kill();[void]$p.WaitForExit(5000);S 'killed in game mode'
 Go;S 'started again';Cmd 2;S 'game mode';Cmd 1;S 'normal mode'
 Cmd 32;$pg=[M]::FindWindowEx($h,[IntPtr]::Zero,'ModeSwitchProfiles',[NullString]::Value);$e=[M]::GetDlgItem($pg,52);[void][M]::SendText($e,0xC,[IntPtr]::Zero,'1.60');Start-Sleep -Milliseconds 700;S "profile preview (page=$pg edit=$e)"
 Cmd 2;S 'shortcut to game mode during preview';Cmd 1;S 'back to normal'
 Cmd 2;[M]::Put($orig);S 'game mode, Windows reset the ramp';[void][M]::PostMessage($h,0x7E,[IntPtr]32,[IntPtr]::Zero);Start-Sleep -Milliseconds 2200;S 'after the display change';[void][M]::PostMessage($h,32945,[IntPtr]::Zero,[IntPtr]::Zero);[void]$p.WaitForExit(15000);S "updater close (exited=$($p.HasExited) code=$($p.ExitCode))"
}finally{if($p -and !$p.HasExited){$p.Kill()};[M]::Put($orig);Set-ItemProperty $reg Browser $b0;if(Test-Path $mark){'leftover mark'}}
