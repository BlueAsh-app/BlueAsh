# 지도 같이 그리기 혼자 시험: 이 PC에 임시 지도 공유 서버(wrangler dev)를 띄우고 지도 창 두 개(나 · 친구 역할)를 나란히 엽니다.
# 타르코프도 서버 배포도 필요 없습니다. 실제 앱의 공유방 기록(map-share.json)은 건드리지 않습니다. 두 창을 모두 닫으면(Esc) 끝납니다.
param([int]$Port=8799,[switch]$SelfTest)
$ErrorActionPreference='Stop'
$repo=Split-Path $PSScriptRoot -Parent
Add-Type -AssemblyName System.Windows.Forms,System.Drawing
Add-Type @'
using System;using System.Runtime.InteropServices;
public static class Dpi{[DllImport("user32.dll")]public static extern bool SetProcessDPIAware();}
'@
[Dpi]::SetProcessDPIAware()|Out-Null
$rt=(Get-ChildItem "$env:LOCALAPPDATA\BlueAsh\runtime" -Directory|Sort-Object LastWriteTime -Descending|Where-Object{Test-Path (Join-Path $_.FullName 'maps\bigmap.jpg')}|Select-Object -First 1)
if(-not $rt){Write-Host '지도 그림이 없습니다. BlueAsh를 한 번 켜고 게임 도우미 > 인게임 지도 설정을 연 뒤 다시 실행해 주세요.';exit 1}
$maps=$rt.FullName+'\maps'
$work=Join-Path $env:TEMP 'blueash-mapshare-try';New-Item -ItemType Directory -Force $work|Out-Null
Write-Host '임시 지도 공유 서버를 켜는 중… (처음은 30초쯤 걸릴 수 있습니다)'
$srv=Start-Process cmd.exe -ArgumentList "/c npx wrangler dev --local --ip 127.0.0.1 --port $Port" -WorkingDirectory (Join-Path $repo 'relay') -WindowStyle Minimized -PassThru
$url="http://127.0.0.1:$Port";$ok=$false
for($i=0;$i -lt 120 -and -not $ok;$i++){Start-Sleep -Milliseconds 500;try{$c=New-Object Net.Sockets.TcpClient;$c.Connect('127.0.0.1',$Port);$c.Close();$ok=$true}catch{}}
if(-not $ok){Write-Host '임시 서버가 켜지지 않았습니다(Node.js·npx 필요).';try{Stop-Process -Id $srv.Id -Force}catch{};exit 1}
Add-Type -Path (Join-Path $repo 'companion\CompanionUI.dll')
$list=@(@('세관','bigmap'),@('해안선','shoreline'),@('삼림','woods'),@('리저브','rezervbase'))
function Open-Map($name,$file,$x,$y,$w,$h){
 $env:BLUEASH_SHARE_FILE=Join-Path $work "$file.json";$env:BLUEASH_SHARE_SERVER=$url
 $win=New-Object ModePulse.MapWindow
 foreach($m in $list){$win.Maps.Items.Add($m[0])|Out-Null}
 $load={param($wnd)$id=$list[$wnd.Maps.SelectedIndex][1];$wnd.Canvas.LoadMap((Join-Path $maps "$id.jpg"));$wnd.MapId=$id;$wnd.ShareMapChanged()}.GetNewClosure()
 $win.Maps.add_SelectedIndexChanged({param($s,$e)& $load $win}.GetNewClosure())
 $win.add_ShareMapRequested({param($s,$e)$i=0;foreach($m in $list){if($m[1] -eq $e.MapId){$win.Maps.SelectedIndex=$i};$i++}}.GetNewClosure())
 $win.Maps.SelectedIndex=0
 # test stand-in for a screenshot position: Shift + left click puts my position there (only with 내 위치 공유 on)
 $win.Canvas.add_MouseClick({param($sn,$e)if([Windows.Forms.Control]::ModifierKeys -band [Windows.Forms.Keys]::Shift){$r=$win.Canvas.MapRect;if($r.Width -gt 0){$win.Share.SendPos($win.MapId,($e.X-$r.X)/$r.Width,($e.Y-$r.Y)/$r.Height,270)}}}.GetNewClosure())
 if($win.Share.Name -eq ''){$win.Share.SetName($name)}
 $win.StartPosition='Manual';$win.ShowOver([IntPtr]::Zero);$win.TopMost=$false;$win.Bounds=New-Object Drawing.Rectangle($x,$y,$w,$h);$win.Text="BlueAsh 지도 시험 · $name"
 $win}
$a=[Windows.Forms.Screen]::PrimaryScreen.WorkingArea;if($SelfTest){$a=New-Object Drawing.Rectangle(-6000,0,1600,900)};$half=[int]($a.Width/2)
$w1=Open-Map '나' 'me' $a.X $a.Y $half $a.Height
$w2=Open-Map '친구' 'friend' ($a.X+$half) $a.Y ($a.Width-$half) $a.Height
if($SelfTest){$t=$w1.Share.Create();while(-not $t.IsCompleted){[Windows.Forms.Application]::DoEvents()};$t=$w2.Share.Join($w1.Share.Code);while(-not $t.IsCompleted){[Windows.Forms.Application]::DoEvents()};foreach($w in $w1,$w2){$w.Share.Open($w.MapId)}
 $pts=New-Object 'System.Collections.Generic.List[System.Drawing.PointF]';$pts.Add((New-Object Drawing.PointF(0.2,0.2)));$pts.Add((New-Object Drawing.PointF(0.4,0.3)));$sw=[Diagnostics.Stopwatch]::StartNew();$st=$null
 while($sw.ElapsedMilliseconds -lt 15000){[Windows.Forms.Application]::DoEvents();Start-Sleep -Milliseconds 20;if($st -eq $null -and $w1.Share.Online -and $w2.Share.Online){$st=$w1.Share.Add('bigmap','pen',$pts)};if($st -ne $null -and @($w2.Share.Strokes|?{$_.Id -eq $st.Id}).Count -eq 1){break}}
 $w2.Maps.SelectedIndex=1;$sw.Restart();while($sw.ElapsedMilliseconds -lt 3000){[Windows.Forms.Application]::DoEvents();Start-Sleep -Milliseconds 20};"switch id=$($w2.MapId) px=$($w2.Canvas.MapImage.Height) seen=$(($w1.Share.Members|?{$_.Id -eq $w2.Share.Member}).Map)"
 "room=$($w2.Share.InRoom) members=$($w2.Share.Members.Count) got=$(@($w2.Share.Strokes).Count)";$w1.Share.Leave().Wait();$w2.Share.Leave().Wait();$w1.Hide();$w2.Hide()}
Write-Host ''
Write-Host '1) 왼쪽 창에서 [공유] → 초대 코드 만들기'
Write-Host '2) 오른쪽 창에서 [공유] → 그 코드를 넣고 참가'
Write-Host '4) 위치 공유: [공유]에서 내 위치 공유를 켜고, Shift+왼쪽 클릭하면 그 자리가 내 위치로 친구 창에 보입니다(시험용, 실제로는 지도 키 스크린샷).'
Write-Host '3) 우클릭을 누른 채 끌면 그려지고, 가운데 버튼은 내 선만 지웁니다. 지도 바꾸기·이름·색도 바꿔 보세요.'
Write-Host '두 창을 모두 닫으면(Esc) 임시 서버도 꺼집니다.'
while($w1.Visible -or $w2.Visible){[Windows.Forms.Application]::DoEvents();Start-Sleep -Milliseconds 10}
foreach($w in $w1,$w2){try{$w.Share.Disconnect()}catch{}}
try{& taskkill /T /F /PID $srv.Id *>$null}catch{}
Write-Host '시험을 끝냈습니다.'
