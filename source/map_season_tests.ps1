param([string]$Store='',[string]$Shots='',[int]$W=1500,[int]$H=900,[string]$Mode='')
# The season bubble, its card and the new season's quests, through the helper's own LoadMap (companion/season.json, no server).
# -Store keeps the downloaded quest cache between runs; -Shots saves pictures (the window stays off-screen).
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'helper_test_load.ps1')
$bad=0;function Check($ok,$label){if($ok){"PASS: $label"}else{$script:bad++;"FAIL: $label"}}
if(!$Store){$Store=Join-Path ([IO.Path]::GetTempPath()) ('blueash-season-'+$PID)}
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
if($Mode){$logs=Join-Path $Store 'logs';$d=Join-Path $logs 'log_2026.12.28_1-00-00_1.4.0.0.1';[void][IO.Directory]::CreateDirectory($d);[IO.File]::WriteAllText((Join-Path $d '2026.12.28_1-00-00_1.4.0.0.1 application_000.log'),"2026-12-28 01:00:01.000|1.4.0.0.1|Info|application|Session mode: $Mode`n")} # -Mode PvpSeason: as if the game said so
Set-Field status (New-Object Windows.Forms.Label);Set-Field config $cfg;Set-Field map $win;Set-Field store $Store;Set-Field root (Join-Path $Store 'x');Set-Field questLogs $logs;Set-Field markerShipped (Join-Path $Store 'maps\markers.json');Set-Field markerCache (Join-Path $Store 'none.json')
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
# Every icon drawn alone and measured: the middle of its painted pixels has to be the point it was asked for.
Add-Type -ReferencedAssemblies System.Drawing @'
using System;using System.Drawing;using System.Drawing.Imaging;using System.Runtime.InteropServices;
public static class InkBox{public static float[] Of(Bitmap b){var d=b.LockBits(new Rectangle(0,0,b.Width,b.Height),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);var p=new byte[d.Stride*b.Height];Marshal.Copy(d.Scan0,p,0,p.Length);b.UnlockBits(d);
 int l=b.Width,r=-1,t=b.Height,m=-1;for(int y=0;y<b.Height;y++)for(int x=0;x<b.Width;x++)if(p[y*d.Stride+x*4+3]>40){l=Math.Min(l,x);r=Math.Max(r,x);t=Math.Min(t,y);m=Math.Max(m,y);}return new[]{(l+r+1)/2f,(t+m+1)/2f,r-l+1,m-t+1};}}
'@
$worst=0;$count=0;foreach($file in Get-ChildItem (Join-Path $PSScriptRoot 'season-icons/*.png')){$n=$file.BaseName;$count++;foreach($size in 50,75,100){ # 100, 150 and 200% screens
 $b=New-Object Drawing.Bitmap(300,300);$g=[Drawing.Graphics]::FromImage($b);[ModePulse.SeasonArt]::Draw($g,$n,150,150,$size);$g.Dispose();$i=[InkBox]::Of($b);$b.Dispose()
 $off=[Math]::Max([Math]::Abs($i[0]-150),[Math]::Abs($i[1]-150));if($off -gt $worst){$worst=$off};if($off -gt 0.75 -or [Math]::Max($i[2],$i[3]) -lt $size*0.9){Check $false "picture $n at $size px: off by $off px, ink $($i[2])x$($i[3])"}}}
Check ($count -ge 13 -and $worst -le 0.75) ("{0} pictures centred, worst {1:n2} px" -f $count,$worst)
$season=[ModePulse.Quests]::Season($Store,$mode)
Check ($season -and $season['quests'].Count -ge 7) "$mode season quests $(@($season['quests']).Count)"
Check (@($season['rules']).Count -ge 10) 'season rules'
Check (($mode -eq 'pvp-season') -eq (@($season['quests']|Where-Object {$_['id'] -eq 's2-peace'}).Count -eq 1)) 'UNTAR tasks only in PvP Season'
[ModePulse.Story]::Use((Join-Path $Store 'story-progress.json'))
function Pick($id){$win.Maps.SelectedItem=($rows|Where-Object {$_['id'] -eq $id}|Select-Object -First 1)['displayName'];[void]$load.Invoke($app,@())}
[ModePulse.Story]::AddedQuests.Clear();[ModePulse.Story]::SeasonSeen=$false;Pick 'rezervbase';$c=$win.Canvas
Check ($c.SeasonLabel.Length -gt 0) "bubble: $($c.SeasonLabel)"
$has={param($id) @($c.QuestAll|Where-Object {(','+$_.Ref+',').Contains(",$id,")}).Count}
Check ((& $has 's2-gh-retreat') -eq 0) 'not on the map before it is picked'
Shot 'closed'
$win.OpenSeason();Shot 'card';$notes=@($win.Season.GetType().GetField('rows',$flags).GetValue($win.Season)|Where-Object {$_.GetType().GetField('Kind').GetValue($_) -eq 'note'}).Count;Check (($notes -eq 1) -eq ($mode -ne 'pvp-season') -and ($win.Season.Tab -eq 0) -eq ($mode -eq 'pvp-season')) "season-only rules marked in $mode, its own tab first";$win.Season.SetTab(0);Shot 'card-season';$win.Season.SetTab(1);Shot 'card-all';$win.Season.SetTab(2);Shot 'card-quests'
foreach($q in $season['quests']){[void][ModePulse.Story]::AddedQuests.Add($q['id'])}
Pick 'rezervbase';Check ((& $has 's2-gh-retreat') -ge 2) 'Failed Retreat: transit and barracks'
$fit=$c.MapRect;$bar=$c.GetType().GetProperty('KindBarTop',$flags).GetValue($c);Check ($fit.Bottom -le $bar -and $fit.Height -gt 200) "the picture ends above the pills ($($fit.Bottom) / $bar)";$away=@($win.KeyList.GetType().GetField('qRows',$flags).GetValue($win.KeyList)|Where-Object {$_.Away});Check ($away.Count -ge 1 -and @($away|Where-Object {(& $has $_.Id) -gt 0}).Count -eq 0) 'added quests without a goal here are not counted';Check ((& $has 's2-gh-mark') -eq 1) 'The Mark on Reserve';[void]$win.CloseSeason();Shot 'reserve'
Pick 'woods';Check ((& $has 's2-gh-invite') -eq 2) 'Invitation: both bunker transits';Check ((& $has 's2-gh-trails') -eq 1) 'Trails on Woods';Shot 'woods'
Pick 'bigmap';Check ((& $has 's2-gh-trails') -eq 1) 'Trails on Customs';Shot 'customs'
Pick 'shoreline';Check ((& $has 's2-gh-mark') -eq 1) 'The Mark on Shoreline'
Pick 'lighthouse';Check ((& $has 's2-gh-mark') -eq 1 -and (& $has 's2-gh-trails') -eq 1) 'The Mark and Trails on Lighthouse'
$side=@([ModePulse.Quests]::SideQuests('woods',$logs,$Store)|ForEach-Object {$_.Ref});Check ($side -contains 's2-gh-dark') 'kill task listed without a spot'
if($mode -eq 'pvp-season'){Pick 'interchange';Check ((& $has 's2-cable') -ge 1) 'Lay the Cable on Interchange';Shot 'interchange'}
# The banner says NEW until it is opened once; a press opens the panel, another closes it, and it does not come back with the window.
$win.Show();$win.Location=New-Object Drawing.Point(-6000,0);function Pump($ms){$t=[Diagnostics.Stopwatch]::StartNew();while($t.ElapsedMilliseconds -lt $ms){[Windows.Forms.Application]::DoEvents();Start-Sleep -Milliseconds 15}}
Pump 300;$b=New-Object Drawing.Bitmap($win.Width,$win.Height);$win.DrawToBitmap($b,(New-Object Drawing.Rectangle(0,0,$win.Width,$win.Height)));$b.Dispose() <# off-screen it is not painted by itself, and the bubble gets its place when drawn #>;$card=$win.GetType().GetField('seasonCard',$flags).GetValue($win);$box=$c.SeasonBox;$x=[int]($box.X+10);$y=[int]($box.Y+10)
function Mouse($name,$buttons){$e=[Windows.Forms.MouseEventArgs]::new([Windows.Forms.MouseButtons]$buttons,1,$x,$y,0);$list=New-Object object[] 1;$list[0]=$e.psobject.BaseObject;[void]$c.GetType().GetMethod($name,$flags).Invoke($c,$list)}
Check (!$card.Visible) 'panel closed at first';Mouse 'OnMouseMove' 'None';Check (!$card.Visible) 'hover alone does not open it'
Mouse 'OnMouseDown' 'Left';Pump 200;Check ($card.Visible -and [ModePulse.Story]::SeasonSeen) 'a press opens it, NEW is gone';Mouse 'OnMouseDown' 'Left';Check (!$card.Visible) 'a second press closes it'
Mouse 'OnMouseDown' 'Left';$win.Hide();$win.Show();Check (!$card.Visible) 'closed again with the window'
$trader='';$q=[ModePulse.Quests]::Quest($logs,$Store,'s2-gh-mark',[ref]$trader)
Check ($trader.Length -gt 0 -and @($q['steps']).Count -eq 3 -and [ModePulse.Quests]::Rewards($q,$logs,$Store).Count -ge 2) "quest card data: $($q['name']) / $trader"
if([ModePulse.I18n]::Language -eq 'ko'){Check (@($season['quests']|Where-Object {$_['name'] -notmatch '[가-힣]'}).Count -eq 0 -and $q['brief'] -match '[가-힣]') 'Korean names and briefings'}
# UN troops where they first appear: PvP Season only, each tag inside the map, none over another, off with its pill.
[ModePulse.Story]::AddedQuests.Clear();$tags=$win.Canvas.GetType().GetField('untarTags',$flags);$seen=0
foreach($id in 'bigmap','woods','lighthouse','shoreline','interchange','tarkovstreets','sandbox'){if(!($rows|Where-Object {$_['id'] -eq $id})){Check $false "map id $id";continue}
 Pick $id;$u=@($win.Canvas.Pins|Where-Object {$_.Kind -eq 'untar'});$seen+=$u.Count;if($mode -ne 'pvp-season'){continue}
 Shot "un-$id";$win.Show();$win.Location=New-Object Drawing.Point(-6000,0);$b=New-Object Drawing.Bitmap($win.Width,$win.Height);$win.DrawToBitmap($b,(New-Object Drawing.Rectangle(0,0,$win.Width,$win.Height)));$b.Dispose()
 $hover=$win.Canvas.GetType().GetField('hover',$flags);if($id -eq 'bigmap'){foreach($p in $u){$t=@($tags.GetValue($win.Canvas)|Where-Object {$_.Value -eq $p})[0].Key;$hover.SetValue($win.Canvas,$p);$win.Canvas.GetType().GetField('hoverAt',$flags).SetValue($win.Canvas,(New-Object Drawing.Point([int]$t.X,[int]$t.Bottom)));Shot ("un-tip"+[array]::IndexOf($u,$p))};$hover.SetValue($win.Canvas,$null)}
 $r=@($tags.GetValue($win.Canvas)|ForEach-Object {$_.Key});$over=0;for($a=0;$a -lt $r.Count;$a++){for($z=$a+1;$z -lt $r.Count;$z++){if($r[$a].IntersectsWith($r[$z])){$over++}}}
 Check ($u.Count -gt 0 -and $r.Count -eq $u.Count -and $over -eq 0) ("$id UN: "+(($u|ForEach-Object {"$($_.Tier) [$($_.Outline.Count)]"}) -join ' | '))}
if($mode -eq 'pvp-season'){[ModePulse.Story]::ToggleKind('untar');Pick 'bigmap';Check (@($win.Canvas.Pins|Where-Object {$_.Kind -eq 'untar'}).Count -eq 0) 'UN troops off with their pill';[ModePulse.Story]::ToggleKind('untar')}else{Check ($seen -eq 0) 'no UN troops outside PvP Season'}
# Extracts of the season: new ones on the map from the start, the UN's car instead of the rouble one, conditions; other modes unchanged.
[ModePulse.Story]::AddedQuests.Clear()
function Exits($id,$role){$win.Role.SelectedItem=$role;Pick $id;,@($win.Canvas.Pins|Where-Object {$_.Kind -eq 'exit'})}
$want=@{woods=@('Village Ford','UN Bridge V-Ex','UN Roadblock South');lighthouse=@('UN Checkpoint North');interchange=@('Roadside Pipeline','Exit to Railway','UN Power Station V-Ex','UN Checkpoint');sandbox=@('Meat Truck Hatch','UN Police Cordon V-Ex');bigmap=@('UN Dorms V-Ex','Trailer Park','UN Checkpoint');shoreline=@('UN Road to North V-Ex','UN Checkpoint');tarkovstreets=@('UN Primorsky V-Ex','Sewer River')}
foreach($id in $want.Keys){$e=Exits $id 'PMC';$names=@($e|ForEach-Object {$_.Name});$twice=@($names|Group-Object|Where-Object {$_.Count -gt 1}).Count
 if($mode -eq 'pvp-season'){$miss=@($want[$id]|Where-Object {$names -notcontains $_});$fee=@($e|Where-Object {$_.Name -like 'UN * V-Ex' -and $_.Condition -notmatch '(?<!\d)(100|150|200)(?!\d)'}).Count;$old=@($e|Where-Object {$_.Condition -match '20[,.  ]?000'}).Count
  Check (!$miss -and !$twice -and !$fee -and !$old) "$id season exits: $($names.Count) missing[$($miss -join ',')] twice=$twice nofee=$fee roubles=$old"
  $e|Where-Object {$_.Condition}|ForEach-Object {"   $($_.Name): $($_.Condition -replace "`n",' / ')"}
  if($id -in 'woods','interchange'){$hover=$win.Canvas.GetType().GetField('hover',$flags);foreach($n in 'Roadside Pipeline','UN Bridge V-Ex','UN Roadblock North'){$p=@($e|Where-Object {$_.Name -eq $n})[0];if($p){$hover.SetValue($win.Canvas,$p);$win.Canvas.GetType().GetField('hoverAt',$flags).SetValue($win.Canvas,(New-Object Drawing.Point(500,300)));Shot ("exit-"+($n -replace ' ','-'));$hover.SetValue($win.Canvas,$null)}}};Shot "exits-$id"}
 else{Check (@($names|Where-Object {$_ -like 'UN * V-Ex' -or $_ -in 'Village Ford','Roadside Pipeline','Meat Truck Hatch'}).Count -eq 0) "$id no season exits in $mode"}}
if($mode -eq 'pvp-season'){$n=@((Exits 'interchange' 'SCAV')|ForEach-Object {$_.Name});Check ($n -contains 'Power plant transformer' -and $n -contains 'Roadside Pipeline' -and $n -notcontains 'Exit to Railway') 'scav exits of the season'
 $n=@((Exits 'woods' 'SCAV')|ForEach-Object {$_.Name});Check ($n -contains 'Abandoned UN Post' -and $n -notcontains 'Village Ford') 'Abandoned UN Post for scavs'}
# Place names have a pill of their own under the map.
[void](Exits 'bigmap' 'PMC');$pill=@($win.Canvas.Kinds|Where-Object {$_.Key -eq 'label'});Check ($pill.Count -eq 1 -and $pill[0].On -and $win.Canvas.ShowLabels) 'place names on, with a pill';[ModePulse.Story]::ToggleKind('label');[void](Exits 'bigmap' 'PMC')
Check (!$win.Canvas.ShowLabels -and @($win.Canvas.Kinds|Where-Object {$_.Key -eq 'label' -and !$_.On}).Count -eq 1) 'place names off, the pill stays';$win.Canvas.GetType().GetField('kindHot',$flags).SetValue($win.Canvas,'untar');Shot 'names-off';$win.Canvas.GetType().GetField('kindHot',$flags).SetValue($win.Canvas,'');[ModePulse.Story]::ToggleKind('label')
$b=New-Object Drawing.Bitmap(300,300);$g=[Drawing.Graphics]::FromImage($b);$g.SmoothingMode='AntiAlias';$dp=[ModePulse.MapCanvas].GetMethod('DrawPlace',[Reflection.BindingFlags]'Static,NonPublic');[void]$dp.Invoke($null,[object[]]@($g.psobject.BaseObject,[single]150,[single]150,[single]36));$g.Dispose();$i=[InkBox]::Of($b);$b.Dispose();Check ([Math]::Abs($i[0]-150) -le .75 -and [Math]::Abs($i[1]-150) -le .75) "place icon centred: $($i -join ' ')"
# "Friend's Extract": the Scav-only exits as candidates behind a switch (PvP Season, PMC); the one the game lists becomes an exit.
function Friends{,@($win.Canvas.AllPins|Where-Object {$_.Kind -eq 'scavexit'})}
[void](Exits 'bigmap' 'PMC');$f=Friends
if($mode -eq 'pvp-season'){
 Check ($f.Count -ge 5 -and @($win.Canvas.Pins|Where-Object {$_.Kind -eq 'scavexit'}).Count -eq 0 -and $win.Canvas.FriendNote -eq '') "modifier exits off at first: $($f.Count) candidates on Customs"
 [ModePulse.Story]::ToggleKind('scavexit')
 foreach($id in 'bigmap','woods','shoreline','interchange','lighthouse','rezervbase','factory4_day','tarkovstreets','sandbox'){if(!($rows|Where-Object {$_['id'] -eq $id})){continue};$e=Exits $id 'PMC';$f=Friends;$n=@($f|ForEach-Object {$_.Name});$twice=@($n+@($e|ForEach-Object {$_.Name})|Group-Object|Where-Object {$_.Count -gt 1}|ForEach-Object {$_.Name})
  Check (!$twice -and ($f.Count -gt 0) -eq ($win.Canvas.FriendNote.Length -gt 0)) "$id modifier exits: $($n -join ', ') $(if($twice){'TWICE '+($twice -join ',')})";Shot "friend-$id"}
 [void](Exits 'bigmap' 'PMC');$f=Friends;$one=$f[0];$app.GetType().GetField('raidRoleKnown',$flags).SetValue($app,$true);$app.GetType().GetField('mapId',$flags).GetValue($app)|Out-Null
 $hover=$win.Canvas.GetType().GetField('hover',$flags);$hover.SetValue($win.Canvas,$one);$win.Canvas.GetType().GetField('hoverAt',$flags).SetValue($win.Canvas,(New-Object Drawing.Point(420,260)));Shot 'friend-tip';$hover.SetValue($win.Canvas,$null)
 $sf=$app.GetType().GetMethod('ShowFriend',$flags);[void]$win.Canvas.Available.Add($one.Name);[void]$sf.Invoke($app,@());[void]$sf.Invoke($app,@())
 $hit=@($win.Canvas.Pins|Where-Object {$_.Kind -eq 'exit' -and $_.Name -eq $one.Name});Check ($hit.Count -eq 1 -and $hit[0].Tag.Length -gt 0) "the game lists $($one.Name): an exit now, once";Shot 'friend-listed'
 [ModePulse.Story]::ToggleKind('scavexit');[void]$load.Invoke($app,@());Check (@($win.Canvas.Pins|Where-Object {$_.Kind -eq 'exit' -and $_.Name -eq $one.Name}).Count -eq 1 -and @($win.Canvas.Pins|Where-Object {$_.Kind -eq 'scavexit'}).Count -eq 0) 'it stays with the switch off'
 [void]$app.GetType().GetMethod('ResetRaid',$flags).Invoke($app,@());Check (@($win.Canvas.Pins|Where-Object {$_.Name -eq $one.Name -and $_.Kind -eq 'exit'}).Count -eq 0 -and (Friends).Count -eq $f.Count) 'gone with the raid'
 # Read off the game's list, switch off: two PMC exits and one Scav exit; and a list without it opens none.
 $af=$app.GetType().GetMethod('ApplyExitFrame',$flags);function Listed($texts){[void]$app.GetType().GetMethod('ResetRaid',$flags).Invoke($app,@());foreach($round in 1,2){$fr=New-Object ModePulse.ExitFrame;$fr.Seen=$true;$fr.Count=$texts.Count;for($i=0;$i -lt $texts.Count;$i++){$r=New-Object ModePulse.ExitRow;$r.Index=$i;$r.Text=$texts[$i];$r.Confidence=.96;$fr.Rows.Add($r)};[void]$af.Invoke($app,[object[]]@($fr.psobject.BaseObject))};,@($win.Canvas.Pins|Where-Object {$_.Kind -eq 'exit' -and $_.Tier -eq 'scav'}|ForEach-Object {$_.Name})}
 $n=Listed @('EXFIL01 Crossroads','EXFIL02 Trailer Park','EXFIL03 Factory Shacks');Check ($n.Count -eq 1 -and $n[0] -eq 'Factory Shacks' -and $win.Canvas.Available.Contains('Factory Shacks') -and $win.Role.SelectedItem -eq 'PMC') "read from the list: $($n -join ',')"
 $n=Listed @('EXFIL01 Crossroads','EXFIL02 Trailer Park','EXFIL03 Dorms V-Ex');Check ($n.Count -eq 0) "none listed, none shown $($n -join ',')"
 [void](Exits 'bigmap' 'SCAV');Check ((Friends).Count -eq 0 -and @($win.Canvas.Kinds|Where-Object {$_.Key -eq 'scavexit'}).Count -eq 0) 'nothing of it on the Scav map'
}else{Check ($f.Count -eq 0 -and @($win.Canvas.Kinds|Where-Object {$_.Key -eq 'scavexit'}).Count -eq 0) "no modifier exits in $mode"}
# When exits open (PvP Season): minutes before a raid, a countdown in it (shut = not green), open after; nothing of it in other modes.
$c=$win.Canvas;$tagsF=$c.GetType().GetField('exitTags',$flags);$script:ms=-1;$c.RaidClock=[Func[long]]{[long]$script:ms}
function Exit-Pin($e,$n){@($e|Where-Object {$_.Name -eq $n})[0]}
function Say($p){$o=$false;$c.ExitTime($p,[ref]$o)+$(if($o){' [open]'})}
$e=Exits 'bigmap' 'PMC'
if($mode -eq 'pvp-season'){
 $t=Exit-Pin $e 'Railroad to Reserve';$z=Exit-Pin $e 'ZB-1011';$free=Exit-Pin $e 'UN Checkpoint'
 Check ($t.Opens -eq 10 -and !$t.OpensAbout -and $t.Tag -and $z.Opens -eq 10 -and $z.OpensAbout -and $free.Opens -eq -1 -and $free.Tag) "customs timers: $($t.Tag) $(Say $t) / $(Say $z) / $($free.Tag)"
 $script:ms=-1;$a=$c.ExitShut($t);$script:ms=228000;$b=$c.ExitShut($t);$left=Say $t;$script:ms=599500;$last=Say $t;$script:ms=600000;$d=$c.ExitShut($t);$open=Say $t
 Check (!$a -and $b -and !$d -and $left -match '6:12' -and $last -match '0:01' -and $open -like '*[[]open]') "countdown: $left / $last / $open"
 foreach($id in 'bigmap','woods','interchange','sandbox','tarkovstreets','shoreline','lighthouse'){$script:ms=if($id -eq 'sandbox'){1200000}else{228000};$e=Exits $id 'PMC';Shot "time-$id";$win.Show();$pic=New-Object Drawing.Bitmap($win.Width,$win.Height);$win.DrawToBitmap($pic,(New-Object Drawing.Rectangle(0,0,$win.Width,$win.Height)));$pic.Dispose()
  $r=@($tagsF.GetValue($c));$over=0;$out=0;for($i=0;$i -lt $r.Count;$i++){if($r[$i].X -lt 0 -or $r[$i].Right -gt $c.Width){$out++};for($j=$i+1;$j -lt $r.Count;$j++){if($r[$i].IntersectsWith($r[$j])){$over++}};foreach($u in $tags.GetValue($c)){if($u.Key.IntersectsWith($r[$i])){$over++}}}
  Check ($r.Count -gt 0 -and $over -eq 0 -and $out -eq 0) "$id exit tags $($r.Count) overlapping=$over outside=$out"}
 $e=Exits 'bigmap' 'SCAV';Check (@($e|Where-Object {$_.Opens -ge 0}).Count -eq 0) 'no timers for a scav'
 # The app's own clock: only in a raid, only on that raid's map.
 $app.GetType().GetField('raidStart',$flags).SetValue($app,[long][ModePulse.Input]::GetTickCount64()-90000);Set-Field raidPhase 'started';Set-Field raidMap 'bigmap';$in=$app.RaidClock();Set-Field raidMap 'woods';$other=$app.RaidClock();Set-Field raidMap 'bigmap';Set-Field raidPhase 'ended';$end=$app.RaidClock()
 Check ($in -ge 90000 -and $in -lt 95000 -and $other -eq -1 -and $end -eq -1) "raid clock $in / $other / $end"
}else{Check (@($e|Where-Object {$_.Opens -ge 0 -or $_.Tag}).Count -eq 0) "no timers or tags in $mode"}
$win.Role.SelectedItem='PMC'
# The way to End of the Line: the same steps in every mode; ticks per mode, a later one proves the earlier, taking one back takes the later ones too.
$path=$season['path'];$pr=@($path['rows']);Check ($pr.Count -eq 10 -and @($pr|Where-Object {$_['quest']}).Count -eq 7 -and @($pr|Where-Object {!$_['title'] -or !$_['body']}).Count -eq 0) "path rows $($pr.Count)"
Check (@($pr[4]['maps']).Count -eq 3 -and @($pr[0]['maps'])[0]['id'] -eq 'woods' -and @($pr[2]['maps'])[0]['id'] -eq 'shoreline') 'path: maps to go to'
$P=[ModePulse.SeasonPath];$card=$win.Season;function Done(){,$P::Done($path,$mode,$logs,$Store)};function Tick($i,$on){$P::Tick($path,$i,$on,$mode,$logs,$Store)}
[ModePulse.Quests]::CacheFile=Join-Path $Store 'quest-log-index.json';$switch={param($s,$e) Pick $e.MapId} # what the helper does when the window asks for another map
$win.add_ShareMapRequested($switch);$win.add_StoryLocateRequested({param($s,$e) Pick $e.MapId;[void]$win.Canvas.FocusStory($e.Id)});$win.add_StoryChanged({[void]$load.Invoke($app,@())})
$win.OpenSeason();$card.SetTab(3);Shot 'path-start'
[ModePulse.Story]::AddedQuests.Clear();[void][ModePulse.Story]::AddedQuests.Add('s2-gh-retreat')
Tick 2 $true;$d=Done;Check ($d[0] -and $d[1] -and $d[2] -and !$d[3] -and $P::Now($path,$d) -eq 4) 'the intercom proves Jaeger and level 2'
Tick 3 $true;Check ([ModePulse.Story]::AddedQuests.Contains('s2-gh-trails')) 'the next quest goes on the map';Tick 4 $true;Tick 7 $true;$d=Done;Check ($P::Now($path,$d) -eq 6 -and $d[7] -and !$d[6] -and !$d[5]) 'one trial of three'
Pick 'woods';$win.OpenSeason();$card.SetTab(3);Shot 'path-middle';Tick 6 $true;Tick 8 $true;$d=Done;Check ($P::Now($path,$d) -eq 7 -and $d[5] -and [ModePulse.Quests]::DoneByHand($mode,'s2-gh-skin')) 'three trials: the door opens, In Beast''s Skin is done'
Pick 'woods';$win.OpenSeason();$card.SetTab(3);Shot 'path-open';Tick 9 $true;Check ($P::Now($path,(Done)) -eq 8) 'all done';Tick 3 $false;$d=Done;Check ($P::Now($path,$d) -eq 4 -and !$d[4] -and !$d[9]) 'taking a step back takes the later ones too'
# A map pill: switches the map, puts the quest there. The intercom is on Shoreline.
$go=$win.GetType().GetMethod('GoSeasonStep',$flags);function Go($i,$m){$x=New-Object object[] 2;$x[0]=$pr[$i];$x[1]=$m;[void]$go.Invoke($win,$x)}
Go 4 'lighthouse';Check ($win.MapId -eq 'lighthouse' -and !$c.SeasonOpen -and @($c.QuestAll|Where-Object {$_.Ref -match 's2-gh-trails'}).Count -eq 1) "pill: Trails on $($win.MapId)";Shot 'path-go'
Go 2 'shoreline';Check ($win.MapId -eq 'shoreline' -and $c.StoryFocus -eq $pr[2]['story']) "pill: intercom on $($win.MapId)";Shot 'path-intercom'
Tick 0 $false
$win.Dispose()
if($bad){throw "$bad failed"};'map season: all passed'
