param([string]$Raw,[int]$Cell,[string]$Names,[string]$Out,[string]$Sheet='')
# Cut each picture to its painted pixels, scale it to a 184 px longer side and centre it in 192x192. -Sheet: all of them on the panel's colour.
$ErrorActionPreference='Stop';Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing @'
using System;using System.Drawing;using System.Drawing.Imaging;using System.Runtime.InteropServices;
public static class Cut{public static Rectangle Ink(Bitmap b,Rectangle a){var d=b.LockBits(a,ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);int w=a.Width*4;var p=new byte[w*a.Height];for(int y=0;y<a.Height;y++)Marshal.Copy(IntPtr.Add(d.Scan0,y*d.Stride),p,y*w,w);b.UnlockBits(d);
 int l=a.Width,r=-1,t=a.Height,m=-1;for(int y=0;y<a.Height;y++)for(int x=0;x<a.Width;x++)if(p[y*w+x*4+3]>60){l=Math.Min(l,x);r=Math.Max(r,x);t=Math.Min(t,y);m=Math.Max(m,y);}return Rectangle.FromLTRB(a.X+l,a.Y+t,a.X+r+1,a.Y+m+1);}}
'@
$all=New-Object Drawing.Bitmap $Raw;$list=$Names.Split(',')
for($i=0;$i -lt $list.Count;$i++){$ink=[Cut]::Ink($all,(New-Object Drawing.Rectangle(($i*$Cell),0,$Cell,$all.Height)));$k=184/[Math]::Max($ink.Width,$ink.Height);$w=$ink.Width*$k;$h=$ink.Height*$k
 $b=New-Object Drawing.Bitmap(192,192);$g=[Drawing.Graphics]::FromImage($b);$g.InterpolationMode='HighQualityBicubic';$g.PixelOffsetMode='HighQuality'
 $g.DrawImage($all,(New-Object Drawing.RectangleF((96-$w/2),(96-$h/2),$w,$h)),(New-Object Drawing.RectangleF($ink.X,$ink.Y,$ink.Width,$ink.Height)),'Pixel');$g.Dispose();$b.Save((Join-Path (Resolve-Path $Out) "$($list[$i]).png"));$b.Dispose()}
if($Sheet){$n=$list.Count;$b=New-Object Drawing.Bitmap(($n*150),260);$g=[Drawing.Graphics]::FromImage($b);$g.Clear([Drawing.Color]::FromArgb(20,35,74));$g.InterpolationMode='HighQualityBicubic';for($i=0;$i -lt $n;$i++){$p=[Drawing.Image]::FromFile((Join-Path (Resolve-Path $Out) "$($list[$i]).png"));$g.DrawImage($p,($i*150+8),10,134,134);$g.DrawImage($p,($i*150+55),183,40,40);$p.Dispose()};$g.Dispose();$b.Save($Sheet);$b.Dispose()}
$all.Dispose()
