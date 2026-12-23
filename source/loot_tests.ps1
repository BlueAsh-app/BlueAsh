# Loot grade, flea fee and trader-offer rules (price/PriceCore.cs Loot), loaded from the built helper.
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'helper_test_load.ps1')
$L=[ModeSwitchPrice.Loot]
function Check($ok,$what){if(-not $ok){throw "FAIL: $what"}}
# Fee: listing at the base value costs 2 x 5 % of it; asking 10x the base costs far more than asking the base.
Check ($L::Fee(10000,10000) -eq 1000) 'fee at base value'
Check ($L::Fee(10000,100000) -gt 10*$L::Fee(10000,10000)) 'fee grows above base value'
Check ($L::Fee(0,5000) -eq 0) 'no base value, no fee'
$i=New-Object ModeSwitchPrice.Item;$i.Price=50000;$i.Offers=10;$i.Base=40000;$i.Slots=2;$i.Stack=1;$i.TraderPrice=20000
$net=$L::Net($i);Check ($net -gt 40000 -and $net -lt 50000) "net $net"
Check ($L::PerSlot($i) -eq $net/2) 'per slot uses the better of net and trader'
Check ($L::Grade(70000) -eq [char]'S' -and $L::Grade(30000) -eq [char]'A' -and $L::Grade(14999) -eq [char]'C' -and $L::Grade(100) -eq [char]'D') 'grades'
$i.Banned=$true;Check ($L::Net($i) -eq 0 -and $L::PerSlot($i) -eq 10000) 'banned: trader price only'
$i.Ammo=$true;Check ($L::PerSlot($i) -eq 0) 'ammo has no grade'
# Trader offers: an open offer beats a lower-level quest-locked one; a completed quest opens its offer.
$o=$L::BestOffer('t1|3|q1;t2|4|',$null);Check ($o.Open -and $o.Trader -eq 't2') 'open offer first'
$o=$L::BestOffer('t1|3|q1',$null);Check ((-not $o.Open) -and $o.Quest -eq 'q1') 'quest locked'
$done=New-Object 'System.Collections.Generic.HashSet[string]';[void]$done.Add('q1')
$o=$L::BestOffer('t1|3|q1;t2|4|',$done);Check ($o.Open -and $o.Trader -eq 't1') 'completed quest opens the lower level'
Check ($null -eq $L::BestOffer('',$null)) 'no offers'
# Intelligence Center 3 takes 30 % off the fee; below level 3 nothing.
$lv=New-Object 'System.Collections.Generic.Dictionary[string,int]';$lv[$L::IntelCenterId]=2;Check ($L::Discount($lv) -eq 0) 'intel 2: no discount'
$lv[$L::IntelCenterId]=3;Check ($L::Discount($lv) -eq 0.3 -and $L::Fee(10000,10000,0.3) -eq 700) 'intel 3: 30 % off'
Check ($L::Discount($null) -eq 0) 'no levels'
$j=New-Object ModeSwitchPrice.Item;$j.Price=15000;$j.Offers=5;$j.Base=30000;$j.Slots=1;$j.Stack=1;$j.TraderPrice=12000
Check ($L::Sell($j) -eq [Math]::Max($L::Net($j),12000)) 'sell = better of net and trader'
$j.Category=[ModeSwitchPrice.Catalog]::CategoryKey('throwables');Check ($L::Grenade($j) -and $L::PerSlot($j) -eq 0) 'grenades get no grade'
Check ($L::Verdict($j,$false,$false) -eq 'grenade') 'verdict: grenade'
$j.Id='5a0c27731526d80618476ac4';Check (-not $L::Grenade($j)) 'flashbang is not an emergency grenade';$j.Id=''
$w=New-Object ModeSwitchPrice.Item;$w.Banned=$true;$w.Category=[ModeSwitchPrice.Catalog]::CategoryKey('assault-rifles');Check ($L::Verdict($w,$false,$false) -eq 'gear') 'verdict: flea-banned weapon is gear'
$w.Category=[ModeSwitchPrice.Catalog]::CategoryKey('special-equipment');Check ($L::Verdict($w,$true,$false) -eq 'gear') 'verdict: flea-banned key is gear'
Check ($L::Verdict($w,$false,$true) -eq 'used') 'verdict: flea-banned with a use'
Check ($L::Verdict($w,$false,$false) -eq 'grade') 'verdict: flea-banned, no use: graded by trader price'
$w.Banned=$false;$w.Category=[ModeSwitchPrice.Catalog]::CategoryKey('assault-rifles');Check ($L::Verdict($w,$false,$false) -eq 'grade') 'verdict: listed weapon graded by price'
# Ammo: class = pen/10 (5+ past it = half a tier up), best two of a calibre up, open at trader loyalty 1-2 down a tier (3 = half).
$b=New-Object ModeSwitchPrice.Item;$b.Box=$true;$b.Pen=62;$b.Damage=75
function Off($open,$lv){$o=New-Object ModeSwitchPrice.Loot+Offer;$o.Open=$open;$o.Level=$lv;$o}
Check ($L::AmmoTier($b,$null) -eq [char]'S' -and $L::AmmoTier($b,(Off $false 2)) -eq [char]'S' -and $L::AmmoTier($b,(Off $true 4)) -eq [char]'S') 'pack: class 6, no open low-loyalty trader = S'
Check ($L::AmmoTier($b,(Off $true 2)) -eq [char]'A') 'pack: class 6 open at loyalty 2 = A'
$b.Pen=54;Check ($L::AmmoTier($b,$null) -eq [char]'A') 'pack: class 5 = A';$b.Pen=44;Check ($L::AmmoTier($b,$null) -eq [char]'B') 'pack: class 4 = B'
$b.Pen=2;$b.Damage=265;Check ($L::HeavyHitter($b) -and $L::AmmoTier($b,$null) -eq [char]'A' -and $L::AmmoTier($b,(Off $true 1)) -eq [char]'B') 'pack: hard hitter (RIP) = A, open at loyalty 1 = B'
$b.Pen=31;$b.Damage=54;Check ($L::AmmoTier($b,(Off $true 1)) -eq [char]'D') 'pack: common round from a trader = D'
# 9x39 as tarkov.dev has it: BP 54, SP-6 48 (Peacekeeper loyalty 4 after a quest), SPP 43, PAB-9 35, SP-5 28 (loyalty 2).
$rows=New-Object 'System.Collections.Generic.List[ModeSwitchPrice.Item]';foreach($p in 54,48,43,35,28){$r=New-Object ModeSwitchPrice.Item;$r.Ammo=$true;$r.Caliber='Caliber9x39';$r.Pen=$p;$rows.Add($r)}
$pk=New-Object ModeSwitchPrice.Item;$pk.Box=$true;$pk.Caliber='Caliber9x39';$pk.Pen=48;$rows.Add($pk);[ModeSwitchPrice.Catalog]::RankCalibers($rows)
Check ($rows[1].CalRank -eq 2 -and $rows[1].CalCount -eq 5 -and $pk.CalRank -eq 2 -and $rows[4].CalRank -eq 5) 'calibre rank: SP-6 is 2nd of five 9x39 rounds (pack too)'
Check ($L::AmmoTier($rows[0],$null) -eq [char]'S') '9x39 BP (best of its calibre) = S'
Check ($L::AmmoTier($rows[1],(Off $false 4)) -eq [char]'A') '9x39 SP-6 (class 4 sure, near 5, 2nd of calibre, quest-locked) = A'
Check ($L::AmmoTier($rows[4],(Off $true 2)) -eq [char]'D') '9x39 SP-5 (low pen, loyalty 2) = D'
# Armour materials: aramid best, glass worst, ceramic in the bottom two; class 6 no trader = S, sold = A; a 48-slot bag no trader sells = S.
$A=[ModeSwitchPrice.Armor]
Check ($A::Rank('Aramid') -eq 0 -and $A::Rank('Glass') -eq 7 -and $A::Rank('Ceramic') -eq 6 -and $A::Rank('x') -eq -1) 'material ranks'
Check ($A::Tier(0) -eq [char]'S' -and $A::Tier(6) -eq [char]'C' -and $A::Tier(7) -eq [char]'D') 'material tiers'
Check ($A::Rank('Combined') -lt $A::Rank('Ceramic')) 'combined beats ceramic'
Check ($A::ClassTier(6,$false) -eq [char]'S' -and $A::ClassTier(6,$true) -eq [char]'A' -and $A::ClassTier(5,$false) -eq [char]'A' -and $A::ClassTier(3,$false) -eq [char]'0') 'armour class tiers'
Check ($A::BagTier(48,$false) -eq [char]'S' -and $A::BagTier(35,$false) -eq [char]'A' -and $A::BagTier(48,$true) -eq [char]'0' -and $A::BagTier(20,$false) -eq [char]'0') 'bag tiers'
Check ($A::Better([char]'D',[char]'S') -eq [char]'S' -and $A::Better([char]'A',[char]'0') -eq [char]'A') 'better of two grades'
'PASS: flea fee, net, per-slot grade, ammo offers, hideout discount, grenades, banned verdicts, ammo pack tiers, armour and bags'
