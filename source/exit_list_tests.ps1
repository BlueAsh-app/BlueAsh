# The in-game exit list: found by its layout, read row by row, and turned into green / grey exits on the map.
# -Screens <folder of game screenshots>: also prints what is read from real pictures.
param([string]$Screens='')
$ErrorActionPreference='Stop';. (Join-Path $PSScriptRoot 'helper_test_load.ps1')
function Assert($ok,$why){if(!$ok){throw "FAIL: $why"}}
$repo=Split-Path $PSScriptRoot -Parent;$flags=[Reflection.BindingFlags]'Instance,NonPublic';$tmp=Join-Path $env:TEMP ('exitlist-'+[Guid]::NewGuid().ToString('N'));[void](New-Item -ItemType Directory $tmp)
# A list drawn with the game's proportions (measured on 4K screenshots): 860 px lime header at 2160p, rows 104 px apart.
$names='Dorms V-Ex','ZB-1013','ZB-1011','Old Gas Station','Railroad Passage';$moves='리저브로 이동','공장으로 이동'
function New-List([int]$height,[double]$light,[bool]$white,[int]$shown=99,[bool]$header=$true){
 $s=$height/2160.0;$w=[int]($height*.62);$b=New-Object Drawing.Bitmap $w,([int]($height*.9));$g=[Drawing.Graphics]::FromImage($b);$g.TextRenderingHint='AntiAlias'
 $c={param($r,$gg,$bb)New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb([int]($r*$light),[int]($gg*$light),[int]($bb*$light)))}
 $dim=[int](255*$light);$panel=[int](75*$light);$g.Clear($(if($white){[Drawing.Color]::FromArgb($dim,$dim,$dim)}else{[Drawing.Color]::FromArgb(38,52,24)}));$x=$w-1150*$s
 if($header){$g.FillRectangle((& $c 143 196 36),[single]$x,[single](8*$s),[single](860*$s),[single](110*$s));$f=New-Object Drawing.Font 'Malgun Gothic',([single](46*$s)),'Bold','Pixel';$g.DrawString('탈출구 목록',$f,[Drawing.Brushes]::Black,[single]($x+110*$s),[single](32*$s))}
 $bold=New-Object Drawing.Font 'Malgun Gothic',([single](46*$s)),'Bold','Pixel';$thin=New-Object Drawing.Font 'Segoe UI',([single](38*$s)),'Regular','Pixel';$i=0;$top=122
 foreach($n in @($names)+@($moves)){if($i -ge $shown){break};$move=$i -ge $names.Count;$h=if($move){110}else{100}
  $g.FillRectangle((New-Object Drawing.SolidBrush $(if($white){[Drawing.Color]::FromArgb($panel,$panel,$panel)}else{[Drawing.Color]::FromArgb(12,16,8)})),[single]$x,[single]($top*$s),[single](1146*$s),[single]($h*$s))
  $label=if($move){"지역이동0$($i-$names.Count+1)"}else{"탈출지점0$($i+1)"};$g.DrawString($label,$bold,$(if($move){& $c 245 115 40}else{& $c 175 190 195}),[single]($x+20*$s),[single](($top+$h/2-33)*$s));$g.DrawString($n,$thin,(& $c 175 190 195),[single]($x+290*$s),[single](($top+$h/2-27)*$s));if($i -eq 0 -or $i -eq 3){$g.DrawString('??:??:??',$bold,(& $c 175 190 195),[single]($x+905*$s),[single](($top+$h/2-33)*$s))};if($i -eq 5){$g.DrawString('0:00:57',$bold,(& $c 175 190 195),[single]($x+910*$s),[single](($top+$h/2-33)*$s))};$top+=$h+4;$i++}
 $g.Dispose();$b}
foreach($h in 1080,1440,2160){foreach($light in 1.0,.66){foreach($white in $true,$false){$b=New-List $h $light $white;$rows=[ModePulse.ExitList]::Find($b,$h);Assert ($rows.Count -eq 7 -and @($rows|?{$_.Red}).Count -eq 2) "rows at $h light $light white ${white}: $($rows.Count)";Assert ((@($rows|?{$_.Timed}|%{$_.Index}) -join ',') -eq '0,3,5') "time cells at $h light $light white ${white}: $(@($rows|?{$_.Timed}|%{$_.Index}) -join ',')";$b.Dispose()}}}
$b=New-List 1440 1 $false 3;Assert ([ModePulse.ExitList]::Find($b,1440).Count -eq 3) 'a list still sliding in: only the rows there are';$b.Dispose()
$b=New-List 1440 1 $false 99 $false;Assert ([ModePulse.ExitList]::Find($b,1440).Count -eq 0) 'no header, no list';$b.Dispose()
$g0=New-Object Drawing.Bitmap 892,1296;$g=[Drawing.Graphics]::FromImage($g0);$g.Clear([Drawing.Color]::FromArgb(110,150,40));$g.Dispose();Assert ([ModePulse.ExitList]::Find($g0,1440).Count -eq 0) 'a green meadow is not the list';$g0.Dispose()
$markers=Join-Path $repo 'data/maps/markers.json';if(!(Test-Path $markers)){$markers=Join-Path $repo 'maps/markers.json'}
$ocrRoot="$env:LOCALAPPDATA\BlueAsh\ocr";$model='korean_PP-OCRv5_mobile_rec';$rec=$null
Add-Type -Name Shell -Namespace ExitListTest -MemberDefinition '[DllImport("user32.dll")] public static extern IntPtr GetShellWindow();';$b=[ModePulse.ExitList]::Grab([ExitListTest.Shell]::GetShellWindow());Assert ($b.Width -gt 300 -and $b.Height -gt 500 -and [ModePulse.ExitList]::Find($b,[int]($b.Height/.9)).Count -eq 0) 'the screen corner is captured';$b.Dispose()
if((Test-Path "$ocrRoot\$model\.ok") -and (Test-Path $markers)){$rec=New-Object ModeSwitchPrice.PaddleRec $ocrRoot,$model
 $pins=[ModePulse.Pin[]]@([ModePulse.FandomMarkers]::Pins('bigmap','PMC','',$markers)|?{$_.Kind -in 'exit','transit'})
 foreach($h in 1080,2160){$b=New-List $h 1 $true;$f=[ModePulse.ExitList]::Read($b,$h,$rec,[int[]]@(),$pins);$hit=@($f.Rows|%{[ModePulse.ExitMatch]::Match([string[]]@($_.Text),$pins)});Assert ($hit.Count -eq 7 -and $hit -contains 'ZB-1011' -and $hit -contains 'ZB-1013' -and $hit -contains 'Dorms V-Ex') "every row read at ${h}: $($hit -join ', ')";Assert ((@($f.Rows|?{$_.Unsure -and !$_.Red}|%{$_.Index}) -join ',') -eq '0,3') "unknown times at $h";$b.Dispose()}}
# The check itself, on a real app object: customs, PMC.
$app=[Runtime.Serialization.FormatterServices]::GetUninitializedObject([ModePulse.CompanionApp]);function Set-Field($n,$v){$app.GetType().GetField($n,$flags).SetValue($app,$v)};function Get-Field($n){$app.GetType().GetField($n,$flags).GetValue($app)}
$window=New-Object ModePulse.MapWindow;$window.Canvas.MapImage=New-Object Drawing.Bitmap 800,600;$window.MapId='shoreline';$window.Role.SelectedItem='PMC'
Set-Field map $window;Set-Field markerShipped $markers;Set-Field markerCache (Join-Path $tmp 'none.json');Set-Field status (New-Object Windows.Forms.Label);Set-Field mapId 'shoreline_PMC';Set-Field raidRoleKnown $true;Set-Field store $tmp;Set-Field seenPath (Join-Path $tmp 'seen.json');Set-Field questLogs $tmp;Set-Field mode 'pve';Set-Field extraMap ''
foreach($x in 'catalog','lastFrame','taxiLastFrame','seenExits','extraShown'){Set-Field $x ([Activator]::CreateInstance($app.GetType().GetField($x,$flags).FieldType))}
[IO.File]::WriteAllText([ModePulse.Quests]::CachePath($tmp,''),'{"keyDetails":23,"exits":{"shoreline":[{"name":"CCP Temporary","faction":"pmc","x":-855.85,"y":-59.44,"z":476.82},{"name":"Svetliy Dead End","faction":"scav","x":0,"y":0,"z":0}]}}')
$app.GetType().GetField('exitSettleMs',[Reflection.BindingFlags]'Static,NonPublic').SetValue($null,0)
$apply=$app.GetType().GetMethod('ApplyExitFrame',$flags);$clear=$app.GetType().GetMethod('ClearExitEvidence',$flags)
function Frame($rows,[int]$count=-1){$f=New-Object ModePulse.ExitFrame;$f.Seen=$true;foreach($r in $rows){$x=New-Object ModePulse.ExitRow;$x.Index=$r[0];$x.Text=$r[1];$x.Confidence=$r[2];$x.Red=$r[1] -like '지역*';if($r.Count -gt 3){$x.Timed=$true;$x.Clock=$r[3]};$f.Rows.Add($x)};$f.Count=$(if($count -ge 0){$count}else{$f.Rows.Count});$apply.Invoke($app,@($f.PSObject.BaseObject))}
function Reset{$clear.Invoke($app,$null);$window.Canvas.Available.Clear();$window.Canvas.ExitsPartial=$false;$window.Canvas.Pins.Clear();$window.Canvas.Pins.AddRange([ModePulse.FandomMarkers]::Pins('shoreline','PMC','',$markers))
 Set-Field autoExits (New-Object ModePulse.ExitSchedule);Set-Field exitGeneration 1}
if(Test-Path $markers){
 Reset;$all=@(,@(0,'탈출지점01 Road to Customs',.95))+@(,@(1,'탈출지점02 Tunnel',.93))+@(,@(2,'탈출지점03 Pier Boat',.6))+@(,@(3,'지역이동01 등대로 이동',.95));[void]$window.Canvas.Available.Add('Railway Bridge')
 Frame $all;$a=$window.Canvas.Available;Assert ($a.Contains('Road to Customs') -and $a.Contains('Tunnel') -and !$a.Contains('Pier Boat')) "a clear full name needs one look, an unclear one two: $($a -join ', ')";Assert ($window.Canvas.ExitsPartial) 'nothing turns grey while the list is still being read'
 Frame @(,@(2,'탈출지점03 Pier Boat',.6)) 4;Assert ($a.Contains('Pier Boat') -and !$a.Contains('Railway Bridge') -and !$window.Canvas.ExitsPartial -and (Get-Field autoExits) -eq $null) "all rows settled: exactly the listed exits, the check ends: $($a -join ', ')"
 $settle=$app.GetType().GetField('exitSettleMs',[Reflection.BindingFlags]'Static,NonPublic');$settle.SetValue($null,5000);Reset;$two=@(@(0,'탈출지점01 Road to Customs',.95),@(1,'탈출지점02 Tunnel',.95));Frame $two;Frame $two;Assert ((Get-Field autoExits) -ne $null -and $window.Canvas.ExitsPartial) 'a list that may still be sliding in does not end the check';$settle.SetValue($null,0)
 Reset;Frame @(@(0,'탈출지점01 Road to Customs',.95),@(1,'탈출지점02 T##n',.4),@(2,'탈출지점03 Pier Boat',.95));1..3|%{$f=New-Object ModePulse.ExitFrame;$apply.Invoke($app,@($f.PSObject.BaseObject))}
 Assert ($window.Canvas.ExitsPartial -and $window.Canvas.Available.Count -eq 2 -and (Get-Field autoExits) -eq $null) 'the list closed with a row unread: the other exits are not greyed out'
 Reset;1..3|%{Frame @(,@(0,'지역이동01 등대로 이동',.95))};Assert ((Get-Field autoExits) -ne $null -and $window.Canvas.ExitsPartial) 'the line of a transit zone is not the exit list'
 Reset;Frame @(,@(0,'지역이동01 등대로 이동',.95));Frame @(@(1,'탈출지점02 Tunnel',.95),@(2,'탈출지점03 Pier Boat',.95)) 3;Frame @(@(0,'탈출지점01 Road to Customs',.95),@(1,'탈출지점02 Tunnel',.95),@(2,'탈출지점03 Pier Boat',.95))
 Assert ($a.Contains('Road to Customs') -and $a.Count -eq 3 -and !$window.Canvas.ExitsPartial) "a one-row list before the real one does not hide its first exit: $($a -join ', ')"
 Reset;Frame @(@(0,'탈출지점01 Road to Customs',.95),@(1,'탈출지점02 Tunnel',.95,'??:??:??'),@(2,'탈출지점03 Pier Boat',.95,'0:04:31'));Assert (($window.Canvas.Unsure -join ',') -eq 'Tunnel') "only ??:??:?? is uncertain: $($window.Canvas.Unsure -join ',')";$window.Canvas.Unsure.Clear()
 Reset;$ccp=@(@(0,'탈출지점01 Road to Customs',.95),@(1,'탈출지점02 CCP Temporary',.95),@(2,'탈출지점03 Pier Boat',.95));Frame $ccp;Frame @() 3
 Assert ($window.Canvas.Available.Contains('CCP Temporary') -and @($window.Canvas.Pins|?{$_.Name -eq 'CCP Temporary'}).Count -eq 1 -and !$window.Canvas.ExitsPartial) 'an exit without a map marker is added when the game lists it'
 Reset;Frame @(@(0,'탈출지점01 Road to Customs',.95),@(1,'탈출지점02 Brand New Exit',.96),@(2,'탈출지점03 Pier Boat',.95));Frame @(,@(1,'탈출지점02 Brand New Exit',.96)) 3;Frame @(,@(1,'탈출지점02 Brand New Exit',.96)) 3
 Assert (!$window.Canvas.ExitsPartial -and $window.Canvas.Available.Count -eq 2) 'a clearly read exit no data has does not keep the check open'}
if($Screens -and $rec){foreach($p in (Get-ChildItem $Screens -Filter *.png)){$b=New-Object Drawing.Bitmap $p.FullName;$cw=[int]($b.Height*.62);$c=$b.Clone((New-Object Drawing.Rectangle ($b.Width-$cw),0,$cw,([int]($b.Height*.9))),'Format32bppArgb');$f=[ModePulse.ExitList]::Read($c,$b.Height,$rec,[int[]]@(),[ModePulse.Pin[]]@());if($f.Seen){"$($p.Name): "+(($f.Rows|%{$_.Text}) -join ' | ')};$b.Dispose();$c.Dispose()}}
if($rec){$rec.Dispose()}
'PASS: exit list layout at three resolutions, rows read, one/two-look confirmation, exact set, partial list, exits without a marker'
