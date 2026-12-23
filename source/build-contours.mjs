// The download site's background: contour lines like a game map's, relay/public/contours.svg. Run again to redraw (same seed, same picture).
import fs from 'node:fs';
const W=1600,H=1000,C=10,nx=W/C+1,ny=H/C+1;let seed=20261223;const rnd=()=>{seed=(seed*1664525+1013904223)>>>0;return seed/2**32;};
// a few broad hills and hollows
const hills=Array.from({length:16},()=>({x:rnd()*W*1.2-W*.1,y:rnd()*H*1.2-H*.1,r:150+rnd()*260,q:.6+rnd()*.8,a:rnd()*Math.PI,h:(rnd()<.3?-1:1)*(.5+rnd()*.7)}));
const f=(x,y)=>{let v=0;for(const h of hills){const c=Math.cos(h.a),s=Math.sin(h.a),dx=x-h.x,dy=y-h.y,u=(c*dx+s*dy)/h.r,w=(c*dy-s*dx)/(h.r*h.q);v+=h.h*Math.exp(-(u*u+w*w)/2);}return v;};
const g=[];for(let j=0;j<ny;j++)for(let i=0;i<nx;i++)g.push(f(i*C,j*C));
const lo=Math.min(...g),hi=Math.max(...g),N=17,thin=[],bold=[];
for(let k=1;k<N;k++){const L=lo+(hi-lo)*k/N,next=new Map(),pt=new Map();
 const put=(a,b)=>{for(const [p,q] of [[a,b],[b,a]]){if(!next.has(p))next.set(p,[]);next.get(p).push(q);}};
 // crossing on a cell edge: key = edge, position by interpolation
 const cross=(i,j,d)=>{const a=g[j*nx+i],b=d?g[(j+1)*nx+i]:g[j*nx+i+1],t=(L-a)/(b-a),key=(j*nx+i)*2+d;pt.set(key,d?[i*C,(j+t)*C]:[(i+t)*C,j*C]);return key;};
 for(let j=0;j<ny-1;j++)for(let i=0;i<nx-1;i++){const a=g[j*nx+i]>L,b=g[j*nx+i+1]>L,c=g[(j+1)*nx+i+1]>L,d=g[(j+1)*nx+i]>L,e=[];
  if(a!==b)e.push(cross(i,j,0));if(b!==c)e.push(cross(i+1,j,1));if(d!==c)e.push(cross(i,j+1,0));if(a!==d)e.push(cross(i,j,1));
  if(e.length===2)put(e[0],e[1]);else if(e.length===4){put(e[0],e[1]);put(e[2],e[3]);}}
 const left=new Set(next.keys()),walk=s=>{const o=[s];left.delete(s);let p=s;for(;;){const q=next.get(p).find(n=>left.has(n));if(q===undefined)break;o.push(q);left.delete(q);p=q;}return [o,next.get(p).includes(s)&&o.length>2];};
 const lines=[];for(const s of [...left].filter(s=>next.get(s).length===1))if(left.has(s))lines.push(walk(s));while(left.size)lines.push(walk(left.values().next().value));
 for(const [o,closed] of lines){let p=o.map(n=>pt.get(n)).filter((_,i,a)=>i%4===0||i===a.length-1);if(p.length<5)continue;const r=v=>Math.round(v),mid=(a,b)=>[(a[0]+b[0])/2,(a[1]+b[1])/2];
  // quadratic curves through the midpoints: smooth and small
  let d;if(closed){const m=mid(p[p.length-1],p[0]);d=`M${r(m[0])} ${r(m[1])}`;for(let i=0;i<p.length;i++){const e=mid(p[i],p[(i+1)%p.length]);d+=`Q${r(p[i][0])} ${r(p[i][1])} ${r(e[0])} ${r(e[1])}`;}d+='Z';}
  else{d=`M${r(p[0][0])} ${r(p[0][1])}`;for(let i=1;i<p.length-1;i++){const e=i===p.length-2?p[i+1]:mid(p[i],p[i+1]);d+=`Q${r(p[i][0])} ${r(p[i][1])} ${r(e[0])} ${r(e[1])}`;}}
  (k%4===0?bold:thin).push(d);}}
const svg=`<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${W} ${H}" preserveAspectRatio="xMidYMid slice" fill="none" stroke="#9db2ff"><path stroke-width="1" stroke-opacity=".55" d="${thin.join('')}"/><path stroke-width="1.5" stroke-opacity=".9" d="${bold.join('')}"/></svg>`;
fs.writeFileSync(new URL('../relay/public/contours.svg',import.meta.url),svg);console.log(svg.length,'bytes',thin.length+bold.length,'lines');
