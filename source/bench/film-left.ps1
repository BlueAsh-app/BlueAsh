param([string]$Root)
# Made-up leftovers for the film (sparse files: they look large and take no space). Only inside $Root.
Add-Type @"
using System;using System.IO;using System.Runtime.InteropServices;using Microsoft.Win32.SafeHandles;
public static class Sp{[DllImport("kernel32.dll")]static extern bool DeviceIoControl(SafeFileHandle h,uint c,IntPtr i,int n,IntPtr o,int m,out int r,IntPtr v);
public static void Make(string f,double gb){Directory.CreateDirectory(Path.GetDirectoryName(f));using(var s=new FileStream(f,FileMode.Create)){int r;DeviceIoControl(s.SafeFileHandle,0x900C4,IntPtr.Zero,0,IntPtr.Zero,0,out r,IntPtr.Zero);s.SetLength((long)(gb*1073741824));}File.SetLastWriteTime(f,DateTime.Now.AddDays(-120));}}
"@
$c="$Root\steamapps\common";foreach($e in @(('Frostline Legends',61.4,.004),('Neon Drift 2',23.7,.0009),('Iron Harbor',12.2,.0021),('Skybreak Arena',7.6,0))){[Sp]::Make("$c\$($e[0])\Content\pak0.pak",$e[1]);if($e[2]){[Sp]::Make("$c\$($e[0])\Saves\slot1.sav",$e[2])}}
[Sp]::Make("$Root\steamapps\shadercache\999001\a.foz",5.9);[Sp]::Make("$Root\steamapps\workshop\content\999001\m.bin",8.4)
foreach($n in 'FrostlineLegends','NeonDrift','IronHarbor'){[Sp]::Make("$Root\local\$n\Saved\Logs\a.log",.6);[Sp]::Make("$Root\local\$n\Saved\Config\a.ini",.00001)}
