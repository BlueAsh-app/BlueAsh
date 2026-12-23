# Lists app pictures that caught the classic Windows frame (a light bar along the top): powershell -File frame-check.ps1 -Dir <folder>
param([string]$Dir)
Add-Type -AssemblyName System.Drawing
$n=0;$bad=0
Get-ChildItem $Dir -Recurse -Filter *.png | ForEach-Object {
  $b=[Drawing.Bitmap]::FromFile($_.FullName);$n++;$light=0
  foreach($f in 0.3,0.5,0.7){foreach($y in 2,6,10){$p=$b.GetPixel([int]($b.Width*$f),$y);if($p.GetBrightness() -gt 0.5){$light++}}}
  $b.Dispose();if($light -ge 6){$bad++;"FRAME $($_.FullName.Substring($Dir.Length))"}
}
"$bad of $n"
