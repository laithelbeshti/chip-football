// Chip Football in JavaScript: the same match and the same brains as core/*.h (season 5).
// Checked against the C++ version tick by tick (see lesson/check.sh).
// The whole match is 108 whole numbers: 10 players x 8, then the rest.
const CF = (() => {
  const L = 40000, W = 20000, MID = 10000, GOAL = 1500, HALF = 2400, FULL = 4800, AREA = 6000;
  const [BX, BY, BVX, BVY, OWN, LAST, OUTBY, HELD, SHOT, S0, S1, TICK, PAUSE, START, KICK, Z, VZ, HANDS, DEAD, TAKER, WAIT, BARRED, INDIRECT, F0, F1, K0, K1, RNG] = Array.from({ length: 28 }, (_, i) => 80 + i), SIZE = 108;
  const E = { PASS: 0, SHOT: 1, CONTROL: 2, TACKLE: 3, SAVE: 4, GOAL: 5, GOALKICK: 6, KICKIN: 7, CORNER: 8, FOUL: 9, FREEKICK: 10, INDIRECT: 11, TENMETRES: 12, PENALTY: 13, HEADER: 14, VOLLEY: 15 };
  const KICK_IN = 1, CORNER = 2, CLEARANCE = 3, FREE_KICK = 4, INDIRECT_KICK = 5, TEN = 6, PENALTY = 7;
  const tr = Math.trunc, cl = (v, a, b) => v < a ? a : v > b ? b : v;
  const len = (x, y) => Math.floor(Math.sqrt(x * x + y * y));
  const team = p => p > 4 ? 1 : 0, keeps = p => p % 5 === 0;
  let X = 0, Y = 0;                       // second result of small vector helpers
  const wl = (x, y, n) => { const l = len(x, y); if (!l) { X = Y = 0; return; } X = tr(x * n / l); Y = tr(y * n / l); };
  const lim = (x, y, n) => { if (len(x, y) > n) wl(x, y, n); else { X = x; Y = y; } };
  let ALONG = 0;
  const seg2 = (px, py, ax, ay, bx, by) => {
    const dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy; let t = 0;
    if (l2 > 0) { t = (px - ax) * dx + (py - ay) * dy; t = t <= 0 ? 0 : t >= l2 ? 1024 : tr(t * 1024 / l2); }
    ALONG = t;
    const ex = px - ax - tr(dx * t / 1024), ey = py - ay - tr(dy * t / 1024);
    return ex * ex + ey * ey;
  };
  const rnd = m => { let s = m[RNG]; s ^= s << 13; s ^= s >>> 17; s ^= s << 5; m[RNG] = s; return s >>> 0; };
  const chance = (m, p) => (rnd(m) >>> 8) % 1000 < p;
  const noise = (m, r) => (rnd(m) >>> 8) % (2 * r + 1) - r;
  const HOME = [1500, 10000, 9000, 10000, 15000, 4500, 15000, 15500, 17000, 10000];
  const ZONE = [[300, 6000, 300, W - 300], [300, 24000, 300, W - 300], [300, L - 300, 300, 7000], [300, L - 300, 13000, W - 300], [16000, L - 300, 300, W - 300]];
  const zx = (x, i) => cl(x, ZONE[i][0], ZONE[i][1]), zy = (y, i) => cl(y, ZONE[i][2], ZONE[i][3]);

  function spot(m, i) {
    let x = HOME[i % 5 * 2], y = HOME[i % 5 * 2 + 1];
    if (i === m[KICK] * 5 + 4) { x = L / 2 - 400; y = MID; }
    X = i > 4 ? L - x : x; Y = i > 4 ? W - y : y;
  }
  function place(m) {
    for (let i = 0; i < 10; i++) { const o = i * 8; spot(m, i); m[o] = X; m[o + 1] = Y; m[o + 2] = m[o + 3] = 0; m[o + 4] = i > 4 ? -400 : 400; m[o + 5] = m[o + 6] = 0; }
    m[BX] = L / 2; m[BY] = MID; m[BVX] = m[BVY] = 0; m[OWN] = m[LAST] = m[OUTBY] = m[KICK] * 5 + 4;
    m[HELD] = m[SHOT] = m[PAUSE] = m[Z] = m[VZ] = m[HANDS] = m[DEAD] = m[INDIRECT] = m[K0] = m[K1] = 0; m[BARRED] = -1;
  }
  function start(seed) {
    const m = new Int32Array(SIZE);
    m[RNG] = Math.imul(seed, 2654435761 | 0) ^ 0x9E3779B9;
    if (!m[RNG]) m[RNG] = 1;
    for (let i = 0; i < 8; i++) rnd(m);
    m[START] = m[KICK] = rnd(m) >>> 31;
    place(m);
    return m;
  }
  const touched = (m, p) => { m[LAST] = m[OUTBY] = p; if (m[BARRED] !== p) { m[BARRED] = -1; m[INDIRECT] = 0; } m[K0 + 1 - team(p)] = 0; };
  const give = (m, p) => { touched(m, p); m[OWN] = p; m[BVX] = m[BVY] = m[Z] = m[VZ] = m[HANDS] = m[HELD] = m[SHOT] = 0; };
  const inArea = (x, y, def) => { if (def) { x = L - x; y = W - y; } y -= MID; y = y < -GOAL ? y + GOAL : y > GOAL ? y - GOAL : 0; return x * x + y * y <= AREA * AREA; };
  const carry = m => { const o = m[OWN] * 8; m[BX] = cl(m[o] + m[o + 4], 0, L); m[BY] = cl(m[o + 1] + m[o + 5], 0, W); };
  const SHOWN = [7, 7, 8, 6, 10, 11, 12, 13];
  function restart(m, dead, t, x, y, ev) {
    const prev = m[LAST]; m[BX] = x; m[BY] = y; m[BVX] = m[BVY] = 0; m[OWN] = m[BARRED] = -1;
    m[Z] = m[VZ] = m[HANDS] = m[HELD] = m[SHOT] = m[WAIT] = m[INDIRECT] = 0; m[DEAD] = dead; m[TAKER] = t * 5;
    if (dead === TEN || dead === PENALTY) m[TAKER] = t * 5 + 4;
    else if (dead !== CLEARANCE) { let b = Infinity; for (let i = t * 5 + 1; i < t * 5 + 5; i++) { const dx = m[i * 8] - x, dy = m[i * 8 + 1] - y, d = dx * dx + dy * dy; if (d < b) { b = d; m[TAKER] = i; } } }
    ev.push([SHOWN[dead], m[TAKER], prev]);
  }
  function foul(m, by, on, ev) {
    const bad = team(by), x = m[BX], y = m[BY]; ev.push([E.FOUL, by, on]);
    if (inArea(x, y, bad)) return restart(m, PENALTY, 1 - bad, bad ? L - AREA : AREA, MID, ev);
    if (++m[F0 + bad] <= 5) return restart(m, FREE_KICK, 1 - bad, x, y, ev);
    (bad ? L - x : x) < 10000 ? restart(m, TEN, 1 - bad, x, y, ev) : restart(m, TEN, 1 - bad, bad ? L - 10000 : 10000, MID, ev);
  }
  function kick(m, k, dx, dy, power, loft, mess, type, ev) {
    let speed = tr(1100 * power / 255);
    if (m[HANDS] && speed > 800) speed = 800;
    if (type === E.HEADER && speed > 620) speed = 620;
    wl(dx, dy, speed); let vx = X, vy = Y;
    let err = speed < 700 ? tr(speed / 18) : tr(speed / cl(m[HELD], 4, 10)); err = tr(err * mess / 100);
    vx += noise(m, err); vy += noise(m, err); m[BVX] = vx; m[BVY] = vy; m[VZ] = loft * 2;
    if (loft) m[VZ] += noise(m, 4 + tr(tr(m[VZ] / 12) * mess / 100));
    if (m[HANDS]) m[Z] = 900;
    if (m[DEAD]) { m[BARRED] = k; m[INDIRECT] = m[DEAD] === KICK_IN || m[DEAD] === CLEARANCE || m[DEAD] === INDIRECT_KICK ? 1 : 0; m[DEAD] = 0; } else touched(m, k);
    m[LAST] = m[OUTBY] = k; m[K0 + 1 - team(k)] = 0; if (keeps(k)) m[K0 + team(k)] = 1;
    m[HANDS] = 0; m[OWN] = -1; m[k * 8 + 6] = 8;
    const right = k < 5, to = right ? L - m[BX] : m[BX], f = right ? vx : -vx; m[SHOT] = 0;
    if (speed > 800 && to < L / 2 && f > 0) { const off = m[BY] + tr(vy * to / f) - MID; if (off > -2 * GOAL && off < 2 * GOAL) m[SHOT] = 1 + tr(to / 100); }
    if (type !== E.PASS) ev.push([type, k, k]);
    ev.push([power === 255 ? E.SHOT : E.PASS, k, k]);
  }
  const push = new Int32Array(20);
  function move(m, act) {
    for (let i = 0; i < 10; i++) {
      const o = i * 8, a = i * 6; if (m[o + 6] > 0) m[o + 6]--;
      let max = m[OWN] === i ? 225 : 300; max = tr(max * (1000 - tr(m[o + 7] * 50 / 100)) / 1000);
      lim(tr(act[a] * max / 127), tr(act[a + 1] * max / 127), max);
      lim(X - m[o + 2], Y - m[o + 3], 40);
      m[o + 2] += X; m[o + 3] += Y; m[o] += m[o + 2]; m[o + 1] += m[o + 3];
      const v = len(m[o + 2], m[o + 3]), e = v - 110; m[o + 7] = cl(m[o + 7] + tr(e / (e > 0 ? 25 : 14)), 0, 1000);
      if (v > 60) { wl(m[o + 2], m[o + 3], 400); m[o + 4] = X; m[o + 5] = Y; }
    }
    push.fill(0);
    for (let i = 0; i < 10; i++) for (let j = i + 1; j < 10; j++) {
      const dx = m[i * 8] - m[j * 8], dy = m[i * 8 + 1] - m[j * 8 + 1];
      if (dx > 600 || dx < -600 || dy > 600 || dy < -600) continue;
      const l = len(dx, dy);
      if (l > 0 && l < 600) { wl(dx, dy, (600 - l) >> 1); push[2 * i] += X; push[2 * i + 1] += Y; push[2 * j] -= X; push[2 * j + 1] -= Y; }
    }
    for (let i = 0; i < 10; i++) {
      const o = i * 8, t = i > 4; let x = m[o] + push[2 * i], y = m[o + 1] + push[2 * i + 1];
      if (t) { x = L - x; y = W - y; }
      if (!m[DEAD] || m[TAKER] !== i) { x = zx(x, i % 5); y = zy(y, i % 5); }
      m[o] = t ? L - x : x; m[o + 1] = t ? W - y : y;
    }
  }
  function withPlayer(m, act, ev) {
    const o = m[OWN], a = o * 6; m[HELD]++; carry(m);
    if (act[a + 4] > 0 && m[HELD] >= 5 && (act[a + 2] || act[a + 3])) return kick(m, o, act[a + 2], act[a + 3], act[a + 4], act[a + 5], 100, E.PASS, ev);
    if (keeps(o)) {
      if (m[HELD] > 80 && (o ? m[BX] > L / 2 : m[BX] < L / 2)) { let x = m[BX]; const y = m[BY]; if (inArea(x, y, team(o))) x = o ? L - 6100 : 6100; restart(m, INDIRECT_KICK, 1 - team(o), x, y, ev); }
      return;
    }
    const first = o > 4 ? 0 : 5;
    for (let i = first; i < first + 5; i++) {
      const hands = keeps(i), p = i * 8;
      if (m[p + 6] || len(m[p] - m[BX], m[p + 1] - m[BY]) > (hands ? 1800 : 1000)) continue;
      const gx = i > 4 ? L : 0, front = len(m[p] - gx, m[p + 1] - MID) < len(m[BX] - gx, m[BY] - MID);
      if (chance(m, hands ? 16 : front ? 14 : 42)) return foul(m, i, o, ev);
      if (chance(m, hands ? 150 : front ? 300 : 40)) {
        m[o * 8 + 6] = 12;
        if (!hands && chance(m, 350)) { touched(m, i); m[OWN] = -1; m[HELD] = m[SHOT] = 0; m[p + 6] = 4; m[BVX] = noise(m, 420); m[BVY] = noise(m, 420); ev.push([E.TACKLE, i, o]); return; }
        give(m, i); m[HANDS] = hands && inArea(m[BX], m[BY], team(i)) ? 1 : 0; ev.push([E.TACKLE, i, o]); return;
      }
    }
  }
  function free(m, act, ev) {
    const fx = m[BX], fy = m[BY]; let tx = fx + m[BVX], ty = fy + m[BVY];
    const speed = len(m[BVX], m[BVY]); let best = -1, bk = 0;
    for (let i = 0; i < 10; i++) {
      if (m[i * 8 + 6] || i === m[BARRED]) continue;
      const hands = keeps(i); if (m[Z] > 2150 + (hands ? 150 : 0)) continue;
      const d = Math.floor(Math.sqrt(seg2(m[i * 8], m[i * 8 + 1], fx, fy, tx, ty)));
      if (d > (hands ? 1250 : m[Z] > 1300 ? 600 : 800)) continue;
      const key = ALONG * 4 + d;
      if (best < 0 || key < bk || (key === bk && chance(m, 500))) { best = i; bk = key; }
    }
    if (best >= 0) {
      const a = best * 6, hands = keeps(best), high = m[Z] > 1300 && !hands, t = team(best);
      if (!hands && m[Z] > 500 && act[a + 4] > 0 && (act[a + 2] || act[a + 3]) && (high || act[a + 4] === 255)) {
        if (chance(m, high ? 700 : 550)) return kick(m, best, act[a + 2], act[a + 3], act[a + 4], act[a + 5], high ? 170 : 160, high ? E.HEADER : E.VOLLEY, ev);
        m[best * 8 + 6] = 5;
      } else if (!high) {
        let c = speed < 700 ? 1000 : hands ? (m[SHOT] ? cl(600 + tr(370 * (m[SHOT] - 40) / 100), 600, 970) : 720) : 350;
        if (m[Z] > 1300) c = tr(c * 80 / 100); else if (!hands && (m[Z] > 500 || m[VZ] < -150)) c = tr(c * 45 / 100);
        if (!m[SHOT] && speed > 250 && t !== team(m[LAST]) && !hands) c = tr(c * 400 / 1000);
        if (chance(m, c)) {
          const prev = m[LAST], save = m[SHOT] && hands && team(prev) !== t;
          if (hands && prev !== best && team(prev) === t && m[K0 + t]) {
            let x = m[BX], y = m[BY]; if (inArea(x, y, t)) { x = t ? L - 6100 : 6100; y = MID; }
            ev.push([E.CONTROL, best, prev]); return restart(m, INDIRECT_KICK, 1 - t, x, y, ev);
          }
          if (save && speed > 700 && chance(m, 350)) {
            touched(m, best); m[best * 8 + 6] = 8; m[SHOT] = 0; const side = m[BY] > m[best * 8 + 1] ? 1 : -1;
            const vx = tr(m[BVX] / 4) + noise(m, 200), vy = side * tr(speed * 45 / 100) + noise(m, 150); m[BVX] = vx; m[BVY] = vy; m[VZ] = 40; ev.push([E.SAVE, best, prev]); return;
          }
          give(m, best); carry(m); m[HANDS] = hands && team(prev) !== t && inArea(m[BX], m[BY], t) ? 1 : 0;
          ev.push([save ? E.SAVE : E.CONTROL, best, prev]); return;
        }
        m[best * 8 + 6] = 5;
        if (m[SHOT] && !hands && m[Z] < 1900 && t !== team(m[LAST]) && chance(m, 900)) {
          const ex = noise(m, 150), ey = noise(m, 150); m[BVX] = tr(-m[BVX] / 4) + ex; m[BVY] = tr(-m[BVY] / 4) + ey; touched(m, best); m[SHOT] = 0;
        } else if (speed >= 700) {
          const r = hands ? 130 : 60, ex = noise(m, r), ey = noise(m, r);
          m[BVX] = tr(m[BVX] * 8 / 10) + ex; m[BVY] = tr(m[BVY] * 8 / 10) + ey; m[OUTBY] = best; m[K0 + 1 - t] = 0; m[BARRED] = -1; m[INDIRECT] = 0;
        }
        tx = m[BX] + m[BVX]; ty = m[BY] + m[BVY];
      }
    }
    if (tx < 0 || tx > L) {
      const line = tx < 0 ? 0 : L, dx = tx - fx, y = fy + (dx ? tr((ty - fy) * (line - fx) / dx) : 0), hi = m[Z] + (dx ? tr(m[VZ] * (line - fx) / dx) : 0), off = y - MID, def = line ? 1 : 0;
      const counts = !m[INDIRECT] && !(m[BARRED] >= 0 && team(m[BARRED]) === def);
      if (off > -GOAL && off < GOAL && hi < 2000 && counts) {
        m[S0 + 1 - def]++; m[BX] = line; m[BY] = y; m[BVX] = m[BVY] = m[VZ] = m[SHOT] = 0; m[Z] = cl(hi, 0, 2000); m[PAUSE] = 100; m[KICK] = def; ev.push([E.GOAL, m[LAST], m[LAST]]); return;
      }
      return team(m[OUTBY]) === def ? restart(m, CORNER, 1 - def, line, off < 0 ? 0 : W, ev) : restart(m, CLEARANCE, def, line ? L - 1500 : 1500, MID, ev);
    }
    if (ty < 0 || ty > W) { const line = ty < 0 ? 0 : W, dy = ty - fy, x = fx + (dy ? tr((tx - fx) * (line - fy) / dy) : 0); return restart(m, KICK_IN, 1 - team(m[OUTBY]), cl(x, 0, L), line, ev); }
    m[BX] = tx; m[BY] = ty; m[Z] += m[VZ];
    if (m[Z] > 0) { m[VZ] -= 25; m[BVX] = tr(m[BVX] * 254 / 256); m[BVY] = tr(m[BVY] * 254 / 256); }
    else { m[Z] = 0; m[VZ] = m[VZ] < -70 ? tr(-m[VZ] * 45 / 100) : 0; m[BVX] = tr(m[BVX] * 248 / 256); m[BVY] = tr(m[BVY] * 248 / 256); }
  }
  // ---- restarts: the taker walks to the ball, the rivals keep away ----
  function mayStand(m, i, x, y) {
    const t = team(m[TAKER]), r = 1 - t; if (i === m[TAKER]) return true;
    if (m[DEAD] === CLEARANCE) return team(i) === t || !inArea(x, y, t);
    if (m[DEAD] >= TEN) { const out = r ? L - x : x, b = r ? L - m[BX] : m[BX]; if (i === r * 5) return out <= (m[DEAD] === PENALTY ? 300 : cl(b - 5000, 300, 6000)); return keeps(i) || out >= b + 5000; }
    const dx = x - m[BX], dy = y - m[BY]; return team(i) === t || keeps(i) || dx * dx + dy * dy >= 25e6;
  }
  function wayOut(m, i) {
    const t = team(m[TAKER]), r = 1 - t, g = (d, o) => d ? L - o : o, px = m[i * 8], py = m[i * 8 + 1];
    if (m[DEAD] === CLEARANCE) { X = g(t, 6900); Y = py; return; }
    if (m[DEAD] >= TEN) { if (keeps(i)) { X = g(r, 0); Y = MID; } else { X = g(r, (r ? L - m[BX] : m[BX]) + 5900); Y = py; } return; }
    wl(px - m[BX], py - m[BY], 5900); X += m[BX]; Y += m[BY];
    if (X < 300 || X > L - 300 || Y < 300 || Y > W - 300) { wl(L / 2 - m[BX], MID - m[BY], 5900); X += m[BX]; Y += m[BY]; }
  }
  function setPiece(m, act, ev) {
    const t = m[TAKER], tm = team(t), ready = m[OWN] === t, fine = []; let legal = true;
    const go = (i, x, y) => { const dx = x - m[i * 8], dy = y - m[i * 8 + 1], l = len(dx, dy); wl(dx, dy, l > 900 ? 127 : tr(l * 127 / 900)); act[i * 6] = X; act[i * 6 + 1] = Y; };
    const old = [];
    for (let i = 0; i < 10; i++) { old.push(m[i * 8], m[i * 8 + 1]); fine[i] = mayStand(m, i, m[i * 8], m[i * 8 + 1]); if (!fine[i]) { wayOut(m, i); go(i, X, Y); } }
    if (ready) act[t * 6] = act[t * 6 + 1] = 0; else go(t, m[BX], m[BY]);
    move(m, act);
    for (let i = 0; i < 10; i++) { let ok = mayStand(m, i, m[i * 8], m[i * 8 + 1]); if (fine[i] && !ok) { m[i * 8] = old[2 * i]; m[i * 8 + 1] = old[2 * i + 1]; m[i * 8 + 2] = m[i * 8 + 3] = 0; ok = true; } if (!ok) legal = false; }
    const o = t * 8;
    if (!ready) {
      if (len(m[o] - m[BX], m[o + 1] - m[BY]) > 450 && ++m[WAIT] < 160) return;
      m[OWN] = t; m[HELD] = m[WAIT] = 0; m[HANDS] = m[DEAD] === CLEARANCE ? 1 : 0; m[o + 2] = m[o + 3] = 0;
      wl((tm ? 0 : L) - m[BX], MID - m[BY], 400); m[o + 4] = X; m[o + 5] = Y; return;
    }
    m[o + 2] = m[o + 3] = 0; m[o] = m[BX] - m[o + 4]; m[o + 1] = m[BY] - m[o + 5];
    const atGoal = m[DEAD] >= TEN;
    if (legal) m[HELD]++; else if (++m[WAIT] > 160) for (let i = 0; i < 10; i++) if (!mayStand(m, i, m[i * 8], m[i * 8 + 1])) { wayOut(m, i); m[i * 8] = X; m[i * 8 + 1] = Y; }
    const a = t * 6;
    if (act[a + 4] > 0 && (act[a + 2] || act[a + 3]) && m[HELD] >= (atGoal ? 28 : 14)) return kick(m, t, act[a + 2], act[a + 3], act[a + 4], act[a + 5], 100, E.PASS, ev);
    if (m[HELD] <= 80) return;
    if (m[DEAD] === KICK_IN) restart(m, KICK_IN, 1 - tm, m[BX], m[BY], ev);
    else if (m[DEAD] === CORNER) restart(m, CLEARANCE, 1 - tm, tm ? 1500 : L - 1500, MID, ev);
    else if (m[DEAD] === CLEARANCE) restart(m, INDIRECT_KICK, 1 - tm, tm ? L - 6100 : 6100, MID, ev);
    else restart(m, INDIRECT_KICK, 1 - tm, m[BX], m[BY], ev);
  }
  const all = new Int32Array(60);
  function step(m, a, b, ev) {
    ev.length = 0; if (m[TICK] >= FULL) return;
    if (++m[TICK] === HALF) { m[F0] = m[F1] = 0; m[KICK] = 1 - m[START]; place(m); for (let i = 0; i < 10; i++) m[i * 8 + 7] = 0; return; }
    if (m[PAUSE] > 0) {
      if (m[PAUSE] <= 80) for (let i = 0; i < 10; i++) { const o = i * 8; spot(m, i); m[o + 2] = tr((X - m[o]) / m[PAUSE]); m[o + 3] = tr((Y - m[o + 1]) / m[PAUSE]); m[o] += m[o + 2]; m[o + 1] += m[o + 3]; m[o + 7] = cl(m[o + 7] - 5, 0, 1000); }
      if (--m[PAUSE] === 0) place(m); return;
    }
    for (let i = 0; i < 30; i++) { all[i] = a[i]; all[30 + i] = i % 6 > 3 ? b[i] : -b[i]; }
    if (m[DEAD]) return setPiece(m, all, ev);
    move(m, all);
    m[OWN] >= 0 ? withPlayer(m, all, ev) : free(m, all, ev);
  }
  const ORDER = [...Array(80).keys(), BX, BY, BVX, BVY, OWN, LAST, HELD, SHOT, S0, S1, TICK, PAUSE, START, KICK, RNG, Z, VZ, HANDS, DEAD, TAKER, WAIT, BARRED, INDIRECT, OUTBY, F0, F1, K0, K1];
  function hash(m) {
    let h = 2166136261 | 0;
    for (const k of ORDER) { const v = m[k]; for (let i = 0; i < 32; i += 8) h = Math.imul(h ^ (v >>> i & 255), 16777619); }
    return h >>> 0;
  }

  // ---- what a team sees: its own goal is always on the left ----
  const me = new Float64Array(20), opp = new Float64Array(10), V = { bx: 0, by: 0, bvx: 0, bvy: 0, own: -1, held: 0, z: 0, vz: 0, dead: 0, barred: -1, theirs: false };
  function look(m, t) {
    const s = t ? -1 : 1, ox = t ? L : 0, oy = t ? W : 0;
    for (let i = 0; i < 5; i++) {
      const p = (t * 5 + i) * 8, q = ((1 - t) * 5 + i) * 8;
      me[i * 4] = ox + s * m[p]; me[i * 4 + 1] = oy + s * m[p + 1]; me[i * 4 + 2] = s * m[p + 2]; me[i * 4 + 3] = s * m[p + 3];
      opp[2 * i] = ox + s * m[q]; opp[2 * i + 1] = oy + s * m[q + 1];
    }
    V.bx = ox + s * m[BX]; V.by = oy + s * m[BY]; V.bvx = s * m[BVX]; V.bvy = s * m[BVY];
    const o = m[DEAD] ? m[TAKER] : m[OWN]; V.own = o < 0 ? -1 : (o + t * 5) % 10; V.held = m[HELD]; V.z = m[Z]; V.vz = m[VZ]; V.dead = m[DEAD];
    V.barred = m[BARRED] >= 0 && team(m[BARRED]) === t ? m[BARRED] % 5 : -1; V.theirs = team(m[DEAD] ? m[TAKER] : m[LAST]) !== t;
  }
  const D = (x, y, u, v) => len(x - u, y - v), d2 = (x, y, u, v) => (x - u) * (x - u) + (y - v) * (y - v);
  const sig = (v, f) => cl(tr(v * 1024 / f), -1024, 1024);
  function lane(ax, ay, bx, by, skip) { let b = Infinity; for (let i = skip ? 1 : 0; i < 5; i++) { const d = seg2(opp[2 * i], opp[2 * i + 1], ax, ay, bx, by); if (d < b) b = d; } return Math.floor(Math.sqrt(b)); }
  let WHO = 0;
  function near(x, y) { let b = Infinity; for (let i = 0; i < 5; i++) { const d = d2(opp[2 * i], opp[2 * i + 1], x, y); if (d < b) { b = d; WHO = i; } } return Math.floor(Math.sqrt(b)); }
  const runTo = (a, o, x, y, u, v) => { const dx = u - x, dy = v - y, l = len(dx, dy); wl(dx, dy, l > 900 ? 127 : tr(l * 127 / 900)); a[o] = X; a[o + 1] = Y; };
  const jog = (a, i) => { const far = D(me[i * 4], me[i * 4 + 1], V.bx, V.by); if (far < 6000) return; const e = far > 14000 ? 40 : far > 10000 ? 55 : 75; a[i * 6] = tr(a[i * 6] * e / 100); a[i * 6 + 1] = tr(a[i * 6 + 1] * e / 100); };
  const kickTo = (a, o, x, y, u, v, p) => { wl(u - x, v - y, 127); a[o + 2] = X; a[o + 3] = Y; a[o + 4] = cl(p, 1, 255); };
  const lobTo = (a, o, x, y, u, v) => { kickTo(a, o, x, y, u, v, cl(tr(tr(tr(D(x, y, u, v) * 106 / 100) / 26) * 255 / 1100), 1, 250)); a[o + 5] = 162; };
  const shootAt = (a, o, u, v, high) => { kickTo(a, o, V.bx, V.by, u, v, 255); if (high) { const t = tr(D(V.bx, V.by, u, v) / 1100) + 1; a[o + 5] = cl(tr((tr(1400 / t) + tr(25 * t / 2)) / 2), 1, 255); } };
  const passP = (x, y) => cl(tr((tr(D(V.bx, V.by, x, y) / 32) + 260) * 255 / 1100), 1, 250);
  const mustShoot = () => V.dead >= TEN, mayShoot = () => V.dead !== KICK_IN && V.dead !== CLEARANCE && V.dead !== INDIRECT_KICK;
  function freest(from) {
    let bx = L / 2, by = MID, room = -1;
    for (let i = 1; i < 5; i++) { const x = me[i * 4], y = me[i * 4 + 1], d = D(V.bx, V.by, x, y); if (i === from || d < 2500) continue; const r = near(x, y) - (d > 16000 ? d - 16000 : 0); if (r > room) { room = r; bx = x + me[i * 4 + 2] * 12; by = y + me[i * 4 + 3] * 12; } }
    return [cl(bx, 800, L - 800), cl(by, 800, W - 800)];
  }
  function inTheAir(a) {
    if (V.own >= 0 || V.dead || V.z + V.vz < 500) return;
    const x = V.bx + V.bvx, y = V.by + V.bvy;
    for (let i = 1; i < 5; i++) {
      if (i === V.barred || d2(me[i * 4], me[i * 4 + 1], x, y) > 3240000) continue;
      if (D(x, y, L, MID) < 9000) { kickTo(a, i * 6, x, y, L, MID + (opp[1] > MID ? -1 : 1) * 1000, 255); continue; }
      if (V.z < 1100 && V.vz <= 0) continue;
      let bx = L, by = y, room = -1;
      for (let j = 1; j < 5; j++) { const u = me[j * 4], v = me[j * 4 + 1], far = D(x, y, u, v); if (j === i || far < 2500 || far > 11000 || u < x - 6000) continue; const s = near(u, v) + tr((u - x) / 4); if (s > room) { room = s; bx = u; by = v; } }
      kickTo(a, i * 6, x, y, bx, by, 130); a[i * 6 + 5] = 20;
    }
  }

  // ---- the neural network: 12 hidden signals + direct connections ----
  const IN = new Float64Array(18), HID = new Float64Array(12), BRAIN = 492;
  function score(w, o, n) {
    let out = 0;
    for (let h = 0; h < 12; h++) { let s = 0; for (let i = 0; i < n; i++) s += w[o++] * IN[i]; s = cl(tr(s / 256), -1024, 1024); HID[h] = s; out += s * w[o++]; }
    for (let i = 0; i < n; i++) out += w[o++] * IN[i];
    return out;
  }
  const inx = x => cl(x, 500, L - 500), iny = y => cl(y, 500, W - 500);
  const CX = [1000, 707, 0, -707, -1000, -707, 0, 707], CY = [0, 707, 1000, 707, 0, -707, -1000, -707];
  function ballScore(w, i, kind, x, y) {           // kind: 0 shoot, 1 pass, 2 run, 3 lob, 4 high shot
    const type = kind === 3 ? 1 : kind === 4 ? 0 : kind, rush = sig(cl(10 - V.held, 0, 12), 12), ab = Math.abs, far = D(V.bx, V.by, x, y);
    IN[0] = 1024; IN[1] = type === 0 ? 1024 : 0; IN[2] = type === 1 ? 1024 : 0; IN[3] = i === 0 ? 1024 : 0;
    IN[4] = sig(x - V.bx, 20000); IN[5] = sig(x, L); IN[6] = sig(ab(y - MID), MID);
    IN[7] = sig(kind === 3 ? lane(x, y, x, y, false) : lane(V.bx, V.by, x, y, type === 0), 4000); IN[8] = sig(near(x, y), 6000); IN[9] = sig(near(me[i * 4], me[i * 4 + 1]), 4000);
    IN[10] = sig(far, 20000); IN[11] = sig(D(V.bx, V.by, L, MID), 20000);
    IN[12] = type === 0 ? sig(ab(opp[1] - y), 3000) : 0; IN[13] = sig(D(x, y, L, MID), 20000);
    IN[14] = type === 0 ? rush : 0; IN[15] = kind === 1 && tr(far / 32) + 260 >= 700 ? rush : 0; IN[16] = kind === 3 ? 1024 : 0; IN[17] = kind === 4 ? 1024 : 0;
    return score(w, 0, 18);
  }
  function withBall(w, i, a, log) {
    let best = -Infinity; const o = i * 6, mx = me[i * 4], my = me[i * 4 + 1];
    const tryIt = (type, x, y, act, to) => {
      const s = ballScore(w, i, type, x, y);
      if (log) log.push({ type, x, y, s, to, in: Array.from(IN), hid: Array.from(HID) });
      if (s > best) { best = s; a.fill(0, o, o + 6); act && act(); }
    };
    const shots = () => { for (const s of [-1, 1]) { if (D(V.bx, V.by, L, MID) >= 16000) return; const y = MID + s * 1100; tryIt(0, L, y, () => shootAt(a, o, L, y, false), s); tryIt(4, L, y, () => shootAt(a, o, L, y, true), s); } };
    if (i === 0) { if (V.held < 20) tryIt(2, mx, my); }
    else if (V.dead) { if (V.held < 14) return; if (mustShoot()) return coachBall(ATTACKING.coach, i, a); if (mayShoot()) shots(); }
    else {
      for (let k = 0; k < 8; k++) { const x = zx(inx(mx + CX[k] * 3), i), y = zy(iny(my + CY[k] * 3), i); tryIt(2, x, y, () => runTo(a, o, mx, my, x, y), k); }
      shots();
    }
    for (let j = 1; j < 5; j++) if (j !== i) {
      const x = inx(me[j * 4] + me[j * 4 + 2] * 8), y = iny(me[j * 4 + 1] + me[j * 4 + 3] * 8), far = D(V.bx, V.by, x, y);
      tryIt(1, x, y, () => kickTo(a, o, V.bx, V.by, x, y, passP(x, y)), j);
      if (far > 5000 && far < 22000) tryIt(3, x, y, () => lobTo(a, o, V.bx, V.by, x, y), j);
    }
  }
  function withoutBall(w, i, gx, gy, a) {
    const x0 = me[i * 4], y0 = me[i * 4 + 1], vx = me[i * 4 + 2], vy = me[i * 4 + 3], o = i * 6; let closer = 0;
    const mine = d2(x0, y0, gx, gy);
    for (let j = 1; j < 5; j++) if (j !== i && d2(me[j * 4], me[j * 4 + 1], gx, gy) < mine) closer++;
    const ours = V.own >= 0 && V.own < 5, theirs = V.own >= 5; let best = -Infinity;
    for (let k = 0; k < 10; k++) {
      let x = x0, y = y0;
      if (k < 8) { x = inx(x0 + CX[k] * 3); y = iny(y0 + CY[k] * 3); } else if (k === 9) { x = gx; y = gy; }
      x = zx(x, i); y = zy(y, i);
      let mate = Infinity;
      for (let j = 1; j < 5; j++) if (j !== i) { const d = d2(me[j * 4], me[j * 4 + 1], x, y); if (d < mate) mate = d; }
      IN[0] = 1024; IN[1] = ours ? 1024 : 0; IN[2] = theirs ? 1024 : 0; IN[3] = k === 9 ? 1024 : 0;
      IN[4] = k === 9 && closer === 0 ? 1024 : 0; IN[5] = k === 9 && closer === 1 ? 1024 : 0; IN[6] = sig(closer, 3);
      IN[7] = sig(x, L); IN[8] = sig(Math.abs(y - MID), MID); IN[9] = sig(x - V.bx, 20000); IN[10] = sig(D(x, y, gx, gy), 20000);
      IN[11] = sig(Math.floor(Math.sqrt(mate)), 10000); IN[12] = sig(near(x, y), 8000); IN[13] = sig(lane(V.bx, V.by, x, y, false), 4000);
      IN[14] = sig(Math.floor(Math.sqrt(seg2(x, y, V.bx, V.by, 0, MID))), 10000); IN[15] = sig(D(x, y, 0, MID), 20000); IN[16] = sig(D(x, y, L, MID), 20000);
      IN[17] = tr(cl(tr(((x - x0) * vx + (y - y0) * vy) / 1000), -900, 900) * 1024 / 900);
      const s = score(w, 246, 18);
      if (s > best) { best = s; a.fill(0, o, o + 6); runTo(a, o, x0, y0, x, y); if (k < 8) jog(a, i); }
    }
  }
  function keeper(a) {
    const mx = me[0], my = me[1], away = D(V.bx, V.by, 0, MID); wl(V.bx, V.by - MID, V.own >= 5 && away < 10000 ? cl(away - 1500, 800, 3000) : 1500); let tx = cl(X, 400, 3000), ty = MID + Y;
    if (V.own < 0) {
      if (V.bvx < -200 && V.bx > mx) { const t = tr((V.bx - mx) / -V.bvx); tx = mx; ty = cl(V.by + V.bvy * cl(t, 0, 60), MID - 1800, MID + 1800); }
      else if (V.bx < 5500 && ((!V.bvx && !V.bvy) || D(mx, my, V.bx, V.by) < near(V.bx, V.by))) { tx = V.bx; ty = V.by; }
    }
    runTo(a, 0, mx, my, tx, ty);
  }
  function getBack(count, presser, busy, a) {
    const marked = [0, 0, 0, 0, 0];
    for (let job = 0; job < count; job++) {
      let x, y;
      if (!job) { wl(-V.bx, MID - V.by, cl(tr(D(V.bx, V.by, 0, MID) / 2), 1500, 4000)); x = V.bx + X; y = V.by + Y; }
      else {
        let who = 0, danger = Infinity;
        for (let o = 1; o < 5; o++) { if (marked[o] || V.own === 5 + o) continue; const d = D(opp[2 * o], opp[2 * o + 1], 0, MID); if (d < danger) { danger = d; who = o; } }
        marked[who] = 1; wl(-opp[2 * who], MID - opp[2 * who + 1], 1200); x = opp[2 * who] + X; y = opp[2 * who + 1] + Y; x = Math.min(x, cl(V.bx - 3000, 3500, 14000));
      }
      x = Math.max(x, 3500); let best = 0, bd = Infinity;
      for (let i = 1; i < 5; i++) { if (busy[i] || i === presser) continue; const u = zx(x, i), v = zy(y, i), d = D(me[i * 4], me[i * 4 + 1], u, v) + 4 * D(u, v, x, y); if (d < bd) { bd = d; best = i; } }
      if (!best) return;
      busy[best] = 1; runTo(a, best * 6, me[best * 4], me[best * 4 + 1], zx(x, best), zy(y, best)); if (me[best * 4] < V.bx) jog(a, best);
    }
  }
  // mind: an array of 492 weights and then how many get back to defend, or {coach: {...}}
  function think(m, t, w, log) {
    look(m, t); const a = new Int16Array(30);
    if (w.coach) { coachThink(w.coach, a); inTheAir(a); return a; }
    const gx = inx(V.bx + V.bvx * 6), gy = iny(V.by + V.bvy * 6), busy = [0, 0, 0, 0, 0]; let presser = 0;
    if (V.own < 0 || V.own >= 5) { let b = Infinity; for (let i = 1; i < 5; i++) { if (i === V.barred) continue; const u = zx(gx, i), v = zy(gy, i), d = D(me[i * 4], me[i * 4 + 1], gx, gy) + 4 * D(u, v, gx, gy); if (d < b) { b = d; presser = i; } } }
    if (V.theirs && V.own !== 0) getBack(w[BRAIN], presser, busy, a);
    for (let i = 0; i < 5; i++) {
      if (busy[i]) continue;
      if (V.own === i) withBall(w, i, a, log); else if (i === 0) keeper(a);
      else if (i === presser) runTo(a, i * 6, me[i * 4], me[i * 4 + 1], zx(gx, i), zy(gy, i)); else withoutBall(w, i, gx, gy, a);
    }
    inTheAir(a); return a;
  }

  // ---- the hand-written coaches (core/bot.h) ----
  const ATTACKING = { coach: { press: 2, range: 13000, pressure: 2600, fwd: 70, line: 2000 } };
  const PATIENT = { coach: { press: 2, range: 11000, pressure: 3600, fwd: 40, line: 3000 } };
  const SHAPE = [0, 0, 11000, 10000, 20000, 3500, 20000, 16500, 28000, 10000];
  function tryPass(s, from, min, a) {
    let bs = -99999, bx = 0, by = 0;
    for (let i = 1; i < 5; i++) if (i !== from) {
      const x = inx(me[i * 4] + me[i * 4 + 2] * 8), y = iny(me[i * 4 + 1] + me[i * 4 + 3] * 8), d = D(V.bx, V.by, x, y);
      if (d < 3000 || d > 22000) continue; const sp = lane(V.bx, V.by, x, y, false); if (sp < min) continue;
      const sc = cl(sp, 0, 4000) + tr((x - V.bx) * s.fwd / 100); if (sc > bs) { bs = sc; bx = x; by = y; }
    }
    if (bs === -99999) return false;
    kickTo(a, from * 6, V.bx, V.by, bx, by, passP(bx, by)); return true;
  }
  function coachBall(s, i, a) {
    const x = me[i * 4], y = me[i * 4 + 1], o = i * 6, side = opp[1] > MID ? -1 : 1;
    if (i === 0) { if (tryPass(s, 0, 1800, a)) return; runTo(a, 0, x, y, 3000, MID); if (V.held > 40) lobTo(a, 0, V.bx, V.by, ...freest(0)); return; }
    if (mustShoot()) return shootAt(a, o, L, MID + side * 1150, V.by & 1);
    const gd = D(V.bx, V.by, L, MID);
    if (gd < s.range && mayShoot()) { const cy = MID + side * 1100; if (gd < 6000 || lane(V.bx, V.by, L, cy, true) > 800) { kickTo(a, o, V.bx, V.by, L, cy, 255); return; } }
    if (V.dead) { if (V.held < 14) return; if (!tryPass(s, i, 900, a)) lobTo(a, o, V.bx, V.by, ...freest(i)); return; }
    const n = near(x, y), who = WHO; if (n < s.pressure && tryPass(s, i, 1200, a)) return;
    wl(L - x, MID - y, 1000); let dx = X, dy = Y;
    if (n < 3000) { wl(x - opp[2 * who], y - opp[2 * who + 1], (3000 - n) >> 1); dx += X; dy += Y; }
    wl(dx, dy, 3000); runTo(a, o, x, y, x + X, y + Y);
  }
  function coachThink(s, a) {
    const mine = V.own >= 0 && V.own < 5; V.own === 0 ? coachBall(s, 0, a) : keeper(a);
    const gx = cl(V.bx + V.bvx * 6, 0, L), gy = cl(V.by + V.bvy * 6, 0, W), ch = [0, 0, 0, 0, 0], to = i => D(me[i * 4], me[i * 4 + 1], gx, gy);
    if (!mine) for (let n = 0; n < s.press; n++) { if (n > 0 && V.bx > 24000) break; let b = -1; for (let i = 1; i < 5; i++) if (!ch[i] && i !== V.barred && (b < 0 || to(i) < to(b))) b = i; ch[b] = 1; }
    for (let i = 1; i < 5; i++) {
      const x = me[i * 4], y = me[i * 4 + 1], o = i * 6;
      if (V.own === i) { coachBall(s, i, a); continue; }
      if (ch[i]) { runTo(a, o, x, y, gx, gy); continue; }
      let sx = SHAPE[2 * i] + tr((V.bx - L / 2) / 2) + s.line + (mine ? 4000 : -4000), sy = SHAPE[2 * i + 1] + tr((V.by - MID) / (mine ? 8 : 4));
      if (mine) {
        let bx = sx, by = sy, bs = -1;
        for (const [tx, ty] of [[0, 0], [3000, 0], [-3000, 0], [0, 3000], [0, -3000]]) {
          const cx = cl(sx + tx, 2000, L - 2500), cy = cl(sy + ty, 1500, W - 1500), sp = cl(lane(V.bx, V.by, cx, cy, false), 0, 3500) - tr(D(x, y, cx, cy) / 8);
          if (sp > bs) { bs = sp; bx = cx; by = cy; }
        }
        sx = bx; sy = by;
      } else if (near(sx, sy) < 6000) {
        const w = WHO; wl(-opp[2 * w], MID - opp[2 * w + 1], 1500); sx = tr((sx + opp[2 * w] + X) / 2); sy = tr((sy * 2 + opp[2 * w + 1] + Y) / 3);
      }
      runTo(a, o, x, y, cl(sx, 2000, L - 2000), cl(sy, 1000, W - 1000)); jog(a, i);
    }
  }
  // A game ready to run: decisions take effect one turn later, as on the chips.
  class Game {
    constructor(seed, a, b) { this.m = start(seed); this.minds = [a, b]; this.now = [new Int16Array(30), new Int16Array(30)]; this.next = [new Int16Array(30), new Int16Array(30)]; this.ev = []; }
    tick() {
      const m = this.m;
      if (m[TICK] % 2 === 0) { this.now = this.next; this.next = [think(m, 0, this.minds[0]), think(m, 1, this.minds[1])]; }
      step(m, this.now[0], this.now[1], this.ev); return this.ev;
    }
    get over() { return this.m[TICK] >= FULL; }
  }
  // Half a match, scored like the on-chip learner: goals x 100 plus a little territory.
  function half(w, rival, side, seed) {
    const g = new Game(seed, side ? rival : w, side ? w : rival), m = g.m; let ter = 0;
    while (m[TICK] < HALF - 1) { g.tick(); ter += tr((side ? L / 2 - m[BX] : m[BX] - L / 2) / 1000); }
    return 100 * (m[S0 + side] - m[S1 - side]) + tr(ter / 1600);
  }
  return { L, W, SIZE, BRAIN, E, BX, BY, BVX, BVY, OWN, LAST, HELD, SHOT, S0, S1, TICK, PAUSE, KICK, Z, VZ, HANDS, DEAD, TAKER, F0, F1, BARRED, RNG, FULL, HALF, start, step, hash, think, Game, half, ATTACKING, PATIENT, rnd, kick, free };
})();
