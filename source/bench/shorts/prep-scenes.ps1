# Pictures for the "what to bring" short: the app's own drawing code (companion/MapPrep.cs) over a real map-selection screen.
# powershell -File prep-scenes.ps1 -Repo <repo>
param($Repo)
$ErrorActionPreference='Stop';$env:BLUEASH_TEST_LANGUAGE='ko';. "$Repo\source\helper_test_load.ps1"
$P="$Repo\source\bench\shorts\img";$bf=[Reflection.BindingFlags]'Static,NonPublic,Public';[void][BlueAshUi.UiFont]::Load("$Repo\BlueAsh.exe",'ko')
$root=[ModePulse.FandomMarkers].GetMethod('Parsed',$bf).Invoke($null,@("$env:LOCALAPPDATA\BlueAsh\quest-places-pve.json"));$Q=$root['quests']
[ModePulse.Story]::DoneSteps.Clear();[ModePulse.Story]::HiddenQuests.Clear()
$want=@{interchange='퀵서비스','거부할 수 없는','아는 것이 힘이다','타르코프의 저격수 - 파트 1';bigmap='황금빛 스웩','떡밥 뿌리기','시청자 확보','큰 손','과거에서 온 배달','애국자를 위한 일거리','퍼니셔 - 파트 1'}
function List($m){$ids=[string[]]@($want[$m]|ForEach-Object{$n=$_;@($Q.Keys|Where-Object{[string]$Q[$_]['name'] -eq $n})[0]}|Where-Object{$_});$l=[ModePulse.MapPrep]::For($m,$Q,$ids);foreach($q in $l){$q.Pick=0;foreach($i in $q.Items){if([ModePulse.MapPrep]::Missing($i)){[ModePulse.MapPrep]::Fetch($i)}}};,$l}
$k=[single]2;$sh=24;$X=20;$top=13;$bg=New-Object Drawing.Bitmap "$P\bg.png";$bg.SetResolution(96,96)
$jpg=[Drawing.Imaging.ImageCodecInfo]::GetImageEncoders()|Where-Object MimeType -eq 'image/jpeg';$ep=New-Object Drawing.Imaging.EncoderParameters 1;$ep.Param[0]=New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality),([long]95)
# Another map's list must not stand beside "인터체인지": the same screen, out of focus.
$tiny=New-Object Drawing.Bitmap 48,27;$g=[Drawing.Graphics]::FromImage($tiny);$g.InterpolationMode='HighQualityBicubic';$g.DrawImage($bg,0,0,48,27);$g.Dispose();$soft=New-Object Drawing.Bitmap 3840,2160;$soft.SetResolution(96,96);$g=[Drawing.Graphics]::FromImage($soft);$g.InterpolationMode='HighQualityBicubic';$g.DrawImage($tiny,-40,-40,3920,2240);$g.Dispose()
function Frame($back,$title,$l,$hot,$eye,$draw,$crop,$file){$o=New-Object Drawing.Bitmap 3840,2160;$o.SetResolution(96,96);$g=[Drawing.Graphics]::FromImage($o);$g.DrawImage($back,0,0,3840,2160);$c=[ModePulse.MapPrep]::Card($title,$l,$k,[int](2160*.95)-$top,$hot,$eye);$c.SetResolution(96,96);$g.DrawImage($c,$X,$top,$c.Width,$c.Height);if($draw){& $draw $g $c};$g.Dispose()
 $z=$o.Clone($crop,$o.PixelFormat);$z.Save($file,$jpg,$ep);$size="$($c.Width)x$($c.Height)";$z.Dispose();$o.Dispose();$c.Dispose();$size}
function Cursor($g,$cx,$cy,$s){$g.SmoothingMode='AntiAlias';$pts=@(@(0,0),@(0,17),@(4,13.4),@(6.6,19.4),@(9.2,18.2),@(6.7,12.4),@(12,12.2))|ForEach-Object{New-Object Drawing.PointF ([single]($cx+$_[0]*$s)),([single]($cy+$_[1]*$s))};$g.FillPolygon([Drawing.Brushes]::White,[Drawing.PointF[]]$pts);$g.DrawPolygon((New-Object Drawing.Pen ([Drawing.Color]::Black),($s*.9)),[Drawing.PointF[]]$pts)}
$full=New-Object Drawing.Rectangle 0,0,2300,1700
$a=List 'interchange';"interchange $($a.Count) $(Frame $bg '인터체인지 준비물' $a -1 $false $null $full "$P\p1.jpg")";$a|ForEach-Object{"  $($_.Name) $($_.Box)"}
$b=List 'bigmap';$tall=New-Object Drawing.Rectangle 0,0,1700,2100;"bigmap $($b.Count) $(Frame $soft '세관 준비물' $b -1 $false $null $tall "$P\p2.jpg")";$b|ForEach-Object{"  $($_.Name) $($_.Box) $($_.Tick) $($_.Eye)"}
# Pointing at a quest: what to do on this map (as released: no rewards yet).
$hot=0;for($i=0;$i -lt $a.Count;$i++){if($a[$i].Name -eq '아는 것이 힘이다'){$hot=$i}}
$tip={param($g,$c)$q=$Q[$a[$hot].Id];$tid=[string]$q['trader'];$f="$env:LOCALAPPDATA\BlueAsh\icons\trader-$tid.png";$face=if(Test-Path $f){New-Object Drawing.Bitmap $f}else{$null};$t=[ModePulse.PrepTip]::Draw($q,[string]$root['traders'][$tid],$face,'interchange',$a[$hot].Id,$k,2000);$t.SetResolution(96,96);$tx=$X+$c.Width-2*$sh+16;$ty=$top+$a[$hot].Box.Y-$sh;$g.DrawImage($t,$tx,$ty,$t.Width,$t.Height);"tip $tx $ty $($t.Width) $($t.Height)"|Out-File "$P\tip.txt";Cursor $g ($X+$a[$hot].Box.X+420) ($top+$a[$hot].Box.Y+110) 3.4}
"tip $(Frame $bg '인터체인지 준비물' $a $hot $false $tip $full "$P\p4.jpg")";Get-Content "$P\tip.txt"
# Hiding one: the eye.
$h=3;$eye={param($g,$c)Cursor $g ($X+$b[$h].Eye.X+$b[$h].Eye.Width*.5) ($top+$b[$h].Eye.Y+$b[$h].Eye.Height*.5) 3.4};"eye $(Frame $soft '세관 준비물' $b $h $true $eye $tall "$P\p5.jpg")"
# Ticking three quests: 30 frames a second, the pointer glides and presses.
New-Item -ItemType Directory -Force "$P\tick"|Out-Null;$n=0;$px=700.0;$py=1500.0;$region=New-Object Drawing.Rectangle 0,0,1500,1560
foreach($t in 0,1,2){[void](Frame $soft '세관 준비물' $b -1 $false $null $region "$P\tmp.jpg");$tx=$X+$b[$t].Tick.X+$b[$t].Tick.Width*.5;$ty=$top+$b[$t].Tick.Y+$b[$t].Tick.Height*.5;$sx=$px;$sy=$py
 foreach($i in 1..18){$e=$i/18.0;$e=$e*$e*(3-2*$e);$px=$sx+($tx-$sx)*$e;$py=$sy+($ty-$sy)*$e;$on=-1;for($j=0;$j -lt $b.Count;$j++){$r=$b[$j].Box;if($px-$X -ge $r.X -and $px-$X -lt $r.Right -and $py-$top -ge $r.Y -and $py-$top -lt $r.Bottom){$on=$j}};$n++;$cx=$px;$cy=$py;[void](Frame $soft '세관 준비물' $b $on $false {param($g,$c)Cursor $g $cx $cy 3.4} $region ("$P\tick\{0:0000}.jpg" -f $n))}
 $b[$t].Packed=$true;foreach($i in 1..8){$n++;[void](Frame $soft '세관 준비물' $b $t $false {param($g,$c)Cursor $g $cx $cy $(if($i -lt 4){3.1}else{3.4})} $region ("$P\tick\{0:0000}.jpg" -f $n))}}
"frames $n"
