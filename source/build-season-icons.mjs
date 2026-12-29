// The season panel's icons (source/season-icons/*.png): plain one-colour shapes on a 96 grid (gaps 6-7 wide, corners 5-8), drawn here
// as SVG and rendered by Edge. The helmet alone is UN blue with white letters. No shading, no outlines, no circles behind: the user
// found thin line icons in tinted circles "AI" and shaded objects childish. Each icon is then cut to what was painted and put back
// in the exact middle of a square, so drawing it centred is drawing it centred. Run: node source/build-season-icons.mjs [sheet.png]
import fs from 'fs';import os from 'os';import path from 'path';import {execFileSync} from 'child_process';
const W=96,C='#d5e0f8',UN='#68b6ff';
// shape minus holes
let n=0;const cut=(shape,holes)=>{const id='m'+n++;return `<mask id="${id}" maskUnits="userSpaceOnUse" x="-20" y="-20" width="136" height="136"><rect x="-20" y="-20" width="136" height="136" fill="#fff"/><g fill="#000" stroke="#000" stroke-width="0">${holes}</g></mask><g mask="url(#${id})">${shape}</g>`};
const bust=(x,y)=>`<circle cx="${x}" cy="${y}" r="9"/><path d="M${x-17} ${y+29}v-3c0-9 7-14 17-14s17 5 17 14v3c0 2-1.500 3-3 3h-28c-1.500 0-3-1-3-3z"/>`;
// U then N, outlined on the photo enlarged ten times: the lean, the heavier right arm of the U and the wide corners of the N are the paint's.
const LETTERS='M168 150L266 128 262 170 213 440C207 510 218 574 250 574 284 574 305 535 313 485L336 330 366 116 476 104 470 240 436 470C420 572 385 622 325 642 262 664 205 664 160 648 112 630 96 598 103 545L121 420zM574 122L710 120 730 205 798 445 826 330 848 130 944 146 938 270 872 669 752 658 726 560 655 382 634 480 612 657 498 644 520 480 556 270z';
const art={
 shield:cut('<path d="M48 5l35 12.500c2 .7 3 2 3 4V46c0 23-15 37-38 46C25 83 10 69 10 46V21.500c0-2 1-3.300 3-4z"/>','<path d="M12 4L88 88" stroke-width="20"/>')+'<path d="M14 10L84 87" stroke="'+C+'" stroke-width="7.500" stroke-linecap="round"/>',
 // the first banner's helmet, which the user chose, with the hand-painted UN traced from the user's photo (LETTERS)
 helmet:`<path fill="${UN}" d="M11 51.700C11 20 28.600 8 49.800 8 74.400 8 83.200 24.400 85 46.200L92 54.900 90.200 62.600 62.100 57.100 5.800 61.500z"/><path fill="none" stroke="${UN}" stroke-width="6.200" stroke-linecap="round" d="M25.100 64.700C30.400 85.500 49.800 89.800 62.100 63.700"/><path fill="#fff" transform="translate(49.5 37.2) scale(.049) translate(-522 -386)" d="${LETTERS}"/>`,
 warning:cut('<path d="M41 11c3-5.500 11-5.500 14 0l36 65c3 5.500-1 12-7 12H12c-6 0-10-6.500-7-12z"/>','<path d="M42.500 34h11l-2 27h-7z"/><circle cx="48" cy="72" r="6"/>'),
 radio:cut('<path d="M28 6c0-2 1.500-3 3-3h4c2 0 3 1 3 3v24h15v-7c0-2 1-3 3-3h6c2 0 3 1 3 3v7h1c4 0 7 3 7 7v49c0 4-3 7-7 7H30c-4 0-7-3-7-7V37c0-3 2-6 5-7z"/>','<rect x="32" y="39" width="32" height="15" rx="2.500"/><path d="M34 65h28M34 75h28M34 85h28" stroke-width="5" stroke-linecap="round"/>'),
 exit:'<path d="M27 44V31c0-27 42-27 42 0v13" fill="none" stroke="'+C+'" stroke-width="10"/>'+cut('<rect x="13" y="41" width="70" height="51" rx="8"/>','<circle cx="48" cy="62" r="7"/><path d="M45 64h6v14c0 1.500-1 2.500-3 2.500s-3-1-3-2.500z"/>'),
 box:'<path d="M46 4.500c1.300-.7 2.700-.7 4 0L84 21 48 39 12 21z"/><path d="M7 27l37.500 18.700V92L10 75c-2-1-3-2.500-3-4.500z"/><path d="M89 27L51.500 45.700V92L86 75c2-1 3-2.500 3-4.500z"/>',
 shop:cut('<circle cx="48" cy="48" r="43"/>','<path fill="none" stroke-width="8.500" d="M65 32c-4-5-9-7-14-7-12 0-19 10-19 23s7 23 19 23c5 0 10-2 14-7M23 42.500h33M23 54h30"/>'),
 strike:'<g transform="rotate(40 48 48)"><path d="M33 2h9v17h-9c-1.500 0-2.500-1-2.500-2.500v-12C30.500 3 31.500 2 33 2zM63 2h-9v17h9c1.500 0 2.500-1 2.500-2.500v-12C65.500 3 64.500 2 63 2z"/><path d="M45 2h6v24h4c9 6 12 15 12 25H29c0-10 3-19 12-25h4z"/><path d="M29.500 57.500h37c-1 14-8 28-15 36-2 2.500-5 2.500-7 0-7-8-14-22-15-36z"/></g>',
 up:'<path d="M48 8l38 25v16L48 24 10 49V33z"/><path d="M48 35l38 25v16L48 51 10 76V60z"/><path d="M48 62l38 25v16L48 78 10 103V87z"/>',
 people:bust(28,14)+bust(68,14)+bust(28,60)+bust(68,60),
 gps:cut('<path d="M56 6c0-2 1.500-3 3-3h5c2 0 3 1 3 3v8c5 1 8 4 8 9v61c0 5-4 9-9 9H30c-5 0-9-4-9-9V23c0-5 4-9 9-9h26z"/>','<rect x="30" y="23" width="36" height="41" rx="3.500"/><circle cx="48" cy="78" r="6.500"/>')+'<path d="M48 29l12 28-12-6-12 6z"/>',
 map:'<path d="M31 11v66L10 88c-3 1.500-6-.5-6-3.500V26c0-2 1-3.500 3-4.500z"/><path d="M37.500 11l21 9v66l-21-9z"/><path d="M65 20l21-11c3-1.500 6 .5 6 3.500V71c0 2-1 3.500-3 4.500L65 86z"/>',
 doc:cut('<path d="M22 4h32v21c0 4 3 7 7 7h21v53c0 4-3 7-7 7H22c-4 0-7-3-7-7V11c0-4 3-7 7-7z"/>','<path d="M29 48h38M29 61h38M29 74h25" stroke-width="6" stroke-linecap="round"/>')+'<path d="M60.500 5L81 25.500H63c-1.500 0-2.500-1-2.500-2.500z"/>',
};
const S=4,cell=W*S+40,names=Object.keys(art),dir=fs.mkdtempSync(path.join(os.tmpdir(),'season-icons-'));
const html=`<!doctype html><body style="margin:0;background:transparent">${names.map((n,i)=>`<svg style="position:absolute;left:${i*cell+20}px;top:20px;overflow:visible" width="${W*S}" height="${W*S}" viewBox="0 0 ${W} ${W}"><g fill="${C}">${art[n]}</g></svg>`).join('')}`;
fs.writeFileSync(path.join(dir,'a.html'),html);const edge=['C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe','C:/Program Files/Microsoft/Edge/Application/msedge.exe'].find(f=>fs.existsSync(f));
const raw=path.join(dir,'all.png');execFileSync(edge,['--headless=new','--disable-gpu','--hide-scrollbars','--default-background-color=00000000','--user-data-dir='+path.join(dir,'p'),`--window-size=${cell*names.length},${cell}`,'--screenshot='+raw,'file:///'+path.join(dir,'a.html').replace(/\\/g,'/')],{stdio:'ignore',timeout:60000});
execFileSync('powershell',['-NoProfile','-ExecutionPolicy','Bypass','-File','source/season-icons/cut.ps1','-Raw',raw,'-Cell',String(cell),'-Names',names.join(','),'-Out','source/season-icons',...(process.argv[2]?['-Sheet',process.argv[2]]:[])],{stdio:'inherit'});
