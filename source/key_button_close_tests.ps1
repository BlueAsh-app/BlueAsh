$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
$root=Join-Path $repo 'price'
$probe=@'
using System;using System.Windows.Forms;
public class KeyButtonProbe:ModeSwitchPrice.KeyButton {
 public void MouseMessage(int msg){var m=Message.Create(Handle,msg,IntPtr.Zero,IntPtr.Zero);base.WndProc(ref m);}
}
'@
$work=Join-Path $PSScriptRoot ('.bundle/key-button-close-test-'+[Guid]::NewGuid().ToString('N'))
[void][IO.Directory]::CreateDirectory($work)
$probePath=Join-Path $work 'KeyButtonProbe.cs'
[IO.File]::WriteAllText($probePath,$probe)
# Compiled against the built helper (source/build-helper.ps1): PriceWindow.cs now also needs WebView2 and CompanionUI.
$helperExe=[IO.Path]::GetFullPath((Join-Path $repo 'companion/BlueAshHelper.exe'));Add-Type -AssemblyName System.Windows.Forms,System.Drawing;[void][Reflection.Assembly]::LoadFrom($helperExe)
# KeyButton.WndProc is protected: mouse messages go in through reflection (the old compiled probe class).
$wndProc=[ModeSwitchPrice.KeyButton].GetMethod('WndProc',[Reflection.BindingFlags]'NonPublic,Instance')
function Send-Mouse($b,[int]$msg){$a=[object[]]@([Windows.Forms.Message]::Create($b.Handle,$msg,[IntPtr]::Zero,[IntPtr]::Zero));[void]$wndProc.Invoke($b,$a)}
[ModeSwitchPrice.Language]::Code='ko'
function Assert($ok,$why){if(!$ok){throw $why}}
# The worker's close path (PriceApp.HideSlot): the price tag (with its linked quest/hideout tags) and the key button hide together.
$src=[IO.File]::ReadAllText((Join-Path $root 'PriceApp.cs'))
Assert ($src.Contains('void HideSlot(Slot s){s.Price.Hide();s.Key.Hide();s.Recipe.Hide();s.Shown=null;s.Covered=false;')) 'Worker hides price and key button together'
function Hide-Slot($s){$s.price.Hide();$s.key.Hide();$s.shown=$null;$s.covered=$false}
$script:zc=0
$keys=Join-Path $work 'my-keys.json'
$price=New-Object ModeSwitchPrice.PriceTag;$quest=New-Object ModeSwitchPrice.PriceTag;$hideout=New-Object ModeSwitchPrice.PriceTag;$key=New-Object ModeSwitchPrice.KeyButton
$price.Linked.Add($quest);$price.Linked.Add($hideout)
$slot=@{price=$price;quest=$quest;hide=$hideout;key=$key;shown=@{item='key'};covered=$false}
try{
 $price.ShowAt('price',[Drawing.Color]::White,-10000,-10000,16)
 $quest.ShowAt('quest',[Drawing.Color]::White,-10000,-10000,16)
 $hideout.ShowAt('hideout',[Drawing.Color]::White,-10000,-10000,16)
 $key.ShowFor($keys,'pve','test-key','test key',-10000,-10000,16)
 Assert ($key.Visible) 'Inspect explicitly shows the register button'
 Send-Mouse $key 0x200 # Hover before the inspect window closes.
 Hide-Slot $slot
 Send-Mouse $key 0x2A3 # WM_MOUSELEAVE can arrive after Hide.
 Assert (!$key.Visible) 'Closed inspect: delayed mouse-leave must not resurrect the key button'
 Assert (!$price.Visible -and !$quest.Visible -and !$hideout.Visible -and !$slot.shown) 'All inspect overlays close together'
 Send-Mouse $key 0x200;Send-Mouse $key 0x202
 Assert (!$key.Visible -and ![ModeSwitchPrice.MyKeys]::Has($keys,'pve','test-key')) 'Hidden mouse events neither show nor register a key'
 $draw=[ModeSwitchPrice.KeyButton].GetMethod('Draw',[Reflection.BindingFlags]'NonPublic,Instance')
 $draw.Invoke($key,@())
 Assert (!$key.Visible) 'A delayed redraw never shows a hidden button'
 $key.ShowFor($keys,'pve','test-key','test key',-10000,-10000,16)
 Assert ($key.Visible -and !$key.Registered) 'A newly opened inspect restores the button'
 Send-Mouse $key 0x200;Send-Mouse $key 0x202
 Assert ($key.Visible -and $key.Registered -and [ModeSwitchPrice.MyKeys]::Has($keys,'pve','test-key')) 'Visible button still registers a key'
 Send-Mouse $key 0x202
 Assert (!$key.Registered -and ![ModeSwitchPrice.MyKeys]::Has($keys,'pve','test-key')) 'Visible button still unregisters a key'
 Send-Mouse $key 0x200;$key.Hide();Send-Mouse $key 0x2A3
 $hot=[ModeSwitchPrice.KeyButton].GetField('hot',[Reflection.BindingFlags]'NonPublic,Instance')
 $tracking=[ModeSwitchPrice.KeyButton].GetField('tracking',[Reflection.BindingFlags]'NonPublic,Instance')
 Assert (!$key.Visible -and !$hot.GetValue($key) -and !$tracking.GetValue($key)) 'Hiding resets hover and mouse tracking'
 # Recipe card placement: on screen, never over the hovered tiles (below, above, left, right).
 $sc=New-Object Drawing.Rectangle(0,0,3840,2160)
 foreach($c in @(@(3000,200,900,600),@(3000,1900,900,600),@(3000,900,900,1500),@(300,900,900,1500))){$tl=New-Object Drawing.Rectangle($c[0],$c[1],90,44);$p=[ModeSwitchPrice.RecipeButton]::Place($tl,$c[2],$c[3],8,$sc);$r=New-Object Drawing.Rectangle($p.X,$p.Y,$c[2],$c[3]);Assert (-not $r.IntersectsWith($tl) -and $sc.Contains($r)) "Recipe card placement $($c -join ',')"}
 Write-Output 'PASS: inspect-close lifecycle, delayed/hidden mouse events, reopen, visible register/unregister, hover reset'
}finally{foreach($form in $price,$quest,$hideout,$key){$form.Dispose()}}
