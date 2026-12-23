# Map-select "what to bring" card (companion/MapPrep.cs): screen reading, which quests and items it lists, and the drawing.
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'helper_test_load.ps1')
function Assert($ok,$why){if(!$ok){throw "FAIL: $why"}}
$S=[ModePulse.MapSelect]
foreach($t in '맵 선택','SELECT LOCATION','Map selection','ВЫБОР КАРТЫ','맵 선 택'){Assert ($S::IsTitle($t)) "title $t"}
foreach($t in '플리마켓','ITEM SEARCH','맵','캐릭터 선택',''){Assert (!$S::IsTitle($t)) "not a title: $t"}
$names=@{'인터체인지'='interchange';'인터채인지'='interchange';'CUSTOMS'='bigmap';'세관'='bigmap';'공장'='factory4_day';'야간 공장'='factory4_day';'그라운드 제로'='sandbox';'타르코프 시내'='tarkovstreets';'ЛЕС'='woods';'해안선'='shoreline';'35 MIN'='';'서버 설정'=''}
foreach($n in $names.Keys){$r=$S::MapOf([string[]]@($n));Assert ($r -eq $names[$n]) "map name '$n' -> '$r'"}
# A drawn screen (white letters on a dark, uneven background), read with Windows OCR; the second look reads nothing again.
$engine=[ModePulse.WinOcr]::Engine('ko')
if($engine){foreach($z in @(1366,768),@(1920,1080),@(3440,1440)){$w=$z[0];$h=$z[1];$f=New-Object Drawing.Bitmap $w,$h;$g=[Drawing.Graphics]::FromImage($f);$g.Clear([Drawing.Color]::FromArgb(18,34,40));$g.TextRenderingHint='AntiAlias'
  $font=New-Object Drawing.Font '맑은 고딕',([single]($h*.044)),([Drawing.FontStyle]::Bold),([Drawing.GraphicsUnit]::Pixel);$mid=New-Object Drawing.StringFormat;$mid.Alignment='Center'
  $g.DrawString('맵 선택',$font,[Drawing.Brushes]::White,[single]($w/2),[single]($h*.014),$mid);$g.DrawString('인터체인지',$font,[Drawing.Brushes]::White,[single]($w/2+$h*.222),[single]($h*.362));$g.Dispose()
  $cut=[Func[Drawing.Rectangle,Drawing.Bitmap]]{param($r)$f.Clone($r,[Drawing.Imaging.PixelFormat]::Format32bppArgb)}
  $a=$S::Look($engine,$f.Size,$cut,$null);Assert ($a.Open -and $a.Map -eq 'interchange') "read ${w}x$h open=$($a.Open) map=$($a.Map)"
  $b=$S::Look($null,$f.Size,$cut,$a);Assert ($b.Open -and $b.Map -eq 'interchange') 'unchanged letters are not read again'
  $e=New-Object Drawing.Bitmap $w,$h;$cut2=[Func[Drawing.Rectangle,Drawing.Bitmap]]{param($r)$e.Clone($r,[Drawing.Imaging.PixelFormat]::Format32bppArgb)};Assert (!$S::Look($engine,$e.Size,$cut2,$a).Open) 'another screen closes it'}}
# A slow fade (each look differs little from the one before) still ends in a fresh read; unknown text is tried again, not forever.
if($engine){$w=1920;$h=1080;$font=New-Object Drawing.Font '맑은 고딕',([single]($h*.044)),([Drawing.FontStyle]::Bold),([Drawing.GraphicsUnit]::Pixel);$mid=New-Object Drawing.StringFormat;$mid.Alignment='Center'
 $frame={param($name,$level,$old,$oldLevel)$f=New-Object Drawing.Bitmap $w,$h;$g=[Drawing.Graphics]::FromImage($f);$g.Clear([Drawing.Color]::FromArgb(12,20,24));$g.TextRenderingHint='AntiAlias';$g.DrawString('맵 선택',$font,[Drawing.Brushes]::White,[single]($w/2),[single]($h*.014),$mid)
  foreach($t in @($old,$oldLevel),@($name,$level)){if($t[1] -gt 0){$g.DrawString($t[0],$font,(New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb($t[1],255,255,255))),[single]($w/2+$h*.222),[single]($h*.362))}};$g.Dispose();$f}
 $st=$null;$steps=@();foreach($i in 0..40){$steps+=,@([int]($i*255/40),[int](255-$i*255/40))};foreach($v in $steps){$f=& $frame '세관' $v[0] '리저브' $v[1];$cut=[Func[Drawing.Rectangle,Drawing.Bitmap]]{param($r)$f.Clone($r,[Drawing.Imaging.PixelFormat]::Format32bppArgb)};$st=$S::Look($engine,$f.Size,$cut,$st);if($v[0] -eq 0){Assert ($st.Map -eq 'rezervbase') "fade start $($st.Map)"}}
 foreach($i in 1..3){$st=$S::Look($engine,$f.Size,$cut,$st)};Assert ($st.Map -eq 'bigmap') "after a slow fade: '$($st.Map)'"
 $f=& $frame '모르는 글자' 255 '' 0;$cut=[Func[Drawing.Rectangle,Drawing.Bitmap]]{param($r)$f.Clone($r,[Drawing.Imaging.PixelFormat]::Format32bppArgb)};foreach($i in 1..3){$st=$S::Look($engine,$f.Size,$cut,$st)};Assert ($st.Map -eq '' -and $st.NameTries -eq 2) 'unknown name tried three times'
 $st=$S::Look($null,$f.Size,$cut,$st);Assert ($st.Open -and $st.Map -eq '') 'then left alone'}
# The character screen before it: the light plate says SCAV or PMC, and the map screen after it remembers.
if($engine){foreach($side in 'PMC','SCAV'){$w=1920;$h=1080;$f=New-Object Drawing.Bitmap $w,$h;$g=[Drawing.Graphics]::FromImage($f);$g.Clear([Drawing.Color]::FromArgb(12,24,28));$g.TextRenderingHint='AntiAlias'
  $font=New-Object Drawing.Font '맑은 고딕',([single]($h*.044)),([Drawing.FontStyle]::Bold),([Drawing.GraphicsUnit]::Pixel);$small=New-Object Drawing.Font '맑은 고딕',([single]($h*.024)),([Drawing.FontStyle]::Regular),([Drawing.GraphicsUnit]::Pixel);$mid=New-Object Drawing.StringFormat;$mid.Alignment='Center';$mid.LineAlignment='Center'
  $g.DrawString('캐릭터 선택',$font,[Drawing.Brushes]::White,[single]($w/2),[single]($h*.044),$mid);foreach($p in 'PMC','SCAV'){$x=$w/2+$h*$(if($p -eq 'PMC'){.209}else{-.208});if($p -eq $side){$g.FillRectangle((New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb(205,196,165))),[single]($x-$h*.069),[single]($h*.619),[single]($h*.138),[single]($h*.034));$ink=[Drawing.Brushes]::Black}else{$ink=[Drawing.Brushes]::LightGray};$g.DrawString($p,$small,$ink,[single]$x,[single]($h*.637),$mid)};$g.Dispose()
  $cut=[Func[Drawing.Rectangle,Drawing.Bitmap]]{param($r)$f.Clone($r,[Drawing.Imaging.PixelFormat]::Format32bppArgb)};$c=$S::Look($engine,$f.Size,$cut,$null);Assert ($c.Character -and !$c.Open -and $c.Side -eq $side) "side $side -> $($c.Side) character=$($c.Character)"
  $e=New-Object Drawing.Bitmap $w,$h;$cut2=[Func[Drawing.Rectangle,Drawing.Bitmap]]{param($r)$e.Clone($r,[Drawing.Imaging.PixelFormat]::Format32bppArgb)};Assert ($S::Look($engine,$e.Size,$cut2,$c).Side -eq $side) 'the side is remembered on the next screens'}}
# Quests: only this map, most items first; hidden quests and ticked objectives left out; optional keys left out.
$quests=(New-Object Web.Script.Serialization.JavaScriptSerializer).DeserializeObject('{"one":{"name":"하나","bring":[{"maps":["bigmap"],"kind":"item","id":"m","name":"마커","n":1,"text":"t1","sub":""}],"steps":[{"text":"t1","maps":["bigmap"]}],"needed":[]},"many":{"name":"여럿","bring":[{"maps":["bigmap"],"kind":"item","id":"c","name":"카메라","n":1,"text":"c1","sub":""},{"maps":["bigmap"],"kind":"item","id":"c","name":"카메라","n":1,"text":"c2","sub":""},{"maps":["bigmap"],"kind":"item","id":"l","name":"라이터","n":1,"text":"l1","sub":""},{"maps":["woods"],"kind":"item","id":"x","name":"다른 맵","n":1,"text":"x1","sub":""}],"steps":[{"text":"c1","maps":["bigmap"]},{"text":"c2","maps":["bigmap"]},{"text":"l1","maps":["bigmap"]}],"needed":[{"map":"bigmap","keys":[{"id":"k","name":"303호실 열쇠 (Dorm room 303 key)","need":"unknown"},{"id":"o","name":"선택 열쇠","need":"optional"}]}]},"other":{"name":"삼림만","bring":[{"maps":["woods"],"kind":"item","id":"x","name":"금목걸이","n":3,"text":"w","sub":""}],"steps":[],"needed":[]}}')
$all=[string[]]@('one','many','other','unknown')
$l=[ModePulse.MapPrep]::For('bigmap',$quests,$all);Assert ($l.Count -eq 2 -and $l[0].Name -eq '여럿') 'the quest with the most comes first, other maps are left out'
Assert (($l[0].Items|ForEach-Object {"$($_.Name)x$($_.Count)"}) -join ',' -eq '카메라x2,라이터x1,303호실 열쇠x1') "items: $(($l[0].Items|ForEach-Object {"$($_.Name)x$($_.Count)"}) -join ',')"
[void][ModePulse.Story]::DoneSteps.Add([ModePulse.Story]::StepKey('many','c1'));Assert ([ModePulse.MapPrep]::For('bigmap',$quests,$all)[0].Items[0].Count -eq 1) 'a ticked objective lowers the count'
foreach($x in 'c2','l1'){[void][ModePulse.Story]::DoneSteps.Add([ModePulse.Story]::StepKey('many',$x))};Assert ([ModePulse.MapPrep]::For('bigmap',$quests,$all).Count -eq 1) 'all ticked: the quest and its keys go'
[ModePulse.Story]::DoneSteps.Clear();[void][ModePulse.Story]::HiddenQuests.Add('many');$l=[ModePulse.MapPrep]::For('bigmap',$quests,$all);Assert ($l.Count -eq 1 -and $l[0].Name -eq '하나') 'a quest hidden on the map is not listed';[ModePulse.Story]::HiddenQuests.Clear()
# The card never grows past the space it has, however many quests there are.
$big=New-Object 'System.Collections.Generic.List[ModePulse.PrepQuest]';foreach($i in 1..30){$q=New-Object ModePulse.PrepQuest;$q.Name="퀘스트 $i";$it=New-Object ModePulse.PrepItem;$it.Id="none$i";$it.Name='아주 긴 이름을 가진 물건이라 두 줄이 되는 경우';$it.Count=2;$q.Items.Add($it);$big.Add($q)}
$c=[ModePulse.MapPrep]::Card('세관 준비물',$big,1,900);Assert ($c -ne $null -and $c.Height -le 900) 'card fits'
# Pointing at a quest: only this map's objectives, text without spaces wraps, a long story never outgrows the screen.
$tipQ=(New-Object Web.Script.Serialization.JavaScriptSerializer).DeserializeObject('{"name":"퀘스트","brief":"BRIEF","steps":[{"text":"세관에서 하기","maps":["bigmap"],"optional":false},{"text":"삼림에서 하기","maps":["woods"],"optional":false}]}')
$tip={param($max)[ModePulse.PrepTip]::Draw($tipQ,'스키어',$null,'bigmap','q',1,$max)}
$tipQ['brief']='';$t1=& $tip 900;$tipQ['steps'][1]['maps']=@('bigmap');$t2=& $tip 900;Assert ($t2.Height -gt $t1.Height-10 -and $t1.Width -eq $t2.Width) 'tip lists the objectives of this map'
$tipQ['steps'][0]['text']='物'*60;$t3=& $tip 900;Assert ($t3.Height -gt $t2.Height+30) 'text without spaces wraps to more lines'
$tipQ['brief']='이야기 '*200;$t4=& $tip 900;$t5=& $tip ($t4.Height-5);Assert ($t4.Height -gt $t3.Height -and $t5.Height -lt $t4.Height) 'the story is shortened when space is short'
# Ticks: a ticked quest folds without resizing the others, a click finds its box, and the ticks last until a PMC raid is played.
$three=New-Object 'System.Collections.Generic.List[ModePulse.PrepQuest]';foreach($i in 0..2){$three.Add($big[$i])}
$open=[ModePulse.MapPrep]::Card('세관 준비물',$three,1,900);$first=$three[0].Box;$w=$first.Width;Assert ($first.Height -gt 50) 'open box';$three[0].Packed=$true;$fold=[ModePulse.MapPrep]::Card('세관 준비물',$three,1,900)
Assert ($fold.Height -lt $open.Height -and $three[0].Box.Y -eq $first.Y -and $three[0].Box.Height -lt 45 -and $three[1].Box.Width -eq $w) 'ticked quest folds in place'
Assert ($three[0].Packed) 'measuring keeps the ticks'
$file=Join-Path ([IO.Path]::GetTempPath()) ('prep-'+[Guid]::NewGuid().ToString('N')+'.json');$key=[ModePulse.PackedQuests]::Key('pve','bigmap','many')
$p=New-Object ModePulse.PackedQuests $file;$p.Toggle($key);$p=New-Object ModePulse.PackedQuests $file;Assert ($p.Has($key)) 'ticks survive a restart'
$p.Raid('r1',$true);Assert ($p.Has($key)) 'a Scav raid keeps the ticks'
$p.Raid('r2',$false);Assert (!$p.Has($key)) 'a PMC raid opens everything again'
$p.Toggle($key);$p.Raid('r2',$false);$p=New-Object ModePulse.PackedQuests $file;$p.Raid('r2',$false);Assert ($p.Has($key)) 'the same raid never clears the next preparation'
$p.Toggle($key);Assert (!$p.Has($key)) 'untick'
# The real window: clicks and hover by message, never the focus.
$win=New-Object ModePulse.PrepWindow;$win.Quests=$three;$script:picked='';$win.add_Picked({param($q)$script:picked=$q.Name});[void]$win.Handle
Add-Type -Namespace T -Name U -MemberDefinition '[DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr h,int m,IntPtr w,IntPtr l);[DllImport("user32.dll")] public static extern int GetWindowLong(IntPtr h,int i);'
$b=$three[1].Box;$at=[IntPtr](($b.X+5) -bor (($b.Y+5) -shl 16));[void][T.U]::SendMessage($win.Handle,0x201,[IntPtr]1,$at);Assert ($script:picked -eq $three[1].Name) "click picked '$($script:picked)'"
$script:picked='';[void][T.U]::SendMessage($win.Handle,0x201,[IntPtr]1,[IntPtr]0);Assert ($script:picked -eq '') 'a click beside the boxes does nothing'
# The eye hides a quest (map too), the "N hidden" line lists them again, a hidden row comes back wherever it is clicked.
$script:eye='';$win.add_EyePicked({param($q)$script:eye=$q.Name});$e=$three[1].Eye;$script:picked='';$at=[IntPtr](($e.X+5) -bor (($e.Y+5) -shl 16));[void][T.U]::SendMessage($win.Handle,0x201,[IntPtr]1,$at);Assert ($script:eye -eq $three[1].Name -and $script:picked -eq '') 'the eye does not tick'
$script:eye='';[void][T.U]::SendMessage($win.Handle,0x203,[IntPtr]1,$at);Assert ($script:eye -eq '') 'a double click hides one quest only'
[void][ModePulse.Story]::HiddenQuests.Add('many');$h=[ModePulse.MapPrep]::For('bigmap',$quests,$all,$true);[ModePulse.Story]::HiddenQuests.Clear();Assert ($h.Count -eq 2 -and $h[1].Name -eq '여럿' -and $h[1].Hidden) 'hidden quests come last when asked for'
$foot=New-Object ModePulse.PrepQuest;$foot.Id='';$foot.Name='숨김 1개';$foot.Footer=$true;$h.Insert(1,$foot);$hc=[ModePulse.MapPrep]::Card('세관 준비물',$h,1,900);Assert ($hc -and $h[1].Box.Height -gt 15 -and $h[1].Box.Y -gt $h[0].Box.Y -and $h[2].Box.Y -gt $h[1].Box.Y -and $h[2].Eye -eq $h[2].Box -and $h[1].Eye.IsEmpty) 'footer and hidden row placed'
$only=New-Object 'System.Collections.Generic.List[ModePulse.PrepQuest]';$only.Add($foot);Assert ([ModePulse.MapPrep]::Card('세관 준비물',$only,1,900) -ne $null) 'a card with only the hidden line'
foreach($n in 1..3){$big.Add($h[2])};$big.Insert(30,$foot);$c=[ModePulse.MapPrep]::Card('세관 준비물',$big,1,900);Assert ($c -and $c.Height -le 900 -and $foot.Box.Height -gt 15) 'a long list keeps the hidden line'
$ex=[T.U]::GetWindowLong($win.Handle,-20);Assert (($ex -band 0x08000000) -and !($ex -band 0x20) -and [int][T.U]::SendMessage($win.Handle,0x21,[IntPtr]0,[IntPtr]0) -eq 3) 'clickable, but never activated';$win.Hide()
$bmp=New-Object Drawing.Bitmap 120,80;$win.ShowBitmap($bmp,-3000,-3000);Assert ($win.Visible -and $win.Width -eq 120 -and $win.Height -eq 80 -and $win.Left -eq -3000) "shown at its size $($win.Bounds)";$win.Hide();$win.ShowBitmap($bmp,-2900,-3000);Assert ($win.Visible -and $win.Left -eq -2900) 'shown again';$win.Dispose()
'map_prep_tests PASS'
