param([string]$Store='',[string]$Shots='',[int]$W=1500,[int]$H=900,[string[]]$Only=@())
# Season documents on the map, through the helper's own LoadMap: off at first, one press of the pill shows them.
# -Store keeps the downloaded quest cache between runs; -Shots saves pictures (the window stays off-screen).
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'helper_test_load.ps1')
$bad=0;function Check($ok,$label){if($ok){"PASS: $label"}else{$script:bad++;"FAIL: $label"}}
Check ([ModePulse.Quests]::DocName('회계 문서 (Financial documents) (Season 2)') -ceq '회계 문서') 'Korean name without the English and the season'
Check ([ModePulse.Quests]::DocName('Финансовая документация (Сезон 1)') -ceq 'Финансовая документация') 'Russian name without the season'
Check ([ModePulse.Quests]::DocName('PMC 인사 기록 (Season 2)') -ceq 'PMC 인사 기록') 'name without brackets of its own'
if(!$Store){$Store=Join-Path ([IO.Path]::GetTempPath()) ('blueash-docs-'+$PID)}
[void][IO.Directory]::CreateDirectory($Store)
$flags=[Reflection.BindingFlags]'Instance,NonPublic'
$app=[Runtime.Serialization.FormatterServices]::GetUninitializedObject([ModePulse.CompanionApp])
function Set-Field($n,$v){$app.GetType().GetField($n,$flags).SetValue($app,$v)}
foreach($f in $app.GetType().GetFields($flags)){if($f.FieldType.IsGenericType -and !$f.FieldType.IsAbstract -and $f.FieldType.GetConstructor(@())){$f.SetValue($app,[Activator]::CreateInstance($f.FieldType))}elseif($f.FieldType -eq [string]){$f.SetValue($app,'')}}
# The maps folder as the app unpacks it: the data pack's pictures with the repo's own fits and floors.
if(!(Test-Path (Join-Path $Store 'maps'))){Copy-Item (Join-Path $PSScriptRoot '../data/maps') $Store -Recurse};Copy-Item (Join-Path $PSScriptRoot '../maps/*.json') (Join-Path $Store 'maps') -Force
$labels=Join-Path $PSScriptRoot '../companion/map-labels.tsv';[void][IO.Directory]::CreateDirectory((Join-Path $Store 'x'));if(Test-Path $labels){Copy-Item $labels (Join-Path $Store 'x') -Force}
$cfg=New-Object ModePulse.CompanionConfig;$cfg.showQuests=$true;$cfg.showKeys=$true
$win=New-Object ModePulse.MapWindow;$win.SetDetached($true)
$logs='C:\Battlestate Games\Escape from Tarkov\Logs'
Set-Field config $cfg;Set-Field map $win;Set-Field store $Store;Set-Field root (Join-Path $Store 'x');Set-Field questLogs $logs;Set-Field markerShipped (Join-Path $Store 'maps\markers.json');Set-Field markerCache (Join-Path $Store 'none.json')
$rows=(New-Object Web.Script.Serialization.JavaScriptSerializer).DeserializeObject([IO.File]::ReadAllText((Join-Path $PSScriptRoot '../maps/catalog.json')))
$catalog=$app.GetType().GetField('catalog',$flags).GetValue($app)
foreach($r in $rows){$r['displayName']=$r['name'];$catalog.Add($r);if(!$win.Maps.Items.Contains($r['displayName'])){[void]$win.Maps.Items.Add($r['displayName'])}}
if($win.Role.Items.Count){$win.Role.SelectedItem='PMC'}
$mode=[ModePulse.Quests]::CurrentMode($logs);if(!$mode){$mode='pve'}
$cache=[ModePulse.Quests]::CachePath($Store,$mode)
if(!(Test-Path $cache)){[ModePulse.Quests]::RefreshIfStale($Store,$mode,[timespan]::FromHours(24));for($i=0;$i -lt 900 -and !(Test-Path $cache);$i++){Start-Sleep -Milliseconds 200}}
Check (Test-Path $cache) "quest data ($mode) $([ModePulse.Quests]::LastError)"
$win.StartPosition='Manual';$win.Location=New-Object Drawing.Point(-6000,0);$win.Size=New-Object Drawing.Size($W,$H);$win.Opacity=1
$load=$app.GetType().GetMethod('LoadMap',$flags)
function Shot($name){if(!$Shots){return};$win.Show();$win.Location=New-Object Drawing.Point(-6000,0);for($i=0;$i -lt 12;$i++){[Windows.Forms.Application]::DoEvents();Start-Sleep -Milliseconds 30}
 $b=New-Object Drawing.Bitmap($win.Width,$win.Height);$win.DrawToBitmap($b,(New-Object Drawing.Rectangle(0,0,$win.Width,$win.Height)));$b.Save((Join-Path $Shots "$name.png"));$b.Dispose()}
$first=$true
foreach($id in @($rows|Where-Object {$_['role'] -eq 'PMC'}|ForEach-Object {$_['id']})){
 if($Only.Count -and $Only -notcontains $id){continue}
 $win.Maps.SelectedItem=($rows|Where-Object {$_['id'] -eq $id}|Select-Object -First 1)['displayName']
 [ModePulse.Story]::Use((Join-Path $Store 'story-progress.json'));if([ModePulse.Story]::ShowDocs){[ModePulse.Story]::ToggleKind('doc')}
 [void]$load.Invoke($app,@());$c=$win.Canvas
 $chip=$c.Kinds|Where-Object {$_.Key -eq 'doc'};$n=if($chip){$chip.Count}else{0}
 if($first){Check (!$chip.On) 'documents start off';Shot "$id-off"}
 Check (@($c.Pins|Where-Object {$_.Kind -eq 'doc'}).Count -eq 0) "$id off: none drawn"
 if($n){[ModePulse.Story]::ToggleKind('doc');[void]$load.Invoke($app,@())
  $d=@($c.Pins|Where-Object {$_.Kind -eq 'doc'});$types=@($d|Group-Object Name)
  Check ($d.Count -eq $n -and $types.Count -eq 2 -and @($d|Group-Object Count).Count -eq 2) ("$id on: "+(($types|ForEach-Object {"$($_.Name) $($_.Count)"}) -join ', '))
  Shot "$id-on"}else{"NOTE: $id has no document spots"}
 $first=$false}
$win.Dispose()
if($bad){throw "$bad failed"};'map docs: all passed'
