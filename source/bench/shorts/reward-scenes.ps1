# Pictures for the "quest rewards" short: the app's own drawing (companion/MapPrep.cs) with rewards and the pick-one comparison. powershell -File reward-scenes.ps1 -Repo <repo> -Out <dir>
param($Repo,$Out)
$ErrorActionPreference='Stop';$env:BLUEASH_TEST_LANGUAGE='ko';. "$Repo\source\helper_test_load.ps1"
$bf=[Reflection.BindingFlags]'Static,NonPublic,Public,Instance';[void][BlueAshUi.UiFont]::Load("$Repo\BlueAsh.exe",'ko');[void](New-Item -ItemType Directory -Force $Out)
$store="$env:LOCALAPPDATA\BlueAsh";$root=[ModePulse.FandomMarkers].GetMethod('Parsed',$bf).Invoke($null,@("$store\quest-places-pve.json"));$quests=$root["quests"]
[ModePulse.Story]::DoneSteps.Clear();[ModePulse.Story]::HiddenQuests.Clear();$k=[single]2.6

$logs='C:\Battlestate Games\Escape from Tarkov\Logs';$T=[ModePulse.Quests].Assembly.GetTypes()|Where-Object{$_.GetMethod('ItemWorth',$bf)}|Select-Object -First 1
$app=[Runtime.Serialization.FormatterServices]::GetUninitializedObject($T);foreach($n in 'store'){$fd=$T.GetField($n,$bf);if($fd){$fd.SetValue($app,$store)}}
foreach($fd in $T.GetFields($bf)){if(!$fd.IsStatic -and $fd.FieldType.Name -like 'Dictionary*' -and $null -eq $fd.GetValue($app)){$fd.SetValue($app,[Activator]::CreateInstance($fd.FieldType))}}
$m=$T.GetMethod('ItemWorth',$bf);[ModePulse.Quests]::ItemWorth=[Delegate]::CreateDelegate([Func[string,string,double]],$app,$m);[void][ModePulse.Quests]::ItemWorth.Invoke("pve","5447a9cd4bdc2dbd208b4567");Start-Sleep 3;try{[void]$T.GetMethod("PriceBook",$bf).Invoke($app,@("pve"))}catch{"$($_.Exception.InnerException)"};"worth of an M4: $([ModePulse.Quests]::ItemWorth.Invoke('pve','5447a9cd4bdc2dbd208b4567'))"
$bg=New-Object Drawing.Bitmap "$Repo\source\bench\shorts\img\bg.png";$tiny=New-Object Drawing.Bitmap 48,27;$g=[Drawing.Graphics]::FromImage($tiny);$g.InterpolationMode='HighQualityBicubic';$g.DrawImage($bg,0,0,48,27);$g.Dispose()
$want=@{bigmap='큰 손','떡밥 뿌리기','황금빛 스웩','시청자 확보','과거에서 온 배달','애국자를 위한 일거리','퍼니셔 - 파트 1'}
$ids=[string[]]@($want.bigmap|ForEach-Object{$n=$_;@($quests.Keys|Where-Object{[string]$quests[$_]['name'] -eq $n})[0]}|Where-Object{$_})
$l=[ModePulse.MapPrep]::For('bigmap',$quests,$ids);foreach($e in $l){$c=[ModePulse.Quests]::Choices($root,'pve',$e.Id);$e.Pick=$(if($c){$c.Rows.Count}else{0});foreach($i in $e.Items){if([ModePulse.MapPrep]::Missing($i)){[ModePulse.MapPrep]::Fetch($i)}}}
$sh=[int](12*$k);$card=[ModePulse.MapPrep]::Card('세관 준비물',$l,$k,2050,-1,$false);$W=$card.Width+[int](380*$k);$H=$card.Height+20
$soft=New-Object Drawing.Bitmap $W,$H;$g=[Drawing.Graphics]::FromImage($soft);$g.InterpolationMode='HighQualityBicubic';$g.DrawImage($tiny,-60,-60,$W+120,$H+120);$g.Dispose()
$meta=@{w=$W;h=$H;rows=@()}
function Save($hot,$file){$c=[ModePulse.MapPrep]::Card('세관 준비물',$l,$k,2050,$hot,$false);$c.SetResolution(96,96);$o=New-Object Drawing.Bitmap $soft;$o.SetResolution(96,96);$g=[Drawing.Graphics]::FromImage($o);$g.DrawImage($c,6,6,$c.Width,$c.Height);$g.Dispose();$o.Save("$Out\$file");$o.Dispose();$c.Dispose()}
Save -1 'list.png'
for($n=0;$n -lt $l.Count;$n++){$e=$l[$n];Save $n "hot$n.png";$d=$quests[$e.Id];$tid=[string]$d['trader'];$f="$store\icons\trader-$tid.png";$face=if(Test-Path $f){New-Object Drawing.Bitmap $f}else{$null}
 $rw=[ModePulse.MapPrep]::Rewards([ModePulse.Quests]::Rewards($d,$logs,$store));foreach($i in $rw){if([ModePulse.MapPrep]::Missing($i)){[ModePulse.MapPrep]::Fetch($i)}}
 $ch=[ModePulse.Quests]::Choices($root,'pve',$e.Id);$t=[ModePulse.PrepTip]::Draw($d,[string]$root['traders'][$tid],$face,'bigmap',$e.Id,$k,2000,$rw,$ch);$t.Save("$Out\tip$n.png")
 $meta.rows+=@{name=[string]$e.Name;y=$e.Box.Y+6;h=$e.Box.Height;x=6+$card.Width-2*$sh+14;tw=$t.Width;th=$t.Height;v=$(if($ch){($ch.Rows|ForEach-Object{"$($_.Name)=$($_.Value)"}) -join ';'}else{''})};$t.Dispose()}
$meta|ConvertTo-Json -Depth 4|Out-File "$Out\meta.json" -Encoding utf8;Get-Content "$Out\meta.json" -Raw
