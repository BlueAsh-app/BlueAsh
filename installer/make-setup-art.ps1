# Pictures of the setup window (installer/skin.iss), at 100, 125, 150 and 200 %: installer/skin/<percent>-*.bmp
#   powershell -ExecutionPolicy Bypass -File installer/make-setup-art.ps1 -Mark <picture of installer/mark.py>
param([Parameter(Mandatory)][string]$Mark)
Add-Type -AssemblyName System.Drawing
$out=Join-Path $PSScriptRoot 'skin';New-Item -ItemType Directory -Force $out|Out-Null
$markPic=[Drawing.Image]::FromFile((Resolve-Path $Mark))
function Rgb($r,$g,$b,$a=255){[Drawing.Color]::FromArgb($a,$r,$g,$b)}
function Mix($a,$b,$t){[Drawing.Color]::FromArgb([int]($a.A+($b.A-$a.A)*$t),[int]($a.R+($b.R-$a.R)*$t),[int]($a.G+($b.G-$a.G)*$t),[int]($a.B+($b.B-$a.B)*$t))}
function Round($x,$y,$w,$h,$r){$p=New-Object Drawing.Drawing2D.GraphicsPath;$d=2*$r;$p.AddArc($x,$y,$d,$d,180,90);$p.AddArc($x+$w-$d,$y,$d,$d,270,90);$p.AddArc($x+$w-$d,$y+$h-$d,$d,$d,0,90);$p.AddArc($x,$y+$h-$d,$d,$d,90,90);$p.CloseFigure();$p}
# 32-bit bitmap with premultiplied alpha, what Windows' AlphaBlend takes (Inno's script cannot draw a PNG onto a canvas)
function Save-Bmp($b,$file){$w=$b.Width;$h=$b.Height;$d=$b.LockBits((New-Object Drawing.Rectangle 0,0,$w,$h),'ReadOnly',[Drawing.Imaging.PixelFormat]::Format32bppPArgb);$row=4*$w;$px=New-Object byte[] ($row*$h)
 for($y=0;$y -lt $h;$y++){[Runtime.InteropServices.Marshal]::Copy([IntPtr]($d.Scan0.ToInt64()+$y*$d.Stride),$px,($h-1-$y)*$row,$row)};$b.UnlockBits($d)
 $m=New-Object IO.MemoryStream;$n=New-Object IO.BinaryWriter $m;$n.Write([byte[]](66,77));$n.Write([int](54+$px.Length));$n.Write([int]0);$n.Write([int]54);$n.Write([int]40);$n.Write([int]$w);$n.Write([int]$h);$n.Write([int16]1);$n.Write([int16]32);foreach($v in 0,$px.Length,2835,2835,0,0){$n.Write([int]$v)};$n.Write($px);[IO.File]::WriteAllBytes($file,$m.ToArray())}
# one picture: drawn in 100 % coordinates at scale $k
function Pic($name,$w,$h,[scriptblock]$draw){$b=New-Object Drawing.Bitmap ([int]($w*$k)),([int]($h*$k)),([Drawing.Imaging.PixelFormat]::Format32bppArgb);$g=[Drawing.Graphics]::FromImage($b);$g.SmoothingMode='AntiAlias';$g.InterpolationMode='HighQualityBicubic';$g.PixelOffsetMode='HighQuality';$g.ScaleTransform($k,$k);& $draw $g;$g.Dispose();Save-Bmp $b "$out\$([int]($k*100))-$name.bmp";$b.Dispose()}
function Box($g,$x,$y,$w,$h,$r,$top,$bottom,$edge){$p=Round $x $y $w $h $r;$b=New-Object Drawing.Drawing2D.LinearGradientBrush (New-Object Drawing.PointF 0,($y-.5)),(New-Object Drawing.PointF 0,($y+$h+.5)),$top,$bottom;$g.FillPath($b,$p);$b.Dispose();$p.Dispose();if($edge.A){$p=Round ($x+.5) ($y+.5) ($w-1) ($h-1) ($r-.5);$n=New-Object Drawing.Pen $edge,1;$g.DrawPath($n,$p);$n.Dispose();$p.Dispose()}}
function Glow($g,$cx,$cy,$rx,$ry,$c){$p=New-Object Drawing.Drawing2D.GraphicsPath;$p.AddEllipse($cx-$rx,$cy-$ry,2*$rx,2*$ry);$b=New-Object Drawing.Drawing2D.PathGradientBrush $p;$bl=New-Object Drawing.Drawing2D.ColorBlend 5;$bl.Positions=[single[]](0,.3,.55,.8,1);$bl.Colors=@((Rgb $c.R $c.G $c.B 0),(Rgb $c.R $c.G $c.B ([int]($c.A*.09))),(Rgb $c.R $c.G $c.B ([int]($c.A*.33))),(Rgb $c.R $c.G $c.B ([int]($c.A*.76))),$c);$b.InterpolationColors=$bl;$g.FillPath($b,$p);$b.Dispose();$p.Dispose()}
$bg=Rgb 8 16 38;$card=Rgb 14 26 58;$line=Rgb 34 54 102;$cobalt=Rgb 52 92 255;$none=Rgb 0 0 0 0
foreach($k in 1,1.25,1.5,2){
 Pic 'back' 760 480 {param($g) $g.Clear($bg);$g.SetClip((New-Object Drawing.RectangleF 0,0,320,480))
  Glow $g 150 214 170 200 (Rgb 52 92 255 120);Glow $g 40 480 220 170 (Rgb 38 70 210 70)
  $g.ResetClip();$b=New-Object Drawing.Drawing2D.LinearGradientBrush (New-Object Drawing.PointF 249,0),(New-Object Drawing.PointF 321,0),(Rgb 8 16 38 0),$bg;$g.FillRectangle($b,250,0,71,480);$b.Dispose()
  $g.DrawImage($markPic,-22,46,344,344)}
 Pic 'card-folder' 368 62 {param($g) Box $g 0 0 368 62 12 $card $card $line}
 Pic 'card-options' 368 158 {param($g) Box $g 0 0 368 158 12 $card $card $line;$n=New-Object Drawing.Pen (Rgb 34 54 102 150),1;foreach($y in 50.5,100.5){$g.DrawLine($n,16,$y,352,$y)};$n.Dispose()}
 for($i=0;$i -lt 6;$i++){ # 0..4 = the pointer coming over it, 5 = pressed
  $t=[Math]::Min($i,4)/4;$dn=$i -eq 5
  Pic "main$i" 368 48 {param($g) if($dn){Box $g 0 0 368 48 12 (Rgb 38 72 214) (Rgb 34 64 200) $none}else{Box $g 0 0 368 48 12 (Mix (Rgb 70 110 255) (Rgb 98 134 255) $t) (Mix (Rgb 44 82 246) (Rgb 62 100 255) $t) (Rgb 150 178 255 ([int](70+70*$t)))}}
  Pic "side$i" 368 44 {param($g) $c=$(if($dn){Rgb 16 30 64}else{Mix (Rgb 20 35 74) (Rgb 30 50 100) $t});Box $g 0 0 368 44 12 $c $c (Mix $line (Rgb 70 100 180) $t)}
  Pic "small$i" 84 32 {param($g) $c=$(if($dn){Rgb 20 34 72}else{Mix (Rgb 26 44 90) (Rgb 38 62 122) $t});Box $g 0 0 84 32 9 $c $c (Mix (Rgb 44 68 124) (Rgb 82 114 200) $t)}
 }
 for($i=0;$i -lt 7;$i++){$t=$i/6;$e=1-[Math]::Pow(1-$t,2);Pic "switch$i" 44 24 {param($g) $c=Mix (Rgb 62 75 112) $cobalt $e;Box $g 0 0 44 24 12 $c $c $none;$s=New-Object Drawing.SolidBrush (Rgb 255 255 255);$g.FillEllipse($s,[single](3+20*$e),3,18,18);$s.Dispose()}}
 Pic 'track' 368 8 {param($g) Box $g 0 0 368 8 4 (Rgb 24 40 82) (Rgb 24 40 82) $none}
 Pic 'fill' 368 8 {param($g) $p=Round 0 0 368 8 4;$b=New-Object Drawing.Drawing2D.LinearGradientBrush (New-Object Drawing.PointF -1,0),(New-Object Drawing.PointF 369,0),(Rgb 44 82 246),(Rgb 122 168 255);$g.FillPath($b,$p);$b.Dispose();$p.Dispose()}
 Pic 'done' 64 64 {param($g) Glow $g 32 32 32 32 (Rgb 60 200 140 90);$s=New-Object Drawing.SolidBrush (Rgb 40 190 130);$g.FillEllipse($s,10,10,44,44);$s.Dispose();$n=New-Object Drawing.Pen (Rgb 255 255 255),3.6;$n.StartCap='Round';$n.EndCap='Round';$n.LineJoin='Round';$g.DrawLines($n,[Drawing.PointF[]]@((New-Object Drawing.PointF 22.5,32.5),(New-Object Drawing.PointF 29,39),(New-Object Drawing.PointF 42,25.5)));$n.Dispose()}
}
$markPic.Dispose();"{0} files, {1:n0} KB" -f @(Get-ChildItem $out).Count,((Get-ChildItem $out|Measure-Object Length -Sum).Sum/1KB)
