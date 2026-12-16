// Writes the brains the page uses as base64: 492 weights, then how many get back to defend.
import fs from 'fs';
const h=f=>{const t=fs.readFileSync(f,'utf8').split('= {{')[1].split('}');return[...t[0].matchAll(/-?\d+/g)].map(Number).concat(+t[1].match(/-?\d+/)[0])};
const w=(f,back)=>{const b=fs.readFileSync(f);return Array.from({length:b.length/4},(_,i)=>Math.round(Math.max(-60,Math.min(60,b.readFloatLE(4*i)))*256)).concat(back)};
let s=2026;const r=()=>{s=Math.imul(s^s>>>15,s|1);s^=s+Math.imul(s^s>>>7,s|61);return((s^s>>>14)>>>0)/4294967296},gauss=()=>Math.sqrt(-2*Math.log(1-r()))*Math.cos(6.2832*r());
const B={c3:h('../brains/c3.h'),c6:h('../brains/c6.h'),k3:w('../kaggle/results/trial-12/c3-latest.weights',2),k6:w('../kaggle/results/trial-12/c6-latest.weights',3),baby:Array.from({length:492},()=>Math.round(77*gauss())).concat(0)};
for(const k in B)if(B[k].length!==493)throw k+B[k].length;
fs.writeFileSync('brains.js','const B64='+JSON.stringify(Object.fromEntries(Object.entries(B).map(([k,v])=>[k,Buffer.from(new Int16Array(v).buffer).toString('base64')])))+';\n');
fs.writeFileSync('../build/lesson-brains.txt',['c3','c6','k3','k6','baby'].map(k=>B[k].join(' ')).join('\n')+'\n');
