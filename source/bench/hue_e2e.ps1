param($exe)
# Real NVIDIA driver: game mode with hue 10, back to normal mode, and every hue the driver reports on the way.
# Expected after the switch back: 10 -> 1 -> 0 (one step beside, then the value) and the same step again 3 s later.
Add-Type -TypeDefinition @'
using System;using System.Collections.Generic;using System.Runtime.InteropServices;using System.Threading;
public static class H{
[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern IntPtr FindWindow(string c,string t);
[DllImport("user32.dll")]public static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
[DllImport("nvapi64.dll",EntryPoint="nvapi_QueryInterface",CallingConvention=CallingConvention.Cdecl)]static extern IntPtr Q(uint id);
[UnmanagedFunctionPointer(CallingConvention.Cdecl)]delegate int Init();
[UnmanagedFunctionPointer(CallingConvention.Cdecl)]delegate int Open([MarshalAs(UnmanagedType.LPStr)]string n,out IntPtr h);
[UnmanagedFunctionPointer(CallingConvention.Cdecl)]delegate int Get(IntPtr h,uint o,uint[] i);
[UnmanagedFunctionPointer(CallingConvention.Cdecl)]delegate int Set(IntPtr h,uint o,uint v);
static object D(uint id,Type t){return Marshal.GetDelegateForFunctionPointer(Q(id),t);}
static IntPtr disp;static Get hue,dvc;
public static void Start(string dev){((Init)D(0x0150E828,typeof(Init)))();((Open)D(0x35C29134,typeof(Open)))(dev,out disp);hue=(Get)D(0x95B64341,typeof(Get));dvc=(Get)D(0x0E45002D,typeof(Get));}
public static uint Hue(){var i=new uint[]{12|(1u<<16),0,0};hue(disp,0,i);return i[1];}
public static uint Dvc(){var i=new uint[]{20|(1u<<16),0,0,0,0};dvc(disp,0,i);return i[1];}
public static void Reset(uint v){((Set)D(0xF5A0F22C,typeof(Set)))(disp,0,v);}
public static string Trace(int ms){var s=new List<string>();string last="";var w=System.Diagnostics.Stopwatch.StartNew();while(w.ElapsedMilliseconds<ms){string n="hue "+Hue()+" / vibrance "+Dvc();if(n!=last){s.Add(w.ElapsedMilliseconds+" ms: "+n);last=n;}}return string.Join("\n",s);}}
'@
if(Get-Process TslGame,EscapeFromTarkov -ErrorAction SilentlyContinue){'game running';exit 1}
Add-Type -AssemblyName System.Windows.Forms
$reg='HKCU:\Software\ModeSwitch';$old=Get-ItemProperty $reg
[H]::Start([System.Windows.Forms.Screen]::PrimaryScreen.DeviceName);$h0=[H]::Hue()
Set-ItemProperty $reg Browser 'firefox.exe'
Set-ItemProperty $reg ProfilesV2 '1,100,100,100,100,100,100,100,100,100,100,50,0,1,155,10,100,100,100,100,100,100,155,155,55,10,1,121,10,100,100,100,90,90,90,121,121,60,0,1,155,15,100,100,100,100,100,100,155,155,55,10,1'
try{
 $p=Start-Process $exe -ArgumentList '--tray' -PassThru;$null=$p.Handle
 for($i=0;$i -lt 80;$i++){$h=[H]::FindWindow('ModeSwitchTT',[NullString]::Value);if($h -ne [IntPtr]::Zero){break};Start-Sleep -Milliseconds 150};Start-Sleep 1
 [void][H]::PostMessage($h,0x111,[IntPtr]2,[IntPtr]::Zero);'-- game mode';[H]::Trace(1500)
 [void][H]::PostMessage($h,0x111,[IntPtr]1,[IntPtr]::Zero);'-- normal mode';[H]::Trace(4500)
 [void][H]::PostMessage($h,32945,[IntPtr]::Zero,[IntPtr]::Zero);[void]$p.WaitForExit(15000);"-- closed (exit $($p.ExitCode)), hue $([H]::Hue()) vibrance $([H]::Dvc())"
}finally{if($p -and !$p.HasExited){$p.Kill()};if([H]::Hue() -ne $h0){[H]::Reset($h0);'hue put back by the test'}
 foreach($n in 'Browser','ProfilesV2'){if($null -ne $old.$n){Set-ItemProperty $reg $n $old.$n}else{Remove-ItemProperty $reg $n}}}
