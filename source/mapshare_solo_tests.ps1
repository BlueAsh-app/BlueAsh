# Lines drawn alone (no room) are kept on this PC until erased (map-share-solo.json beside map-share.json), and Undo takes the last one back.
. "$PSScriptRoot/helper_test_load.ps1"
$fail=0;function Check($ok,$what){if($ok){"ok   $what"}else{"FAIL $what";$script:fail++}}
$dir=Join-Path ([IO.Path]::GetTempPath()) ([Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory $dir|Out-Null
try{
 $f=Join-Path $dir 'map-share.json'
 $pts=[Collections.Generic.List[Drawing.PointF]]::new();$pts.Add([Drawing.PointF]::new(0.1,0.1));$pts.Add([Drawing.PointF]::new(0.3,0.4))
 $a=New-Object ModePulse.MapShareClient $f
 $null=$a.Add('customs','pen',$pts);$null=$a.Add('customs','arrow',$pts);$null=$a.Add('woods','pen',$pts)
 $b=New-Object ModePulse.MapShareClient $f
 Check ($b.Strokes.Count -eq 3) "kept after closing ($($b.Strokes.Count))"
 $b.Undo('customs')
 $c=New-Object ModePulse.MapShareClient $f
 Check ($c.Strokes.Count -eq 2 -and @($c.Strokes|?{$_.Kind -eq 'arrow'}).Count -eq 0) 'undo removes the last line on that map and is saved'
 $c.Clear('customs',$false)
 $d=New-Object ModePulse.MapShareClient $f
 Check ($d.Strokes.Count -eq 1 -and $d.Strokes[0].Map -eq 'woods') 'clearing one map keeps the others'
}finally{Remove-Item $dir -Recurse -Force}
if($fail){"FAIL: $fail";exit 1}else{'PASS: solo drawings kept'}
