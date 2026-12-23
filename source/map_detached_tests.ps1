# Detached map (map settings "지도를 별도 창으로", user request 2026-12-10 for dual monitors): checks the real MapWindow
# from companion/BlueAshHelper.exe (loaded by helper_test_load.ps1, like the other helper tests) — it is not on top,
# shows in the taskbar, does not take the foreground, and reopens where it was last put (or over the game if that spot is gone).
. "$PSScriptRoot/helper_test_load.ps1"
Add-Type -Namespace T -Name U -MemberDefinition '[DllImport("user32.dll")] public static extern System.IntPtr GetForegroundWindow();'
$fail=0;function Check($ok,$what){if($ok){"ok   $what"}else{"FAIL $what";$script:fail++}}
$m=New-Object ModePulse.MapWindow
$m.SetDetached($true)
Check (-not $m.TopMost) 'not top-most'
Check $m.ShowInTaskbar 'in the taskbar'
$a=[System.Windows.Forms.Screen]::PrimaryScreen.WorkingArea
$m.SavedBounds="$($a.X+40),$($a.Y+30),900,640"
$front=[T.U]::GetForegroundWindow()
$m.ShowOver([IntPtr]::Zero);[System.Windows.Forms.Application]::DoEvents()
Check ($m.Visible) 'shown'
Check ([T.U]::GetForegroundWindow() -eq $front) 'foreground unchanged'
Check ($m.Bounds.X -eq $a.X+40 -and $m.Bounds.Width -eq 900 -and $m.Bounds.Height -eq 640) "saved spot used ($($m.Bounds))"
$m.HideMap()
$m.SavedBounds='-90000,-90000,900,640'
$m.ShowOver([IntPtr]::Zero);[System.Windows.Forms.Application]::DoEvents()
Check ($m.Bounds.X -gt -10000) "unplugged-monitor spot ignored ($($m.Bounds))"
$m.HideMap();$m.SetDetached($false)
# Tray > 지도 열기 fills the list while the window is still hidden: the 퀘스트/열쇠 tabs must be placed all the same.
$k=New-Object ModePulse.KeyPanel;$k.Size=New-Object System.Drawing.Size 320,700
$k.SetQuests((New-Object 'System.Collections.Generic.List[ModePulse.KeyPanel+QuestRow]'),$true,$true)
$tabs=$k.GetType().GetField('tabs',[System.Reflection.BindingFlags]'NonPublic,Instance').GetValue($k)
Check ($tabs.Left -gt 0 -and $tabs.Width -gt 250 -and $tabs.Height -lt 80) "tabs placed while hidden ($($tabs.Bounds))"
$k.Dispose()
Check ($m.TopMost -and -not $m.ShowInTaskbar) 'overlay mode restored'
$m.Dispose()
$ini='{"keyBindings":[{"keyName":"MakeScreenshot","variants":[{"keyCode":["Print"]},{"keyCode":["M"]}]}]}'
Check ([ModePulse.EftControl]::HasScreenshotKey($ini,77)) 'map key found in MakeScreenshot'
Check (-not [ModePulse.EftControl]::HasScreenshotKey($ini.Replace('"M"','"N"'),77)) 'missing map key noticed'
Check ([ModePulse.EftControl]::OtherScreenshotKey($ini.Replace('"M"','"N"'),77) -eq 'N') 'player key in the second slot named'
Check ([ModePulse.EftControl]::OtherScreenshotKey($ini,77) -eq '') 'map key in the second slot is not "other"'
if($fail){"FAIL: $fail";exit 1}else{'PASS: detached map window'}
