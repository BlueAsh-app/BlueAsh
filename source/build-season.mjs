// The current Tarkov season for the map: the "season" bubble's text and the new quests tarkov.dev does not list yet, with our
// Korean translation. Writes relay/public/quest-guide/season.json (read by CompanionUI.cs AddSeason with the daily quest data),
// so a fix here reaches players without an app update; companion/season.json is the same file, shipped for when the server has none. Languages without a text get English.
// Sources: Battlestate patch notes 1.4.0.0 (telegra.ph/Patch-1400-12-26-2), Escape from Tarkov Wiki (CC BY-SA). Places from
// tarkov.dev exits/transits/locks, or read off the wiki's own map pictures (camp, shack, barracks). Run: node source/build-season.mjs
import fs from 'fs';
const S='pvp-season',PK='5935c25fb3acc3127c3d8cd9',JG='5c0647fdd443bc2504c2d371',PR='54cb50c76803fa8b248b4571',EUR='569668774bdc2da2298b4568',RUB='5449016a4bdc2d6f028b456f';
const t=(ko,en)=>({ko,en});
// icon: a picture in source/season-icons (build-season-icons.mjs). The body's first sentence is drawn brighter.
const rule=(mode,icon,ko,kob,en,enb)=>({mode,icon,title:t(ko,en),body:t(kob,enb)});
const rules=[
 rule(S,'shield','보험을 들 수 없습니다','죽으면 장비를 돌려받지 못합니다. 특성 「피스키퍼의 보험」을 고른 사람만 유로로 들 수 있습니다.','No insurance','Lost gear does not come back. Only the "Peacekeeper\'s Insurance" modifier allows it, for euros.'),
 rule(S,'helmet','UN군이 돌아다닙니다','UN군은 PMC를 먼저 쏘지 않습니다. 하지만 근처에서 뛰거나 조준하면 경고하고, 무시하면 쏩니다.','UN troops patrol','They do not shoot PMCs first. But run or aim near them and they warn you, then fire.'),
 rule(S,'warning','이러면 UN군의 적이 됩니다','UN군 맞히기, 봉인 구역 들어가기, UN 상자 열기. 그 레이드가 끝날 때까지 계속 쫓깁니다.','This makes UN troops hostile','Hitting a soldier, entering a sealed area, opening a UN crate. It lasts the whole raid.'),
 rule(S,'radio','UN 무전기를 꼭 챙기세요','없으면 누구를 죽여도 UN군의 적이 됩니다. 있으면 정당방위와 스캐브 처치는 용서됩니다.','Always carry the UN radio','Without it any kill makes you an enemy. With it, self-defence and Scav kills are forgiven.'),
 rule(S,'exit','탈출구가 줄었습니다','늦게 열리거나 혼자만 쓰는 곳이 있습니다. UN군의 적이면 못 쓰는 곳도 있고, 차량 탈출은 유로로 냅니다.','Fewer extracts','Some open late or are solo only. Some refuse enemies of the UN, and vehicle extracts cost euros.'),
 rule(S,'box','물자가 부족합니다','약, 음식, 큰 배낭, 폭발물이 귀합니다. 상인들이 거의 팔지 않으니 보이면 챙기세요.','Supplies are scarce','Medicine, food, large backpacks and explosives are rare. Traders hardly sell them, so pick them up.'),
 rule(S,'shop','플리마켓은 나중에 열립니다','피스키퍼의 공동 임무를 끝내야 열립니다. 거래는 모두 유로로 합니다.','Flea market opens later','It unlocks after Peacekeeper\'s global task. All trades are in euros.'),
 rule(S,'strike','포격과 UN 보급이 떨어집니다','박격포가 다시 떨어집니다. UN 보급은 자주 오지만 신호탄으로 부를 수는 없습니다.','Mortars and UN airdrops','Mortar strikes are back. UN airdrops come often, but flares cannot call one.'),
 rule(S,'up','스킬이 25% 빨리 오릅니다','모든 스킬 경험치를 더 받습니다. 대신 시즌 초반에는 스캐브 대기 시간이 깁니다.','Skills level 25% faster','Every skill gains more experience. Early on, the Scav cooldown is longer.'),
 rule('','people','한 팀은 최대 4명입니다','5명 파티는 이제 만들 수 없습니다.','Groups of up to 4','Five-player groups are gone.'),
 rule('','gps','GPS 내비게이터가 생겼습니다','탈출구와 퀘스트 지점의 방향, 거리를 보여 줍니다. 래그맨이 팔고, 신호가 막힌 맵에서는 안 됩니다.','New GPS navigator','It shows direction and distance to extracts and task points. Ragman sells it; some maps jam it.'),
 rule('','map','새 맵 End of the Line','삼림 아래 지하 벙커이고 보스는 포보디르입니다. 예거의 「이끄는 손」 퀘스트를 하면 들어갈 수 있습니다.','New map: End of the Line','A bunker under Woods with the boss Povodyr. Jaeger\'s "The Guiding Hand" tasks open it.'),
 rule('','doc','시즌 2 문서로 배틀패스','레이드에서 하루 정해진 만큼 줍습니다. 세 모드가 진행도를 같이 쓰고, 죽어도 남이 못 가져갑니다.','Season 2 documents','Found in raids up to a daily limit. All modes share progress, and nobody can take yours.'),
];
const C='bigmap',W='woods',L='lighthouse',H='shoreline',R='rezervbase',I='interchange',ST='tarkovstreets',G='sandbox';
// step(type, maps, ko, en, places [[map,x,y,z]...], optional)
const step=(type,maps,ko,en,at=[],optional=false)=>({type,maps,text:t(ko,en),at,optional});
const noUn=step('other',[],'UN군(UNTAR) 병사를 공격하지 않기','Do not attack UNTAR officers');
const money=(id,n)=>[id,n];
const quests=[
 {id:'s2-peace',mode:S,trader:PK,en:'Peace Begins with Me',ko:'평화는 나부터',xp:8000,
  brief:'안녕하십니까. 다른 때였다면 저와 협력할 기회를 얻기까지 꽤 애를 쓰셔야 했을 겁니다. 하지만 지금은 상황이 다르죠. 믿을 수 있고, 어디에도 매이지 않은 전문가가 필요합니다. 상인들은 당신을 자기편으로 끌어들이려 하겠지만, 그들 중 누구도 타르코프의 상황을 바꾸거나 사람들을 돕지는 못합니다. 누가 저와 연결해 주겠다고 하면 적당히 맞춰 주세요. 피스키퍼에 대해 몇 가지 물어봐도 좋습니다. 우리의 협력은 비밀이어야 합니다.\n\nUNTAR 파견대는 이미 도시에 거점을 마련했습니다. 하지만 약탈자들 때문에 아직 이 지역을 완전히 장악하지 못했죠. 우리 부대가 있는 구역에서 평화유지군을 도와주십시오. UN군의 오인 사격을 줄여 줄 무전기를 드리겠습니다. 단, UNTAR가 통제하는 구역에서는 응사하거나 스캐브를 처치하는 것만 허용됩니다. 애매할 때는 무전으로 순찰대의 지시를 따르세요. 공격 행위는 우리 병력의 주의를 끌지만, 정당했다고 확인되면 공격받지 않습니다. 평화유지군의 인내심을 시험하거나, 봉인된 구역에 들어가거나, 무엇보다 우리 화물에 손대지 마십시오.',
  steps:[step('shoot',[G,I,ST,C,W,H,L],'그라운드 제로, 인터체인지, 타르코프 시내, 세관, 삼림, 해안선 또는 등대에서 스캐브 5명 처치하기','Eliminate 5 Scavs on Ground Zero, Interchange, Streets of Tarkov, Customs, Woods, Shoreline or Lighthouse'),noUn],
  rewards:[money(EUR,150),['Colt M4A1 5.56x45 assault rifle',1],['5.56x45mm M855',120]]},
 {id:'s2-cable',mode:S,trader:PK,en:'Lay the Cable',ko:'전선 깔기',xp:13000,
  brief:'협력을 이어 가도 되겠군요. 약탈자들이 UNTAR 파견대를 공격하는 일은 줄었지만, 검문소와 그 사이의 통신망이 망가졌습니다.\n\n수리는 우리가 할 수 있습니다. 다만 부대 간 연락을 되살리려면 작동하는 전자 부품과 전원 장치가 필요합니다. 도심 폭발 이후로는 남은 게 거의 없죠.\n\n검문소에 필요한 것을 채워 주시면 UNTAR의 작전이 성공했을 때 당신 몫도 챙겨 드리겠습니다. 이렇게 복잡한 조직이 UN의 공식 예산만으로 굴러간다고 생각하신 건 아니겠죠?\n\n우리 표식이 있는 차량과 야영지를 찾아보십시오. 몇몇 자리에서는 환영받지 못했지만, 우리는 다시 돌아갈 겁니다.',
  guide:'전자 부품이나 전원 물품 아무거나 4개를 인터체인지 2곳과 세관 2곳에 하나씩 숨깁니다. UN군을 공격하면 퀘스트가 실패하고 처음부터 다시 시작됩니다.\n\n인터체인지: 세관 트랜짓 옆 우랄 트럭 근처의 탁자\n인터체인지: OLI 남동쪽 모서리 앞 UN 야영지의 창고 구역\n세관: 빅레드 동쪽, 예전 교차로 탈출구 자리의 UN 검문소 오두막\n세관: 신주유소 남서쪽 언덕 위 UN 관측소의 오두막',
  steps:[step('plantItem',[I],'인터체인지(Interchange)의 세관 트랜짓 옆 우랄 트럭 근처 탁자에 전자 부품이나 전원 물품 숨기기','Stash any Electronics or Energy Elements item at the tables near the Ural truck at the Customs transit on Interchange',[[I,291,23,393]]),
   step('plantItem',[I],'인터체인지(Interchange) ULTRA 쇼핑몰 남쪽 UN 야영지의 창고 구역에 전자 부품이나 전원 물품 숨기기','Stash any Electronics or Energy Elements item in the storage area of the UNTAR camp south of ULTRA mall on Interchange',[[I,-128,21,243.5]]),
   step('plantItem',[C],'세관(Customs)의 UN 검문소 탈출구에 전자 부품이나 전원 물품 숨기기','Stash any Electronics or Energy Elements item at the UN Checkpoint extract on Customs',[[C,-336.3,2.2,-86.4]]),
   step('plantItem',[C],'세관(Customs) 신주유소 위쪽 UN 관측소의 오두막에 전자 부품이나 전원 물품 숨기기','Stash any Electronics or Energy Elements item in the shack at the UNTAR observation post above new gas station on Customs',[[C,485,5,120]]),noUn],
  bring:[[[I],'','전자 부품·전원 물품 아무거나','Any electronics or energy item',2,[0,1]],[[C],'','전자 부품·전원 물품 아무거나','Any electronics or energy item',2,[2,3]]],
  rewards:[money(EUR,750),['Bottle of Dan Jackiel whiskey',2],['Salewa first aid kit',2]]},
 {id:'s2-reroute',mode:S,trader:PK,en:'Rerouting...',ko:'경로 재탐색...',xp:14000,
  brief:'바로 본론으로 들어가죠. EMERCOM과의 합동 작전을 위해 경로를 정찰하던 부대 하나와 연락이 끊겼습니다. 네, 전에 말씀드린 그 작전입니다. SUV 두 대로 움직이던 작은 이동 부대였습니다. 자연보호구역 북쪽, 버려진 UNTAR 검문소에서 멀지 않은 곳에서 연락이 끊겼습니다. 거기서부터 찾아보십시오. 부대에 무슨 일이 있었든, 그들이 모은 정보 보고서가 필요합니다.\n\n한 가지 더. 평화유지군을 공격하고 그냥 넘어갈 수는 없습니다. 이동 부대를 습격했을지 모를 스캐브들에게 그 뜻을 전해 주십시오. 솔직히 진짜 범인을 찾을 필요도 없습니다. 그 지역에 있는 누구든 상관없습니다.',
  guide:'UN 표식이 있는 흰색 SUV 두 대를 찾습니다. 빨간색과 흰색으로 칠한 스캐브 무전탑 바로 옆입니다. 쓰러진 UN 병사 근처에서 보고서를 줍습니다. 보고서를 가지고 탈출하지 못하면 잃어버리고, 퀘스트를 받은 상태에서만 나타납니다. 표적 10명은 삼림에서 누구든 됩니다. UN군은 공격하지 마세요.',
  steps:[step('findQuestItem',[W],'삼림(Woods) 북쪽 무전탑 옆 UN 차량에서 UN 이동 부대의 정보 보고서를 찾아서 획득하기',"Locate and obtain the UNTAR mobile unit's intelligence reports on Woods"),step('giveQuestItem',[],'정보 보고서 건네주기','Hand over the item'),step('shoot',[W],'삼림(Woods)에서 아무 표적 10명 처치하기','Eliminate any 10 targets on Woods'),noUn],
  rewards:[money(EUR,1050),['M67 hand grenade',5],['M18 smoke grenade (Green)',3],['Briefcase with documents (Season 2)',1]]},
 {id:'s2-hydra',mode:S,trader:PK,en:'Decapitate the Hydra',ko:'히드라의 목을 쳐라',xp:35000,
  brief:'반갑습니다. EMERCOM과 함께 세운 대피 경로가 승인됐습니다. 도시 전체를 가로지르는 경로죠. 당신이 찾아 준 정보 보고서가 없었다면 불가능했을 겁니다. 하지만 스캐브와 다른 무장 세력이 습격할 위험은 여전히 큽니다. 손을 써야 합니다.\n\n작전이 시작되기 전에 그들의 연계를 무너뜨리고, 우리의 힘을 적이 될지 모르는 자들에게 보여 주고 싶습니다. 그러려면 우두머리들을 제거해야 하고, 확실하게 해야 합니다.\n\n누구를 노릴지는 직접 고르십시오. 중요한 건 타르코프의 모두가 UNTAR의 뜻을 알아듣게 만드는 것입니다.',
  steps:[step('shoot',[],'아무 보스 3명을 찾아서 처치하기','Locate and neutralize any 3 bosses')],
  rewards:[['Interceptor OTV body armor (UCP)',2],['AFAK tactical individual first aid kit','sell',1],['Surv12 field surgical kit','sell',1]]},
 {id:'s2-disclosure',mode:S,trader:PK,en:'Full Disclosure',ko:'완전한 공개',xp:35000,
  brief:'작전 승인을 받으려 했지만 윗선에서 추가 보고서를 요구하고 있습니다. 대피가 안전하게 이뤄질 수 있다는 걸 미리 발표하려는 것일지도 모르죠. 푸른 헬멧의 평판에 흠이 갈 위험을 무시할 수 없으니, 위에서 요구한 대로 해야 합니다.\n\n당신은 현장에서 많은 시간을 보내니 UNTAR를 도울 수 있습니다. 스캐브에게서 빼앗은 장비와 무기의 견본을 가져다주십시오.\n\n중요한 건 그 견본 중 어느 것도 UN과 연결되면 안 된다는 겁니다. 우리 발표가 엉뚱하게 해석되면 얼마나 큰 대가를 치를지 아시겠죠. 모든 것이 진짜처럼 보이고 의심의 여지가 없어야 합니다.',
  steps:[step('giveItem',[],'레이드 중 획득한 스캐브 무기 10개 건네주기 (UN군 물품 제외)','Find in raid and hand over 10 Scav weapons not associated with UNTAR'),step('giveItem',[],'레이드 중 획득한 스캐브 방탄복 10개 건네주기 (UN군 물품 제외)','Find in raid and hand over 10 Scav body armors not associated with UNTAR'),step('giveItem',[],'레이드 중 획득한 스캐브 배낭 10개 건네주기 (UN군 물품 제외)','Find in raid and hand over 10 Scav backpacks not associated with UNTAR'),step('giveItem',[],'레이드 중 획득한 스캐브 전술 조끼나 플레이트 캐리어 10개 건네주기 (UN군 물품 제외)','Find in raid and hand over 10 Scav chest rigs or plate carriers not associated with UNTAR'),step('giveItem',[],'레이드 중 획득한 얼굴 마스크 10개 건네주기','Find in raid and hand over 10 face masks')],
  rewards:[money(EUR,1893),['TerraGroup Labs access keycard',2],['GIAT FAMAS G2 5.56x45 assault rifle','sell',2],['Propital regenerative stimulant injector','sell',1]]},
 {id:'s2-inout',mode:S,trader:PK,en:'In and Out',wiki:'In and Out (UNTAR Control)',ko:'치고 빠지기',xp:35000,
  brief:'작은 일거리가 하나 있어, 친구. 아주 쉬워. 타르코프에는 UNTAR 친구들이 무서워서 발도 못 들이는 곳이 아직 있거든. 우선 리저브가 그래.\n\n글루하가 거기 검문소를 세우게 둘 리가 없지. 파란 헬멧 녀석들도 별로 내키지 않는 모양이야. 기지에 식량과 무기가 그렇게 남아 있는데도 말이야. 요즘은 식량이 총보다 비싸.\n\n아무튼 피스키퍼가 조용한 작전을 준비해 달라더군. 우리가 봐 둔 길로 들어가서 필요한 창고를 5분 동안 확인하고 바로 빠지는 거야.\n\n그 폴란드인이 제일 신경 쓰는 건 UN군이 러시아 국가비축청 창고를 털었다는 기사가 나지 않는 거지.\n\n너는 그 벙커에 맞는 열쇠만 두고, 지뢰밭을 지나는 길을 정찰해 주면 돼. 계약 전쟁 때 USEC이 차로 치워 둔 길이 아직 남아 있다던데.',
  steps:[step('plantItem',[R],'리저브(Reserve) PSP 창고 사이의 사물함에 [RB-PSP1 열쇠]나 [RB-PSP2 열쇠] 숨기기','Stash an RB-PSP1 key or RB-PSP2 key in the lockers between the PSP Warehouse on Reserve',[[R,78,-11.1,-112]]),step('plantItem',[R],'리저브(Reserve) PSV2 창고 근처의 노란 지게차에 [RB-PSV1 열쇠]나 [RB-PSV2 열쇠] 숨기기','Stash an RB-PSV1 key or RB-PSV2 key in the yellow forklift near the PSV2 Warehouse on Reserve',[[R,41,-11.1,-126]]),step('extract',[R],'리저브(Reserve)에서 삼림 방향 출구(Exit to Woods)로 생존하여 탈출하기','Survive and extract from Reserve through the Exit to Woods',[[R,36.5,-6,-221.6]])],
  bring:[[[R],'RB-PSP1 key','RB-PSP1 / RB-PSP2 열쇠','RB-PSP1 / RB-PSP2 key',1,[0]],[[R],'RB-PSV1 key','RB-PSV1 / RB-PSV2 열쇠','RB-PSV1 / RB-PSV2 key',1,[1]]],
  rewards:[['HighCom Trooper TFO body armor (MultiCam)',2]]},
 {id:'s2-gh-retreat',trader:JG,en:'The Guiding Hand - Failed Retreat',ko:'이끄는 손 - 실패한 퇴각',xp:28000,
  brief:'들어와라, 애송이. 근처 마을에 사람들이 살던 시절의 이 자연보호구역은 모르겠지? 몇 세대가 거기서 살았고, 독일군이 휩쓸고 간 뒤에도 전부 다시 일으켜 세웠다. 그런데 2000년대 들어 물고기가 사라지고 사람들이 병들기 시작했지. 그래서 다들 떠났다. 나는 원인을 알 것 같다. 전쟁이 끝나고 산 밑에 비밀 시설이 지어졌다. 군 시설일지도 모르지. 방치됐다가 나중에 일부가 테라그룹에 넘어간 모양이다. 그 뒤로 얼마 안 돼서 모든 게 틀어졌다.\n\n어떤 시설이고 거기서 뭘 하는지 알아보려 했지만 번번이 쫓겨났다. 기자들도 마찬가지였고, 환경 조사는 국가 기밀이라며 막혔다. 그 기밀 보고서 하나가 리저브 기지의 벙커에 남아 있다는 걸 알아내고 믿을 만한 사람들을 보냈다. 서류철을 찾아서 챙겼다는데 아직 돌아오지 않았어. 군 기지에서 빠져나오는 지점을 확인해 주겠나?',
  guide:'리저브 북서쪽 끝입니다. 삼림으로 가는 트랜짓과, 바로 옆에 붙어 있는 경비 막사 두 채를 차례로 조사합니다.',
  steps:[step('visit',[R],'리저브(Reserve)의 삼림 트랜짓 구역 조사하기','Investigate the Woods transit area on Reserve',[[R,216,-6.3,-202.4]]),step('visit',[R],'리저브(Reserve)의 첫 번째 경비 막사 조사하기','Investigate the first guard barracks on Reserve',[[R,157.7,-6,-231.9]]),step('visit',[R],'리저브(Reserve)의 두 번째 경비 막사 조사하기','Investigate the second guard barracks on Reserve',[[R,188.7,-6,-210.3]])],
  rewards:[money(RUB,275000),['CMS surgical kit',2]]},
 {id:'s2-gh-trails',trader:JG,en:'The Guiding Hand - Trails',ko:'이끄는 손 - 오솔길',xp:28000,
  brief:'들여다볼수록 보리스와 보고서를 어떤 미친놈들이 가져간 것 같다. 그 「목격자」들일지도 모르지. 하지만 놈들이 늘 있던 자리에서는 그런 표식을 본 적이 없고, 네가 말한 문양도 다르다. 어쨌든 이 괴물들의 소굴로 들어가서 보리스와 서류철을 되찾아야 한다.\n\n그 피 묻은 쪽지에 뭐라고 적혀 있었지? 「포보디르가 오솔길에서 너를 찾아낼 것이다」? 그럼 오솔길부터 시작하자. 바깥 길목에서 이 포보디르의 흔적을 찾고, 뭐든 나오면 알려라.',
  guide:'트랜짓 세 곳에 있는 시체에서 포보디르의 쪽지를 줍고 읽습니다.\n등대의 해안선 트랜짓\n삼림의 등대 트랜짓\n세관의 리저브 트랜짓',
  steps:[step('findQuestItem',[L],'등대(Lighthouse)와 해안선(Shoreline) 사이 길목에서 포보디르의 흔적 찾기','Find traces of Povodyr at the transition areas between Lighthouse and Shoreline',[[L,-338.4,17.5,-165.5]]),step('findQuestItem',[W],'등대(Lighthouse)와 삼림(Woods) 사이 길목에서 포보디르의 흔적 찾기','Find traces of Povodyr at the transition areas between Lighthouse and Woods',[[W,496,-16.7,348.3]]),step('findQuestItem',[C],'세관(Customs)과 리저브(Reserve) 사이 길목에서 포보디르의 흔적 찾기','Find traces of Povodyr at the transition areas between Customs and Reserve',[[C,650.6,1.6,124.9]])],
  rewards:[money(RUB,275000),['Aquamari water bottle with filter',3],['Water filter',2]]},
 {id:'s2-gh-skin',trader:JG,en:"The Guiding Hand - In Beast's Skin",ko:'이끄는 손 - 짐승의 가죽을 쓰고',xp:0,
  brief:'시체 셋에 쪽지 셋, 모두 포보디르의 표식이 있다. 광신도든 아니든, 사람을 그렇게 고문하고 몸속에 편지를 우체통처럼 쑤셔 넣는 놈이 제정신일 리 없지. 희생자 중에 보리스가 없었다면 아직 포보디르의 기지에 있는 거다. 쪽지를 보면 산 밑의 그 벙커가 이 미친놈의 소굴인 게 분명해. 지하 통로를 찾을 시간도 없고, 있는지도 모른다.\n\n남은 방법은 하나다. 장단을 맞춰 주면서 들어가는 거야. 놈의 시험을 모두 통과하고 문을 열어 주기를 바랄 수밖에. 그다음은 너와 보리스가 알아서 해라. 둘 다 그럴 만한 실력이 있으니까.',
  guide:'「표식」, 「어둠의 주인」, 「눈먼 자들」 세 퀘스트를 모두 끝내면 완료됩니다.',
  steps:[step('taskStatus',[],'포보디르의 시험 세 가지 모두 통과하기 (표식 · 어둠의 주인 · 눈먼 자들)',"Complete all three Povodyr's trials")],rewards:[]},
 {id:'s2-gh-mark',trader:JG,en:'The Guiding Hand - The Mark',ko:'이끄는 손 - 표식',xp:28000,
  brief:'이딴 쪽지로 자기 패거리에 들어올 놈들이 뭘 알아먹길 바라는 거지? 어디 한번 풀어 보자. 「표식」이라는 건 죽은 PMC의 인식표를 매단 칼을 말하는 것 같다. 쪽지 뒷면에 그려진 것처럼. 평범한 칼도 아니고 우리 군용 칼이다. 6Kh5는 아프가니스탄에서 처음 쓰였는데, 처음에는 특수부대에만 시험용으로 나눠 줬지.\n\n마음에 들지 않지만 보리스와 보고서를 그냥 둘 수는 없다. 그러니 처리해라. 알맞은 칼은 프라퍼에게서 구할 수 있고, 인식표라면… 너 같은 사냥꾼은 전리품 몇 개쯤 굴러다니겠지. 어려우면 내가 만들어 줄 수 있다. 산길로 나가는 출구 근처에 두고 와라. 장비도 없이 거기서 붙잡히는 놈들이 꽤 많다.',
  guide:'[살인자의 칼] 3자루가 필요합니다. 퀘스트를 받으면 예거 우호도 1에서 물물교환으로 구할 수 있고, 레이드 중 획득한 것이 아니어도 됩니다.\n\n등대: Mountain Pass 출구 근처 모래주머니\n리저브: Cliff Descent 출구 근처 빨간 모래 상자\n해안선: Climber\'s Trail 출구 옆 가문비나무',
  steps:[step('plantItem',[L],'등대(Lighthouse)의 Mountain Pass 출구 근처 모래주머니에 [살인자의 칼] 숨기기',"Stash a Killer's knife at the sandbags near the Mountain Pass exit on Lighthouse",[[L,-188.5,41.3,-64.5]]),step('plantItem',[R],'리저브(Reserve)의 Cliff Descent 출구 근처 빨간 모래 상자에 [살인자의 칼] 숨기기',"Stash a Killer's knife at the red sand container near the Cliff Descent exit on Reserve",[[R,-9.2,20.9,208.4]]),step('plantItem',[H],"해안선(Shoreline)의 Climber's Trail 출구 옆 가문비나무에 [살인자의 칼] 숨기기","Stash a Killer's knife at the spruce tree next to the Climber's Trail exit on Shoreline",[[H,-214.3,-1,-361.8]])],
  bring:[[[L],"Killer's knife",'살인자의 칼',"Killer's knife",1,[0]],[[R],"Killer's knife",'살인자의 칼',"Killer's knife",1,[1]],[[H],"Killer's knife",'살인자의 칼',"Killer's knife",1,[2]]],
  rewards:[money(RUB,275000),['Tokarev SVT-40 7.62x54R rifle',2],['SVT-40 7.62x54R 10-round magazine',4]]},
 {id:'s2-gh-blind',trader:JG,en:'The Guiding Hand - Blind Ones',ko:'이끄는 손 - 눈먼 자들',xp:28000,
  brief:'「눈먼 자들의 눈을 뽑아라」. 그래. 문제는 놈이 누구를 눈멀었다고 보느냐다. 내 사람들이 당한 매복을 보면 놈은 PMC를 사냥하고 있다. 평범한 약탈자는 관심 밖이야. 사실 혼자 다니는 용병들이 작전 지역을 어슬렁거리다 사라진다는 얘기는 전에도 들었다. 누가 일부러 사냥감처럼 함정으로 몰아넣고 있을 줄은 몰랐지.\n\n이런 사냥이라면 네가 애먹을 일은 없겠지. 포보디르가 너를 알아볼 만한 가까운 곳에서 움직이고, 진짜 목적을 잊지 마라. 산 밑의 기지로 들어가서 보리스를 데려오는 거다.',
  guide:'삼림, 등대, 리저브 중 한 곳에서 죽지 않고 PMC 2명을 처치합니다.',
  steps:[step('shoot',[W,L,R],'삼림, 등대 또는 리저브에서 사망하지 않고 PMC 대원 2명 처치하기','Eliminate 2 PMC operatives without dying on Woods, Lighthouse, or Reserve')],
  rewards:[money(RUB,275000),['Weapon repair kit',1],['Body armor repair kit',1]]},
 {id:'s2-gh-dark',trader:JG,en:'The Guiding Hand - Master of The Dark',ko:'이끄는 손 - 어둠의 주인',xp:28000,
  brief:'포보디르란 놈은 제대로 말하는 법을 잊은 모양이다. 놈들 중 하나가 되려면 「어둠의 주인이 되어라」. 뭐, 그건 이미 해 봤지. 진짜 사냥꾼은 밤을 두려워하지 않는다고 늘 말했다. 아침에 잠깐 나갔다 올 생각이었더라도, 남의 땅에서 밤을 보내고 불리한 자리에서 싸울 각오는 늘 해 둬야 한다.\n\n한 가지 모르겠는 건 놈이 정확히 어디서 이걸 하길 바라느냐다. 확실하게 해 두는 게 낫다. 시간이 없고, 너를 놈들 편인 척 들여보낼 기회는 이번뿐일지도 모른다.',
  guide:'네 맵에서 게임 속 시간 22:00~06:00 사이에 누구든 3명씩, 모두 12명을 처치합니다.',
  steps:[[W,'삼림(Woods)','Woods'],[I,'인터체인지(Interchange)','Interchange'],[L,'등대(Lighthouse)','Lighthouse'],[C,'세관(Customs)','Customs']].map(([m,k,e])=>step('shoot',[m],`${k}에서 22:00~06:00 사이에 아무 표적 3명 처치하기`,`Eliminate any 3 targets during 22:00 to 06:00 on ${e}`)),
  rewards:[money(RUB,275000),['SV-98 7.62x54R 10-round magazine',4],['SV-98 7.62x54R bolt-action sniper rifle',2]]},
 {id:'s2-gh-invite',trader:JG,en:'The Guiding Hand - Invitation',ko:'이끄는 손 - 초대',xp:65000,
  brief:'자, 이제 포보디르의 기지 문을 두드려 볼 때다. 산에는 벙커 입구가 여러 개 있으니 아무 데로나 들어가 봐라. 그다음부터는 너 혼자다. 포보디르가 차지한 버려진 군 벙커라면 길을 찾기 어려울 거다. 반갑게 맞아 줄 거라고 기대하지도 마라. 그런 미치광이라면 다음 시험이랍시고 목을 조르거나, 고문하거나, 더한 짓을 할지도 모른다. 상상력이 비뚤어진 놈이니까.\n\n임무만 기억해라. 보리스를 찾고, 이미 무슨 일이 생겼다면 내가 찾아오라고 보낸 로스테크나조르 보고서라도 가져와라. 간 김에 둘러보면서 그 시설에 대해 더 알아봐라.',
  guide:'삼림 북쪽 산의 입구 두 곳 중 하나로 End of the Line에 들어갑니다.\n\n보리스의 마지막 메시지: 기차역 관제실 아래 작은 방, 화물 받침대 위의 녹음테이프\n로스테크나조르 보고서: 기차역 관제실, 뒤집힌 탁자 밑\n테라그룹 내부 자료: 기차역 관제실, 서랍장 위',
  steps:[step('visit',[W],'삼림(Woods)에서 End of the Line으로 가는 트랜짓 이용하기','Use the transit from Woods to End of the Line',[[W,-268.2,8,-411.4],[W,-156.9,52.8,-271.6]]),step('visit',[],'문양을 따라가서 보리스 찾기','Follow the symbols and find Boris'),step('findQuestItem',[],'보리스의 마지막 메시지 찾기',"Find Boris's last message"),step('visit',[],'포보디르가 포로를 가둔 장소 조사하기','Investigate the place where Povodyr held his prisoners',[],true),step('visit',[],'포보디르의 고문실 조사하기',"Investigate Povodyr's torture room",[],true),step('findQuestItem',[],'산 밑 시설에 대한 로스테크나조르 보고서를 찾아서 획득하기','Locate and obtain the Rostekhnadzor report on the facility beneath the mountain'),step('findQuestItem',[],'벙커로 바로 이어지는 터널 지도를 찾아서 획득하기','Locate and obtain a tunnel map providing direct access to the bunker',[],true),step('giveQuestItem',[],'보고서 건네주기','Hand over the report'),step('findQuestItem',[],'시설에 대한 테라그룹 내부 자료를 찾아서 획득하기','Locate and obtain the internal TerraGroup data on the facility'),step('giveQuestItem',[],'자료 건네주기','Hand over the data')],
  rewards:[money(RUB,400000),['Grizzly medical kit',2],['Surv12 field surgical kit',2]]},
];
// Rewards and things to bring are named here as the wiki names them; the ids come from tarkov.dev.
const items=(await(await fetch('https://json.tarkov.dev/pvp-season/items_en')).json()).data,byName={};
for(const[k,v]of Object.entries(items))if(k.endsWith(' Name')&&!byName[v])byName[v]=k.slice(0,-5);
const idOf=n=>{if(/^[0-9a-f]{24}$/.test(n))return n;if(!byName[n])throw new Error('no item: '+n);return byName[n]};
// Extracts of the season (PvP Season), by our map id and the game's English name. new = not in the game data before 1.4 (compared
// 2026-12-28); un = closed to enemies of the UN; gps, solo, pack (no backpack), late or late:<minutes in>, end:/int:/str:<level>, euro = fee
// in euros without a known sum; ? = nothing known; late:~N = about N minutes ("should"). 2026-12-28 checked against a second list
// (tarkov.aquapado.com, "season characters only, not PvE or regular PvP"): it agrees, adds Damaged House and Strength 7, and has no
// timer for Southern Road. Conditions: outputlag.com's list of the live game (2026-12-26), only the ones it
// states without "should"; the fees come from the game data (Quests.Exits), not from here.
const exits={
 bigmap:{'Trailer Park':['gps'],'ZB-1011':['late:~10'],'Railroad to Reserve':['solo','late:10'],'UN Checkpoint':['un'],'UN Dorms V-Ex':['un']},
 woods:{'Village Ford':['new','?'],'Abandoned UN Post':['new','?'],'Outskirts':['gps'],'UN Roadblock South':['un'],'UN Bridge V-Ex':['un'],'ZB-016':['late'],'RUAF Gate':['late']},
 interchange:{'Roadside Pipeline':['new','solo','pack'],'Exit to Railway':['new','str:7'],'Power plant transformer':['new','?'],'Railway Exfil':['late:15'],'UN Checkpoint':['un'],'UN Power Station V-Ex':['un']},
 sandbox:{'Meat Truck Hatch':['new','pack'],'Nakatani Basement Stairs':['end:5'],'Emercom Checkpoint':['late:15'],'UN Police Cordon V-Ex':['un']},
 shoreline:{'Tunnel':['int:7'],'Railway Bridge':['late:10'],'Pier Boat':['late'],'UN Checkpoint':['un'],'UN Road to North V-Ex':['un']},
 tarkovstreets:{'Sewer River':['pack'],'Stylobate Building Elevator':['late'],'Crash Site':['late'],'Damaged House':['late'],'UN Expo Checkpoint':['un'],'UN Primorsky V-Ex':['un']},
 lighthouse:{'Passage to Shoreline':['new','pack'],'Southern Road':['?'],'Armored Train':['late'],'UN Checkpoint North':['un'],'Road to Reserve V-Ex':['un','euro']}
};
// How to open End of the Line, in order. Rows with the same n are one stage (any order inside it). quest = English name (our quest above
// or, once tarkov.dev lists it, the real one), story = a step of companion/story.json, hand = only the player can tick it, proof = done once
// any quest of that trader was taken. Sources (2026-12-26..28, no official text with details): escapefromtarkov.miraheze.org End of the Line
// Access Guide, outputlag.com, cixgaming.com, consolepcgaming.com, timesaver.gg; level 9 / 0.60 = tarkov.dev traders; the map's access key
// (Tunnel map) = tarkov.dev maps. Whether Ragman's Junction Station is needed too: one source only, said so.
const gh='The Guiding Hand - ';
const path={title:t('End of the Line 들어가기','Getting into End of the Line'),note:t('모든 모드에서 같습니다. 끝낸 단계는 「완료」를 눌러 주세요.','The same in every mode. Press "Done" on each finished step.'),rows:[
 {n:1,quest:'Introduction',proof:JG,title:t('예거 열기','Unlock Jaeger'),body:t('메카닉의 「소개」 퀘스트입니다. 삼림에 추락한 비행기 옆 사냥꾼 쉼터에서 예거의 메시지를 찾아 메카닉에게 주세요.','Mechanic\'s "Introduction": find Jaeger\'s message at the hunting stand by the crashed plane on Woods and give it to Mechanic.')},
 {n:2,hand:'s2-path-ll2',title:t('예거 우호도 2 만들기','Jaeger loyalty level 2'),body:t('PMC 레벨 9와 예거 평판 0.60이 필요합니다. 예거 퀘스트를 깨면 평판이 오릅니다.','Needs PMC level 9 and 0.60 reputation. Jaeger\'s quests raise it.')},
 {n:3,story:'68de73eb5084448b61a168df',map:H,title:t('항구 수비대에 연락하기','Call the port garrison'),body:t('「투어」 챕터의 목표입니다. 해안선 터미널 앞 감시탑의 인터컴을 한 번 쓰고 바로 떠나세요. 다시 누르거나 벽에 다가가면 경비병이 쏩니다.','A step of the "Tour" chapter. Use the intercom at the watchtower in front of the Terminal on Shoreline once, then leave. Ring again or go near the wall and the guards shoot.')},
 {n:4,quest:gh+'Failed Retreat',body:t('리저브 북서쪽 끝에서 세 곳을 조사합니다. 리저브가 잠겨 있으면 해안선에 다녀온 뒤 프라퍼에게 PMC 인식표를 주세요.','Check three spots at the north-west end of Reserve. Reserve still locked? Go to Shoreline, then give Prapor PMC dogtags.')},
 {n:5,quest:gh+'Trails',body:t('세 맵의 시체에서 쪽지를 줍고 꼭 열어서 읽으세요. 오프라인 연습 레이드에는 쪽지가 없습니다.','Take the note from a body on each of three maps, and open and read it. Offline practice raids have no notes.')},
 {n:6,group:true,title:t('포보디르의 시험 세 가지','Povodyr\'s three trials'),body:t('순서 없이 함께 할 수 있습니다. 셋을 끝내면 「짐승의 가죽을 쓰고」는 저절로 완료됩니다.','In any order. Finishing all three completes "In Beast\'s Skin" by itself.')},
 {n:6,quest:gh+'The Mark',body:t('[살인자의 칼] 3자루를 세 맵에 숨깁니다. 재료인 총검을 프라퍼가 한 번에 2개만 파니 미리 모으세요.','Hide three Killer\'s knives on three maps. Prapor sells only two bayonets per restock, so start early.')},
 {n:6,quest:gh+'Blind Ones',body:t('삼림, 등대, 리저브 중 한 곳에서 죽지 않고 PMC 2명을 처치합니다.','Kill 2 PMCs without dying on Woods, Lighthouse or Reserve.')},
 {n:6,quest:gh+'Master of The Dark',body:t('게임 시간 22:00~06:00에 삼림, 인터체인지, 등대, 세관에서 3명씩 처치합니다.','Kill 3 targets each on Woods, Interchange, Lighthouse and Customs between 22:00 and 06:00.')},
 {n:7,quest:gh+'Invitation',with:gh+"In Beast's Skin",body:t('이 퀘스트를 받으면 들어갈 수 있습니다. 삼림 북쪽 산의 벙커 안에서 바퀴 손잡이가 달린 문을 여세요.','With this quest you can enter: open the wheel door inside the bunker of the mountain in the north of Woods.')},
],after:t('다음부터는 벙커에서 구한 터널 지도를 가지고 있으면 맵 선택 화면에서 바로 갈 수 있습니다. 래그맨의 「Junction Station」 퀘스트도 끝내야 한다는 자료가 있어 아직 확실하지 않습니다.','Later, a Tunnel map found in the bunker lets you pick the map on the location screen. One source says Ragman\'s "Junction Station" must be done too; not certain yet.')};
for(const r of path.rows)if(r.quest&&r.quest.startsWith(gh)&&!quests.some(q=>q.en===r.quest))throw new Error('path '+r.quest);
const out={v:1,season:2,exits,path,from:'2026-12-26',to:'2027-06-30',name:t('UNTAR 통제','UNTAR Control'),rules,quests:quests.map(q=>({id:q.id,mode:q.mode||'',trader:q.trader,name:t(q.ko,q.en),wiki:'https://escapefromtarkov.fandom.com/wiki/'+(q.wiki||q.en).replace(/ /g,'_'),xp:q.xp,brief:{ko:q.brief},steps:q.steps,
 bring:(q.bring||[]).map(([maps,item,ko,en,n,of])=>({maps,id:item?idOf(item):'',name:t(ko,en),n,step:of[0]})),rewards:q.rewards.map(([i,n,level])=>n==='sell'?{id:idOf(i),sell:level}:{id:idOf(i),n})}))};
for(const q of out.quests){const seen=new Set();for(const s of q.steps){if(!s.text.ko||!s.text.en||seen.has(s.text.ko))throw new Error('step '+q.id);seen.add(s.text.ko)}}
for(const f of ['relay/public/quest-guide/season.json','companion/season.json'])fs.writeFileSync(f,JSON.stringify(out));
// Guides and picture captions go where the card already looks for the rest (GuidePack).
const pack='relay/public/quest-guide/tr/ko.json',p=JSON.parse(fs.readFileSync(pack,'utf8'));for(const q of quests)if(q.guide)p.guides[q.id]=q.guide;
Object.assign(p.caps,{'Location marked on map':'지도에 표시한 위치','Locations marked on map':'지도에 표시한 위치','Tables near the Ural truck':'우랄 트럭 근처 탁자','The storage area of the UNTAR camp':'UN 야영지의 창고 구역','The shack at the UN Checkpoint extract':'UN 검문소 탈출구의 오두막','The shack at the UNTAR observation post':'UN 관측소의 오두막','Transit area marked on map':'지도에 표시한 트랜짓 구역','Location of the body':'시체 위치','Note on the body':'시체에 있는 쪽지','Plant area marked on map':'지도에 표시한 숨길 위치','Plant the knife at the sandbags':'모래주머니에 칼 숨기기','Plant the knife at the box':'상자에 칼 숨기기','Plant the knife at the tree':'나무에 칼 숨기기','Bunker at the northern path to the mountain':'산으로 가는 북쪽 길의 벙커','Inside the scav bunker near the village':'마을 근처 스캐브 벙커 안','The door leading to the room, under the train station control room':'기차역 관제실 아래 방으로 들어가는 문','The audio tape to collect on the pallets':'화물 받침대 위의 녹음테이프','The document under the table':'탁자 밑의 문서','The document on top of the drawers':'서랍장 위의 문서'});
fs.writeFileSync(pack,JSON.stringify(p));console.log('season.json',out.rules.length,'rules',out.quests.length,'quests');
