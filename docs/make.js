// Draws the README pictures from real data: one goal, replayed by the checked JavaScript engine.
//   node docs/make.js        (goal.svg and brain.svg)
const fs = require('fs'), { CF, B } = require('../lesson/check.js');
const SEED = 127, GOAL = 3275, FROM = GOAL - 200, HOLD = 3.2, A = '#ff8a1f', C = '#3aa5f0';
const KIND = ['passes', 'shoots', 'has it', 'wins the ball', 'saves', 'GOAL', '', '', '', 'fouls', '', '', '', '', 'HEADS IT', 'VOLLEYS IT'];
const ROLE = ['keeper', 'defender', 'left winger', 'right winger', 'striker'];
const g = new CF.Game(SEED, B.c3, B.c6), m = g.m, rows = [], says = [], hashes = [];
while (m[CF.TICK] < GOAL + 2) {
  const ev = g.tick(), t = m[CF.TICK];
  if (t < FROM) continue;
  for (const e of ev) if (KIND[e[0]]) says.push([t, e[0] === 5 ? 'GOAL' : `${e[1] > 4 ? 'C6' : 'C3'} ${ROLE[e[1] % 5]} ${KIND[e[0]]}`]);
  if ((t - FROM) % 2 === 0) rows.push([...Array(10).keys()].map(i => [m[i * 8], m[i * 8 + 1]]).concat([[m[CF.BX], m[CF.BY], m[CF.HANDS] ? 900 : m[CF.Z]]]));
  if ((t - FROM) % 10 === 0) hashes.push([t, CF.hash(m).toString(16).padStart(8, 0)]);
}
const PLAY = (GOAL - FROM) / 20, DUR = PLAY + HOLD, W = 1200, H = 640;
const P = (x, y, z = 0) => { const q = 1 / (1 + (1 - y / 20000) * .62), yh = -120; return [W / 2 + (x / 40000 - .5) * 1120 * q, yh + 710 * q - z * .028 * q * 1.2, q]; };
const n = v => Math.round(v * 10) / 10, at = t => n(1000 * Math.min(1, t / DUR)) / 1000;
const frac = t => (Math.min(1, t / DUR)).toFixed(4).replace(/0+$/, '').replace(/\.$/, '');
const times = rows.map((_, i) => frac(i / 10)).concat('1').join(';');
const move = pts => `<animateTransform attributeName="transform" type="translate" dur="${DUR}s" repeatCount="indefinite" keyTimes="${times}" values="${pts.concat([pts.at(-1)]).map(p => p.map(n).join()).join(';')}"/>`;
// visible from a to b seconds
const during = (a, b) => `<animate attributeName="opacity" dur="${DUR}s" repeatCount="indefinite" calcMode="discrete" keyTimes="0;${a > 0 ? frac(a) + ';' : ''}${b < DUR ? frac(b) + ';' : ''}1" values="${a > 0 ? '0;1' : '1'};${b < DUR ? '0;0' : '1'}"/>`;
const line = pts => pts.map((p, i) => (i ? 'L' : 'M') + P(...p).slice(0, 2).map(n)).join('');
const arc = (cx, r, a, b) => line(Array.from({ length: 29 }, (_, i) => { const t = a + (b - a) * i / 28; return [cx + Math.cos(t) * r, 10000 + Math.sin(t) * r]; }));
let s = `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${W} ${H}" font-family="'Barlow Condensed','Arial Narrow','Roboto Condensed',Impact,sans-serif" font-weight="800"><title>A real goal by C3 United from match ${SEED}: a header back, two passes and a shot, animated from the match data</title><rect width="${W}" height="${H}" rx="18" fill="#0c3a1c"/><clipPath id="c"><rect width="${W}" height="${H}" rx="18"/></clipPath><g clip-path="url(#c)">`;
let r = 7; const rnd = () => (r = r * 16807 % 2147483647) / 2147483647;
s += `<rect width="${W}" height="262" fill="#06170c"/>`;
for (let k = 0; k < 6; k++) { let people = ''; for (let x = (k % 2) * 12; x < W; x += 25) { if (rnd() < .08) continue; const l = rnd() < .5 ? (x < W / 2 ? '#c9701f' : '#2f7fb8') : rnd() < .5 ? '#3d5a47' : '#b9c6b6', y = 86 + k * 27; people += `<path d="M${n(x)} ${y + 16}h17v13h-17z" fill="${l}"/><circle cx="${n(x + 8.5)}" cy="${y + 9}" r="6.4" fill="#c79a77"/>`; }
  s += `<g opacity="${(.45 + k * .09).toFixed(2)}">${people}<animateTransform attributeName="transform" type="translate" dur="${DUR}s" repeatCount="indefinite" keyTimes="0;${Array.from({ length: 9 }, (_, i) => frac(PLAY + .1 + i * .3)).join(';')};1" values="0,0;0,0;${Array.from({ length: 8 }, (_, i) => `0,${(i + k) % 2 ? 0 : -11}`).join(';')};0,0"/></g>`; }
s += `<rect y="244" width="${W}" height="24" fill="#f6f8ee"/><g fill="#10251a" font-size="18" letter-spacing="1"><g>`;
const ad = '986-BYTE BRAINS  •  NO DECIMALS  •  492 WEIGHTS  •  30 BYTES A TURN  •  THEY PRACTISE WHILE YOU SLEEP  •\u00a0\u00a0';
s += `<text y="262" textLength="1150">${ad}</text><text x="1150" y="262" textLength="1150">${ad}</text><text x="2300" y="262" textLength="1150">${ad}</text><animateTransform attributeName="transform" type="translate" dur="26s" repeatCount="indefinite" values="0,0;-1150,0"/></g></g>`;
for (let i = 0; i < 10; i++) s += `<path d="${line([[i * 4000, 0], [i * 4000 + 4000, 0], [i * 4000 + 4000, 20000], [i * 4000, 20000]])}z" fill="${i % 2 ? '#1f7d3e' : '#27914a'}"/>`;
s += `<g fill="none" stroke="#fff" stroke-width="2.5"><path d="${line([[0, 0], [40000, 0], [40000, 20000], [0, 20000]])}z${line([[20000, 0], [20000, 20000]])}${arc(20000, 3000, 0, 6.2832)}${arc(0, 6000, -1.5708, 1.5708)}${arc(40000, 6000, 1.5708, 4.7124)}"/>`;
for (const x of [0, 40000]) { const b = x ? 1400 : -1400; let net = ''; for (let i = 0; i <= 8; i++) { const y = 8500 + i * 375, f = i / 8; net += line([[x, y, 2000], [x + b, y]]) + line([[x + b * f, 8500, 2000 * (1 - f)], [x + b * f, 11500, 2000 * (1 - f)]]); } s += `<path d="${net}" stroke-width="1" opacity=".4"/><path d="${line([[x, 8500], [x, 8500, 2000], [x, 11500, 2000], [x, 11500]])}" stroke-width="5" stroke-linejoin="round"/>`; }
s += '</g>';
const order = [...Array(10).keys()].sort((a, b) => rows.at(-1)[a][1] - rows.at(-1)[b][1]);
for (const i of order) {
  const c = i > 4 ? C : A, d = i > 4 ? '#1b6fae' : '#c45d00', q = P(0, rows.reduce((a, b) => a + b[i][1], 0) / rows.length)[2], u = 33 * q;
  const leg = k => `<path d="M0 ${n(-u * .8)}L0 0" stroke="#f0c9a4" stroke-width="${n(u * .18)}" stroke-linecap="round"><animateTransform attributeName="transform" type="rotate" dur=".5s" repeatCount="indefinite" values="${26 * k} 0 ${n(-u * .8)};${-26 * k} 0 ${n(-u * .8)};${26 * k} 0 ${n(-u * .8)}"/></path>`;
  s += `<g><ellipse rx="${n(u * .55)}" ry="${n(u * .18)}" fill="#000" opacity=".3"/>${leg(1)}${leg(-1)}<rect x="${n(-u * .27)}" y="${n(-u)}" width="${n(u * .54)}" height="${n(u * .34)}" rx="3" fill="${d}"/><rect x="${n(-u * .33)}" y="${n(-u * 1.6)}" width="${n(u * .66)}" height="${n(u * .7)}" rx="5" fill="${i % 5 ? c : d}"/><circle cy="${n(-u * 1.84)}" r="${n(u * .24)}" fill="#e3b48c"/><path d="M${n(-u * .24)} ${n(-u * 1.86)}a${n(u * .24)} ${n(u * .24)} 0 0 1 ${n(u * .48)} 0z" fill="${['#2b1a10', '#51331b', '#111', '#7a4a1c', '#222'][i * 3 % 5]}"/><text y="${n(-u * 1.09)}" text-anchor="middle" font-size="${n(u * .52)}" fill="#fff">${i % 5 + 1}</text>${move(rows.map(f => P(...f[i]).slice(0, 2)))}</g>`;
}
s += `<g><ellipse rx="7" ry="2.6" fill="#000" opacity=".4"/>${move(rows.map(f => P(f[10][0], f[10][1]).slice(0, 2)))}</g><g><circle cy="-6" r="6.5" fill="#fff" stroke="#10251a" stroke-width="1.3"/>${move(rows.map(f => P(...f[10]).slice(0, 2)))}</g>`;
// the words
s += `<text x="32" y="60" font-size="54" fill="#fff" letter-spacing="1">CHIP FOOTBALL</text><g transform="translate(${W - 372},18)" font-size="30"><rect width="340" height="50" rx="8" fill="#081c0f" stroke="#2b4434"/><path d="M8 0h62v50h-62a8 8 0 0 1-8-8v-34a8 8 0 0 1 8-8z" fill="${A}"/><path d="M174 0h66v50h-66z" fill="${C}"/><text x="35" y="36" text-anchor="middle" fill="#241000">C3</text><text x="207" y="36" text-anchor="middle" fill="#041c2e">C6</text><text x="290" y="36" text-anchor="middle" fill="#cfe5d3" font-size="24">${Math.floor(GOAL / 1200)}:${String(Math.floor(GOAL % 1200 / 20)).padStart(2, 0)}</text>`;
const b1 = m[CF.S0], b2 = m[CF.S1];
s += `<text x="122" y="36" text-anchor="middle" fill="#fff">${b1 - 1} - ${b2}${during(0, PLAY)}</text><text x="122" y="36" text-anchor="middle" fill="#ffe94a" opacity="0">${b1} - ${b2}${during(PLAY, DUR)}</text></g>`;
const cap = says.filter(e => e[1] !== 'GOAL' && !/has it/.test(e[1]));
cap.forEach((e, i) => { s += `<text x="32" y="${H - 18}" font-size="26" fill="#fff" opacity="0">${e[1]}${during((e[0] - FROM) / 20, i < cap.length - 1 ? (cap[i + 1][0] - FROM) / 20 : DUR)}</text>`; });
hashes.forEach(([t, h], i) => { s += `<text x="${W - 32}" y="${H - 18}" text-anchor="end" font-family="monospace" font-weight="400" font-size="19" fill="#a9d8b3" opacity="${i ? 0 : 1}">tick ${t}   hash ${h}${during((t - FROM) / 20, i < hashes.length - 1 ? (hashes[i + 1][0] - FROM) / 20 : DUR)}</text>`; });
s += `<g opacity="0">${during(PLAY + .1, DUR)}<text x="${W / 2}" y="490" text-anchor="middle" font-size="230" fill="${A}" stroke="#081c0f" stroke-width="14" paint-order="stroke" stroke-linejoin="round">GOAL</text></g></g></svg>`;
fs.writeFileSync(__dirname + '/goal.svg', s);

// Both brains, every weight: 12 hidden neurons x 18 inputs + 1 output weight, then 18 direct weights, twice.
const K = 12, half = 13 * K + 14;
let b = `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1000 ${2 * 13 * K + 130}" font-family="system-ui,sans-serif"><title>Every weight of both brains as coloured cells</title><rect width="1000" height="${2 * 13 * K + 130}" rx="14" fill="#081c0f"/>`;
[['c3', 'C3 United', A, 34], ['c6', 'Sporting C6', C, 530]].forEach(([k, name, col, x0]) => {
  b += `<text x="${x0}" y="34" fill="${col}" font-size="20" font-weight="700">${name}</text>`;
  ['with the ball', 'without the ball'].forEach((t, net) => {
    const y0 = 62 + net * (13 * K + 30); b += `<text x="${x0}" y="${y0 - 8}" fill="#a9bdae" font-size="13">${t}</text>`;
    for (let i = 0; i < 246; i++) { const v = B[k][net * 246 + i] / 420, row = i < 228 ? Math.floor(i / 19) : 12, c = i < 228 ? i % 19 : i - 228, o = Math.min(1, .1 + Math.abs(v) * .9); b += `<rect x="${x0 + c * 23}" y="${y0 + row * K}" width="22" height="${K - 1}" fill="${v > 0 ? A : C}" opacity="${o.toFixed(2)}"/>`; }
  });
});
fs.writeFileSync(__dirname + '/brain.svg', b + '</svg>');
console.log('goal.svg', (s.length / 1024 | 0) + ' KB', 'brain.svg', (b.length / 1024 | 0) + ' KB', says.map(e => e.join(' ')).join(' | '));
