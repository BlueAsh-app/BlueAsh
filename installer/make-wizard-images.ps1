# Makes the installer's two pictures in BlueAsh's look (navy, cobalt glow, the mark):
#   installer/wizard.png       the tall picture on the first and last pages (164x314 at 100 %, made at 2.5x for 250 % DPI)
#   installer/wizard-small.png the small mark at the top right of the other pages (55x55 at 100 %, made at 2.5x)
# Run: powershell -ExecutionPolicy Bypass -File installer/make-wizard-images.ps1
Add-Type -AssemblyName System.Drawing
$root=Split-Path $PSScriptRoot -Parent
$mark=[Drawing.Image]::FromFile((Join-Path $root 'source\assets\blueash\blueash-symbol-1024.png'))
function Glow($g,$cx,$cy,$r,$a){$p=New-Object Drawing.Drawing2D.GraphicsPath;$p.AddEllipse($cx-$r,$cy-$r,2*$r,2*$r);$b=New-Object Drawing.Drawing2D.PathGradientBrush $p
 $b.CenterColor=[Drawing.Color]::FromArgb($a,52,92,255);$b.SurroundColors=@([Drawing.Color]::FromArgb(0,52,92,255));$g.FillPath($b,$p);$b.Dispose();$p.Dispose()}
function Picture($w,$h,$markSize,$markY,$file,[scriptblock]$glows,$top=@(13,22,44)){
 $bmp=New-Object Drawing.Bitmap $w,$h;$g=[Drawing.Graphics]::FromImage($bmp);$g.SmoothingMode='AntiAlias';$g.InterpolationMode='HighQualityBicubic'
 $bg=New-Object Drawing.Drawing2D.LinearGradientBrush (New-Object Drawing.Point 0,0),(New-Object Drawing.Point 0,$h),([Drawing.Color]::FromArgb($top[0],$top[1],$top[2])),([Drawing.Color]::FromArgb(7,12,27))
 $g.FillRectangle($bg,0,0,$w,$h);& $glows $g
 $g.DrawImage($mark,[int](($w-$markSize)/2),[int]$markY,$markSize,$markSize)
 $bmp.Save((Join-Path $PSScriptRoot $file),[Drawing.Imaging.ImageFormat]::Png);$g.Dispose();$bmp.Dispose()}
$k=2.5
Picture ([int](164*$k)) ([int](314*$k)) ([int](96*$k)) ([int](96*$k)) 'wizard.png' {param($g) Glow $g (82*$k) (144*$k) (120*$k) 110; Glow $g (150*$k) (20*$k) (90*$k) 50; Glow $g (10*$k) (300*$k) (80*$k) 40}
Picture ([int](55*$k)) ([int](55*$k)) ([int](40*$k)) ([int](7.5*$k)) 'wizard-small.png' {param($g) Glow $g (27.5*$k) (27.5*$k) (27*$k) 70} @(7,12,27) # flat window colour (WizardBackColor): no visible box
$mark.Dispose()
