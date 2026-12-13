# Messages from the shared map's room must be handled on the window's thread. The helper has no Application.Run (it pumps with
# DoEvents), so there is no synchronization context when the map opens: the socket loop then ran on pool threads, changed the
# stroke list while OnPaint read it, and the map stayed a white box with a red X. A local web socket stands in for the relay.
$tmp=Join-Path ([IO.Path]::GetTempPath()) ('share-'+[Guid]::NewGuid().ToString('N'));[void][IO.Directory]::CreateDirectory($tmp)
$l=New-Object Net.Sockets.TcpListener ([Net.IPAddress]::Loopback),0;$l.Start();$port=$l.LocalEndpoint.Port;$l.Stop()
$env:BLUEASH_SHARE_FILE="$tmp\map-share.json";$env:BLUEASH_SHARE_SERVER="http://localhost:$port"
. "$PSScriptRoot/helper_test_load.ps1"
Add-Type -TypeDefinition @'
using System;using System.Net;using System.Net.WebSockets;using System.Text;using System.Threading;using System.Threading.Tasks;
public static class FakeRelay{
 public static int Ui,Off,On,Sent;static HttpListener http;
 public static void Start(int port,int messages){http=new HttpListener();http.Prefixes.Add("http://localhost:"+port+"/");http.Start();Task.Run(()=>Serve(messages));}
 public static void Stop(){http.Close();}
 static async Task Serve(int n){try{var c=await http.GetContextAsync();var ws=(await c.AcceptWebSocketAsync(null)).WebSocket;
   for(int i=0;i<n;i++){var id="s"+(i%400);var text="{\"t\":\"add\",\"s\":{\"id\":\""+id+"\",\"by\":\"friend\",\"map\":\"customs\",\"k\":\"pen\",\"c\":1,\"w\":2,\"p\":[100,100,"+(200+i%9000)+",5000,9000,9000]}}";
    await ws.SendAsync(new ArraySegment<byte>(Encoding.UTF8.GetBytes(text)),WebSocketMessageType.Text,true,CancellationToken.None);Sent++;}}catch{}}
 public static void Changed(object s,EventArgs e){if(Thread.CurrentThread.ManagedThreadId==Ui)On++;else Interlocked.Increment(ref Off);}
 public static EventHandler Handler{get{return Changed;}}
}
'@
$fail=0;function Check($ok,$what){if($ok){"ok   $what"}else{"FAIL $what";$script:fail++}}
[FakeRelay]::Ui=[Threading.Thread]::CurrentThread.ManagedThreadId
$script:paint=@();[System.Windows.Forms.Application]::add_ThreadException({param($s,$e)$script:paint+=$e.Exception.ToString()})
$png="$tmp\map.png";$bmp=New-Object Drawing.Bitmap 800,500;$bmp.Save($png);$bmp.Dispose()
$m=New-Object ModePulse.MapWindow;$m.MapId='customs';$m.Canvas.ShareMapId='customs';$m.Canvas.LoadMap($png)
$m.Share.Room='r'*22;$m.Share.Member='m'*12;$m.Share.Secret='0'*32;$m.Share.TipsDone=$true;$m.Share.add_Changed([FakeRelay]::Handler)
[FakeRelay]::Start($port,4000)
[System.Windows.Forms.Application]::DoEvents();[Threading.SynchronizationContext]::SetSynchronizationContext($null) # as in the helper's own loop
$m.Canvas.Size=New-Object Drawing.Size 400,250;$shot=New-Object Drawing.Bitmap 400,250;$area=New-Object Drawing.Rectangle 0,0,400,250;[void]$m.Canvas.Handle
[Threading.SynchronizationContext]::SetSynchronizationContext($null)
$m.Share.Open('customs') # no window is shown: the canvas paints into a bitmap
$t=[Diagnostics.Stopwatch]::StartNew();while($t.Elapsed.TotalSeconds -lt 40 -and $script:paint.Count -eq 0 -and ([FakeRelay]::On+[FakeRelay]::Off) -lt 4000){try{$m.Canvas.DrawToBitmap($shot,$area)}catch{$script:paint+=$_.Exception.ToString()};[System.Windows.Forms.Application]::DoEvents()}
"     sent $([FakeRelay]::Sent), handled on the window's thread $([FakeRelay]::On), on other threads $([FakeRelay]::Off), $([int]$t.Elapsed.TotalSeconds) s"
Check (([FakeRelay]::On+[FakeRelay]::Off) -gt 0) 'messages arrive'
Check ([FakeRelay]::Off -eq 0) 'every message handled on the window''s thread'
Check ($script:paint.Count -eq 0) 'the map keeps painting while friends draw'
if($script:paint.Count){($script:paint[0] -split "`n")[0..3]}
$m.Share.Disconnect();$m.Dispose();[FakeRelay]::Stop();Remove-Item -LiteralPath $tmp -Recurse -Force
if($fail){"FAIL: $fail";exit 1}else{'PASS: shared map messages on the window''s thread'}
