param([string]$In,[string]$Kofi)
# Captures of site-shots.sh (<In>\<lang>\*.png) to the site's pictures (<Kofi>\<lang>, English at the top): 1160 px wide.
Add-Type -AssemblyName System.Drawing
foreach($d in Get-ChildItem $In -Directory){$to=if($d.Name -eq 'en'){$Kofi}else{Join-Path $Kofi $d.Name}
 foreach($f in Get-ChildItem $d.FullName -Filter *.png){$s=[Drawing.Image]::FromFile($f.FullName);$h=[int]($s.Height*1160/$s.Width);$b=New-Object Drawing.Bitmap 1160,$h,([Drawing.Imaging.PixelFormat]::Format24bppRgb);$g=[Drawing.Graphics]::FromImage($b)
  $g.InterpolationMode='HighQualityBicubic';$g.PixelOffsetMode='HighQuality';$a=New-Object Drawing.Imaging.ImageAttributes;$a.SetWrapMode('TileFlipXY');$g.DrawImage($s,(New-Object Drawing.Rectangle 0,0,1160,$h),0,0,$s.Width,$s.Height,'Pixel',$a)
  $b.Save((Join-Path $to $f.Name));$g.Dispose();$b.Dispose();$s.Dispose()}
 "$($d.Name) done"}
