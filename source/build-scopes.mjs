// Builds source/pubg_scopes.tsv (resource 471): the scope pictures named on the developer PC (aim lab result page),
// shipped so every player's scope is told without naming it first. Each line: code TAB hex(24x24 mean) hex(24x24 stillness),
// block-averaged exactly like recoil::pictureFeat and stretched to 0..255 (the feature normalises scale away).
// Run: node source/build-scopes.mjs   (reads %LOCALAPPDATA%\BlueAsh\aimlab)
import fs from 'fs';import path from 'path';import {fileURLToPath} from 'url';
const dir=path.join(process.env.LOCALAPPDATA,'BlueAsh','aimlab'),N=24,codes=['t','1','2','3','4','6','8'];
function pgm(p){if(!fs.existsSync(p))return null;const b=fs.readFileSync(p);const m=/^P5\s+(\d+)\s+(\d+)\s+(\d+)\s/.exec(b.subarray(0,40).toString('latin1'));if(!m)return null;const w=+m[1],h=+m[2],o=m[0].length;return b.length>=o+w*h?{w,h,p:b.subarray(o,o+w*h)}:null;}
function blocks(g){const v=[];for(let y=0;y<N;y++)for(let x=0;x<N;x++){let s=0,c=0;for(let yy=Math.floor(y*g.h/N);yy<Math.floor((y+1)*g.h/N);yy++)for(let xx=Math.floor(x*g.w/N);xx<Math.floor((x+1)*g.w/N);xx++){s+=g.p[yy*g.w+xx];c++;}v.push(c?s/c:0);}
  const lo=Math.min(...v),hi=Math.max(...v),k=hi>lo?255/(hi-lo):0;return v.map(a=>Math.round((a-lo)*k).toString(16).padStart(2,'0')).join('');}
const rows=fs.readFileSync(path.join(dir,'recoil.tsv'),'utf8').split('\n').map(l=>l.split('\t')).filter(c=>c.length>3&&codes.includes(c[3]));
const per={},out=[];
for(const c of rows.reverse()){if((per[c[3]]=(per[c[3]]||0)+1)>12)continue;const m=pgm(path.join(dir,'recoil',c[0]+'-scope.pgm')),s=pgm(path.join(dir,'recoil',c[0]+'-scope-sd.pgm'));
  if(!m||!s||m.w!==s.w||m.h!==s.h||m.w<N||m.h<N)continue;out.push(c[3]+'\t'+blocks(m)+blocks(s));}
const file=path.join(path.dirname(fileURLToPath(import.meta.url)),'pubg_scopes.tsv');fs.writeFileSync(file,out.join('\n')+'\n');
const n={};for(const l of out)n[l[0]]=(n[l[0]]||0)+1;console.log('pubg_scopes.tsv',out.length,JSON.stringify(n));
