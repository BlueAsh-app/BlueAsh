// BlueAsh's own Tarkov map pictures (the user, 2026-12-14: the wiki pictures drew "stole the wiki maps" replies abroad).
// Source: tarkov-dev-svg-maps (Shebuka and contributors, CC BY-NC-SA 4.0, https://github.com/the-hideout/tarkov-dev-svg-maps),
// recoloured in the BlueAsh palette, no text (place names are drawn by the app: companion/map-labels.tsv).
//
// Each picture is drawn in the SAME frame as the Fandom picture it replaces: the SVG is placed with the game -> picture
// transform already fitted for that map (maps/fit.json, else markers.json "transform"), and every floor listed in
// maps/levels.json (floors the wiki drew beside the map: Factory, the Interchange mall, Reserve buildings) is drawn again
// with that floor's transform, cut to the floor's area. So every mark the app places (wiki exits and spawns, quests, keys,
// my position, shared drawings, edited pins) stays where it was, with no code change. The fit's local correction (ctrl)
// bent game positions onto the wiki drawing; the new picture is the plain transform, so fit.json keeps only "t" here.
//
// Run: node source/build-svg-maps.mjs [map id ...]    (Edge renders the page; the original Fandom JPGs are kept in data/maps/fandom/)
// Then: powershell -File source/build-datapack.ps1, deploy relay, rebuild the exe.
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";

const root = path.join(path.dirname(fileURLToPath(import.meta.url)), "..");
// map id: tarkov.dev name, SVG file, SVG groups for the main map (null: the picture is floors only), groups per levels.json floor
const GF = ["Ground_Level", "First_Floor"];
const MAPS = {
  bigmap: ["customs", "Customs", GF], woods: ["woods", "Woods", ["Ground_Level"]], shoreline: ["shoreline", "Shoreline", GF],
  lighthouse: ["lighthouse", "Lighthouse", ["Ground_Level"]], tarkovstreets: ["streets-of-tarkov", "StreetsOfTarkov", GF],
  sandbox: ["ground-zero", "GroundZero", GF],
  factory4_day: ["factory", "Factory", null, { "지하": ["Basement"], "1층": ["Ground_Floor"], "2층": ["Second_Floor"], "3층": ["Third_Floor"] }],
  interchange: ["interchange", "Interchange", ["Ground_Level"], { "주차장": ["Ground_Level"], "1층": ["First_Floor"], "2층": ["Second_Floor"] }],
  // Reserve's SVG has no upper floors, so no building panels: maps/levels.json has no Reserve floors any more and places
  // inside a building show on that building in the main map.
  // Terminal had no game -> picture transform on the wiki picture: drawn in the SVG's own frame instead, with its marks
  // (PMC spawns, boss spawns) from tarkov.dev written into data/maps/markers.json for that frame.
  terminal: ["terminal", "Terminal", GF, null, true],
  rezervbase: ["reserve", "Reserve", ["Ground_Level"]], // the bunker layer would cover the buildings above it
};
// Upper floors and the underground as their own pictures (the user, 2026-12-14: tell the floors apart): the main map faded
// underneath, that floor's rooms on top. Written as data/maps/<id>.<key>.jpg and listed in fit.json "floors" (bottom to top,
// "" = the main picture); the map window shows a floor switch for them.
const FLOORS = {
  bigmap: [["u", "지하", "Underground_Level"], ["", "1층"], ["f2", "2층", "Second_Floor"], ["f3", "3층", "Third_Floor"]],
  shoreline: [["u", "지하", "Underground_Level"], ["", "1층"], ["f2", "2층", "Second_Floor"], ["f3", "3층", "Third_Floor"]],
  tarkovstreets: [["u", "지하", "Underground_Level"], ["", "1층"], ["f2", "2층", "Second_Floor"], ["f3", "3층", "Third_Floor"], ["f4", "4층", "Fourth_Floor"], ["f5", "5층", "Fifth_Floor"]],
  sandbox: [["u", "지하", "Underground_Level"], ["", "1층"], ["f2", "2층", "Second_Floor"], ["f3", "3층", "Third_Floor"]],
};
const LONG = 4096; // longest side of the picture in pixels (the old ones were ~3000)
const EDGE = "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe";
const work = path.join(os.tmpdir(), "blueash-svgmaps");
fs.mkdirSync(work, { recursive: true });

// BlueAsh palette: dark ground, mid roads; buildings show their ground-floor rooms (First_Floor, which the SVGs mark
// data-keep-with-group="Ground_Level") as light rooms inside darker walls with a dark outline, so each building reads apart.
const STYLE = `
 .trees{fill:#2b4a3a;stroke:#3a5f4b;stroke-width:.7}.cement{fill:#56616f;stroke:#6b7685;stroke-width:.5}.land{fill:#3d5550}.rock{fill:#5d6662;stroke:#727b76;stroke-width:.5}
 .water{fill:#25588f;stroke:#3b74b0;stroke-width:1}.wood{fill:#7a5c3c}.tarmac{fill:#141a23}.gravel{fill:#6e5f4a}
 .building{fill:url(#roofg);stroke:#0a1322;stroke-width:.9;filter:url(#roof)}.floor{fill:#cfdbea;stroke:#1a2638;stroke-width:.45;stroke-linejoin:round}.locked{fill:#cf6a6a}.map_border{fill:none;stroke:#0a1020;stroke-width:2}
 .fence{fill:none;stroke:#5f7c89;stroke-width:.7}.road_tarmac{fill:none;stroke:#10151d;filter:url(#casing)}.road_gravel{fill:none;stroke:#2a221b;filter:url(#casing)}
 .road_small{stroke-width:4}.road_medium{stroke-width:6.5}.road_large{stroke-width:10}.railroad{fill:none;stroke:#8a6b58;stroke-dasharray:5;stroke-width:2.4}
 .powerline{fill:none;stroke:#c2a440;stroke-width:1.1;stroke-dasharray:5,5;opacity:.65}.danger{fill:#e0505033;stroke:#e05050;stroke-dasharray:4,2;stroke-width:1.5}
 .misc,.structure{fill:#6c7787;stroke:#0a1322;stroke-width:.5}.plane,.chopper{fill:#b9c2ce;stroke:#0a1322;stroke-width:.6}.task{fill:#000}.stairs{fill:#ffd24a}.shadow{filter:drop-shadow(0 0 1.5px #000a)}`;
// SVG filters the style uses. Roofs read as real buildings seen from above (the user, 2026-12-15): concrete lit from the
// top-left (gradient), fine grain, a raised parapet rim with its shadow falling inside onto the roof, a soft cast shadow
// on the ground plus a tight contact shadow at the walls. Roads are dark lanes with a light kerb edge (the user, 2026-12-15: black roads like the wiki pictures, easier to read).
const DEFS = `<svg width="0" height="0" style="position:absolute"><defs>
<linearGradient id="roofg" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#d4dbe5"/><stop offset="1" stop-color="#9aa5b3"/></linearGradient>
<linearGradient id="roofc" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#bcc5d1"/><stop offset="1" stop-color="#8590a0"/></linearGradient>
<filter id="roof" x="-15%" y="-15%" width="140%" height="140%" color-interpolation-filters="sRGB">
 <feOffset in="SourceAlpha" dx="2.6" dy="3.4" result="o1"/><feGaussianBlur in="o1" stdDeviation="1.6" result="b1"/>
 <feFlood flood-color="#000" flood-opacity=".55"/><feComposite in2="b1" operator="in" result="cast"/>
 <feOffset in="SourceAlpha" dx=".9" dy="1.2" result="o2"/><feFlood flood-color="#000" flood-opacity=".7"/><feComposite in2="o2" operator="in" result="contact"/>
 <feTurbulence type="fractalNoise" baseFrequency="2.2" numOctaves="2" seed="7" result="n"/>
 <feColorMatrix in="n" type="matrix" values="0 0 0 0 0  0 0 0 0 0  0 0 0 0 0  0 0 0 .4 -.14" result="grain"/>
 <feComposite in="grain" in2="SourceAlpha" operator="in" result="g2"/>
 <feMorphology in="SourceAlpha" operator="erode" radius="1.3" result="inner"/>
 <feComposite in="SourceAlpha" in2="inner" operator="out" result="rim"/>
 <feFlood flood-color="#ffffff" flood-opacity=".2"/><feComposite in2="rim" operator="in" result="rimlit"/>
 <feOffset in="inner" dx="1" dy="1.3" result="io"/><feComposite in="inner" in2="io" operator="out" result="ishade"/>
 <feFlood flood-color="#000" flood-opacity=".32"/><feComposite in2="ishade" operator="in" result="parapet"/>
 <feOffset in="SourceAlpha" dx="1.1" dy="1.1" result="o3"/><feComposite in="SourceAlpha" in2="o3" operator="out" result="edge"/>
 <feFlood flood-color="#ffffff" flood-opacity=".42"/><feComposite in2="edge" operator="in" result="lit"/>
 <feMerge><feMergeNode in="cast"/><feMergeNode in="contact"/><feMergeNode in="SourceGraphic"/><feMergeNode in="g2"/><feMergeNode in="rimlit"/><feMergeNode in="parapet"/><feMergeNode in="lit"/></feMerge></filter>
<filter id="casing" x="-5%" y="-5%" width="110%" height="110%" color-interpolation-filters="sRGB">
 <feMorphology in="SourceAlpha" operator="dilate" radius=".9" result="d"/><feFlood flood-color="#8494a8" flood-opacity=".9"/><feComposite in2="d" operator="in" result="case"/>
 <feMerge><feMergeNode in="case"/><feMergeNode in="SourceGraphic"/></feMerge></filter></defs></svg>`;
const BG = "#070c1b"; // companion MapCanvas.OnPicture treats this colour as "no map here"
// Cities are mostly buildings: dimmer rooms there, or the light blue covers the whole picture.
const CITY = ".building{fill:url(#roofc)}.floor{fill:#b3c3d8}";
const CITIES = ["tarkovstreets", "sandbox"];
// Terminal paints its out-of-bounds harbour as one huge "locked" area: a quiet colour there.
const EXTRA = { terminal: ".locked{fill:#3a2c38}" };

const read = (f) => JSON.parse(fs.readFileSync(f, "utf8").replace(/^\uFEFF/, ""));
const fitFile = path.join(root, "maps/fit.json"), fit = read(fitFile);
const levels = read(path.join(root, "maps/levels.json"));
const markers = read(path.join(root, "data/maps/markers.json")).maps;
const tdFile = path.join(work, "maps.json");
if (!fs.existsSync(tdFile)) fs.writeFileSync(tdFile, await (await fetch("https://raw.githubusercontent.com/the-hideout/tarkov-dev/main/src/data/maps.json")).text());
const td = read(tdFile);

// the SVG with only the named top-level groups (each group is a "\n  <g id=..." block up to the next one or </svg>)
function only(svg, groups) {
  const starts = [...svg.matchAll(/\n {2}<g id="([^"]+)"/g)].map((m) => ({ id: m[1], at: m.index }));
  const end = svg.lastIndexOf("</svg>");
  let out = svg.slice(0, starts[0].at);
  starts.forEach((s, i) => { if (groups.includes(s.id)) out += svg.slice(s.at, i + 1 < starts.length ? starts[i + 1].at : end); });
  const missing = groups.filter((g) => !starts.some((s) => s.id === g));
  if (missing.length) throw new Error("no SVG group " + missing.join(", "));
  return out + "</svg>";
}

// The SVGs keep shipping containers and train cars as plain small "buildings" (the user, 2026-12-15: those little
// squares are not plain squares, draw them as what they are). A four-corner shape in a building group is told apart by
// its real size: a container is 2-3.4 m wide and 4.5-13.5 m long, a train car 2.4-4.2 m wide and 13.5-30 m long.
// They get their own paint and ribs across the short side; everything else stays a building.
const BOX = ["#a4553a", "#3f6f9e", "#4f7a52", "#8a8f96", "#b9773a", "#7a4a6a"]; // container paints
function quad(d) { // the corners of a closed path made of straight lines only, else null
  const tk = d.match(/[MmLlHhVvZz]|-?(?:\d+\.?\d*|\.\d+)(?:e-?\d+)?/g) || []; let i = 0, cmd = "", x = 0, y = 0; const p = [];
  const num = () => +tk[i++];
  while (i < tk.length) {
    if (/[A-Za-z]/.test(tk[i])) cmd = tk[i++];
    if (/[Zz]/.test(cmd)) { cmd = ""; continue; }
    if (!cmd || i >= tk.length) return null;
    const r = cmd === cmd.toLowerCase(), c = cmd.toUpperCase();
    if (c === "M" || c === "L") { const a = num(), b = num(); x = r ? x + a : a; y = r ? y + b : b; if (c === "M") cmd = r ? "l" : "L"; }
    else if (c === "H") { const a = num(); x = r ? x + a : a; } else if (c === "V") { const b = num(); y = r ? y + b : b; } else return null;
    p.push([x, y]);
  }
  if (p.length === 5 && Math.hypot(p[4][0] - p[0][0], p[4][1] - p[0][1]) < 1e-3) p.pop();
  return p.length === 4 ? p : null;
}
function objects(svg, mPerUnit) {
  let n = { box: 0, car: 0 };
  // building groups only: from <g ... class="building..."> to the matching </g>
  svg = svg.replace(/(<g [^>]*class="(?:shadow )?building[^"]*"[^>]*>)([\s\S]*?)(\n {4}<\/g>)/g, (all, open, inner, close) => open + inner.replace(/<path d="([^"]+)"([^>]*?)\/?>(?:<\/path>)?/g, (el, d, rest) => {
    const p = /transform/.test(rest) ? null : quad(d); if (!p) return el;
    const e1 = Math.hypot(p[1][0] - p[0][0], p[1][1] - p[0][1]) * mPerUnit, e2 = Math.hypot(p[2][0] - p[1][0], p[2][1] - p[1][1]) * mPerUnit;
    const L = Math.max(e1, e2), S = Math.min(e1, e2), wagon = S >= 2.4 && S <= 4.2 && L >= 13.5 && L <= 30, box = S >= 1.9 && S <= 3.4 && L >= 4.5 && L < 13.5 && L / S >= 1.7;
    if (!wagon && !box) return el;
    // long side runs from a to b, the short side from a to c
    const [a, b, c] = e1 >= e2 ? [p[0], p[1], p[3]] : [p[1], p[2], p[0]], u = 1 / mPerUnit; // u: one metre in SVG units
    const ribs = [], step = wagon ? 1.4 : 0.6;
    for (let t = step; t < L - step / 2; t += step)
      ribs.push(`M${(a[0] + (b[0] - a[0]) * t / L).toFixed(3)} ${(a[1] + (b[1] - a[1]) * t / L).toFixed(3)}l${(c[0] - a[0]).toFixed(3)} ${(c[1] - a[1]).toFixed(3)}`);
    const paint = wagon ? "#5b4636" : BOX[Math.abs(Math.round(p[0][0] * 7 + p[0][1] * 13)) % BOX.length];
    n[wagon ? "car" : "box"]++;
    const mid = wagon ? `<path d="M${((a[0] + c[0]) / 2).toFixed(3)} ${((a[1] + c[1]) / 2).toFixed(3)}l${(b[0] - a[0]).toFixed(3)} ${(b[1] - a[1]).toFixed(3)}" stroke="#0000004d" stroke-width="${(0.35 * u).toFixed(3)}"/>` : "";
    return `<g class="obj"><path d="${d}" fill="${paint}" stroke="#0a1322" stroke-width="${(0.3 * u).toFixed(3)}"/><path d="${ribs.join("")}" fill="none" stroke="#00000040" stroke-width="${(0.16 * u).toFixed(3)}"/>${mid}</g>`;
  }) + close);
  console.log("  objects:", n.box, "containers,", n.car, "train cars");
  return svg;
}

// Hill shading (the user, 2026-12-15: the wiki pictures showed the terrain). The SVGs have no heights, so the ground is
// estimated from the heights of everything tarkov.dev places on the map (containers, loose loot, spawns, doors, exits):
// a Gaussian average on a grid, points far above or below it (upper floors, bunkers) dropped, then lit from the north-west.
// Drawn over the ground, under the buildings and water (a second copy of the SVG shows only those on top).
const TERRAIN = ["bigmap", "woods", "shoreline", "lighthouse", "rezervbase", "interchange"];
function terrain(md, pic, W, H, t) {
  const pts = [];
  for (const k of ["spawns", "lootContainers", "lootLoose", "extracts", "locks", "hazards", "stationaryWeapons", "switches", "transits"])
    for (const o of md[k] || []) { const p = o.position || o.location?.position || o.positions?.[0]; if (p && isFinite(p.y)) { const [x, y] = pic(p); pts.push([x, y, p.y]); } }
  const S = 8, gw = Math.ceil(W / S), gh = Math.ceil(H / S), ppm = W * Math.hypot(t[0], t[1]); // picture px per game metre
  const grid = (list, sigmaM) => { const sig = (sigmaM * ppm) / S, r = Math.ceil(sig * 3), num = new Float64Array(gw * gh), den = new Float64Array(gw * gh);
    for (const [x, y, h] of list) { const cx = x / S, cy = y / S;
      for (let j = Math.max(0, Math.floor(cy - r)); j <= Math.min(gh - 1, Math.ceil(cy + r)); j++)
        for (let i = Math.max(0, Math.floor(cx - r)); i <= Math.min(gw - 1, Math.ceil(cx + r)); i++) {
          const d2 = (i - cx) ** 2 + (j - cy) ** 2; if (d2 > r * r) continue; const w = Math.exp(-d2 / (2 * sig * sig)); num[j * gw + i] += w * h; den[j * gw + i] += w; } }
    return { num, den }; };
  const at = (g, x, y) => { const i = Math.min(gw - 1, Math.max(0, Math.round(x / S))), j = Math.min(gh - 1, Math.max(0, Math.round(y / S))), k = j * gw + i; return g.den[k] > 1e-6 ? g.num[k] / g.den[k] : NaN; };
  let g = grid(pts, 45), keep = pts;
  for (let pass = 0; pass < 2; pass++) { keep = keep.filter(([x, y, h]) => { const e = at(g, x, y); return !(Math.abs(h - e) > 3); }); g = grid(keep, 60); }
  const wide = grid(keep, 140), mean = keep.reduce((a, p) => a + p[2], 0) / keep.length;
  const hgt = new Float64Array(gw * gh);
  for (let k = 0; k < gw * gh; k++) { const c = Math.min(1, g.den[k] / 2), wv = wide.den[k] > 1e-6 ? wide.num[k] / wide.den[k] : mean, fv = g.den[k] > 1e-6 ? g.num[k] / g.den[k] : wv; hgt[k] = c * fv + (1 - c) * wv; }
  const cell = S / ppm, ex = 2, out = new Uint8ClampedArray(gw * gh * 4), lx = -0.5, ly = -0.5, lz = Math.SQRT1_2; // light from the north-west, 45 degrees
  let lo = Infinity, hi = -Infinity; for (const v of hgt) { lo = Math.min(lo, v); hi = Math.max(hi, v); }
  for (let j = 0; j < gh; j++) for (let i = 0; i < gw; i++) {
    const h = (a, b) => hgt[Math.min(gh - 1, Math.max(0, b)) * gw + Math.min(gw - 1, Math.max(0, a))];
    const dx = ((h(i + 1, j) - h(i - 1, j)) / (2 * cell)) * ex, dy = ((h(i, j + 1) - h(i, j - 1)) / (2 * cell)) * ex, n = Math.hypot(dx, dy, 1);
    const lit = (-dx * lx - dy * ly + lz) / n - lz, k = (j * gw + i) * 4, alt = (h(i, j) - lo) / Math.max(1, hi - lo) - 0.5;
    const conf = Math.min(1, g.den[j * gw + i] / 3) ** 2; // no heights near (outside the map): no shading
    const v = (lit * 1.6 + alt * 0.25) * conf; // facing the light: lighter; away: darker; higher ground: a little lighter
    if (v >= 0) { out[k] = out[k + 1] = out[k + 2] = 235; out[k + 3] = Math.min(55, v * 170); } else { out[k] = 0; out[k + 1] = 6; out[k + 2] = 14; out[k + 3] = Math.min(130, -v * 230); } }
  console.log("  terrain", keep.length + "/" + pts.length + " heights", lo.toFixed(0) + ".." + hi.toFixed(0) + " m");
  return `<canvas class="terrain" id="tr" width="${gw}" height="${gh}"></canvas><script>{const c=document.getElementById("tr"),x=c.getContext("2d"),d=x.createImageData(${gw},${gh});d.data.set(Uint8ClampedArray.from(atob("${Buffer.from(out).toString("base64")}"),ch=>ch.charCodeAt(0)));x.putImageData(d,0,0);}</script>`;
}
const pick = process.argv.slice(2);
const markersFile = path.join(root, "data/maps/markers.json"), markersAll = read(markersFile);
let jsonMaps = null;
const tdMap = async (tdName) => {
  if (!jsonMaps) { const jf = path.join(work, "jmaps.json"); if (!fs.existsSync(jf)) fs.writeFileSync(jf, await (await fetch("https://json.tarkov.dev/regular/maps")).text()); jsonMaps = read(jf); }
  const all = jsonMaps.data?.maps || jsonMaps.data || jsonMaps;
  return (Array.isArray(all) ? all : Object.values(all)).find((x) => x.normalizedName === tdName);
};
// Key names (English, from the wiki link) for room numbers: the helper's own quest cache on this PC.
const keyNames = (() => {
  const f = path.join(process.env.LOCALAPPDATA || "", "BlueAsh", "quest-places-pve.json");
  if (!fs.existsSync(f)) throw new Error("no " + f + " (open the BlueAsh map once to build it)");
  const out = {}; for (const [id, k] of Object.entries(read(f).keys)) out[id] = decodeURIComponent((k.wiki || "").split("/wiki/")[1] || "").replace(/_/g, " ");
  return out;
})();
for (const [id, [tdName, svgName, mainGroups, floorGroups, ownFrame]] of Object.entries(MAPS)) {
  if (pick.length && !pick.includes(id)) continue;
  const svgFile = path.join(work, svgName + ".svg");
  if (!fs.existsSync(svgFile)) fs.writeFileSync(svgFile, await (await fetch("https://assets.tarkov.dev/maps/svg/" + svgName + ".svg")).text());
  let svg = fs.readFileSync(svgFile, "utf8");
  if (!/<style id="style_common">/.test(svg)) throw new Error(svgName + ": no style_common block");
  svg = svg.replace(/<style id="style_common">[\s\S]*?<\/style>/, `<style id="style_common">${STYLE}${CITIES.includes(id) ? CITY : ""}${EXTRA[id] || ""}</style>`);
  const vb = svg.match(/viewBox="([^"]+)"/)[1].split(/[\s,]+/).map(Number);
  svg = svg.replace(/<svg /, `<svg width="${vb[2]}" height="${vb[3]}" `);
  const [[x0, z0], [x1, z1]] = td.find((g) => g.normalizedName === tdName).maps[0].bounds;
  const dx = (x1 - x0) / vb[2], dz = (z1 - z0) / vb[3];
  svg = objects(svg, (Math.abs(dx) + Math.abs(dz)) / 2);
  // own frame: the picture is the SVG's bounds, t maps game straight onto it
  if (ownFrame) markers[id] = { ...markers[id], w: Math.round(Math.abs(x1 - x0) * 100), h: Math.round(Math.abs(z1 - z0) * 100) };
  const m = markers[id], W = m.w >= m.h ? LONG : Math.round((LONG * m.w) / m.h), H = m.w >= m.h ? Math.round((LONG * m.h) / m.w) : LONG;
  if (ownFrame) {
    fit[id] = { t: [1 / (x1 - x0), 0, -x0 / (x1 - x0), 0, 1 / (z1 - z0), -z0 / (z1 - z0)] };
    const md = await tdMap(tdName);
    const uv = (p) => ({ x: +((p.x - x0) / (x1 - x0)).toFixed(5), y: +((p.z - z0) / (z1 - z0)).toFixed(5) });
    const list = [];
    for (const sp of md.spawns.filter((sp) => sp.categories.includes("player"))) list.push({ k: "spawn_pmc", n: "PMC Spawn", d: "", ...uv(sp.position) });
    for (const e of md.extracts) list.push({ k: e.faction === "scav" ? "exfil_scav" : "exfil_pmc", n: e.name, d: "", ...uv(e.position) });
    const seen = new Set();
    // real bosses only (tarkov.dev lists AI squads such as blackDivision here too); a location without positions takes the
    // positions of the spawn zone with the same name
    for (const b of md.bosses.filter((b) => /^boss/.test(b.mob))) for (const l of b.spawnLocations || []) {
      const pos = l.positions?.length ? l.positions : md.spawns.filter((sp) => sp.zoneName === l.name).map((sp) => sp.position);
      if (!pos.length || seen.has(l.name)) continue;
      seen.add(l.name); const c = pos.reduce((a, p) => ({ x: a.x + p.x / pos.length, z: a.z + p.z / pos.length }), { x: 0, z: 0 });
      list.push({ k: "spawn_boss", n: "Random Boss Spawn", d: "", ...uv(c) }); }
    markersAll.maps[id] = { image: "BlueAsh (tarkov-dev-svg-maps)", w: m.w, h: m.h, markers: list };
    fs.writeFileSync(markersFile, "\uFEFF" + JSON.stringify(markersAll));
    console.log(id, list.length + " marks from tarkov.dev");
  }
  // one copy of the SVG placed by t (game -> picture, normalised), optionally cut to a game area [xa, za, xb, zb]
  const place = (groups, t, area) => {
    // SVG px (px, py) -> game (x, z) -> picture px: u = t0 x + t1 z + t2, v = t3 x + t4 z + t5
    const A = W * t[0] * dx, C = W * t[1] * dz, E = W * (t[0] * x0 + t[1] * z0 + t[2]);
    const B = H * t[3] * dx, D = H * t[4] * dz, F = H * (t[3] * x0 + t[4] * z0 + t[5]);
    let clip = "";
    if (area) {
      const xs = [(area[0] - x0) / dx, (area[2] - x0) / dx], ys = [(area[1] - z0) / dz, (area[3] - z0) / dz];
      const [l, r] = [Math.min(...xs), Math.max(...xs)], [tp, bt] = [Math.min(...ys), Math.max(...ys)];
      clip = `clip-path:polygon(${l}px ${tp}px,${r}px ${tp}px,${r}px ${bt}px,${l}px ${bt}px);`;
    }
    return only(svg, groups).replace(/<svg /, `<svg style="position:absolute;left:0;top:0;transform-origin:0 0;transform:matrix(${A},${B},${C},${D},${E},${F});${clip}" `);
  };
  const mainT = fit[id]?.t || markers[id]?.transform;
  if (ownFrame && !mainT) throw new Error(id + ": own frame without t");
  if (!mainT) throw new Error(id + ": no game -> picture transform");
  let body = mainGroups ? place(mainGroups, mainT) : "";
  for (const e of floorGroups ? levels[id] || [] : []) {
    const groups = floorGroups[e.floor] || floorGroups["*"];
    if (!groups) throw new Error(id + ": no SVG groups for floor " + e.floor);
    body += place(groups, e.t, e.area);
  }
  const md = await tdMap(tdName), pic = (p) => [W * (mainT[0] * p.x + mainT[1] * p.z + mainT[2]), H * (mainT[3] * p.x + mainT[4] * p.z + mainT[5])];
  // Room numbers (the user, 2026-12-15: the wiki pictures had the dorm room numbers): every locked door whose key names a
  // 3-digit room ("Dorm room 214 key", "Health Resort east wing room 306 key"), on the floor its first digit names.
  const rooms = {};
  for (const l of md.locks) { const n = keyNames[l.key] || "", m = n.match(/\broom (\d)(\d\d)\b/i); if (!m) continue;
    (rooms[m[1]] ??= []).push([...pic(l.position), m[1] + m[2]]); }
  // neighbouring doors share a corridor spot: the next free spot beside it (a tag is about 30 x 15 px)
  const roomsOn = (floor) => { const put = [];
    for (const [x, y, n] of (rooms[floor] || []).sort((a, b) => a[1] - b[1] || a[0] - b[0])) {
      const spot = [[0, 0], [0, 17], [0, -17], [36, 0], [-36, 0], [36, 17], [-36, -17], [0, 34], [0, -34]].map(([dx, dy]) => [x + dx, y + dy]).find(([px, py]) => put.every(([qx, qy]) => Math.abs(px - qx) > 35 || Math.abs(py - qy) > 16)) || [x, y];
      put.push([...spot, n]); }
    return put.map(([x, y, n]) => `<div class="room" style="left:${x.toFixed(1)}px;top:${y.toFixed(1)}px">${n}</div>`).join(""); };
  const shade = TERRAIN.includes(id) ? terrain(md, pic, W, H, mainT) : "";
  const top = shade ? `<div class="top">${body}</div>` : "";
  // Building insides like the wiki pictures (the user, 2026-12-15): the upper floors' rooms faint on the roofs, so a
  // building with no ground-floor plan still shows its layout, then the ground-floor rooms again on top of them.
  // walls about 2.4 picture px thick on every map (the filter radius is in SVG units, and the SVGs differ in scale)
  const walls = `<svg width="0" height="0" style="position:absolute"><filter id="walls" x="-5%" y="-5%" width="110%" height="110%" color-interpolation-filters="sRGB"><feMorphology in="SourceAlpha" operator="dilate" radius="${(2.4 / Math.hypot(W * mainT[0] * dx, H * mainT[3] * dx)).toFixed(3)}" result="d"/><feFlood flood-color="#141d2b"/><feComposite in2="d" operator="in" result="wall"/><feMerge><feMergeNode in="wall"/><feMergeNode in="SourceGraphic"/></feMerge></filter></svg>`;
  const upper = (FLOORS[id] || []).filter(([k]) => k.startsWith("f")).map(([, , g]) => g);
  const plan = mainGroups?.includes("First_Floor") ? (upper.length ? `<div class="ghost">${place(upper, mainT)}</div>` : "") + `<div class="plan">${walls}${place(["First_Floor"], mainT)}</div>` : "";
  const render = (name, html, quality = 90) => {
    const page = path.join(work, name + ".html"), png = path.join(work, name + ".png"), jpg = path.join(root, "data/maps", name + ".jpg");
    fs.writeFileSync(page, `<!doctype html><meta charset="utf-8"><style>html,body{margin:0;background:${BG};overflow:hidden}
#w{position:relative;width:${W}px;height:${H}px;overflow:hidden}.under{opacity:.3;filter:saturate(.4)}
#w>svg,#w>div>svg{position:absolute}.terrain{position:absolute;left:0;top:0;width:${W}px;height:${H}px}
.ghost{opacity:.3}.ghost svg *,.plan svg *{visibility:hidden}.ghost .floor,.ghost .floor *,.plan .floor,.plan .floor *,.plan .stairs,.plan .stairs *{visibility:visible}.ghost .shadow,.plan .shadow{filter:none}.plan .floor{filter:url(#walls)}
.top svg *{visibility:hidden}.top .building,.top .building *,.top .floor,.top .floor *,.top .stairs,.top .stairs *,.top .locked,.top .locked *{visibility:visible}.top .building{filter:url(#roof)}
.room{position:absolute;transform:translate(-50%,-50%);font:bold 11px/13px Segoe UI,sans-serif;color:#ffe08a;background:#0b1424e6;border:1px solid #ffd24a99;border-radius:3px;padding:0 3px;white-space:nowrap}</style>${DEFS}<div id="w">${html}</div>`);
    execFileSync(EDGE, ["--headless=new", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1", `--window-size=${W},${H}`, "--screenshot=" + png, "file:///" + page.replace(/\\/g, "/")], { stdio: "ignore" });
    execFileSync("powershell", ["-NoProfile", "-Command", `Add-Type -AssemblyName System.Drawing;$b=[Drawing.Image]::FromFile('${png}');$c=[Drawing.Imaging.ImageCodecInfo]::GetImageEncoders()|?{$_.MimeType -eq 'image/jpeg'};$p=New-Object Drawing.Imaging.EncoderParameters 1;$p.Param[0]=New-Object Drawing.Imaging.EncoderParameter([Drawing.Imaging.Encoder]::Quality,[long]${quality});$b.Save('${jpg}',$c,$p);$b.Dispose()`]);
    console.log(name, W + "x" + H, (fs.statSync(jpg).size / 1024).toFixed(0) + " KB");
  };
  // keep the wiki picture once, then write the new one as the map picture
  const keep = path.join(root, "data/maps/fandom", id + ".jpg");
  fs.mkdirSync(path.dirname(keep), { recursive: true });
  if (!fs.existsSync(keep)) fs.copyFileSync(path.join(root, "data/maps", id + ".jpg"), keep);
  render(id, body + shade + top + plan + roomsOn("1"));
  fit[id] = { t: mainT, source: "svg", ...(ownFrame ? {} : { wiki: true }), note: "BlueAsh picture from tarkov-dev-svg-maps drawn with this t (build-svg-maps.mjs); no local correction" };
  if (FLOORS[id]) {
    for (const [key, , group] of FLOORS[id]) if (key) render(id + "." + key, `<div class="under">${body + shade + top + plan}</div>` + place([group], mainT) + roomsOn(key.startsWith("f") ? key.slice(1) : "-"), 82); // mostly the faded main map: the pack must stay under 25 MB
    fit[id].floors = FLOORS[id].map(([key, name]) => ({ name, file: key ? id + "." + key + ".jpg" : "" }));
  }
}
fs.writeFileSync(fitFile, JSON.stringify(fit));
console.log("fit.json updated");
