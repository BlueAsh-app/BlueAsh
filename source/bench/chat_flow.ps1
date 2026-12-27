param([string]$Exe,[string]$Out,[string]$Lang="ko",[switch]$Bell)
# Drives the conversation window of the test copy (BLUEASH_TT_CHAT = a thread file; BLUEASH_TT_SENDFAIL = sending fails):
# scroll to the top, type, Enter, wait; one picture per step. Nothing is sent anywhere by a test copy.
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;using System.Runtime.InteropServices;
public static class C{
[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern IntPtr FindWindow(string c,string n);
[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern IntPtr FindWindowEx(IntPtr p,IntPtr a,string c,string n);
[DllImport("user32.dll")]public static extern bool SetWindowPos(IntPtr h,IntPtr a,int x,int y,int cx,int cy,uint f);
[DllImport("user32.dll")]public static extern bool PrintWindow(IntPtr h,IntPtr dc,uint f);
[DllImport("user32.dll")]public static extern bool GetWindowRect(IntPtr h,out R r);
[DllImport("user32.dll")]public static extern bool SetProcessDPIAware();
[DllImport("user32.dll")]public static extern IntPtr PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
[DllImport("user32.dll",CharSet=CharSet.Unicode)]public static extern IntPtr SendMessage(IntPtr h,uint m,IntPtr w,string l);
[DllImport("user32.dll",CharSet=CharSet.Unicode,EntryPoint="SendMessageW")]public static extern IntPtr GetText(IntPtr h,uint m,IntPtr w,System.Text.StringBuilder l);
[DllImport("user32.dll")]public static extern IntPtr GetDlgItem(IntPtr h,int id);
[DllImport("user32.dll")]public static extern IntPtr GetWindow(IntPtr h,uint c);
[DllImport("user32.dll")]public static extern bool ShowWindow(IntPtr h,int c);
[DllImport("user32.dll")]public static extern bool IsWindowVisible(IntPtr h);
public struct R{public int L,T,R_,B;}}
"@
[C]::SetProcessDPIAware()|Out-Null
$key='HKCU:\Software\ModeSwitch';$old=Get-ItemProperty $key;Set-ItemProperty $key Language $Lang
New-Item -ItemType Directory -Force $Out|Out-Null
function Shot($h,$n){$r=New-Object C+R;[C]::GetWindowRect($h,[ref]$r)|Out-Null;$b=New-Object Drawing.Bitmap ($r.R_-$r.L),($r.B-$r.T);$g=[Drawing.Graphics]::FromImage($b);$dc=$g.GetHdc();[C]::PrintWindow($h,$dc,0)|Out-Null;$g.ReleaseHdc($dc);$b.Save("$Out\$n.png");$g.Dispose();$b.Dispose()}
$p=Start-Process $Exe -PassThru
try{
$h=[IntPtr]::Zero;for($i=0;$i -lt 60 -and $h -eq [IntPtr]::Zero;$i++){Start-Sleep -Milliseconds 100;$h=[C]::FindWindow("ModeSwitchTT",[NullString]::Value)}
[C]::SetWindowPos($h,[IntPtr]::Zero,-4000,0,0,0,0x15)|Out-Null;Start-Sleep -Milliseconds 2500
if($Bell){[C]::PostMessage($h,0x111,[IntPtr]87,[C]::GetDlgItem($h,87))|Out-Null;Start-Sleep -Milliseconds 900;$m=[C]::FindWindow("BlueAshMaintenance",[NullString]::Value);if($m -ne [IntPtr]::Zero){Shot $m bell;$q=New-Object C+R;[C]::GetWindowRect($m,[ref]$q)|Out-Null;[C]::PostMessage($m,0x202,[IntPtr]::Zero,[IntPtr]((($q.B-$q.T-53)*65536)+78))|Out-Null}else{"no bell"}}
else{[C]::PostMessage($h,0x111,[IntPtr]74,[C]::GetDlgItem($h,74))|Out-Null;Start-Sleep -Milliseconds 900;Shot $h form;$f=[C]::FindWindowEx($h,[IntPtr]::Zero,"BlueAshFeedback",[NullString]::Value);[C]::PostMessage($f,0x111,[IntPtr]249,[C]::GetDlgItem($f,249))|Out-Null} # the report page and its button
Start-Sleep -Milliseconds 1200;$page=[C]::FindWindow("BlueAshChat",[NullString]::Value);if($page -eq [IntPtr]::Zero){"no conversation window";return};Shot $page open
$edit=[C]::GetDlgItem($page,240)
for($i=0;$i -lt 12;$i++){[C]::PostMessage($page,0x20A,[IntPtr](120*65536),[IntPtr]::Zero)|Out-Null};Start-Sleep -Milliseconds 700;Shot $page top
[C]::SendMessage($edit,0xC,[IntPtr]::Zero,"Test message 1`r`nsecond line")|Out-Null;[C]::PostMessage($edit,0x102,[IntPtr]13,[IntPtr]1)|Out-Null;Start-Sleep -Milliseconds 1200;Shot $page sent
$s=New-Object Text.StringBuilder 400;[C]::GetText($edit,0xD,[IntPtr]400,$s)|Out-Null;"box after Enter: ["+$s.ToString().Replace("`r`n","|")+"]"
# fold into the tab, a picture of both, and out again: the text typed before must still be there
[C]::SendMessage($edit,0xC,[IntPtr]::Zero,"draft")|Out-Null;$tab=[C]::FindWindowEx($h,[IntPtr]::Zero,"BlueAshChatTab",[NullString]::Value);Shot $h main_open
[C]::PostMessage($tab,0x202,[IntPtr]::Zero,[IntPtr]0)|Out-Null;Start-Sleep -Milliseconds 90;$q=New-Object C+R;[C]::GetWindowRect($page,[ref]$q)|Out-Null;$x1=$q.L;Start-Sleep -Milliseconds 700;"folded: visible="+[C]::IsWindowVisible($page)+" moved="+($x1-($q.L))
Shot $h main_folded;[C]::PostMessage($tab,0x202,[IntPtr]::Zero,[IntPtr]0)|Out-Null;Start-Sleep -Milliseconds 700;$s=New-Object Text.StringBuilder 400;[C]::GetText($edit,0xD,[IntPtr]400,$s)|Out-Null
$m=New-Object C+R;[C]::GetWindowRect($h,[ref]$m)|Out-Null;[C]::GetWindowRect($page,[ref]$q)|Out-Null;"unfolded: visible="+[C]::IsWindowVisible($page)+" draft=["+$s+"] offset="+($q.L-$m.L)+","+($q.T-$m.T)
[C]::SetWindowPos($h,[IntPtr]::Zero,-4300,120,0,0,0x15)|Out-Null;Start-Sleep -Milliseconds 200;[C]::GetWindowRect($h,[ref]$m)|Out-Null;[C]::GetWindowRect($page,[ref]$q)|Out-Null;"after moving BlueAsh: offset="+($q.L-$m.L)+","+($q.T-$m.T)
# minimised and back (never activated): the docked talk returns in its place
[C]::ShowWindow($h,7)|Out-Null;Start-Sleep -Milliseconds 400;"minimised: talk visible="+[C]::IsWindowVisible($page);[C]::ShowWindow($h,4)|Out-Null;Start-Sleep -Milliseconds 500;[C]::GetWindowRect($h,[ref]$m)|Out-Null;[C]::GetWindowRect($page,[ref]$q)|Out-Null;"restored: talk visible="+[C]::IsWindowVisible($page)+" offset="+($q.L-$m.L)+","+($q.T-$m.T)
# folded and pressed again at once: turns round, no second start
[C]::PostMessage($tab,0x202,[IntPtr]::Zero,[IntPtr]0)|Out-Null;Start-Sleep -Milliseconds 60;[C]::PostMessage($tab,0x202,[IntPtr]::Zero,[IntPtr]0)|Out-Null;Start-Sleep -Milliseconds 500;[C]::GetWindowRect($page,[ref]$q)|Out-Null;"pressed twice: talk visible="+[C]::IsWindowVisible($page)+" offset="+($q.L-$m.L)+","+($q.T-$m.T)
# BlueAsh to the tray takes the docked talk along; back again it is folded; taken off, it stays without BlueAsh
[C]::ShowWindow($h,0)|Out-Null;Start-Sleep -Milliseconds 300;"BlueAsh hidden: talk visible="+[C]::IsWindowVisible($page);[C]::ShowWindow($h,8)|Out-Null;Start-Sleep -Milliseconds 300
[C]::PostMessage($tab,0x202,[IntPtr]::Zero,[IntPtr]0)|Out-Null;Start-Sleep -Milliseconds 500;$k=($m.R_-$m.L)/1160.0;[C]::PostMessage($page,0x202,[IntPtr]::Zero,[IntPtr]([int](32*$k)*65536+[int](374*$k)))|Out-Null;Start-Sleep -Milliseconds 600
[C]::ShowWindow($h,0)|Out-Null;Start-Sleep -Milliseconds 300;"taken off, BlueAsh hidden: talk visible="+[C]::IsWindowVisible($page)+" owner="+[C]::GetWindow($page,4);Shot $page off
[C]::ShowWindow($h,8)|Out-Null;[C]::PostMessage($page,0x202,[IntPtr]::Zero,[IntPtr]([int](32*$k)*65536+[int](410*$k)))|Out-Null;Start-Sleep -Milliseconds 500;"X: talk visible="+[C]::IsWindowVisible($page)
[C]::PostMessage($h,0x8000+177,[IntPtr]::Zero,[IntPtr]::Zero)|Out-Null;$p.WaitForExit(4000)|Out-Null;if($p.HasExited){"exit "+$p.ExitCode}else{"killed";$p.Kill()}
}finally{if(-not $p.HasExited){$p.Kill()};Set-ItemProperty $key Language $old.Language}
