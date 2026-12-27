// node render.mjs <name> [fps] : frame-by-frame render of player.html (Edge via puppeteer-core) piped into ffmpeg.
import fs from 'fs'; import path from 'path'; import { spawn } from 'child_process'; import { fileURLToPath } from 'url';
import puppeteer from 'puppeteer-core';
const DIR = path.dirname(fileURLToPath(import.meta.url));
const PK = process.env.LOCALAPPDATA + '/Microsoft/WinGet/Packages/';
const FB = PK + fs.readdirSync(PK).find(d => d.startsWith('Gyan.FFmpeg'));
const FFMPEG = path.join(FB, fs.readdirSync(FB).find(d => d.startsWith('ffmpeg-')), 'bin/ffmpeg.exe');
const name = process.argv[2], FPS = +(process.argv[3] || 60), only = process.argv[4]; // only = "t1,t2" -> stills
const spec = JSON.parse(fs.readFileSync(path.join(DIR, 'spots.json'), 'utf8'))[name];
function size(f) { const b = fs.readFileSync(path.join(DIR, f)); if (b[0] === 0x89) return [b.readUInt32BE(16), b.readUInt32BE(20)];
  for (let i = 2; i < b.length;) { if (b[i] !== 0xFF) { i++; continue } const m = b[i + 1]; if (m >= 0xC0 && m <= 0xC3) return [b.readUInt16BE(i + 7), b.readUInt16BE(i + 5)]; i += 2 + b.readUInt16BE(i + 2) } }
const sizes = {}; spec.scenes.forEach(s => { if (s.img) sizes[s.img] = size(s.img) });
const br = await puppeteer.launch({ executablePath: 'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe', headless: true, args: ['--force-device-scale-factor=1', '--disable-gpu-vsync', '--allow-file-access-from-files'] });
const pg = await br.newPage(); await pg.setViewport({ width: 1080, height: 1920, deviceScaleFactor: 1 });
await pg.goto('file:///' + path.join(DIR, 'player.html').replace(/\\/g, '/'), { waitUntil: 'load' });
const total = await pg.evaluate((s, z) => setup(s, z), spec, sizes);
await pg.evaluate(async () => { await document.fonts.ready; await Promise.all([...document.images].map(i => i.decode().catch(() => 0))) });
if (only) { for (const t of only.split(',')) { await pg.evaluate(async t => { render(t); await Promise.all([...document.images].filter(i => !i.complete).map(i => i.decode().catch(() => 0))) }, +t); await pg.screenshot({ path: path.join(DIR, `${name}-${t}.png`) }) } await br.close(); process.exit(0) }
const ff = spawn(FFMPEG, ['-y', '-loglevel', 'error', '-f', 'image2pipe', '-framerate', String(FPS), '-c:v', 'mjpeg', '-i', '-', '-c:v', 'libx264', '-preset', 'slow', '-crf', '16', '-pix_fmt', 'yuv420p', '-r', String(FPS), '-movflags', '+faststart', path.join(DIR, `${name}.mp4`)], { stdio: ['pipe', 'inherit', 'inherit'] });
const n = Math.round(total * FPS);
for (let i = 0; i < n; i++) {
  await pg.evaluate(async t => { render(t); await Promise.all([...document.images].filter(i => !i.complete).map(i => i.decode().catch(() => 0))) }, i / FPS);
  const buf = await pg.screenshot({ type: 'jpeg', quality: 95, optimizeForSpeed: true });
  if (!ff.stdin.write(buf)) await new Promise(r => ff.stdin.once('drain', r));
}
ff.stdin.end(); await new Promise(r => ff.on('close', r)); await br.close();
console.log('done', name, total.toFixed(1) + 's', n, 'frames');
