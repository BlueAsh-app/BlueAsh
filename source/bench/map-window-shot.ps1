param([string]$Out)
# The real map window off-screen (no quest or share data), to look at its frame, buttons and pickers.
. "$PSScriptRoot/../helper_test_load.ps1"
$m=New-Object ModePulse.MapWindow;$m.SetDetached($true)
$m.MapId='customs';$m.Canvas.LoadMap((Resolve-Path "$PSScriptRoot/../../data/maps/bigmap.jpg").Path)
[void]$m.Maps.Items.Add('Customs');$m.Maps.SelectedIndex=0
$m.StartPosition='Manual';$m.Location=New-Object Drawing.Point(-4000,0);$m.Size=New-Object Drawing.Size(1500,900);$m.Opacity=1;$m.Show();$m.Location=New-Object Drawing.Point(-4000,0)
for($i=0;$i -lt 20;$i++){[Windows.Forms.Application]::DoEvents();Start-Sleep -Milliseconds 30}
$b=New-Object Drawing.Bitmap($m.Width,$m.Height);$m.DrawToBitmap($b,(New-Object Drawing.Rectangle(0,0,$m.Width,$m.Height)));$b.Save($Out);$m.Dispose()
