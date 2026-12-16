// Erangel "good spots" from real matches (PUBG official API), computed on the developer's PC.
//   node source/pubg-spots.mjs collect [batches]   sample match ids (10 req/min limit), keep Erangel matches, reduce each
//                                                  telemetry to what scoring needs: %TEMP%\blueash-spots\<id>.json
//   node source/pubg-spots.mjs score [--write]     find stays, score 32 m cells, check on held-out matches,
//                                                  --write adds "spot1"/"spot2" lines to data/maps/pubg/Erangel.txt
// Method: after the first circle, a "stay" is a player keeping within 25 m of a point for over 60 s. Each stay counts its
// minutes and whether the player died during it. A cell's expected deaths = its stay minutes x the death rate per minute of
// all stays in the same phase (5-minute buckets since the first circle). Score = (deaths + a) / (expected + a): below 1 =
// fewer deaths than others at that time. Only cells with enough stays from enough players are kept.
// The key is read from relay/.dev.vars (PUBG_KEY) and never printed.
import fs from "node:fs";
import path from "node:path";
import os from "node:os";
import zlib from "node:zlib";
import { fileURLToPath } from "node:url";

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const cache = path.join(os.tmpdir(), "blueash-spots");
fs.mkdirSync(cache, { recursive: true });
const key = (fs.readFileSync(path.join(root, "relay/.dev.vars"), "utf8").match(/^PUBG_KEY=(.+)$/m) || [])[1]?.trim();
const WORLD = 816000, CELL = 3200;
// The maps collected (all 8 km). Erangel matches stay in the cache root (the first ones), the others in a folder each.
// SPOT_MAP picks the one scored: erangel (default), taego, miramar, vikendi.
const MAPS = { Baltic_Main: "Erangel", Tiger_Main: "Taego", Desert_Main: "Miramar", DihorOtok_Main: "Vikendi" };
const dirOf = (file) => (file === "Erangel" ? cache : path.join(cache, file));
for (const file of Object.values(MAPS)) fs.mkdirSync(dirOf(file), { recursive: true });
const SPOT = { erangel: "Erangel", taego: "Taego", miramar: "Miramar", vikendi: "Vikendi" }[process.env.SPOT_MAP || "erangel"];
const listed = (file) => fs.readdirSync(dirOf(file)).filter((f) => f.endsWith(".json"));
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

async function api(url) {
  for (let i = 0; i < 6; i++) {
    const r = await fetch(url, { headers: { Authorization: "Bearer " + key, Accept: "application/vnd.api+json" } });
    if (r.status === 429) { await sleep(65000); continue; }
    if (!r.ok) throw new Error(r.status + " " + url.replace(/[?].*/, ""));
    return r.json();
  }
  throw new Error("rate limited");
}

// One match -> { at, players: {id: [[t,x,y],...]}, deaths: {id: t}, first: t of the first circle } or null (other map / mode).
async function reduce(id) {
  const skip = path.join(cache, id + ".skip");
  for (const file of Object.values(MAPS)) if (fs.existsSync(path.join(dirOf(file), id + ".json"))) return "cached";
  if (fs.existsSync(skip) && fs.statSync(skip).size > 0) return "cached"; // an empty .skip is from the Erangel-only days: look again
  const m = await api(`https://api.pubg.com/shards/steam/matches/${id}`);
  const a = m.data.attributes;
  const file = MAPS[a.mapName];
  if (!file || a.matchType !== "official" || !/^(solo|duo|squad)(-fpp)?$/.test(a.gameMode)) { fs.writeFileSync(skip, "x"); return "skip"; }
  const asset = (m.included || []).find((x) => x.type === "asset");
  const url = asset?.attributes?.URL;
  if (!url || !/^https:\/\/telemetry-cdn\.pubg\.com\//.test(url)) { fs.writeFileSync(skip, "x"); return "skip"; }
  const r = await fetch(url, { headers: { "Accept-Encoding": "gzip" } });
  if (!r.ok) throw new Error("telemetry " + r.status);
  let buf = Buffer.from(await r.arrayBuffer());
  if (buf[0] === 0x1f && buf[1] === 0x8b) buf = zlib.gunzipSync(buf);
  const ev = JSON.parse(buf.toString("utf8"));
  const start = Date.parse(ev.find((e) => e._T === "LogMatchStart")?._D || a.createdAt);
  const t = (e) => (Date.parse(e._D) - start) / 1000;
  const players = {}, deaths = {};
  let first = null;
  for (const e of ev) {
    if (e._T === "LogPlayerPosition") {
      const c = e.character;
      if (!c || !c.accountId || c.accountId.startsWith("ai.") || e.elapsedTime <= 0) continue;
      (players[c.accountId] ??= []).push([Math.round(t(e)), Math.round(c.location.x), Math.round(c.location.y)]);
    } else if (e._T === "LogPlayerKillV2" || e._T === "LogPlayerKill") {
      const v = e.victim;
      if (v?.accountId && !v.accountId.startsWith("ai.") && deaths[v.accountId] == null) deaths[v.accountId] = Math.round(t(e));
    } else if (e._T === "LogGameStatePeriodic" && first == null && e.gameState?.poisonGasWarningRadius > 0) {
      first = Math.round(t(e));
    }
  }
  if (first == null) { fs.writeFileSync(skip, "x"); return "skip"; }
  fs.writeFileSync(path.join(dirOf(file), id + ".json"), JSON.stringify({ at: a.createdAt, mode: a.gameMode, first, players, deaths }));
  return file === SPOT ? "kept" : "other map";
}

// Batch b samples the 24 h starting b days ago (b=0: the last 24 h); the API keeps 14 days.
async function collect(batches, from = 0) {
  if (!key) throw new Error("PUBG_KEY missing in relay/.dev.vars");
  for (let b = from; b < from + batches; b++) {
    const start = new Date(Date.now() - (b + 1) * 86400000 + 3600000).toISOString().replace(/\.\d+Z$/, "Z");
    const s = await api("https://api.pubg.com/shards/steam/samples" + (b ? "?filter[createdAt-start]=" + start : ""));
    const ids = s.data.relationships.matches.data.map((x) => x.id);
    let kept = 0, skipped = 0, failed = 0;
    for (const id of ids) {
      try { const r = await reduce(id); if (r === "kept") kept++; else if (r === "skip") skipped++; } catch { failed++; }
    }
    const total = listed(SPOT).length;
    console.log(`day -${b}: ${ids.length} ids, +${kept} Erangel, ${skipped} other, ${failed} failed, ${total} Erangel matches cached`);
    await sleep(7000);
  }
}

// More matches than the daily samples: the players already seen, 10 per request (10 requests a minute), each listing their
// recent matches (the API keeps 14 days). Erangel ones are reduced as above, until the cache holds `target` matches.
async function crawl(target) {
  // Matches passed over while only Erangel was kept (empty .skip): look at them again for the other maps.
  const old = fs.readdirSync(cache).filter((f) => f.endsWith(".skip") && fs.statSync(path.join(cache, f)).size === 0).map((f) => f.slice(0, -5));
  if (old.length) { console.log(old.length + " older matches to look at again"); let n = 0; for (const id of old) { fs.rmSync(path.join(cache, id + ".skip")); try { await reduce(id); } catch {} if (++n % 500 === 0) console.log("rechecked " + n + ": " + Object.values(MAPS).map((m) => m + " " + listed(m).length).join(", ")); } }
  const seen = path.join(cache, "players-done.txt");
  const done = new Set(fs.existsSync(seen) ? fs.readFileSync(seen, "utf8").split("\n").filter(Boolean) : []);
  const ids = new Set();
  for (const file of Object.values(MAPS)) for (const f of listed(file)) for (const id of Object.keys(JSON.parse(fs.readFileSync(path.join(dirOf(file), f), "utf8")).players)) if (id.startsWith("account.") && !done.has(id)) ids.add(id);
  const queue = [...ids].sort(() => Math.random() - 0.5);
  console.log(queue.length + " players to ask");
  const count = () => listed(SPOT).length;
  let total = count();
  for (let i = 0; i < queue.length && total < target; i += 10) {
    const group = queue.slice(i, i + 10);
    let res;
    try { res = await api("https://api.pubg.com/shards/steam/players?filter[playerIds]=" + group.join(",")); } catch (e) { console.log("players: " + e.message); continue; }
    fs.appendFileSync(seen, group.join("\n") + "\n");
    const matches = new Set();
    for (const p of res.data || []) for (const m of p.relationships?.matches?.data || []) matches.add(m.id);
    let kept = 0;
    for (const id of matches) { try { if ((await reduce(id)) === "kept") kept++; } catch {} }
    total += kept;
    console.log(`players ${i + group.length}/${queue.length}: ${matches.size} matches, +${kept} Erangel, ${total} cached`);
    await sleep(6100);
  }
}

// ---- open ground only ----
// The user wants spots outside towns (hills, fields, woods), usable without a building. The game data has no buildings, so
// they come from the official map picture (Erangel.u8, 4096 px = 2 m a pixel): roofs are bright (>= BRIGHT), and a roof
// fills an 8 m square where a road (a few px wide) does not. Towns are where roofs crowd (see TOWN below).
// Shut by hand: bridges (bright like land) and towns the roof finder misses (Farm: low dark roofs). Boxes u0,v0,u1,v1 (0..1).
// Areas the user circled as missing spots on 2026-12-14 (u, v, radius, how many to add).
const ASKED = { Erangel: [[0.286, 0.211, 0.045, 2], [0.730, 0.267, 0.028, 1], [0.570, 0.461, 0.055, 2], [0.759, 0.516, 0.045, 2], [0.441, 0.778, 0.016, 1], [0.441, 0.815, 0.016, 1], [0.693, 0.808, 0.025, 1]] };
const BRIDGES = { Erangel: [[0.395, 0.635, 0.445, 0.705], [0.655, 0.625, 0.675, 0.69], [0.628, 0.53, 0.684, 0.59]] };
const BRIGHT = Number(process.env.SPOT_BRIGHT || 185), TOWN = Number(process.env.SPOT_TOWN || 8), TOWN_R = Number(process.env.SPOT_TOWN_R || 3);
function buildingCells() {
  const N = 4096, g = fs.readFileSync(path.join(root, "relay/public/pubg/" + SPOT + ".u8")), sum = new Uint32Array((N + 1) * (N + 1));
  for (let y = 0; y < N; y++) { let row = 0; for (let x = 0; x < N; x++) { row += g[y * N + x] >= BRIGHT ? 1 : 0; sum[(y + 1) * (N + 1) + x + 1] = sum[y * (N + 1) + x + 1] + row; } }
  const box = (x0, y0, x1, y1) => sum[y1 * (N + 1) + x1] - sum[y0 * (N + 1) + x1] - sum[y1 * (N + 1) + x0] + sum[y0 * (N + 1) + x0];
  const C = Math.ceil(WORLD / CELL), roof = new Uint8Array(C * C), px = N * CELL / WORLD;
  for (let y = 0; y + 4 <= N; y += 2) for (let x = 0; x + 4 <= N; x += 2) if (box(x, y, x + 4, y + 4) >= 12) roof[Math.floor(y / px) * C + Math.floor(x / px)] = 1;
  // Water (dark, <= 40) in over half a cell shuts it too: bridges and boats are not spots.
  const wet = new Uint32Array(C * C);for (let y = 0; y < N; y += 2) for (let x = 0; x < N; x += 2) if (g[y * N + x] <= 40) wet[Math.floor(y / px) * C + Math.floor(x / px)]++;
  const shut = new Set();
  // Bridges are bright like land: their boxes (u0,v0,u1,v1 on the map, 0..1) by hand.
  for (const [u0, v0, u1, v1] of BRIDGES[SPOT] || []) for (let cy = Math.floor(v0 * C); cy <= Math.ceil(v1 * C); cy++) for (let cx = Math.floor(u0 * C); cx <= Math.ceil(u1 * C); cx++) shut.add(cx + "," + cy);
  for (let i = 0; i < C * C; i++) if (wet[i] > (px / 2) * (px / 2) * 0.5) shut.add((i % C) + "," + Math.floor(i / C));
  // Towns only (the user, 2026-12-14: a lone small building is fine): a cell is shut when TOWN or more of the 32 m cells within
  // TOWN_R cells of it hold a roof. A village fills that window, a farmhouse or a shed does not.
  for (let cy = 0; cy < C; cy++) for (let cx = 0; cx < C; cx++) { let n = 0;
    for (let dy = -TOWN_R; dy <= TOWN_R; dy++) for (let dx = -TOWN_R; dx <= TOWN_R; dx++) { const x = cx + dx, y = cy + dy; if (x >= 0 && y >= 0 && x < C && y < C) n += roof[y * C + x]; }
    if (n >= TOWN) shut.add(cx + "," + cy); }
  return shut;
}

// ---- scoring ----
function stays(track, first, died) {
  const out = [];
  let i = 0;
  while (i < track.length) {
    if (track[i][0] < first) { i++; continue; }
    const [t0, x0, y0] = track[i];
    let j = i;
    while (j + 1 < track.length && Math.hypot(track[j + 1][1] - x0, track[j + 1][2] - y0) <= 2500) j++;
    const t1 = track[j][0], dur = t1 - t0;
    if (dur >= 60) {
      // died during the stay: before the next sample that left it (positions come every ~10 s)
      const end = j + 1 < track.length ? track[j + 1][0] : t1 + 15;
      out.push({ x: x0, y: y0, t0, min: dur / 60, dead: died != null && died >= t0 && died <= end, phase: Math.min(5, Math.floor((t0 - first) / 300)) });
      i = j + 1;
    } else i++;
  }
  return out;
}

function tally(files) {
  const all = [];
  for (const f of files) {
    const m = JSON.parse(fs.readFileSync(path.join(dirOf(SPOT), f), "utf8"));
    for (const [id, track] of Object.entries(m.players)) for (const s of stays(track, m.first, m.deaths[id])) all.push({ ...s, who: id });
  }
  return all;
}

function cells(list) {
  const rate = [], mins = [], dead = [];
  for (const s of list) { mins[s.phase] = (mins[s.phase] || 0) + s.min; dead[s.phase] = (dead[s.phase] || 0) + (s.dead ? 1 : 0); }
  for (let p = 0; p < 6; p++) rate[p] = mins[p] ? dead[p] / mins[p] : 0;
  const map = new Map();
  for (const s of list) {
    const cx = Math.floor(s.x / CELL), cy = Math.floor(s.y / CELL), k = cx + "," + cy;
    const c = map.get(k) || { cx, cy, n: 0, d: 0, e: 0, who: new Set() };
    c.n++; c.d += s.dead ? 1 : 0; c.e += s.min * rate[s.phase]; c.who.add(s.who);
    map.set(k, c);
  }
  return map;
}

// Every scored cell over the official map (relay/public/pubg/Erangel.u8, 4096 px grey), all matches together:
// green = fewer deaths than others at that time, red = more, stronger the surer (more stays). The picked spots get a white
// outline. Written as a BMP to %TEMP%\blueash-spots-heat.bmp so the picks can be checked by eye.
function heat(map, minStays, picked, shut) {
  const N = 2048, gray = fs.readFileSync(path.join(root, "relay/public/pubg/" + SPOT + ".u8")), px = Buffer.alloc(N * N * 3);
  for (let y = 0; y < N; y++) for (let x = 0; x < N; x++) { const g = gray[(y * 2) * 4096 + x * 2] * 0.75; const i = ((N - 1 - y) * N + x) * 3; px[i] = px[i + 1] = px[i + 2] = g; }
  const cellPx = CELL / WORLD * N, A = 3;
  for (const k of shut) { const [cx, cy] = k.split(",").map(Number); for (let y = Math.round(cy * cellPx); y < Math.round((cy + 1) * cellPx) && y < N; y++) for (let x = Math.round(cx * cellPx); x < Math.round((cx + 1) * cellPx) && x < N; x++) { if (x < 0 || y < 0) continue; const i = ((N - 1 - y) * N + x) * 3; px[i] = px[i] * 0.45; px[i + 1] = px[i + 1] * 0.45; px[i + 2] = px[i + 2] * 0.45 + 40; } }
  for (const c of map.values()) {
    if (c.n < minStays / 4 || shut.has(c.cx + "," + c.cy)) continue;
    const r = Math.log((c.d + A) / (c.e + A)), sure = Math.min(1, c.n / minStays), a = Math.min(0.85, Math.abs(r) * 0.9) * sure;
    const col = r < 0 ? [60, 230, 120] : [255, 70, 60];
    const x0 = Math.round(c.cx * cellPx), y0 = Math.round(c.cy * cellPx), x1 = Math.round((c.cx + 1) * cellPx), y1 = Math.round((c.cy + 1) * cellPx);
    for (let y = y0; y < y1 && y < N; y++) for (let x = x0; x < x1 && x < N; x++) { const i = ((N - 1 - y) * N + x) * 3; for (let k = 0; k < 3; k++) px[i + 2 - k] = px[i + 2 - k] * (1 - a) + col[k] * a; }
  }
  for (const c of picked) { const cx = (c.cx + 0.5) * cellPx, cy = (c.cy + 0.5) * cellPx, R = 14;
    for (let t = 0; t < 360; t += 1) for (const rr of [R, R + 1]) { const x = Math.round(cx + rr * Math.cos(t * Math.PI / 180)), y = Math.round(cy + rr * Math.sin(t * Math.PI / 180)); if (x >= 0 && y >= 0 && x < N && y < N) { const i = ((N - 1 - y) * N + x) * 3; px[i] = px[i + 1] = px[i + 2] = 255; } } }
  const head = Buffer.alloc(54); head.write("BM"); head.writeUInt32LE(54 + px.length, 2); head.writeUInt32LE(54, 10); head.writeUInt32LE(40, 14);
  head.writeInt32LE(N, 18); head.writeInt32LE(N, 22); head.writeUInt16LE(1, 26); head.writeUInt16LE(24, 28); head.writeUInt32LE(px.length, 34);
  const out = path.join(os.tmpdir(), "blueash-spots-heat-" + SPOT + ".bmp"); fs.writeFileSync(out, Buffer.concat([head, px])); console.log("heat map:", out);
}

function score(write) {
  const at = (f) => JSON.parse(fs.readFileSync(path.join(dirOf(SPOT), f), "utf8")).at;
  const files = listed(SPOT).map((f) => [at(f), f]).sort().map((x) => x[1]);
  if (files.length < 20) throw new Error("only " + files.length + " matches cached");
  const cut = Math.floor(files.length * 0.75), train = cells(tally(files.slice(0, cut))), test = cells(tally(files.slice(cut)));
  const A = 3, MIN_STAYS = Number(process.env.SPOT_MIN || 40), MIN_PLAYERS = Number(process.env.SPOT_PLAYERS || 25);
  const shut = buildingCells();
  const ranked = [...train.values()].filter((c) => c.n >= MIN_STAYS && c.who.size >= MIN_PLAYERS && !shut.has(c.cx + "," + c.cy))
    .map((c) => ({ ...c, s: (c.d + A) / (c.e + A) })).sort((a, b) => a.s - b.s);
  // Every open cell that beats the average (score below MAXS: 1, Erangel 0.6 — the user: about 10% deaths per stay there), no fixed count (the user, 2026-12-14), each at least SPOT_GAP cm
  // from a better one; the best quarter as "best". SPOT_COUNT caps it only when set.
  const COUNT = Number(process.env.SPOT_COUNT || Infinity), MAXS = Number(process.env.SPOT_MAXS || { Erangel: 0.6 }[SPOT] || 1), GAP = Number(process.env.SPOT_GAP || 12000);
  const picked = [];for (const c of ranked) { if (picked.length >= COUNT || c.s >= MAXS) break; if (picked.every((p) => Math.hypot(p.cx - c.cx, p.cy - c.cy) * CELL >= GAP)) picked.push(c); }
  // Areas the user circled on the in-game map as missing (u, v, radius 0..1, how many): the best open cells there, with fewer
  // stays allowed (quieter ground), still only ones beating the average and apart from the others.
  const asked = [];
  for (const [u, v, r, k] of ASKED[SPOT] || []) {
    const near = [...train.values()].filter((c) => c.n >= 12 && c.who.size >= 6 && !shut.has(c.cx + "," + c.cy) && Math.hypot((c.cx + 0.5) * CELL / WORLD - u, (c.cy + 0.5) * CELL / WORLD - v) <= r)
      .map((c) => ({ ...c, s: (c.d + A) / (c.e + A) })).filter((c) => c.s < 1).sort((a, b) => a.s - b.s);
    let got = 0;for (const c of near) { if (got >= k) break; if (picked.concat(asked).every((p) => Math.hypot(p.cx - c.cx, p.cy - c.cy) * CELL >= GAP * 0.7)) { asked.push(c); got++; } }
    console.log(`asked ${u},${v}: ${near.length} open cells, took ${got}` + (got ? " (" + asked.slice(-got).map((c) => "x" + c.s.toFixed(2) + " n" + c.n).join(", ") + ")" : ""));
  }
  picked.push(...asked);picked.sort((a, b) => a.s - b.s);
  const nBest = Math.round(picked.length / 4), best = picked.slice(0, nBest), good = picked.slice(nBest);
  const check = (set) => { let d = 0, e = 0; for (const c of set) { const t = test.get(c.cx + "," + c.cy); if (t) { d += t.d; e += t.e; } } return e ? d / e : NaN; };
  console.log(`${files.length} matches (${cut} for scoring, ${files.length - cut} held out), ${ranked.length} cells with enough stays`);
  console.log(`held-out deaths vs expected: best ${check(best).toFixed(2)}, good ${check(good).toFixed(2)}, all ranked ${check(ranked).toFixed(2)} (1.00 = average)`);
  for (const [name, set] of [["best", best], ["good", good]]) console.log(name, set.map((c) => `${((c.cx + 0.5) * CELL / WORLD).toFixed(3)},${((c.cy + 0.5) * CELL / WORLD).toFixed(3)} x${c.s.toFixed(2)} n${c.n}`).join("  "));
  console.log(`${picked.length} spots (${best.length} best), held-out of all picked ${check(picked).toFixed(2)}`);
  { const per = (set) => { let d = 0, n = 0; for (const c of set) { const t = test.get(c.cx + "," + c.cy); if (t) { d += t.d; n += t.n; } } return (100 * d / n).toFixed(1); }; console.log(`held-out deaths per stay: picked ${per(picked)}%, best ${per(best)}%, everywhere ${per([...test.values()])}%`); }
  heat(cells(tally(files)), MIN_STAYS, picked, shut);
  if (!write) return;
  const file = path.join(root, "data/maps/pubg/" + SPOT + ".txt");
  const kept = fs.readFileSync(file, "utf8").split(/\r?\n/).filter((l) => !/^spot[12]\t/.test(l) && !/^# spot/.test(l));
  while (kept.length && kept[kept.length - 1] === "") kept.pop();
  kept.push(`# spot1 = 최고 자리, spot2 = 좋은 자리 (source/pubg-spots.mjs, 경기 ${files.length}판, ${new Date().toISOString().slice(0, 10)})`);
  for (const [k, set] of [["spot1", best], ["spot2", good]]) for (const c of set) kept.push(`${k}\t${((c.cx + 0.5) * CELL / WORLD).toFixed(4)}\t${((c.cy + 0.5) * CELL / WORLD).toFixed(4)}\t${k === "spot1" ? "최고 자리" : "좋은 자리"}`);
  fs.writeFileSync(file, kept.join("\r\n") + "\r\n");
  console.log("written", file);
}

const [cmd, arg] = process.argv.slice(2);
if (cmd === "collect") await collect(Number(arg) || 1, Number(process.argv[4]) || 0);
else if (cmd === "crawl") await crawl(Number(arg) || 10000);
else if (cmd === "score") score(process.argv.includes("--write"));
else console.log("usage: node source/pubg-spots.mjs collect [days] [from day] | score [--write]");
