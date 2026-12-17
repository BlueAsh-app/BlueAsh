param([string]$Helper='', [string]$Maps=(Join-Path $PSScriptRoot '../maps'))
$ErrorActionPreference='Stop'
if(!$Helper){. (Join-Path $PSScriptRoot 'helper_test_load.ps1')}else{
 Add-Type -AssemblyName System.Windows.Forms,System.Drawing,System.Web.Extensions,System.Net.Http
 [void][Reflection.Assembly]::LoadFrom((Resolve-Path $Helper).Path)
}
# Exercise the actual screenshot queue without watching the user's files or opening a game.
$app=[Runtime.Serialization.FormatterServices]::GetUninitializedObject([ModePulse.CompanionApp])
$flags=[Reflection.BindingFlags]'Instance,NonPublic'
function Set-TestField($name,$value){$app.GetType().GetField($name,$flags).SetValue($app,$value)}
$cfg=New-Object ModePulse.CompanionConfig
$cfg.shotPos=$true;$cfg.shotDelete=$false
$window=New-Object ModePulse.MapWindow
$window.Canvas.MapImage=New-Object Drawing.Bitmap(800,600)
$markers=[IO.Path]::GetFullPath((Join-Path $Maps 'markers.json'))
Set-TestField config $cfg
Set-TestField map $window
Set-TestField markerShipped $markers
Set-TestField status (New-Object Windows.Forms.Label)
Set-TestField nextShotWatch ([datetime]::MaxValue)
Set-TestField shotDeletes ([Activator]::CreateInstance($app.GetType().GetField('shotDeletes',$flags).FieldType))
$queue=[ModePulse.ScreenshotPosition].GetField('queue','NonPublic,Static').GetValue($null)
$read=$app.GetType().GetMethod('ReadScreenshots',$flags)
$file='2026-10-09[02-03]_160.25, 17.05, 54.94_0.06533, 0.70220, -0.06525, 0.70597_14.44 (0).png'
$failed=@();$count=0;$wiki=0
try{
 foreach($row in (Get-Content (Join-Path $Maps 'catalog.json') -Raw -Encoding UTF8|ConvertFrom-Json)){
  $id=$row.id
  if(!$([ModePulse.FandomMarkers]::Transform($id,$markers))){continue}
  $variants=@('');if([ModePulse.FandomMarkers]::HasWiki($id,$markers)){$variants+='_wiki';$wiki++}
  foreach($suffix in $variants){
   $key=$id+'_'+$row.role+$suffix
   [ModePulse.FandomMarkers]::WikiOn=($suffix -ne '')
   $window.MapId=$id;$window.Canvas.MeShown=$false;$window.Canvas.PositionNote='test'
   Set-TestField mapId $key
   $queue.Enqueue($file)
   $read.Invoke($app,$null)
   $expected=[ModePulse.FandomMarkers]::ToImage($id,$markers,160.25,17.05,54.94)
   if(!$window.Canvas.MeShown -or [Math]::Abs($window.Canvas.MeX-$expected[0]) -gt 0.00001 -or [Math]::Abs($window.Canvas.MeY-$expected[1]) -gt 0.00001){$failed+=$key}
   $count++
  }
 }
 if($wiki -lt 18 -or $failed.Count){throw "Position failures ($($failed.Count)/$count, wiki=$wiki): $failed"}
 "PASS: $count screenshot positions including $wiki wiki map/role combinations"
}finally{$window.Canvas.MapImage.Dispose();$window.Dispose()}