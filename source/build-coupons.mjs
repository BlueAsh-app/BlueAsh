// node source/build-coupons.mjs : coupons.json (English item names) -> companion/coupons.txt, the plain text the coupon page reads
// (coupon_core.h): items by tarkov.dev id with their Korean names. Names that match nothing or several items are listed; --list <words> searches.
// coupon-watch.mjs uses find and write for the list it keeps by itself.
import fs from "node:fs";
import { pathToFileURL } from "node:url";
const root = new URL("..", import.meta.url), get = async (p) => (await (await fetch("https://json.tarkov.dev/pve/" + p)).json()).data;
const [items, en, ko] = await Promise.all([get("items"), get("items_en"), get("items_ko")]);
const ours = JSON.parse(fs.readFileSync(new URL("companion/item-names.ko.json", root), "utf8")), byHand = ours.names || ours, koName = (i, k) => /[가-힣]/.test(k) ? k : typeof byHand[i] === "string" ? byHand[i] : Array.isArray(byHand[i]) ? byHand[i][0] : byHand[i]?.name || k;
const all = Object.values(items.items || items).map((i) => ({ id: i.id, en: en[i.id + " Name"] || "", ko: koName(i.id, ko[i.id + " Name"] || ""), t: i.types || [] })).filter((i) => i.en);
const n = (s) => s.toLowerCase().replace(/[^a-z0-9.]+/g, " ").trim();
function match(name) { const w = n(name); let hit = all.filter((i) => n(i.en) === w); if (!hit.length) hit = all.filter((i) => n(i.en).startsWith(w)); if (!hit.length) hit = all.filter((i) => n(i.en).includes(w));
  if (hit.length > 1) hit = hit.filter((i) => !i.t.includes("preset")); return hit.sort((a, b) => a.en.length - b.en.length); }
// The item's full name when it can only be that item (or colours of it): what a site wrote by hand is not trusted further than that.
export function find(name) { if (n(name).length < 5) return ""; for (const w of [name, name.replace(/s$/i, "")]) { const hit = match(w); if (hit.length && (hit.length === 1 || hit.every((i) => i.en.replace(/ \([^)]*\)$/, "") === hit[0].en.replace(/ \([^)]*\)$/, "")))) return hit[0].en; } return ""; }
export function write(data, file) { let out = `updated=${data.updated}\n`, bad = 0;
  for (const c of data.codes) {
    if (!/^[A-Za-z0-9]{3,30}$/.test(c.code) || !["ok", "check"].includes(c.state)) throw new Error(c.code);
    out += `\ncode=${c.code}\nstate=${c.state}\n${c.tag ? "tag=" + c.tag + "\n" : ""}${c.date ? "date=" + c.date + "\n" : ""}`;
    for (const raw of c.items) { const [, name, count] = /^(.*?)(?:\*(\d+))?$/.exec(raw), hit = match(name);
      if (hit.length !== 1) { bad++; console.log(c.code, "|", name, "->", hit.slice(0, 5).map((i) => i.en)); }
      out += `item=${hit[0]?.id || ""}|${count || 1}|${hit[0]?.en || name}|${hit[0]?.ko || hit[0]?.en || name}\n`; }
  }
  fs.writeFileSync(file, out); console.log(data.codes.length, "codes,", bad, "names to check"); }
if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  if (process.argv[2] === "--list") for (const w of process.argv.slice(3)) console.log(w, "\n  " + all.filter((i) => n(i.en).includes(n(w))).slice(0, 14).map((i) => i.en + "  [" + i.t.join() + "]").join("\n  "));
  else write(JSON.parse(fs.readFileSync(new URL("source/coupons.json", root), "utf8")), new URL("companion/coupons.txt", root));
}
