const fs=require('fs');const{CF,B}=new Function(fs.readFileSync(__dirname+'/engine.js','utf8')+fs.readFileSync(__dirname+'/brains.js','utf8')+'const B=Object.fromEntries(Object.entries(B64).map(([k,v])=>{const b=Uint8Array.from(Buffer.from(v,"base64"));return[k,new Int16Array(b.buffer)]}));return{CF,B}')();
module.exports={CF,B};
if(require.main===module){const M=[B.c3,B.c6,B.k3,B.k6,B.baby,CF.ATTACKING,CF.PATIENT],seen=Array(16).fill(0),t=Date.now();
for(let k=0;k<196;k++){const g=new CF.Game((1000+k*Math.imul(7919,k%3?1:400000))>>>0,M[k%7],M[(k/7|0)%7]);let h=2166136261|0;while(!g.over){for(const e of g.tick())seen[e[0]]++;h=Math.imul(h^CF.hash(g.m),16777619)}
console.log(k+' '+g.m[CF.S0]+'-'+g.m[CF.S1]+' '+CF.hash(g.m).toString(16).padStart(8,0)+' '+(h>>>0).toString(16).padStart(8,0))}
console.log(seen.join(' ')+' ');console.error('ms per match',(Date.now()-t)/196)}
