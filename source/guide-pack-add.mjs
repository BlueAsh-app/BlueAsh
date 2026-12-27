// Adds what the translation packs (relay/public/quest-guide/tr/<lang>.json) do not have yet: guides, briefings, captions, key
// places that the wiki got since the pack was made. Existing entries stay as they are.
// Inputs from source/bench/wiki-sources.ps1: --sources all.json {guides:{id:text}, captions:{text:1}, keys:{id:text}},
//   --need need.json {lang:[guide ids]} (briefings only where the game's own text is missing), --lang ko,ja,...
// Translator: the large local model kept in %LOCALAPPDATA%\BlueAsh\ai\review, partly on the graphics card. Resumable
// (%TEMP%\blueash-pack-add\<lang>.json); stops by itself while Tarkov or PUBG runs, so a game never shares the card with it.
import fs from "node:fs"; import path from "node:path"; import os from "node:os"; import { spawn, execSync } from "node:child_process"; import { fileURLToPath } from "node:url";
const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), ".."), arg = (n) => { const i = process.argv.indexOf(n); return i > 0 ? process.argv[i + 1] : ""; };
const NAMES = { ko: "Korean", ja: "Japanese", "zh-CN": "Simplified Chinese", ru: "Russian", de: "German", es: "Spanish", fr: "French", "pt-BR": "Brazilian Portuguese", it: "Italian", pl: "Polish", tr: "Turkish", "zh-TW": "Traditional Chinese (Taiwan)" };
const SCRIPT = { ko: /[가-힣]/, ja: /[぀-ヿ一-鿿]/, "zh-CN": /[一-鿿]/, "zh-TW": /[一-鿿]/, ru: /[Ѐ-ӿ]/ };
const read = (f) => JSON.parse(fs.readFileSync(f, "utf8").replace(/^\uFEFF/, "")), S = read(arg("--sources")), need = read(arg("--need"));
const glossary = {}; for (const l of fs.readFileSync(path.join(root, "companion/ai-glossary.tsv"), "utf8").split(/\r?\n/)) { const p = l.split("\t"); if (p.length === 3 && !l.startsWith("#")) (glossary[p[0]] ??= []).push([p[1], p[2]]); }
for (const g of Object.values(glossary)) g.sort((a, b) => b[0].length - a[0].length);
const names = (lang, t) => (glossary[lang] || []).filter(([a]) => new RegExp("(^|[^\\p{L}])" + a.replace(/[.*+?^${}()|[\]\\]/g, "\\$&") + "([^\\p{L}]|$)", a[0] === a[0].toLowerCase() ? "iu" : "u").test(t)).slice(0, 30).map((x) => x.join(" = ")).join("; ");
const ai = path.join(os.homedir(), "AppData/Local/BlueAsh/ai"), port = 51893, base = `http://127.0.0.1:${port}`;
const up = async () => { try { return (await fetch(base + "/health")).ok; } catch { return false; } };
const gaming = () => /EscapeFromTarkov\.exe|TslGame\.exe/i.test(execSync("tasklist", { maxBuffer: 1 << 24 }).toString());
let srv = null; const stop = () => { if (srv) { srv.kill(); srv = null; } };
async function start() { if (srv && await up()) return; stop();
  srv = spawn(path.join(ai, "llama-b12065/llama-server.exe"), ["-m", path.join(ai, "review/Qwen3-30B-A3B-Instruct-2507-Q4_K_M.gguf"), "-ngl", "99", "--n-cpu-moe", "20", "-c", "16384", "-np", "2", "--host", "127.0.0.1", "--port", String(port), "--no-webui"], { cwd: path.join(ai, "llama-b12065"), stdio: "ignore", windowsHide: true });
  for (let i = 0; i < 360; i++) { if (await up()) return; await new Promise((r) => setTimeout(r, 500)); } throw new Error("llama-server did not start"); }
const SPEECH = { ko: " Write natural spoken Korean in the voice of a rough black-market trader talking to a mercenary: plain informal speech (반말, ~네/~군/~지/~라고), except the trader Therapist, who speaks politely. No literal word-for-word Korean, no English words left except brand and weapon names." };
async function one(lang, text, kind, who) {
  const sys = `You translate Escape from Tarkov text into ${NAMES[lang]} for players of the game. ` + (kind === "b" ? `The text is what the trader ${who || ""} says when giving a quest.${SPEECH[lang] || " Keep the speaker's rough, natural voice."}` : kind === "desc" ? "The text is an item description; write it the way the game describes items, in short factual sentences." : "The text is a player guide; write clear polite instructions.") + " Keep line breaks and the bullet •. Answer with the translation only." + (names(lang, text) ? ` Use exactly these names: ${names(lang, text)}.` : "");
  for (let n = 0; n < 3; n++) { const r = await fetch(base + "/v1/chat/completions", { method: "POST", headers: { "content-type": "application/json" }, body: JSON.stringify({ messages: [{ role: "system", content: sys }, { role: "user", content: text }], temperature: 0.2 + n * 0.2, max_tokens: 3000 }) }); if (!r.ok) continue;
    const t = ((await r.json()).choices?.[0]?.message?.content || "").trim(); const bad = !t || (SCRIPT[lang] && !SCRIPT[lang].test(t)) || /[가-힣぀-ヿ一-鿿][a-z]{2}|[a-z]{4,} [a-z]{3,} [a-z]{3,} [a-z]{3,}/.test(SCRIPT[lang] ? t : "") || (lang === "ko" && /[぀-ヿ一-鿿]/.test(t)) || t.length > text.length * 3 + 60; if (!bad) return t; }
  return null; }
const traders = read(arg("--who") || path.join(os.tmpdir(), "wk/who.json")), cacheDir = path.join(os.tmpdir(), "blueash-pack-add"); fs.mkdirSync(cacheDir, { recursive: true });
try { for (const lang of arg("--lang").split(",")) { const cf = path.join(cacheDir, lang + ".json"), cache = fs.existsSync(cf) ? read(cf) : {}, pf = path.join(root, "relay/public/quest-guide/tr", lang + ".json"), pack = read(pf);
    const jobs = [...need[lang].map((id) => ["guides", id, S.guides[id], id.endsWith("-b") ? "b" : "g", traders[id.replace("-b", "")]]), ...Object.keys(S.captions).filter((c) => !pack.caps[c]).map((c) => ["caps", c, c, "g"]), ...Object.keys(S.keys).filter((k) => !pack.keys[k]).map((k) => ["keys", k, S.keys[k], "g"]), ...(lang === "ko" ? Object.entries(S.desc || {}).map(([k, t]) => ["desc", k, t, "desc"]) : [])];
    let at = 0, bad = 0; const t0 = Date.now();
    const work = async () => { while (at < jobs.length) { const [part, id, text, kind, who] = jobs[at++], key = part + "|" + id; if (cache[key]) continue; while (gaming()) { stop(); await new Promise((r) => setTimeout(r, 30000)); } await start(); const t = await one(lang, text, kind, who).catch(() => null); if (t) { cache[key] = t; fs.writeFileSync(cf, JSON.stringify(cache)); } else bad++; } };
    await start(); await Promise.all([work(), work()]);
    for (const [part, id] of jobs) { const t = cache[part + "|" + id]; if (t && part !== "desc") pack[part][id] = t; } pack.made = new Date().toISOString().slice(0, 10); fs.writeFileSync(pf, JSON.stringify(pack));
    console.log(lang, "jobs", jobs.length, "failed", bad, Math.round((Date.now() - t0) / 1000) + " s"); } } finally { stop(); }
