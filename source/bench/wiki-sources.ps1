param($repo,$data,$out,[int]$part=0,[int]$of=1)
# Every quest guide, briefing, picture caption and key location exactly as the app reads them from the wiki (QuestWiki / KeyWiki),
# for source/build-guide-pack.mjs. $data = a quest-places-<mode>.json; $out = folder (pages are kept there, so it can be run again).
$env:BLUEASH_TEST_LANGUAGE='en'
. "$repo\source\helper_test_load.ps1"
[ModePulse.QuestWiki]::Relay=''
$js=New-Object Web.Script.Serialization.JavaScriptSerializer;$js.MaxJsonLength=[int]::MaxValue;$root=$js.DeserializeObject([IO.File]::ReadAllText($data))
$store="$out\store";[void](New-Item -ItemType Directory -Force "$store\quest-wiki","$store\key-wiki")
$r=@{guides=@{};captions=@{};keys=@{};errors=@()};$n=0
foreach($id in $root['quests'].Keys){if(($n++)%$of -ne $part){continue};$w=[string]$root['quests'][$id]['wiki'];if(!$w){continue}
 $g=[ModePulse.QuestWiki]::Load($store,$id,$w);if($g.Error -and $g.Error -ne 'no guide'){$r.errors+="$id $($g.Error)"};if($g.Text){$r.guides[$id]=$g.Text};if($g.Dialogue){$r.guides["$id-b"]=$g.Dialogue};foreach($p in $g.Pictures){if($p.Caption){$r.captions[($p.Caption -replace '\s+',' ').Trim()]=1}}}
foreach($id in $root['keys'].Keys){if(($n++)%$of -ne $part){continue};$w=[string]$root['keys'][$id]['wiki'];if(!$w){continue}
 $t=[ModePulse.KeyWiki]::Location($store,$id,$w);if($t){$r.keys[$id]=$t};$k=[ModePulse.KeyWiki]::Load($store,$id,$w);if($k.Failed){$r.errors+="$id key"};foreach($p in @($k.Lock)+@($k.Inside)){if($p.Caption){$r.captions[($p.Caption -replace '\s+',' ').Trim()]=1}}}
[IO.File]::WriteAllText("$out\part$part.json",$js.Serialize($r));"part $part guides $($r.guides.Count) captions $($r.captions.Count) keys $($r.keys.Count) errors $($r.errors.Count) $($r.errors|select -First 3)"
