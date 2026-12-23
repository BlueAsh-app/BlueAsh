# Site pictures of the inspect-window cards: a real game screenshot of an inspect window (-Base: 2300x1322 crop, window at
# 204,20) with the helper's own cards and tiles drawn on it, from this PC's price / barter / craft data.
# cable = the screenshot as taken; bank, key = the same window with that item's picture and text put in.
param([string]$Base,[string]$Pics,[string]$Out,[string]$Lang='ko')
$ErrorActionPreference='Stop';$env:BLUEASH_TEST_LANGUAGE=$Lang
. (Join-Path $PSScriptRoot '..\helper_test_load.ps1')
[ModeSwitchPrice.Language]::Code=$Lang
$store=$env:LOCALAPPDATA+'\BlueAsh';$ko=$Lang -eq 'ko';$js=New-Object Web.Script.Serialization.JavaScriptSerializer;$js.MaxJsonLength=[int]::MaxValue;$names=$js.DeserializeObject([IO.File]::ReadAllText("$Pics\$Lang.json"))['data'];$fmtT=[ModeSwitchPrice.Language].GetMethod('T',[type[]]@([string],[object[]]))
function Say([string]$t,[object[]]$v){if($v){$fmtT.Invoke($null,@($t,$v))}else{[ModeSwitchPrice.Language]::T($t)}}
$all=[Reflection.BindingFlags]'Instance,NonPublic,Public';$app=New-Object ModeSwitchPrice.PriceApp $PID;$type=$app.GetType()
$cat=New-Object ModeSwitchPrice.Catalog('pve',$store,'ko');[void]$cat.LoadCache();$tq=New-Object ModeSwitchPrice.TaskIndex('pve',$store);[void]$tq.LoadCache();if($Lang -ne 'ko'){$tq.RefreshIfStale([TimeSpan]::FromDays(3));foreach($n in 1..60){if($tq.Stations -and @($tq.Stations).Count){break};Start-Sleep -Milliseconds 500}};$rc=New-Object ModeSwitchPrice.Recipes('pve',$store);[void]$rc.LoadCache()
$type.GetField('catalogs',$all).GetValue($app)['pve']=$cat;$type.GetField('tasks',$all).GetValue($app)['pve']=$tq;$type.GetField('recipes',$all).GetValue($app)['pve']=$rc;$type.GetField('histories',$all).GetValue($app)['pve']=New-Object ModePulse.QuestHistory('','pve')
$th=60;$wL=208;$wR=1803;$wT=23;$wB=676;$mid=[int]($wT+$th*2.95-($th*1.2+4)/2);$size=[int]($th*0.95);$gap=[Math]::Max(4,[int][Math]::Floor($size/5))
function C($a,$r,$g,$b){[Drawing.Color]::FromArgb($a,$r,$g,$b)}
function Window($g,$pic,$title,$kind,$kg,$desc,$zoom){
 # the picture panel: black with the game's faint diagonal stripes, brightest in the middle
 $w=1592;$h=610;$p=New-Object Drawing.Bitmap $w,$h;$pg=[Drawing.Graphics]::FromImage($p);$pg.Clear([Drawing.Color]::Black);$pg.SmoothingMode='AntiAlias'
 $pen=New-Object Drawing.Pen (C 255 46 46 46),9;for($x=-$h;$x -lt $w;$x+=24){$pg.DrawLine($pen,$x,0,$x+$h,$h)}
 $path=New-Object Drawing.Drawing2D.GraphicsPath;$path.AddEllipse(-340,-130,$w+680,$h+260);$fade=New-Object Drawing.Drawing2D.PathGradientBrush $path;$fade.CenterColor=(C 0 0 0 0);$fade.SurroundColors=@((C 255 0 0 0));$pg.FillRectangle($fade,0,0,$w,$h)
 $g.DrawImage($p,204,66,$w,$h)
 $white=New-Object Drawing.SolidBrush (C 255 222 226 226);$grey=New-Object Drawing.SolidBrush (C 255 112 116 116);$black=New-Object Drawing.SolidBrush ([Drawing.Color]::Black);$bar=New-Object Drawing.SolidBrush (C 255 25 28 28)
 $g.FillRectangle($bar,252,24,1420,38);$f1=New-Object Drawing.Font ($(if($ko){'Malgun Gothic'}else{'Bahnschrift'})),27,([Drawing.FontStyle]::Regular),([Drawing.GraphicsUnit]::Pixel);$f2=New-Object Drawing.Font 'Bahnschrift Light',22,([Drawing.FontStyle]::Regular),([Drawing.GraphicsUnit]::Pixel)
 $g.DrawString($title,$f1,$white,252,$(if($ko){24}else{27}));$g.DrawString($kind,$f2,$grey,220,79);$g.DrawImage($script:src,(New-Object Drawing.Rectangle 1612,68,42,42),1612,68,42,42,'Pixel');$right=New-Object Drawing.StringFormat;$right.Alignment='Far';$f3=New-Object Drawing.Font 'Bahnschrift',27,([Drawing.FontStyle]::Regular),([Drawing.GraphicsUnit]::Pixel);$g.DrawString($kg,$f3,$white,1779,77,$right)
 $i=[Drawing.Image]::FromFile($pic);$z=[int](512*$zoom);$g.DrawImage($i,[int](1000-$z/2),[int](392-$z/2),$z,$z);$i.Dispose()
 Below $g $desc
}
function Below($g,$desc){ # what is under the picture: no item-specific rows, only the description
 $black=New-Object Drawing.SolidBrush ([Drawing.Color]::Black);$white=New-Object Drawing.SolidBrush (C 255 205 210 210);$g.FillRectangle($black,206,756,1588,250)
 $f=New-Object Drawing.Font ($(if($ko){'Malgun Gothic'}else{'Bahnschrift Light'})),24,([Drawing.FontStyle]::Regular),([Drawing.GraphicsUnit]::Pixel);$g.DrawString($desc,$f,$white,(New-Object Drawing.RectangleF 230,790,1540,200))}
function Buttons($g){ # the two buttons in English
 if($ko){return};$f=New-Object Drawing.Font 'Bahnschrift',22,([Drawing.FontStyle]::Regular),([Drawing.GraphicsUnit]::Pixel);$w=New-Object Drawing.SolidBrush (C 255 225 230 230)
 foreach($b in @(@(712,252,'ADD TO FAVORITES'),@(1085,262,'DISCARD'))){$c=$script:src.GetPixel($b[0]-6,714);$br=New-Object Drawing.SolidBrush $c;$g.FillRectangle($br,$b[0],700,$b[1]-$(if($b[0] -lt 800){12}else{0}),28);$g.DrawString($b[2],$f,$w,$b[0]+8,701)}}
function Badge($item,$th){ # the grade as ShowPrice words it: value per slot; armour also by class; grenades are emergency gear
 $ps=[ModeSwitchPrice.Loot]::PerSlot($item,0);$gr=[string][ModeSwitchPrice.Loot]::Grade($ps);$sub=Say '칸당 {0}루블' @($ps.ToString('N0'))
 if($item.ArmorClass -ge 4){$buy=![string]::IsNullOrEmpty($item.Buy);$gr=[string][ModeSwitchPrice.Armor]::Better([char]$gr,[ModeSwitchPrice.Armor]::ClassTier($item.ArmorClass,$buy));$sub=(Say $(if($buy){'{0}클래스 · 상인 판매 있음'}else{'{0}클래스 · 상인 판매 없음'}) @($item.ArmorClass))+' · '+$sub}
 if([ModeSwitchPrice.Loot]::Grenade($item)){return [ModeSwitchPrice.RecipeButton]::GradeBadge('!',(C 255 196 140 255),(Say '비상용 물건'),(Say '수류탄 · 버리지 말고 챙기기'),$th)}
 $word=@{S='꼭 챙기기';A='챙기기';B='자리 있으면';C='여유 있을 때만';D='버려도 됨'}[$gr];$col=@{S=(C 255 196 140 255);A=(C 255 104 176 255);B=(C 255 128 214 140);C=(C 255 205 205 205);D=(C 255 150 150 150)}[$gr]
 return [ModeSwitchPrice.RecipeButton]::GradeBadge($gr,$col,(Say $word),$sub,$th)}
function Overlay($g,$item,$kinds,$hot,$card){
 $s=$g.Save();$b=Badge $item $th;$g.DrawImage($b,[int]($wL+$th*0.4),[int]($mid-$b.Height/2),$b.Width,$b.Height)
 $net=[ModeSwitchPrice.Loot]::Net($item,0);$line=Say '시세 {0} · 실수령 {1}루블' @($item.Price.ToString('N0'),$net.ToString('N0'));$pt=[ModeSwitchPrice.PriceTag]::Render($line,(C 255 255 214 64),[int]($th*0.55));$g.DrawImage($pt,[int]($wR-$th*0.45-$pt.Width),[int]($wB-$th*0.3-$pt.Height),$pt.Width,$pt.Height)
 $k=New-Object 'Collections.Generic.List[int]';$kinds|ForEach-Object{$k.Add($_)};$tiles=if($k.Contains(2)){[ModeSwitchPrice.RecipeButton]::Tiles($k,$hot,$size,$gap,(C 255 196 140 255),'S','')}else{[ModeSwitchPrice.RecipeButton]::Tiles($k,$hot,$size,$gap)};$tx=[int]($wR-$th*0.4)-$tiles.Width;$ty=$mid-[int](($size+2)/2);$g.DrawImage($tiles,$tx,$ty,$tiles.Width,$tiles.Height)
 $cx=[Math]::Max($tx+$tiles.Width-$card.Width,1232);$g.DrawImage($card,$cx,$ty+$tiles.Height+$gap,$card.Width,$card.Height);$g.Restore($s)
 # the mouse pointer on the hovered tile
 $px=$tx+1+$kinds.IndexOf($hot)*($size+$gap)+$size*0.55;$py=$ty+$size*0.55;$pts=[Drawing.PointF[]]@(@(0,0),@(0,34),@(8,27),@(13,39),@(19,36),@(14,25),@(25,25)|ForEach-Object{New-Object Drawing.PointF ($px+$_[0]),($py+$_[1])})
 $wb=New-Object Drawing.SolidBrush ([Drawing.Color]::White);$bp=New-Object Drawing.Pen ([Drawing.Color]::Black),2.4;$g.FillPolygon($wb,$pts);$g.DrawPolygon($bp,$pts)}
function RecipeCard($id,[bool]$craft){$m=$type.GetMethod('RecipeCard',$all);$uses=$rc.For($id);$bmp=$null;foreach($n in 1..12){$bmp=$m.Invoke($app,@($craft,$uses,'pve',[double]0,$th));$type.GetField('fetching',$all).GetValue($app).Clear();if($n -gt 1 -and $type.GetField('icons',$all).GetValue($app).Count -eq $script:last){break};$script:last=$type.GetField('icons',$all).GetValue($app).Count;Start-Sleep -Milliseconds 1500};return $bmp}
function Shot($name,[scriptblock]$draw){
 $script:src=New-Object Drawing.Bitmap $Base;$o=New-Object Drawing.Bitmap 2300,1322;$g=[Drawing.Graphics]::FromImage($o);$g.SmoothingMode='AntiAlias';$g.TextRenderingHint='AntiAliasGridFit';$g.InterpolationMode='HighQualityBicubic';$g.DrawImage($src,0,0,2300,1322);& $draw $g;$g.Dispose()
 $f=New-Object Drawing.Bitmap 1500,862;$g=[Drawing.Graphics]::FromImage($f);$g.InterpolationMode='HighQualityBicubic';$g.PixelOffsetMode='HighQuality';$g.DrawImage($o,(New-Object Drawing.Rectangle 0,0,1500,862),160,0,2120,1218,'Pixel');$g.Dispose()
 $jpg=[Drawing.Imaging.ImageCodecInfo]::GetImageEncoders()|Where-Object MimeType -eq 'image/jpeg';$q=New-Object Drawing.Imaging.EncoderParameters 1;$q.Param[0]=New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality),([long]86);$f.Save("$Out\$name.jpg",$jpg,$q);$f.Dispose();$o.Dispose();$src.Dispose()}
Shot 'tarkov-barter' {param($g);$id='5d0375ff86f774186372f685'
 if(!$ko){$bar=New-Object Drawing.SolidBrush (C 255 25 28 28);$g.FillRectangle($bar,430,24,300,38);Below $g "[Military cable (MCable)]`nA reinforced military cable designed for use in systems with increased operation intensity."}
 Buttons $g;Overlay $g ($cat.ById($id)) @(0) 0 (RecipeCard $id $false)}
Shot 'tarkov-craft' {param($g);$id='5af0561e86f7745f5f3ad6ac'
 Window $g "$Pics\bank.png" $(if($ko){'휴대형 보조배터리 (Portable Powerbank)'}else{'Portable Powerbank'}) 'Barter items > Electronics' '0.300 kg' $(if($ko){"재충전이 가능한 대용량 휴대형 배터리입니다."}else{"A portable rechargeable high-capacity battery."}) 0.95
 Buttons $g;Overlay $g ($cat.ById($id)) @(0,1) 1 (RecipeCard $id $true)}
if(Test-Path "$Pics\keycard-$Lang.png"){Shot 'tarkov-keytip' {param($g);$id='5780cf942459777df90dcb72'
 Window $g "$Pics\key.png" $(if($ko){'기숙사 214호실 열쇠 (Dorm room 214 key)'}else{'Dorm room 214 key'}) 'Keys > Mechanical keys' '0.010 kg' $(if($ko){"3층 기숙사 건물의 열쇠로, '214'이라는 주기표가 붙여져 있습니다."}else{"A key to the three-story dormitory with a tag reading '214' on it."}) 1.0
 $card=[Drawing.Image]::FromFile("$Pics\keycard-$Lang.png");Buttons $g;Overlay $g ($cat.ById($id)) @(4) 4 $card}}
# armour: the material card, built by the helper's own ShowMaterial
Shot 'tarkov-armor' {param($g);$id='609e8540d5c319764c2bc2e9';$item=$cat.ById($id);$st=$type.GetNestedType('Slot',$all);$slot=[Activator]::CreateInstance($st);$btn=New-Object ModeSwitchPrice.RecipeButton;$st.GetField('Recipe').SetValue($slot,$btn)
 $type.GetMethod('ShowMaterial',$all).Invoke($app,@($slot,$item,0,0,$th))|Out-Null;$card=$btn.GetType().GetField('matCard',$all).GetValue($btn).Invoke()
 Window $g "$Pics\$id.png" $names["$id Name"] 'Gear > Armor vests' ('{0:0.000} kg' -f 1.7) $names["$id Description"] 1.0
 Buttons $g;Overlay $g $item @(2) 2 $card;$btn.Dispose()}
# the six grades, one item each
$o=New-Object Drawing.Bitmap 1500,862;$g=[Drawing.Graphics]::FromImage($o);$g.SmoothingMode='AntiAlias';$g.TextRenderingHint='AntiAliasGridFit';$g.InterpolationMode='HighQualityBicubic';$g.Clear((C 255 10 12 18));$n=0
$nf=New-Object Drawing.Font ($(if($ko){'Malgun Gothic'}else{'Bahnschrift'})),21,([Drawing.FontStyle]::Regular),([Drawing.GraphicsUnit]::Pixel);$ni=New-Object Drawing.SolidBrush (C 255 205 210 218);$line=New-Object Drawing.Pen (C 255 44 50 66),1.5;$fill=New-Object Drawing.SolidBrush (C 255 17 21 32)
$sf=New-Object Drawing.StringFormat;$sf.Trimming='EllipsisCharacter';$sf.FormatFlags='NoWrap'
foreach($id in '5c0530ee86f774697952d952','5d0375ff86f774186372f685','590c5bbd86f774785762df04','57347c77245977448d35f6e2','57347c1124597737fb1379e3','5710c24ad2720bc3458b45a3'){
 $x=30+($n%3)*485;$y=30+[Math]::Floor($n/3)*411;$n++;$g.FillRectangle($fill,$x,$y,470,391);$g.DrawRectangle($line,$x,$y,470,391);$g.DrawString($names["$id Name"],$nf,$ni,(New-Object Drawing.RectangleF ($x+20),($y+16),430,30),$sf)
 $i=[Drawing.Image]::FromFile("$Pics\$id.png");$g.DrawImage($i,$x+125,$y+54,220,220);$i.Dispose();$b=Badge ($cat.ById($id)) 62;$k=[Math]::Min(1,430/$b.Width);$g.DrawImage($b,[single]($x+20),[single]($y+300),[single]($b.Width*$k),[single]($b.Height*$k))}
$g.Dispose();$jpg=[Drawing.Imaging.ImageCodecInfo]::GetImageEncoders()|Where-Object MimeType -eq 'image/jpeg';$q=New-Object Drawing.Imaging.EncoderParameters 1;$q.Param[0]=New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality),([long]88);$o.Save("$Out\tarkov-grade.jpg",$jpg,$q)
"$Lang done: barters $(@($rc.For('5af0561e86f7745f5f3ad6ac')|Where-Object{!$_.Craft}).Count) for the powerbank"
