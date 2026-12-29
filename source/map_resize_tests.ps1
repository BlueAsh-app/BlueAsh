# Resizing, full screen and zooming out of the map window (both over the game and detached), on the real MapWindow.
. "$PSScriptRoot/helper_test_load.ps1"
Add-Type -Namespace T2 -Name U -MemberDefinition '[DllImport("user32.dll")] public static extern System.IntPtr SendMessage(System.IntPtr h,int m,System.IntPtr w,System.IntPtr l);'
$fail=0;function Check($ok,$what){if($ok){"ok   $what"}else{"FAIL $what";$script:fail++}}
function Pump{[System.Windows.Forms.Application]::DoEvents()}
$flags=[Reflection.BindingFlags]'Instance,NonPublic'
function Call($o,$n,$v){$o.GetType().GetMethod($n,$flags).Invoke($o,[object[]]@($v.PSObject.BaseObject))}
function Hit($m,$x,$y){$p=$m.PointToScreen((New-Object Drawing.Point $x,$y));[int][T2.U]::SendMessage($m.Handle,0x84,[IntPtr]::Zero,[IntPtr](($p.Y -shl 16) -bor ($p.X -band 0xFFFF)))}
function Drag($m,$b){Call $m 'OnResizeBegin' ([EventArgs]::Empty);$m.Bounds=$b;Call $m 'OnResizeEnd' ([EventArgs]::Empty)}
# The "game" is a window off the screens, so the popup map never covers what the player is doing.
$game=New-Object System.Windows.Forms.Form;$game.FormBorderStyle='None';$game.ShowInTaskbar=$false;$game.StartPosition='Manual';$game.Bounds=New-Object Drawing.Rectangle -6000,0,1920,1080;[void]$game.Handle
$mon=[System.Windows.Forms.Screen]::PrimaryScreen.Bounds;$scr=$game.Bounds
$m=New-Object ModePulse.MapWindow;$script:saves=0;$m.add_BoundsSaved({$script:saves++})
$m.ShowOver($game.Handle);Pump
$first=$m.Bounds;Check ($m.Visible -and $m.TopMost) "popup shown, on top ($first)"
$w=$m.ClientSize.Width;$h=$m.ClientSize.Height
Check ((Hit $m 2 300) -eq 10 -and (Hit $m ($w-2) 300) -eq 11 -and (Hit $m 300 2) -eq 12 -and (Hit $m 300 ($h-2)) -eq 15) 'popup edges resize'
Check ((Hit $m 2 2) -eq 13 -and (Hit $m ($w-2) 2) -eq 14 -and (Hit $m 2 ($h-2)) -eq 16 -and (Hit $m ($w-2) ($h-2)) -eq 17 -and (Hit $m ($w-15) ($h-2)) -eq 17) 'popup corners resize'
Drag $m $first;Check ($saves -eq 0) 'a click without a move saves nothing'
$want=New-Object Drawing.Rectangle ($scr.X+60),($scr.Y+50),1000,640
Drag $m $want;Check ($m.PopupBounds -eq "$($want.X),$($want.Y),1000,640" -and $m.SavedBounds -eq '' -and $saves -eq 1) "popup size saved on its own ($($m.PopupBounds))"
$m.HideMap();$m.ShowOver($game.Handle);Pump;Check ($m.Bounds -eq $want) 'popup reopens at the saved size'
$m.SetFull($true);Pump;Check ($m.Bounds -eq $scr -and $m.Full) "full screen covers the screen ($($m.Bounds)) visible=$($m.Visible)"
Check ((Hit $m 2 300) -ne 10) 'no resize rim in full screen'
$m.HideMap();$m.ShowOver($game.Handle);Pump;Check ($m.Bounds -eq $scr) 'reopens in full screen'
$m.SetFull($false);Pump;Check ($m.Bounds -eq $want) 'leaving full screen restores the size'
Call $m 'OnKeyDown' (New-Object System.Windows.Forms.KeyEventArgs ([System.Windows.Forms.Keys]::F11));Check ($m.Full) 'F11 turns it on'
Call $m 'OnKeyDown' (New-Object System.Windows.Forms.KeyEventArgs ([System.Windows.Forms.Keys]::Escape));Check (-not $m.Visible) 'Esc still closes the popup map'
$m.SetFull($false);$m.PopupBounds='0,0,900,640';$m.ShowOver($game.Handle);Pump;Check ($m.Bounds -eq $first) 'a spot off the game is centred again'
$m.HideMap();$m.SetDetached($true);$m.SavedBounds="$($mon.X+40),$($mon.Y+30),900,640";$m.ShowOver([IntPtr]::Zero);Pump;$m.SetFull($true);Pump;Check ($m.Bounds -eq $mon) 'detached full screen'
Call $m 'OnKeyDown' (New-Object System.Windows.Forms.KeyEventArgs ([System.Windows.Forms.Keys]::Escape));Pump;Check ($m.Visible -and -not $m.Full -and $m.Width -eq 900) 'detached: Esc leaves full screen, window stays'
# Zoom: below "fit", stops there, and passes through exactly 1
$png=Join-Path ([IO.Path]::GetTempPath()) ('map-'+[Guid]::NewGuid().ToString('N')+'.png')
$bmp=New-Object Drawing.Bitmap 1600,900;$g=[Drawing.Graphics]::FromImage($bmp);$g.Clear([Drawing.Color]::SeaGreen);$g.Dispose();$bmp.Save($png);$bmp.Dispose()
$c=$m.Canvas;$c.LoadMap($png);$at=New-Object Drawing.Point ([int]($c.Width/2)),([int]($c.Height/2));$fitW=$c.MapRect.Width
1..12|ForEach-Object{$c.ZoomAt(1/1.2,$at)};Check ([Math]::Abs($c.Zoom-0.5) -lt 0.001 -and [Math]::Abs($c.MapRect.Width-$fitW/2) -le 2) "zooms out to half of fit ($fitW -> $($c.MapRect.Width) px)"
$c.LoadMap($png);Check ([Math]::Abs($c.Zoom-0.5) -lt 0.001) 'zoomed-out view kept for the next map'
$hit1=$false;1..6|ForEach-Object{$c.ZoomAt(1.2,$at);if($c.Zoom -eq 1){$hit1=$true}};Check $hit1 'passes through fit'
$c.LoadMap($png);Check ($c.Zoom -eq 1) 'zoomed-in view resets to fit'
$m.Dispose();Remove-Item -LiteralPath $png
# Settings survive a save and load; an older file without the new keys keeps the defaults
$cfg=Join-Path ([IO.Path]::GetTempPath()) ('cfg-'+[Guid]::NewGuid().ToString('N')+'.json')
$t=[ModePulse.MapWindow].Assembly.GetTypes()|Where-Object Name -eq 'CompanionConfig'
$k=$t::Load($cfg);$k.mapPopup='1,2,900,640';$k.mapFull=$true;$k.Save($cfg);$k=$t::Load($cfg);Check ($k.mapPopup -eq '1,2,900,640' -and $k.mapFull) 'settings saved and loaded'
[IO.File]::WriteAllText($cfg,'{"mapKey":77}');$k=$t::Load($cfg);Check ($k.mapPopup -eq '' -and -not $k.mapFull -and $k.mapKey -eq 77) 'older settings file still loads';Remove-Item -LiteralPath $cfg
if($fail){"FAIL: $fail";exit 1}else{'PASS: map resize, full screen, zoom out'}
