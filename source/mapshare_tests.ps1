# Map sharing (companion/MapShare.cs): stroke packing, parsing, the eraser's hit test; with -Relay <url of `wrangler dev`>
# two real clients: invite code, join, live strokes, the banner's "who is drawing where", own-only delete, offline queue,
# reconnect with the full state, clear for everyone, leave, and the remembered room.
param([string]$Relay='')
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
Add-Type -Path (Join-Path $PSScriptRoot '../companion/CompanionUI.dll')
$fail=0;function Check($ok,$what){if($ok){"PASS $what"}else{"FAIL $what";$script:fail++}}
function P($x,$y){New-Object System.Drawing.PointF($x,$y)}
$pts=New-Object 'System.Collections.Generic.List[System.Drawing.PointF]';$pts.Add((P 0 0));$pts.Add((P 0.5 0.5));$pts.Add((P 0.5 0.5));$pts.Add((P 1.2 1))
Check ((([ModePulse.MapShareClient]::Pack($pts)) -join ',') -eq '0,0,5000,5000,10000,10000') 'pack: 0..10000, repeats dropped, off-map clamped'
$dot=New-Object 'System.Collections.Generic.List[System.Drawing.PointF]';$dot.Add((P 0.25 0.75))
Check ((([ModePulse.MapShareClient]::Pack($dot)) -join ',') -eq '2500,7500,2504,7500') 'pack: a click is a short dot'
Check ([ModePulse.MapShareClient]::NormCode(' ab-c 2d3 ') -eq 'ABC2D3') 'code typed with a dash and lower case'
$d=@{id='abcdef12';by='m';map='customs';k='arrow';c=3;w=9;p=@(1,2,30000,4)}
$s=[ModePulse.MapShareClient]::ReadStroke($d);Check ($s.Kind -eq 'arrow' -and $s.Width -eq 3 -and $s.P[2] -eq 10000 -and $s.Color -eq 3) 'read a stroke (width and points kept in range)'
Check ($null -eq [ModePulse.MapShareClient]::ReadStroke(@{id='x';p=@(1,2,3)})) 'odd point count refused'
$seg=[System.Drawing.PointF[]]@((P 0 0),(P 100 0))
Check ([ModePulse.MapCanvas]::Near($seg,(P 50 4),6) -and -not [ModePulse.MapCanvas]::Near($seg,(P 50 12),6)) 'eraser hits near the line only'
function Pts($arr){$l=New-Object 'System.Collections.Generic.List[System.Drawing.PointF]';foreach($p in $arr){$l.Add((P $p[0] $p[1]))};return ,$l}
$circle=Pts (0..40|%{$a=$_/40*2*[Math]::PI;,@((0.5+0.1*[Math]::Cos($a)),(0.5+0.1*[Math]::Sin($a)))})
$star=Pts (0..5|%{$a=-[Math]::PI/2+$_*4*[Math]::PI/5;,@((0.5+0.1*[Math]::Cos($a)),(0.5+0.1*[Math]::Sin($a)))})
$route=Pts @(@(0.1,0.1),@(0.15,0.2),@(0.25,0.22),@(0.3,0.35),@(0.4,0.4))
$square=Pts @(@(0.4,0.4),@(0.6,0.4),@(0.6,0.6),@(0.4,0.6),@(0.405,0.41))
Check ([ModePulse.MapShareClient]::Shape($route,1) -eq 'arrow') 'auto: an open line becomes a route arrow'
Check ([ModePulse.MapShareClient]::Shape($circle,1) -eq 'zone') 'auto: a circle becomes an enemy-warning zone'
Check ([ModePulse.MapShareClient]::Shape($star,1) -eq 'star') 'auto: a star becomes an important spot'
Check ([ModePulse.MapShareClient]::Shape($square,1) -eq 'zone') 'auto: a rough square stays a zone, not a star'
if($Relay -eq ''){if($fail){exit 1};exit 0}

$tmp=Join-Path $env:TEMP ('mapshare-'+[Guid]::NewGuid().ToString('N'));New-Item -ItemType Directory $tmp|Out-Null
function Client($n,$name){$c=New-Object ModePulse.MapShareClient((Join-Path $tmp "$n.json"));$c.Server=$Relay;$c.Name=$name;$c}
function WaitFor([scriptblock]$cond,$ms=8000){$t=[Diagnostics.Stopwatch]::StartNew();while($t.ElapsedMilliseconds -lt $ms){try{if(& $cond){return $true}}catch{};Start-Sleep -Milliseconds 50};$false}
$a=Client 'a' 'Alpha';$b=Client 'b' 'Bravo'
$a.Create().Wait();Check ($a.InRoom -and $a.Code.Length -eq 6) 'room made, invite code given'
$b.Color=$a.Color;$b.Join($a.Code.Substring(0,3)+'-'+$a.Code.Substring(3)).Wait();Check ($b.InRoom -and $b.Room -eq $a.Room -and $b.Color -ne $a.Color) 'friend joined with the code; a taken colour is not given twice'
$a.Open('customs');$b.Open('shoreline')
Check (WaitFor {$a.Online -and $b.Online -and @($a.Members|?{$_.Online}).Count -eq 2}) 'both connected and see each other online'
Check (WaitFor {@($b.Members|?{$_.Id -eq $a.Member})[0].Map -eq 'customs'}) 'the friend sees which map I look at'
$line=New-Object 'System.Collections.Generic.List[System.Drawing.PointF]';$line.Add((P 0.1 0.1));$line.Add((P 0.2 0.3));$line.Add((P 0.4 0.35))
$s1=$a.Add('customs','arrow',$line)
Check (WaitFor {@($b.Strokes|?{$_.Id -eq $s1.Id -and $_.By -eq $a.Member -and $_.Color -eq $a.Color -and $_.Map -eq 'customs'}).Count -eq 1}) 'my arrow reached the friend with my colour, on its map'
$who=$b.Drawer('shoreline');Check ($who -ne $null -and $who.Id -eq $a.Member -and $who.DrawMap -eq 'customs') 'banner: the friend sees I am drawing on another map'
$b.Delete([string[]]@($s1.Id));Start-Sleep -Milliseconds 400;Check (@($a.Strokes|?{$_.Id -eq $s1.Id}).Count -eq 1) 'a friend cannot erase my line'
$a.Delete([string[]]@($s1.Id));Check (WaitFor {@($b.Strokes|?{$_.Id -eq $s1.Id}).Count -eq 0}) 'my eraser removes it for the friend'
$b.Disconnect();$s2=$a.Add('customs','pen',$line);Start-Sleep -Milliseconds 300;$b.Open('shoreline')
Check (WaitFor {$b.Online -and @($b.Strokes|?{$_.Id -eq $s2.Id}).Count -eq 1}) 'reconnecting gets what was drawn meanwhile'
$a.Disconnect();$s3=$a.Add('customs','pen',$line);$a.Open('customs')
Check (WaitFor {@($b.Strokes|?{$_.Id -eq $s3.Id}).Count -eq 1}) 'a line drawn while offline is sent on reconnect'
$sb=$b.Add('customs','pen',$line);Check (WaitFor {@($a.Strokes|?{$_.Id -eq $sb.Id}).Count -eq 1}) 'the friend draws back'
$a.Clear('customs',$false);Check (WaitFor {@($b.Strokes|?{$_.By -eq $a.Member}).Count -eq 0 -and @($b.Strokes|?{$_.Id -eq $sb.Id}).Count -eq 1}) 'clear mine keeps the friend''s line'
$b.Clear('customs',$true);Check (WaitFor {@($a.Strokes|?{$_.Map -eq 'customs'}).Count -eq 0}) 'clear all empties the map for everyone'
$b.SetColor(4);Check (WaitFor {@($a.Members|?{$_.Id -eq $b.Member})[0].Color -eq 4}) 'colour change seen by the friend'
$a.SendPos('customs',0.25,0.5,90);Start-Sleep -Milliseconds 400;Check ((@($b.Members|?{$_.Id -eq $a.Member})[0].PosMap) -eq '') 'position is not sent while sharing is off'
$a.SetSharePos($true);$a.SendPos('customs',0.25,0.5,90);Check (WaitFor {$m=@($b.Members|?{$_.Id -eq $a.Member})[0];$m.PosMap -eq 'customs' -and $m.PosX -eq 2500 -and $m.PosY -eq 5000 -and $m.PosH -eq 90}) 'my shared position reaches the friend'
$b.Leave().Wait();Check ((-not $b.InRoom) -and (WaitFor {$a.Members.Count -eq 1})) 'leaving: gone from the team, my app forgets the room'
$again=New-Object ModePulse.MapShareClient((Join-Path $tmp 'a.json'));Check ($again.InRoom -and $again.Room -eq $a.Room -and $again.Secret -eq $a.Secret) 'the room is remembered for the next time'
Check (-not ((Get-Content (Join-Path $tmp 'a.json') -Raw).Contains($a.Secret))) 'the secret is not stored in plain text'
$bad=Client 'c' 'X';$bad.Join('ZZZZZZ').Wait();Check ((-not $bad.InRoom) -and $bad.Error -eq 'code') 'a wrong code is refused'
$a.Disconnect()
if($fail){exit 1}
