// Keeps the Tarkov coupon list current without an app release and without a PC: .github/workflows/coupons.yml runs this every six
// hours and publishes the two files on the branch "coupons"; the relay hands coupons.txt to the app (relay/coupons.js).
//   node source/coupon-watch.mjs <folder>   reads and writes <folder>/coupons.json and coupons.txt (starts from source/coupons.json)
// Only sites that let programs read them. No code is ever tried against the game: the list is what the sites say, and what players
// press in BlueAsh ("안 되는 쿠폰", counted by the relay) hides a code sooner than the sites do.
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
const CODE = "([A-Za-z0-9]{3,30})";
// on/dead/off: headings or lines where the working list starts, the ended list starts, and both stop. row/gone: how a code is written there.
export const SITES = {
  shanethegamer: { url: "https://www.shanethegamer.com/redeem-codes/escape-from-tarkov-codes/", on: /^#2 All Active/i, dead: /^#2 .*Expired/i, off: /^#2 How to/i, row: new RegExp(`^\\*\\*${CODE}\\*\\* \\|\\s*(.*)`), gone: new RegExp(`^\\*\\*${CODE}\\*\\*(?: –|$)`) },
  "tarkov.help": { url: "https://tarkov.help/en/article/promocodes-tarkov", on: /^Promo ?codes? from/i, off: /^(===|How to)/i, row: /^([A-Z0-9]{3,30})$/ },
  dexerto: { url: "https://www.dexerto.com/escape-from-tarkov/all-escape-from-tarkov-promo-codes-and-discounts-1752105/", on: /^#2 Active/i, dead: /^#\d .*Expired/i, off: /^(More codes|#2 )/i, row: new RegExp(`^\\*\\*${CODE}\\*\\*(?:NEW)?(?: \\|)?$`), gone: new RegExp(`^\\*?\\*?${CODE}\\*?\\*?$`), next: true },
  beebom: { url: "https://beebom.com/escape-from-tarkov-codes/", on: /^#2 All New/i, dead: /^#3 .*Expired/i, off: /^#2 /i, row: new RegExp(`^\\*\\*${CODE}\\*\\*:\\s*(.*)`), gone: new RegExp(`^${CODE}$`) },
};
export const lines = (html, inline) => html.replace(/<(script|style|noscript|svg)[\s\S]*?<\/\1>/gi, "").replace(/<h([1-4])[^>]*>/gi, "\n#$1 ").replace(/<br[^>]*>|<\/li>/gi, inline ? "; " : "\n").replace(/<li[^>]*>/gi, inline ? "" : "\n").replace(/<(p|tr|div|table|ul)[^>]*>/gi, "\n")
  .replace(/<\/?(strong|b)(\s[^>]*)?>/gi, "**").replace(/<\/t[dh]>/gi, " | ").replace(/<[^>]+>/g, "").replace(/&amp;/g, "&").replace(/&times;/g, "x").replace(/&#8211;|&ndash;/g, "–").replace(/&nbsp;|&#160;/g, " ")
  .split("\n").map((l) => l.replace(/\s+/g, " ").trim()).filter((l) => l && l !== "|");
// What one page says: {on: {CODE: {name, text}}, dead: Set, date}. Keys are upper case; the game wants the spelling as printed.
export function read(site, html) {
  const out = { on: {}, dead: new Set(), date: /"dateModified":\s*"(\d{4}-\d\d-\d\d)/.exec(html)?.[1] || "" }; let mode = "", last = null;
  for (const l of lines(html, site.next)) {
    if (site.on.test(l)) { mode = "on"; continue; } if (site.dead?.test(l)) { mode = "dead"; continue; } if (mode && site.off.test(l)) mode = "";
    if (mode === "on") { const m = site.row.exec(l); if (m) { last = out.on[m[1].toUpperCase()] = { name: m[1], text: m[2] || "" }; } else if (site.next && last && !last.text) last.text = l.replace(/\s*\|\s*$/, ""); }
    else if (mode === "dead") { const m = site.gone.exec(l); if (m) out.dead.add(m[1].toUpperCase()); }
  }
  for (const c of out.dead) delete out.on[c];
  return out;
}
// The new list from the old one and what the sites say. A page not touched for two weeks, or one we could no longer read, has no say;
// with fewer than two voices left nothing changes. A code that was taken off stays off: old roundups list dead codes for months.
export function decide(old, said, today) {
  const fresh = Object.values(said).filter((s) => s && Object.keys(s.on).length && (!s.date || (Date.parse(today) - Date.parse(s.date)) / 864e5 <= 14));
  if (fresh.length < 2) return { list: old, changes: [], voices: fresh.length };
  const gone = new Set((old.gone || []).map((c) => c.toUpperCase())), codes = [], changes = [];
  const ask = (c) => ({ on: fresh.filter((s) => s.on[c]).length, dead: fresh.filter((s) => s.dead.has(c)).length });
  for (const c of old.codes) { const k = c.code.toUpperCase(), v = ask(k);
    if (v.on === 0 || v.dead >= 2 || (v.dead && v.on < 2)) { gone.add(k); changes.push("- " + c.code); continue; }
    codes.push({ ...c, state: v.dead ? "check" : "ok" }); }
  const have = new Set(codes.map((c) => c.code.toUpperCase()));
  for (const k of new Set(fresh.flatMap((s) => Object.keys(s.on)))) { const v = ask(k); if (have.has(k) || gone.has(k) || v.on < 2 || v.dead) continue;
    const names = fresh.filter((s) => s.on[k]).map((s) => s.on[k].name), texts = fresh.filter((s) => s.on[k]).map((s) => s.on[k].text);
    codes.unshift({ code: names.includes(k) ? k : names[0], state: "ok", date: today, items: [], texts }); changes.push("+ " + codes[0].code); }
  return { list: { ...old, updated: changes.length ? today : old.updated, codes, gone: [...gone].sort() }, changes, voices: fresh.length };
}
// "2x Bottles (0.6L); Graphics card" -> known item names. A half-read list would mislead, so below 70 % it stays "not published".
export function items(texts, find) {
  let best = [];
  for (const t of texts) { const parts = t.split(/;|,(?![^(]*\))/).map((p) => p.trim()).filter(Boolean), hit = [];
    for (const p of parts) { const m = /^(?:x?(\d[\d,]*)\s*x?\s+)?(.+?)(?:\s*[x*]\s?(\d+))?$/i.exec(p), n = Number((m[1] || m[3] || "1").replace(/,/g, "")), name = find(m[2]); if (name) hit.push(n > 1 ? `${name}*${n}` : name); }
    if (parts.length && hit.length / parts.length >= .7 && hit.length > best.length) best = hit; }
  return best;
}
async function main(dir) {
  const file = path.join(dir, "coupons.json"), from = fs.existsSync(file) ? file : fileURLToPath(new URL("coupons.json", import.meta.url));
  const old = JSON.parse(fs.readFileSync(from, "utf8")), said = {};
  await Promise.all(Object.entries(SITES).map(async ([name, site]) => { try {
    const r = await fetch(site.url, { headers: { "user-agent": "tarkov-coupon-list/1.0" }, signal: AbortSignal.timeout(30000) }); if (!r.ok) throw new Error("HTTP " + r.status);
    said[name] = read(site, await r.text()); console.log(name, said[name].date || "-", "works:", Object.keys(said[name].on).length, "ended:", said[name].dead.size); } catch (e) { console.log(name, "not read:", e.message); } }));
  const { list, changes, voices } = decide(old, said, new Date().toISOString().slice(0, 10));
  if (voices < 2) { console.error("Only " + voices + " site could be read: the list stays as it was."); process.exitCode = 1; return; }
  console.log(changes.length ? changes.join("\n") : "no change"); const { find, write } = await import("./build-coupons.mjs");
  for (const c of list.codes) if (c.texts) { c.items = items(c.texts, find); delete c.texts; }
  fs.mkdirSync(dir, { recursive: true }); fs.writeFileSync(file, JSON.stringify(list, null, 1) + "\n"); write(list, path.join(dir, "coupons.txt"));
}
if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) { if (!process.argv[2]) { console.error("folder?"); process.exit(2); } await main(process.argv[2]); }
