// Place names on the Tarkov map: positions from tarkov.dev (src/data/maps.json, MIT, the-hideout/tarkov-dev), names in
// Korean as players call them (the user, 2026-12-14: "신골조 구골조" style). Other languages show the English name.
// Writes companion/map-labels.tsv: map id, x, z, y (height or -), size, English, Korean.
// Run: node source/build-map-labels.mjs   (re-fetches maps.json; edit KO below to rename a place)
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), "..");
const ID = { customs: "bigmap", factory: "factory4_day", interchange: "interchange", "the-lab": "laboratory", lighthouse: "lighthouse",
  reserve: "rezervbase", shoreline: "shoreline", woods: "woods", "streets-of-tarkov": "tarkovstreets", "ground-zero": "sandbox" };

const KO = {
  bigmap: { "Big Red": "빅레드", Dorms: "기숙사", "New Gas": "신주유소", "Old Gas": "구주유소", Fortress: "요새", Crackhouse: "크랙하우스",
    "Streamer House": "스트리머 하우스", "Main Bridge": "메인 다리", "Sniper Hill": "저격 언덕", Storage: "창고", "Trailer Park": "트레일러 파크",
    "Junk Bridge": "고철 다리", "Repair Shop": "정비소", "Sniper Ridge": "저격 능선", "Old Construction": "구골조", Skeleton: "신골조",
    "Warehouse 3": "3번 창고", Depot: "차량 기지", "Warehouse 7": "7번 창고", "Military Checkpoint": "군 검문소", "Bus Station": "버스 정류장",
    "Warehouse 4": "4번 창고", "Powerline Tower": "송전탑", "Warehouse 17": "17번 창고" },
  factory4_day: { "Office Building": "사무동", "Main Office": "사장실", "Breach Room": "벽 뚫린 방", "Locked Office": "잠긴 사무실",
    "North Stairs": "북쪽 계단", "South Stairs": "남쪽 계단", "Sky Bridge": "구름다리", Connector: "연결 통로", "Locker Rooms": "탈의실",
    Sinks: "세면대", Hole: "구멍", Platform: "플랫폼", Servers: "서버실", "Med Tent": "의무 텐트", Silos: "사일로", "Heli Crash": "헬기 추락",
    Pit: "구덩이", "Underground Stash": "지하 은닉처", "Scav Bunker": "스캐브 벙커", "Blue Containers": "파란 컨테이너", "Wood Room": "나무 방",
    "Glass Hall": "유리 홀", Boilers: "보일러실", "Pumping Station": "펌프장", "East Halls": "동쪽 복도", Forklifts: "지게차", Rafters: "서까래" },
  interchange: { "Power Station": "발전소", "Go Kart": "고카트", "Four Camp": "포 캠프", "Cargo Containers": "화물 컨테이너", "Wall Break": "벽 구멍",
    Ramps: "경사로", "Oli Tower": "올리 타워", "Idea Tower": "이데아 타워", "Scav Camp": "스캐브 캠프", "Highway Construction": "고속도로 공사장",
    "Garage A": "주차장 A", "Garage B": "주차장 B", "Garage C": "주차장 C", "Garage D": "주차장 D", IDEA: "이데아", Goshan: "고샨", OLI: "올리",
    Kiba: "키바", TECHLIGHT: "테크라이트", EMERCOM: "이머컴", Ultra: "울트라", "Book Store": "서점", "Burger Spot": "버거 스팟",
    "Burger House": "버거 하우스", "Fashion Store": "옷 가게", "Urban Clothes": "어반 클로즈", "Dino Clothes": "디노 클로즈", Sports: "스포츠",
    "ТАРЗДРАВ": "타르즈드라브 약국", "АПТЕКА": "약국", "МЕБЕЛЬ МК": "가구점", "МУЗЕЙ ИСТОРИИ": "역사 박물관", "ЗАКРЫТО НА РЕМОНТ": "수리 중 가게",
    "СКОРО ОТКРЫТИЕ": "개점 예정 가게", "НА-СВЯЗИ": "나 스뱌지 통신사", "ПУШКИН": "푸시킨", "Coffee Joy": "커피 조이", Mantis: "맨티스",
    Generic: "제네릭", Rasmussen: "라스무센" },
  laboratory: { Parking: "주차장", "Vestibules #1": "현관 1", "Vestibules #2": "현관 2", "Main Working Area": "주 작업 구역",
    "Negotiation Room": "협상실", "Infirmary Lvl 1": "의무실 1층", "Test Room": "실험실", "Server Room": "서버실", "Warehouse Tunnels": "창고 통로",
    Warehouse: "창고", "Warehouse Gate": "창고 문", "Lecture Hall": "강의실", "Recreation Area": "휴게 구역", Gym: "체육관",
    "Men's Locker Room": "남자 탈의실", "Women's Locker Room": "여자 탈의실", "Boiler Room": "보일러실", "Security Barracks": "경비 숙소",
    Reception: "로비", "Administrative Office": "관리 사무실", "Security Office": "경비실", "Security #1": "경비실 1", "Security #2": "경비실 2",
    "Conference Room": "회의실", Cafeteria: "식당", "Offices #1": "사무실 1", "Offices #2": "사무실 2", "Infirmary Lvl 2": "의무실 2층",
    "Sterile Laboratory": "무균 실험실", "Control Room": "통제실", "Corridor To Building #2": "2동 가는 복도" },
  lighthouse: { "Train Yard": "기차 야적장", "Drug Lab": "마약 공장", "Water Treatment": "정수장", "Plant 1": "1공장", "Plant 2": "2공장",
    "Plant 3": "3공장", Pipes: "파이프", "Gunner Nest": "기관총 진지", Island: "섬", Cabins: "오두막", Cottages: "별장", Convenience: "편의점",
    "Red Brick": "붉은 벽돌집", Hillside: "언덕 마을", Boathouses: "보트 창고", "Dead Tree": "죽은 나무", Construction: "공사장",
    "Pikes Peak Resort": "파이크스 피크 리조트", "Grand Chalet": "그랜드 샬레", "Tennis Court": "테니스장", "Lightkeeper Island": "등대섬",
    "Crash Site": "추락 지점" },
  rezervbase: { "K Buildings": "K동", "White Queen": "화이트 퀸", "White Pawn": "화이트 폰", "Black Bishop": "블랙 비숍", "White Bishop": "화이트 비숍",
    "White King": "화이트 킹", "Black Knight": "블랙 나이트", "White Knight": "화이트 나이트", "White Rook": "화이트 룩", "Train Station": "기차역",
    "Black Pawn": "블랙 폰", Barracks: "막사", "E1 Bunkers": "E1 벙커", "E2 Bunkers": "E2 벙커", "д - Warehouse Bunkers": "д 창고 벙커",
    Garage: "차고", Mechanic: "정비소", "Gas Station": "주유소", "Shipping Yard": "하역장", K1: "K1", K2: "K2", K3: "K3", K4: "K4", K5: "K5",
    K6: "K6", Dome: "돔", Tarmac: "활주로" },
  shoreline: { Resort: "요양소", "Power Station": "발전소", "Gas Station": "주유소", "Weather Station": "기상 관측소", "Radio Tower": "라디오 탑",
    Swamp: "늪", Village: "마을", Cabins: "오두막", Cottages: "별장", "Tank Bridge": "탱크 다리", Pier: "부두", "Scav Island": "스캐브 섬",
    "Bus Stop": "버스 정류장", Construction: "공사장", Bunker: "벙커", Crane: "크레인", "Scav Farm": "스캐브 농장", "West Wing": "서관",
    "East Wing": "동관", Admin: "본관" },
  woods: { Sawmill: "제재소", "Scav Town": "스캐브 마을", "Old Sawmill": "구 제재소", "Cultist Village": "광신도 마을", "USEC Camp": "USEC 캠프",
    "Military Camp": "군 캠프", Ponds: "연못", "Crash Site": "추락 지점", Checkpoint: "검문소", Shack: "판잣집", Lumber: "목재 야적장",
    Cabins: "오두막", "Bus Stop": "버스 정류장", "Jaeger's Camp": "예거 캠프", "Sniper Rock": "저격 바위", Convoy: "수송대" },
  tarkovstreets: { "Primorsky Ave.": "프리모르스키 대로", "Kilmov St.": "클리모프 거리", "Nikitskaya St.": "니키츠카야 거리",
    "Verhnyaya St.": "베르흐냐야 거리", "Malevecha St.": "말레비치 거리", "Chekannaya St.": "체칸나야 거리", "Nizhnyaya St.": "니즈냐야 거리",
    "Razvedchikov St.": "라즈베드치코프 거리", "Zmejskij Alley": "즈메이스키 골목", "Kamchatskaya St.": "캄차츠카야 거리",
    "Kilmov Shopping Mall": "클리모프 쇼핑몰", Beluga: "벨루가", "Cardinal Apartments": "카디널 아파트", Construction: "공사장", Lexos: "렉소스",
    "Sparja Grocery": "스파르야 마트", Cinema: "영화관", Shestyorochka: "셰스툐로치카", "Pinewood Hotel": "파인우드 호텔",
    "Teppakot / Koener": "테파코트 / 코에너", Concordia: "콩코르디아", "Cardinal Bank": "카디널 은행", "LERM Expo": "레름 엑스포",
    "Sparja Express": "스파르야 익스프레스", "Burger Spot": "버거 스팟", "Post Office": "우체국", "Pharmacy 1": "약국 1", Office: "사무실",
    "Corner Restaurant": "모퉁이 식당", "Pharmacy 2": "약국 2", "Pharmacy 3": "약국 3", Tarbank: "타르뱅크", School: "학교",
    "Vet Clinic": "동물병원", Hive: "하이브", "Family Market": "패밀리 마켓", "Marked Hotel": "마크드 호텔", "South Hotel": "남쪽 호텔",
    "Abandon Factory": "폐공장", Diner: "다이너", "Primorskij 49": "프리모르스키 49", "Prestigio Cafe": "프레스티지오 카페",
    "Bilbo Coffee": "빌보 커피" },
  sandbox: { TerraGroup: "테라그룹", Skyside: "스카이사이드", Fusion: "퓨전", Empire: "엠파이어", "Capital Insight": "캐피털 인사이트",
    Nakatani: "나카타니", "Elemental Global": "엘리멘탈 글로벌", Oasis: "오아시스", "ASAP Winery": "ASAP 와이너리", Tarbank: "타르뱅크",
    "GAGRIN Hotel": "가가린 호텔", "M Showroom": "M 쇼룸", "Science Office": "과학 사무실" },
};

// Places the floor transforms put in the wrong drawing: Interchange "Power Station" is outside the mall but its height sends it to the parking floor.
const SKIP = { interchange: ["Power Station"] };

const maps = await (await fetch("https://raw.githubusercontent.com/the-hideout/tarkov-dev/main/src/data/maps.json")).json();
const rows = [], missing = [];
for (const g of maps) {
  const id = ID[g.normalizedName];
  if (!id) continue;
  for (const l of g.maps[0].labels || []) {
    if (SKIP[id]?.includes(l.text)) continue;
    // a height inside the label's floor (bottom..top), for maps drawn floor by floor; none for single-floor maps
    const y = l.bottom != null ? l.bottom + Math.min(1.5, ((l.top ?? l.bottom + 3) - l.bottom) / 2) : l.top != null && l.top < 1000 ? l.top - 1.5 : null;
    const ko = KO[id]?.[l.text];
    if (!ko) missing.push(id + ": " + l.text);
    const clean = (s) => String(s).replace(/[\t\r\n]/g, " ");
    rows.push([id, l.position[0], l.position[1], y == null ? "-" : y, l.size || "-", clean(l.text), clean(ko || l.text)].join("\t"));
  }
}
const out = path.join(root, "companion/map-labels.tsv");
fs.writeFileSync(out, "﻿# map\tx\tz\ty\tsize\ten\tko  (tarkov.dev labels, MIT; Korean names by BlueAsh)\r\n" + rows.join("\r\n") + "\r\n");
console.log(rows.length + " labels written to " + out + (missing.length ? "\nkept in English (no Korean name): " + missing.join(", ") : ""));
