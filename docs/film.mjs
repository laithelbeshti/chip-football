// Films a match in the 3D viewer, frame by frame, in a hidden browser. Needs chromium and ffmpeg.
//   SEED=1236 make play3d, then: node docs/film.mjs <from tick> <to tick> <camera 0-2> <out.gif>
import { spawn, execSync } from 'node:child_process'; import fs from 'node:fs'; import os from 'node:os';
const [from, to, cam, out] = process.argv.slice(2), FPS = 12, W = 960, H = 540, dir = fs.mkdtempSync(os.tmpdir() + '/film-');
const page = 'file://' + new URL('../viewer/match3d.html', import.meta.url).pathname, sleep = t => new Promise(r => setTimeout(r, t));
const b = spawn(process.env.BROWSER_BIN || 'chromium-browser', ['--headless=new', '--remote-debugging-port=9444', '--user-data-dir=' + dir + '/profile', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--hide-scrollbars', 'about:blank'], { stdio: 'ignore' });
let tab; for (let i = 0; i < 60 && !tab; i++) { await sleep(300); try { tab = (await (await fetch('http://127.0.0.1:9444/json')).json()).find(t => t.type === 'page'); } catch {} }
const ws = new WebSocket(tab.webSocketDebuggerUrl); await new Promise(r => ws.onopen = r); let id = 0; const wait = {};
ws.onmessage = m => { const d = JSON.parse(m.data); wait[d.id]?.(d.result); };
const send = (method, params = {}) => new Promise(r => { wait[++id] = r; ws.send(JSON.stringify({ id, method, params })); });
await send('Page.enable'); await send('Emulation.setDeviceMetricsOverride', { width: W, height: H, deviceScaleFactor: 1, mobile: false });
// The page's clock only moves when we say so.
await send('Page.addScriptToEvaluateOnNewDocument', { source: `let T=0,q=[];performance.now=()=>T;window.requestAnimationFrame=f=>q.push(f);window.__step=ms=>{T+=ms;const c=q;q=[];c.forEach(f=>f(T))}` });
await send('Page.navigate', { url: `${page}#t=${from - 20}&cam=${cam}` }); await sleep(4000);
const hide = `document.head.insertAdjacentHTML('beforeend','<style>#bar,#stats{display:none!important}</style>')`;
await send('Runtime.evaluate', { expression: hide + ';for(let i=0;i<20;i++)__step(50)' });
const n = Math.round((to - from) / 20 * FPS);
for (let i = 0; i < n; i++) { await send('Runtime.evaluate', { expression: `__step(${1000 / FPS})` }); const r = await send('Page.captureScreenshot', { format: 'png' }); fs.writeFileSync(`${dir}/${String(i).padStart(4, 0)}.png`, Buffer.from(r.data, 'base64')); }
ws.close(); b.kill();
execSync(`ffmpeg -loglevel error -y -framerate ${FPS} -i ${dir}/%04d.png -vf "scale=640:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=96:stats_mode=full[p];[b][p]paletteuse=dither=none:diff_mode=rectangle" ${out}`);
console.log(n + ' frames, ' + (fs.statSync(out).size / 1e6).toFixed(1) + ' MB', dir);
