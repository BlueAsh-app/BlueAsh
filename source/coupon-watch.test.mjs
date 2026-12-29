// node --test source/coupon-watch.test.mjs : reading the sites' pages and deciding what goes on or off the list (no network).
import test from "node:test";
import assert from "node:assert";
import { SITES, read, decide, items } from "./coupon-watch.mjs";
const shane = `<i "dateModified":"2026-12-27T17:51:52+00:00"></i><h1>All Active Codes</h1><p>Three codes: <strong>NEWONE</strong></p><h2>All Active Escape from Tarkov Codes</h2><table><tr><td><strong>NEWONE</strong></td><td>Graphics card</td></tr></table><p><strong>NEWONE</strong> is a kit</p><h2>Recently Expired Codes</h2><ul><li><strong>OLDONE</strong> &#8211; gave a rifle</li><li><strong>NOTEXT</strong></li></ul><p>Some lists still show <strong>LIAR</strong></p><h2>How to Redeem</h2><ul><li><strong>LAUNCHER</strong></li></ul>`;
const help = `<p>Promo codes from 26.12.2026.</p><p>NEWONE</p><p>=====</p><p>How to activate</p><p>LAUNCHER</p>`;
const dex = `<i "dateModified":"2026-12-28T00:00:00.000Z"></i><h2>Active codes</h2><table><tr><td><div><strong>NEWONE</strong></div><span>NEW</span></td><td><div><ul><li>2x Fleece fabric</li><li>Graphics card</li></ul></div></td></tr><tr><td><div><strong>OLDONE</strong></div></td><td><div>Loot</div></td></tr></table><p>More codes</p><p><strong>MECHARENA</strong></p>`;
const said = () => ({ a: read(SITES.shanethegamer, shane), b: read(SITES["tarkov.help"], help), c: read(SITES.dexerto, dex) });
test("each page: working and ended codes, nothing from the guide text", () => {
  const s = said();
  assert.deepEqual(Object.keys(s.a.on), ["NEWONE"]); assert.deepEqual([...s.a.dead], ["OLDONE", "NOTEXT"]); assert.equal(s.a.date, "2026-12-27");
  assert.deepEqual(Object.keys(s.b.on), ["NEWONE"]); assert.deepEqual(Object.keys(s.c.on), ["NEWONE", "OLDONE"]); assert.match(s.c.on.NEWONE.text, /2x Fleece fabric; Graphics card/);
});
const base = { updated: "2026-12-20", codes: [{ code: "OLDONE", state: "ok", items: [] }] };
test("two sites add a code, a site that says ended takes one off, and it stays off", () => {
  const r = decide(base, said(), "2026-12-29");
  assert.deepEqual(r.changes, ["- OLDONE", "+ NEWONE"]); assert.equal(r.list.updated, "2026-12-29"); assert.deepEqual(r.list.gone, ["OLDONE"]);
  const s = said(); s.a.dead.clear(); s.b.on.OLDONE = { name: "OLDONE", text: "" };
  assert.deepEqual(decide(r.list, s, "2026-12-30").changes, []);
});
test("one site alone adds nothing; one of three saying ended leaves it as doubtful", () => {
  const s = said(); s.b.on = { NEWONE: s.b.on.NEWONE, ALONE: { name: "ALONE", text: "" } }; assert.ok(!decide(base, s, "2026-12-29").list.codes.some((c) => c.code === "ALONE"));
  s.b.on.OLDONE = { name: "OLDONE", text: "" }; assert.equal(decide(base, s, "2026-12-29").list.codes.find((c) => c.code === "OLDONE").state, "check");
});
test("pages that broke or went stale never empty the list", () => {
  const s = said(); assert.equal(decide(base, { a: read(SITES.shanethegamer, "<p>403</p>"), b: s.b }, "2026-12-29").list, base);
  assert.equal(decide(base, { a: s.a, c: s.c }, "2027-02-01").voices, 0);
});
test("the spelling the game wants is kept", () => { const s = said(); for (const k of "ac") s[k].on.WIPE = { name: "Wipe", text: "" }; assert.ok(decide(base, s, "2026-12-29").list.codes.some((c) => c.code === "Wipe")); });
test("rewards: counts, and nothing when too little is understood", () => {
  const find = (n) => ({ "Fleece fabric": "Fleece fabric", "Graphics card": "Graphics card" })[n] || "";
  assert.deepEqual(items(["Free kit", "2x Fleece fabric; Graphics card"], find), ["Fleece fabric*2", "Graphics card"]); assert.deepEqual(items(["Graphics card; some gun; ammo"], find), []);
});
