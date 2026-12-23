param([string]$Dir,[string]$Out,[int]$Cols=2,[int]$W=960)
# Contact sheet of every png in a folder.
Add-Type -AssemblyName System.Drawing
$f=@(Get-ChildItem $Dir -Filter *.png|Sort-Object Name);$H=[int]($W*780/1160);$rows=[Math]::Ceiling($f.Count/$Cols)
$b=New-Object Drawing.Bitmap ($Cols*($W+8)),($rows*($H+22));$g=[Drawing.Graphics]::FromImage($b);$g.InterpolationMode='HighQualityBicubic';$ft=New-Object Drawing.Font 'Segoe UI',10
for($i=0;$i -lt $f.Count;$i++){$m=[Drawing.Image]::FromFile($f[$i].FullName);$x=($i%$Cols)*($W+8);$y=[Math]::Floor($i/$Cols)*($H+22);$g.DrawImage($m,[int]$x,[int]($y+18),$W,$H);$g.DrawString($f[$i].Name,$ft,[Drawing.Brushes]::Yellow,[single]$x,[single]$y);$m.Dispose()}
$b.Save($Out,[Drawing.Imaging.ImageFormat]::Jpeg)
