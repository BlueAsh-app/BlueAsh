param([string]$Maps=(Join-Path $PSScriptRoot '../maps'))
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'helper_test_load.ps1')
$failures=New-Object 'Collections.Generic.List[string]'
function Check-Case($ok,$label){if(!$ok){$failures.Add($label);"FAIL: $label"}else{"PASS: $label"}}
function Check-Line($line,$options,$expected){
 $actual=@(Match-Exits @($line) ($options|ForEach-Object {[pscustomobject]@{Name=$_}})) -join ','
 Check-Case ($actual -ceq $expected) "$line -> '$actual' (expected '$expected')"
}
Check-Line '탈출지점01 Northern UN Roadblock' @('UN Roadblock','Northern UN Roadblock') 'Northern UN Roadblock'
Check-Line 'ZB-1013' @('ZB-1011','ZB-1013') 'ZB-1013'
Check-Line '탈출지점02 Med Tent Gate 00:13:15' @('Gate 0','Med Tent Gate','Gate 3') 'Med Tent Gate'
Check-Line '탈출지점01 Gate 3' @('Gate 0','Med Tent Gate','Gate 3') 'Gate 3'
Check-Line 'EXFIL 02 D-2' @('D-2') 'D-2'
Check-Line 'EXFIL 02 ZB-10130' @('ZB-1013') ''
Check-Line 'EXFIL 02 ZB-015' @('ZB-014','ZB-016') ''
Check-Line 'Bunker Hermetic Door' @('Bunker Hermetic Door','Depot Hermetic Door') 'Bunker Hermetic Door'
Check-Line 'Transit to Lighthouse' @('Lighthouse','Transit to Lighthouse') 'Transit to Lighthouse'
Check-Line 'EXFIL 01 00:10:13' @('ZB-1013') ''
Check-Line "Smugglers' Bunker" @("Smugglers' Bunker (ZB-1012)") "Smugglers' Bunker (ZB-1012)"
$flags=[Reflection.BindingFlags]'Instance,NonPublic'
$app=[Runtime.Serialization.FormatterServices]::GetUninitializedObject([ModePulse.CompanionApp])
function Set-Field($name,$value){$app.GetType().GetField($name,$flags).SetValue($app,$value)}
function Init-Field($name){Set-Field $name ([Activator]::CreateInstance($app.GetType().GetField($name,$flags).FieldType))}
$cfg=New-Object ModePulse.CompanionConfig
$cfg.shotPos=$true;$cfg.shotDelete=$false
$window=New-Object ModePulse.MapWindow
$window.Canvas.MapImage=New-Object Drawing.Bitmap(800,600)
$markers=[IO.Path]::GetFullPath((Join-Path $Maps 'markers.json'))
Set-Field relay ''
Set-Field config $cfg
Set-Field map $window
if(!(Test-Path -LiteralPath $markers) -and !$PSBoundParameters.ContainsKey('Maps')){
 $markers=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../data/maps/markers.json'))
}
if(!(Test-Path -LiteralPath $markers)){throw 'Specify -Maps with the extracted marker pack.'}
Set-Field markerShipped $markers
Set-Field status (New-Object Windows.Forms.Label)
Set-Field nextShotWatch ([datetime]::MaxValue)
foreach($x in 'shotDeletes','catalog','lastFrame','taxiLastFrame','seenExits','exitCheck','extraShown'){Init-Field $x}
$catalog=$app.GetType().GetField('catalog',$flags).GetValue($app)
foreach($id in 'woods','shoreline','factory4_day','sandbox'){
 [void]$window.Maps.Items.Add($id)
 foreach($role in 'PMC','SCAV'){$row=New-Object 'Collections.Generic.Dictionary[string,object]';$row['id']=$id;$row['displayName']=$id;$row['role']=$role;$catalog.Add($row)}
}
$queue=[ModePulse.ScreenshotPosition].GetField('queue','NonPublic,Static').GetValue($null)
$read=$app.GetType().GetMethod('ReadScreenshots',$flags)
$state=$app.GetType().GetMethod('RaidState',$flags)
try{
 foreach($pair in @(@('Shoreline','shoreline'),@('Factory4_Night','factory4_day'),@('Sandbox_High','sandbox'))){
  $window.Maps.SelectedIndex=0
  Set-Field boardSent ('started|'+$pair[1])
  $state.Invoke($app,@([string[]]@('0',$pair[0],'PMC','raid','started','9','1','0'),[datetime]::UtcNow))
  Check-Case ($window.Maps.SelectedItem -ceq $pair[1]) "raid state selects $($pair[1])"
 }
 $window.MapId='factory4_day'; Set-Field mapId 'factory4_day_PMC_wiki'
 Set-Field markerCache (Join-Path $PSScriptRoot 'unused.json')
 $window.Canvas.Pins.AddRange([ModePulse.FandomMarkers]::Pins('factory4_day','PMC','',$markers))
 $lines=New-Object 'Collections.Generic.List[string]';$lines.Add('Camera Bunker Door');$lines.Add('Office Window')
 $obs=New-Object 'Collections.Generic.Dictionary[string,string]'
 $apply=$app.GetType().GetMethod('ApplyExitLines',$flags)
 $state.Invoke($app,@([string[]]@('0','factory4_day','PMC','raid','started','9','1','0'),[datetime]::UtcNow))
 $apply.Invoke($app,@($lines.PSObject.BaseObject,$obs.PSObject.BaseObject));$apply.Invoke($app,@($lines.PSObject.BaseObject,$obs.PSObject.BaseObject))
 Check-Case ($window.Role.SelectedItem -eq 'PMC') 'OCR cannot override a known raid role'
 $window.Role.SelectedItem='PMC'
 $state.Invoke($app,@([string[]]@('0','factory4_day','UNKNOWN','new','started','10','2','0'),[datetime]::UtcNow))
 $apply.Invoke($app,@($lines.PSObject.BaseObject,$obs.PSObject.BaseObject))
 Check-Case ($window.Role.SelectedItem -eq 'PMC') 'one frame cannot switch unknown role'
 $apply.Invoke($app,@($lines.PSObject.BaseObject,$obs.PSObject.BaseObject))
 Check-Case ($window.Role.SelectedItem -eq 'SCAV') 'two matching frames resolve unknown role'
 Set-Field raidPhase 'unknown'
 Set-Field mapKeyAt ([DateTime]::UtcNow)
 Set-Field mapId 'woods_PMC_wiki'
 $window.MapId='woods';$window.Canvas.PositionNote='test'
 $file='2026-10-09[02-03]_160.25, 17.05, 54.94_0.06533, 0.70220, -0.06525, 0.70597_14.44 (0).png'
 $queue.Enqueue($file)
 $read.Invoke($app,$null)
 Check-Case ($window.Canvas.MeShown -and !$app.GetType().GetField('shotDeletes',$flags).GetValue($app).Count) 'valid map-key coordinates survive unknown phase without forced deletion'
 $window.Canvas.MeShown=$false; Set-Field raidPhase 'ended'
 $queue.Enqueue($file);$read.Invoke($app,$null)
 Check-Case (!$window.Canvas.MeShown) 'ended raid does not restore stale position'
}finally{$window.Canvas.MapImage.Dispose();$window.Dispose()}
$work=Join-Path ([IO.Path]::GetTempPath()) ('blueash-report-'+[Guid]::NewGuid().ToString('N'))
function Add-Session($dir,$id){
 $d=Join-Path $dir 'log_2026.12.17';[void][IO.Directory]::CreateDirectory($d)
 [IO.File]::WriteAllText((Join-Path $d 'application_000.log'),'2026-12-17 10:00:00.000|Info|application|Session mode: Pve')
 [IO.File]::WriteAllText((Join-Path $d 'push-notifications_000.log'),('{"type": 10, "dt": 1797500000, "text": "quest", "templateId": "'+$id+' description"}'))
}
$a='aaaaaaaaaaaaaaaaaaaaaaaa';$b='bbbbbbbbbbbbbbbbbbbbbbbb'
[ModePulse.Story]::Use((Join-Path $work 'not-created.json'))
Check-Case ([ModePulse.Story]::WikiMap) 'fresh install uses saved-profile picture default'
$logs=Join-Path $work 'first';Add-Session $logs $a
$other=Join-Path $work 'second';Add-Session $other $b
$cache=[ModePulse.Quests]::CachePath($work,'pve')
[IO.File]::WriteAllText($cache,(@{quests=@{$a=@{name='test';places=@(@{map='laboratory_dark';x=0;y=-3;z=0;text='lab';outline=@()})}}}|ConvertTo-Json -Depth 9))
Check-Case ([ModePulse.Quests]::Active($logs,'pve').Contains($a)) 'first log source'
Check-Case ([ModePulse.Quests]::Pins('laboratory',$logs,$work,$markers).Count -eq 1) 'dark lab objective on shared lab map'
[IO.File]::AppendAllText((Join-Path $logs 'log_2026.12.17/push-notifications_000.log'),('{"type": 10, "dt": 1797500010, "text": "quest", "templateId": "'+$b+' description"}'))
Check-Case ([ModePulse.Quests]::Active($logs,'pve').Contains($b)) 'new quest appears on immediate map reopen'
$active=[ModePulse.Quests]::Active($other,'pve')
Check-Case ($active.Count -eq 1 -and $active.Contains($b)) 'log source change isolates previous quest state'
Add-Session $other $a
[ModePulse.Quests]::RequestRescan()
$active=[ModePulse.Quests]::Active($other,'pve')
Check-Case ($active.Count -eq 1 -and $active.Contains($a)) 'manual refresh reads replaced same-size quest log'
if($failures.Count){throw "$($failures.Count) report regression(s)"}
