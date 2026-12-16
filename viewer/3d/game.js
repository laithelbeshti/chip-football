// Chip Football 3D: turns a match (positions 10 times a second, plus events)
// into players that run, pass, shoot, slide and dive.
//
// Nothing here decides anything. Every move on screen comes from something that
// happened in the match. An event is known a moment before it is shown, so a
// player can swing his leg back before the kick. Live matches are shown a
// little over a second late for the same reason.
"use strict";
(() => {
  const $ = id => document.getElementById(id);
  const { smooth, clamp, ANKLE } = Body;
  const V = THREE.Vector3, TAU = 2 * Math.PI;
  const LIVE = !!window.LIVE, DELAY = 26, R_BALL = 0.105;
  const R = LIVE ? { names: ["C3 United", "Sporting C6"], tps: 20, tpf: 2, ticks: 4800, frames: [], events: [] } : window.REPLAY;
  if (!R) { $("say").textContent = "No match found. Run: make play3d"; return; }
  const COLORS = ["#ffb02e", "#58c4ff"];
  const ROLE = ["the keeper", "the defender", "the left winger", "the right winger", "the striker"];
  const team = p => p < 5 ? 0 : 1, keeper = p => p % 5 === 0;
  const F = R.frames;
  const last = LIVE ? R.ticks : (F.length - 1) * R.tpf;
  const ask = new URLSearchParams(location.hash.slice(1));  // #t=900&pause&cam=1, for tests

  // ---------- where things are, at any moment (metres)
  const wx = v => v / 100 - 20, wz = v => v / 100 - 10;
  const at = i => F[clamp(i, 0, F.length - 1)];
  const gap = (a, b, n) => Math.hypot(a[n] - b[n], a[n + 1] - b[n + 1]);
  // A smooth curve through the frames. Nobody slides across when they are put
  // back for the second half.
  function place(p, tick, out = {}) {
    const f = clamp(tick / R.tpf, 0, F.length - 1), i = Math.floor(f), u = f - i, n = p * 2;
    const b = at(i), c = at(i + 1);
    if (gap(b, c, n) > 200) { out.x = wx(b[n]); out.z = wz(b[n + 1]); return out; }
    let a = at(i - 1), d = at(i + 2);
    if (gap(a, b, n) > 200) a = b;
    if (gap(c, d, n) > 200) d = c;
    const s = k => 0.5 * (2 * b[k] + (c[k] - a[k]) * u + (2 * a[k] - 5 * b[k] + 4 * c[k] - d[k]) * u * u + (3 * b[k] - a[k] - 3 * c[k] + d[k]) * u * u * u);
    out.x = wx(s(n)); out.z = wz(s(n + 1));
    return out;
  }
  function speedOf(p, tick) {
    const a = place(p, tick - 3), b = place(p, tick + 3), dt = (Math.min(tick + 3, (F.length - 1) * R.tpf) - Math.max(0, tick - 3)) / R.tps;
    const x = b.x - a.x, z = b.z - a.z;
    return Math.hypot(x, z) > 2.6 || dt <= 0 ? { x: 0, z: 0, v: 0 } : { x: x / dt, z: z / dt, v: Math.hypot(x, z) / dt };
  }
  function ballOnFloor(tick) {
    const f = clamp(tick / R.tpf, 0, F.length - 1), i = Math.floor(f), b = at(i), c = at(i + 1);
    const k = gap(b, c, 20) > 400 ? 0 : f - i;
    return { x: wx(b[20] + (c[20] - b[20]) * k), z: wz(b[21] + (c[21] - b[21]) * k) };
  }
  // Where the ball was going just before somebody took it at tick t. (The match
  // moves it to his feet in the same instant.)
  function arriving(t, tick = t - 0.5) {
    const i = Math.max(1, Math.ceil(t / R.tpf) - 1), a = at(i - 1), b = at(i), k = gap(a, b, 20) > 400 ? 0 : tick / R.tpf - i;
    return { x: wx(b[20] + (b[20] - a[20]) * k), z: wz(b[21] + (b[21] - a[21]) * k) };
  }
  const ownerAt = tick => at(Math.floor(tick / R.tpf))[22];

  // Steps taken so far, added up frame by frame.
  const steps = Array.from({ length: 10 }, (_, p) => [p * 0.37]);
  function stepsAt(p, tick) {
    const s = steps[p], f = clamp(tick / R.tpf, 0, F.length - 1), i = Math.floor(f);
    while (s.length < i + 2) { const v = speedOf(p, (s.length - 0.5) * R.tpf).v; s.push(s[s.length - 1] + v * R.tpf / R.tps / Body.cycle(v)); }
    return s[i] + (s[i + 1] - s[i]) * (f - i);
  }

  // ---------- from events to moves
  let moves, flights, holds, goals;
  const dice = n => { const s = Math.sin(n * 127.1 + (R.seed || 1) % 1000) * 43758.5453; return s - Math.floor(s); };
  const scorerOf = i => R.goalTeam[i];
  function compile() {
    moves = Array.from({ length: 10 }, () => []); flights = []; holds = []; goals = []; R.goalTeam = [];
    const E = R.events;
    let score = R.startScore || [0, 0];
    const hasBall = [];  // keepers: is it in his hands?
    E.forEach((e, i) => {
      const nextKick = E.slice(i + 1, i + 8).find(n => n.p === e.p && (n.k === "pass" || n.k === "shot"));
      const free = nextKick ? (nextKick.t - e.t) / R.tps : 9, after = E[i + 1];
      const add = (p, k, more) => { const m = { k, t: e.t, free, ...more }; moves[p].push(m); return m; };
      const inHand = () => { const f = F[Math.ceil(e.t / R.tpf)]; return !f || f.length < 24 || !!f[24]; };
      const caught = () => { if (!inHand()) return; hasBall[e.p] = true; holds.push({ p: e.p, from: e.t, to: after ? after.t : 1e9, thrown: !!after && after.p === e.p && (after.k === "pass" || after.k === "shot") }); };
      const air = E[i - 1] && E[i - 1].t === e.t && E[i - 1].p === e.p ? E[i - 1].k : "";
      if (e.k === "header") add(e.p, "header");
      else if (e.k === "volley") add(e.p, "kick", { hard: true });
      else if ((e.k === "pass" || e.k === "shot") && (air === "header" || air === "volley")) hasBall[e.p] = false;
      else if (e.k === "foul") { const m = { k: "tackle", t: e.t, free: 9, by: e.p, rough: true }; moves[e.p].push(m); moves[e.o].push({ k: "fall", t: e.t, free: 9 }); }
      else if (e.k === "pass" || e.k === "shot") {
        if (hasBall[e.p]) { add(e.p, "throw"); flights.push({ k: "throw", t: e.t }); }
        else {
          add(e.p, "kick", { hard: e.k === "shot" });
          if (e.k === "shot") {
            const end = after && after.t - e.t < 40 ? after : null, big = end && ["goal", "save", "goalkick"].includes(end.k);
            flights.push({ k: "shot", t: e.t, to: end ? end.t : e.t + 16, high: big ? 0.1 + 1.45 * dice(e.t) ** 1.4 : 0.12, rise: !!big });
          }
        }
        hasBall[e.p] = false;
      } else if (e.k === "save") { add(e.p, "dive"); caught(); }
      else if (e.k === "control") {
        // By the rules a keeper may not pick up a pass from a teammate.
        if (keeper(e.p) && (team(e.o) !== team(e.p) || e.o === e.p)) { add(e.p, "catch"); caught(); }
        else if (e.p !== e.o || free > 0.5) add(e.p, "trap");
      } else if (e.k === "tackle") {
        if (keeper(e.p)) { add(e.p, "smother"); caught(); add(e.o, "stumble"); }
        else { const m = add(e.p, "tackle", { by: e.p }); moves[e.o].push({ k: "stumble", t: e.t, by: m }); }
      } else if (e.k === "goal") {
        const t = e.s[0] > score[0] ? 0 : 1;
        goals.push(e); R.goalTeam.push(t);
        for (let p = 0; p < 10; p++) moves[p].push({ k: team(p) !== t ? "sad" : p === e.p ? "joy" : "cheer", t: e.t, free: 9 });
        moves[(1 - t) * 5].push({ k: "beaten", t: e.t, free: 9 });
      } else if (e.k === "goalkick") {  // the keeper picks it up and throws it
        const go = E.slice(i + 1).find(n => n.p === e.p && (n.k === "pass" || n.k === "shot"));
        hasBall[e.p] = true; holds.push({ p: e.p, from: e.t, to: go ? go.t : 1e9, waits: true });
      }
      score = e.s;
    });
    for (const list of moves) list.sort((a, b) => a.t - b.t);
  }

  // ---------- the scene
  const cv = $("view");
  const gl = new THREE.WebGLRenderer({ canvas: cv, antialias: true });
  gl.setPixelRatio(Math.min(devicePixelRatio, 2));
  gl.shadowMap.enabled = true; gl.shadowMap.type = THREE.PCFSoftShadowMap;
  gl.toneMapping = THREE.ACESFilmicToneMapping; gl.toneMappingExposure = 1.05;
  const scene = new THREE.Scene(), camera = new THREE.PerspectiveCamera(50, 1, 0.1, 140);
  const hall = Hall.build(scene, R.names, COLORS);

  const SKIN = ["#e8b48c", "#8a5a38", "#c98d5f", "#f0c6a2", "#5f3c25", "#d39c6e", "#f2ccad", "#7a4c2e", "#b97d50", "#ecbc95"];
  const HAIR = ["#2a1a10", "#100c0a", "#17100c", "#8a5a2a", "#0d0a09", "#3b2415", "#c79a52", "#0f0b0a", "#1d130d", "#5a371c"];
  const STYLE = ["short", "afro", "flat", "bun", "flat", "short", "short", "bald", "flat", "bun"];
  const players = SKIN.map((skin, p) => {
    const c3 = !team(p), k = keeper(p);
    const b = Body.build({
      skin, hair: HAIR[p], style: STYLE[p], beard: p % 4 === 1, number: p % 5 + 1,
      shirt: k ? (c3 ? "#2f9e5b" : "#e0457b") : COLORS[team(p)], trim: k ? "#f4f6f2" : c3 ? "#1b1410" : "#f7fbff",
      shorts: k ? "#1a2026" : c3 ? "#1b1a1e" : "#12324e", socks: k ? (c3 ? "#2f9e5b" : "#e0457b") : c3 ? "#ffb02e" : "#12324e",
      boots: ["#f5f5f0", "#e84a3a", "#2b2f36", "#b7f04a", "#3fa0ff"][(p * 3) % 5], gloves: k ? "#f1f4ee" : null, ink: k ? "#f4f6f2" : c3 ? "#1b1410" : "#0d2438",
    });
    b.root.scale.setScalar(0.97 + dice(p) * 0.07);
    scene.add(b.root);
    return { ...b, yaw: c3 ? Math.PI / 2 : -Math.PI / 2, bank: 0, lean: 0 };
  });

  function ballTexture() {
    const c = document.createElement("canvas"); c.width = 512; c.height = 256;
    const g = c.getContext("2d"), p = new V();
    const img = g.createImageData(512, 256), spots = new THREE.IcosahedronGeometry(1, 0).attributes.position, s = [];
    for (let i = 0; i < spots.count; i++) { p.fromBufferAttribute(spots, i).normalize(); if (!s.some(q => q.distanceTo(p) < 0.1)) s.push(p.clone()); }
    for (let y = 0; y < 256; y++) for (let x = 0; x < 512; x++) {
      const a = x / 512 * TAU, b = y / 256 * Math.PI;
      p.set(-Math.cos(a) * Math.sin(b), Math.cos(b), Math.sin(a) * Math.sin(b));
      const near = s.map(q => q.angleTo(p)).sort((m, n) => m - n), i = (y * 512 + x) * 4;
      const color = near[0] < 0.33 ? [24, 44, 62] : near[1] - near[0] < 0.035 ? [150, 160, 168] : [250, 250, 246];
      img.data.set([...color, 255], i);
    }
    g.putImageData(img, 0, 0);
    const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace; return t;
  }
  const ball = new THREE.Mesh(new THREE.SphereGeometry(R_BALL, 24, 18), new THREE.MeshStandardMaterial({ map: ballTexture(), roughness: 0.45 }));
  ball.castShadow = true; scene.add(ball);
  const ring = new THREE.Mesh(new THREE.RingGeometry(0.4, 0.48, 40), new THREE.MeshBasicMaterial({ color: "#fff", transparent: true, opacity: 0.8, depthWrite: false }));
  ring.rotation.x = -Math.PI / 2; ring.position.y = 0.012; scene.add(ring);

  // ---------- the ball
  const shown = { x: 0, y: R_BALL, z: 0 };
  let left = null;  // where the ball last was in a keeper's hands
  const inHands = tick => holds.find(h => tick >= h.from && tick < h.to && (!h.waits || ownerAt(tick) === h.p));
  const goalNow = tick => goals.find(g => tick >= g.t && tick < g.t + 101);
  function ballAt(tick) {
    const soon = holds.find(h => tick < h.from && tick > h.from - 2 && ownerAt(tick) < 0);
    const b = soon ? arriving(soon.from, tick) : ballOnFloor(tick), o = { x: b.x, y: R_BALL, z: b.z };
    const g = goalNow(tick);
    if (g) {  // into the net, then down
      const s = (tick - g.t) / R.tps, w = wx(F[Math.min(F.length - 1, Math.ceil(g.t / R.tpf))][20]) < 0 ? -1 : 1, h = heightAt(g.t - 0.01);
      const before = ballOnFloor(g.t - 2), line = ballOnFloor(g.t + 2);
      const slope = clamp((line.z - before.z) / Math.max(0.1, Math.abs(line.x - before.x)), -1.2, 1.2), deep = 0.85 * smooth(-0.1, 0.16, s) - 0.25 * smooth(0.2, 0.8, s);
      o.x = w * (20 + deep); o.z = clamp(line.z + slope * Math.min(deep, 0.5), -1.4, 1.4);
      const drop = h - 4.9 * Math.max(0, s - 0.08) ** 2;
      const land = 0.08 + Math.sqrt(Math.max(0, h - R_BALL) / 4.9), late = s - land;
      o.y = late < 0 ? Math.max(R_BALL, drop) : R_BALL + 0.16 * h * Math.abs(Math.sin(late * 7)) * Math.exp(-late * 4);
      return o;
    }
    o.y = heightAt(tick);
    return o;
  }
  function heightAt(tick) {
    if (F.length && F[0].length > 23) {  // since season 5 the match itself knows
      const f = clamp(tick / R.tpf, 0, F.length - 1), i = Math.floor(f), a = at(i), b = at(i + 1);
      if (a[22] >= 0 && a[24]) return R_BALL + 0.9;
      return R_BALL + (a[23] + ((gap(a, b, 20) > 400 ? a[23] : b[23]) - a[23]) * (f - i)) / 100;
    }
    for (let i = flights.length - 1; i >= 0; i--) {
      const f = flights[i];
      if (tick < f.t || tick - f.t > 60) { if (tick - f.t > 60) break; continue; }
      const s = (tick - f.t) / R.tps;
      if (f.k === "throw") return R_BALL + Math.max(0, 0.5 - 4.9 * s * s);
      const len = Math.max(0.05, (f.to - f.t) / R.tps), u = s / len;
      if (u <= 1) return R_BALL + f.high * (f.rise ? Math.sin(u * 1.75) / Math.sin(1.75) : Math.sin(u * Math.PI));
      return R_BALL;
    }
    return R_BALL;
  }

  // ---------- one player, one moment
  const angle = a => { a = (a + Math.PI) % TAU; return (a < 0 ? a + TAU : a) - Math.PI; };
  // World to body: the body stands at (x, z) and looks along yaw.
  const local = (w, me, yaw, y = w.y || 0) => { const dx = w.x - me.x, dz = w.z - me.z, c = Math.cos(yaw), s = Math.sin(yaw); return new V(dx * c - dz * s, y, dx * s + dz * c); };
  const bump = (t, a, b, c, d) => smooth(a, b, t) * (1 - smooth(c, d, t));

  // Things about a move that need the frames around it. Worked out when it starts.
  function study(m, p) {
    if (m.ready) return m;
    m.ready = true;
    const t = m.t, me = place(p, t);
    m.me = me;
    const b = ["dive", "catch", "trap", "header"].includes(m.k) ? arriving(t) : ballOnFloor(m.k === "tackle" || m.k === "smother" ? t - 1 : t); b.y = heightAt(t - 0.01); m.ball = b;
    if (m.k === "kick" || m.k === "throw") {
      const i = Math.ceil(t / R.tpf), a = at(i), c = at(i + 1);
      m.yaw = gap(a, c, 20) > 4 ? Math.atan2(c[20] - a[20], c[21] - a[21]) : null;
    }
    if (m.k === "dive" || m.k === "beaten") m.foot = 0;
    if (m.k === "dive") m.far = Math.hypot(b.x - me.x, b.z - me.z) > 0.62;
    if (m.k === "throw") {  // still on the floor after a dive: he pushes it away
      const d = moves[p].find(d => d.k === "dive" && t - d.t < 16 && t > d.t);
      m.flat = !!d && study(d, p).far;
    }
    if (m.k === "tackle") {
      const own = team(p) ? 20 : -20, v = speedOf(p, t - 2).v, behind = Math.hypot(me.x - own, me.z) > Math.hypot(b.x - own, b.z);
      m.yaw = Math.atan2(b.x - me.x, b.z - me.z);
      // A slide needs a run-up, and time to get up again before the next kick.
      m.slide = m.rough || m.free > 0.85 && (behind ? v > 2.2 : v > 4.4);
      m.foot = m.slide ? (dice(t) < 0.5 ? 1 : -1) : local(b, me, m.yaw).x > 0 ? 1 : -1;
    }
    if (m.k === "beaten") {  // when was the ball closest to him?
      let best = 9;
      for (let k = t - 12; k <= t; k += 0.5) { const q = ballOnFloor(k), a = place(p, k), d = Math.hypot(q.x - a.x, q.z - a.z); if (d < best) { best = d; m.t = k; m.ball = { ...q, y: heightAt(k - 0.01) }; m.me = a; } }
      m.off = best > 2.6;
    }
    return m;
  }

  function pose(p, tick, dt) {
    const P = players[p], me = place(p, tick), vel = speedOf(p, tick), b = ballAt(tick), owner = ownerAt(tick), mine = owner === p;
    const near = Math.hypot(b.x - me.x, b.z - me.z), toBall = Math.atan2(b.x - me.x, b.z - me.z);
    const list = [];
    for (const m of moves[p]) { if (m.t - 12 > tick) break; if (tick - m.t < 100) { study(m, p); if (!m.off) list.push(m); } }
    const time = m => (tick - m.t) / R.tps;

    // Which way he faces: where he runs, or the ball when he is slow.
    const runs = mine ? 1 : keeper(p) ? smooth(3, 4.5, vel.v) : smooth(1.4, 3.4, vel.v);
    const go = mine ? toBall : vel.v > 0.1 ? Math.atan2(vel.x, vel.z) : P.yaw;
    let want = toBall + angle(go - toBall) * runs, rate = 9;
    for (const m of list) {
      const s = time(m);
      if ((m.k === "kick" || m.k === "throw") && !m.flat && m.yaw !== null && s > -0.34 && s < 0.12) {
        const turn = angle(m.yaw - want);
        m.heel = m.heel ?? (m.k === "kick" && !m.hard && Math.abs(turn) > 2.3);
        if (!m.heel) { want += turn * (m.hard || m.k === "throw" ? 0.9 : 0.65); rate = 15; }
        m.side = m.side ?? (Math.abs(turn) < 0.25 ? (p % 3 ? -1 : 1) : turn > 0 ? -1 : 1);
      }
      if (m.k === "tackle" && s > -0.4 && s < 0.35) { want = m.yaw; rate = 14; }
      if ((m.k === "dive" || m.k === "catch" || m.k === "beaten" || m.k === "smother") && s > -0.4 && s < 0.6) { want = Math.atan2(m.ball.x - m.me.x, m.ball.z - m.me.z); if (m.k !== "smother") want = angle(want - (team(p) ? -Math.PI / 2 : Math.PI / 2)) * 0.35 + (team(p) ? -Math.PI / 2 : Math.PI / 2); rate = 14; }
    }
    const was = P.yaw;
    P.yaw = dt === null ? want : P.yaw + angle(want - P.yaw) * (1 - Math.exp(-rate * dt));
    const yaw = P.yaw, c = Math.cos(yaw), s = Math.sin(yaw);
    const vx = vel.x * c - vel.z * s, vz = vel.x * s + vel.z * c;

    // Lean into speeding up, and into bends.
    const ahead = speedOf(p, tick + 2).v - speedOf(p, tick - 2).v;
    const ease = dt === null ? 1 : 1 - Math.exp(-7 * dt);
    P.lean += (clamp(ahead / 0.2 / 8, -1, 1) - P.lean) * ease;
    P.bank += (dt ? clamp(angle(yaw - was) / dt * vel.v * 0.012, -0.3, 0.3) - P.bank : 0) * ease;
    const theirs = owner >= 0 ? team(owner) !== team(p) : team(at(Math.floor(tick / R.tpf))[22] < 0 ? p : owner) !== team(p);
    const ready = keeper(p) && !mine ? 1 - smooth(13, 19, near) : theirs && !mine ? 0.8 * (1 - smooth(4, 9, near)) : 0;
    const g = goalNow(tick), q = Body.move(stepsAt(p, tick), vx, vz, { ready: g ? 0 : ready, lean: P.lean, bank: P.bank, time: tick / R.tps, id: p });
    q.ly = clamp(angle(toBall - yaw), -1.1, 1.1) * 0.75;
    if (near < 4) q.lp += 0.3 * (1 - smooth(1, 4, near)) * (b.y < 0.6 ? 1 : 0);

    const fix = {};
    const spot = w => local(w, me, yaw);
    const pin = (k, v, w) => { if (w <= 0) return; fix[k] = fix[k] ? [fix[k][0].clone().lerp(v, w), Math.max(fix[k][1], w)] : [v, w]; };
    const foot = side => side > 0 ? "lf" : "rf", hand = side => side > 0 ? "lh" : "rh";
    // Hands that go up swing out in front, not through the shoulder.
    const arms = (w, l, r) => { const arc = 0.9 * w * (1 - w); armsTo(w, l, r); q.lhz += arc * clamp(l[1] + 0.3, 0, 1); q.rhz += arc * clamp(r[1] + 0.3, 0, 1); };
    const armsTo = (w, l, r) => { [q.lhx, q.lhy, q.lhz] = [q.lhx, q.lhy, q.lhz].map((v, i) => v + (l[i] - v) * w); [q.rhx, q.rhy, q.rhz] = [q.rhx, q.rhy, q.rhz].map((v, i) => v + (r[i] - v) * w); };
    let down = 0, grip = null;

    for (const m of list) {
      const s = time(m), o = local(m.ball, m.me, yaw);  // the ball, seen from the body, when they meet
      if (m.k === "kick" && s > -0.36 && s < 0.5) {
        const side = m.side ?? -1, hard = m.hard ? 1 : 0, yawTo = (m.yaw ?? yaw) - yaw, dir = new V(Math.sin(yawTo), 0, Math.cos(yawTo));
        const back = new V(side * 0.12, 0, 0).addScaledVector(dir, -(0.4 + 0.32 * hard)).setY(0.27 + 0.2 * hard);
        const hit = o.clone().addScaledVector(dir, -0.15).setY(Math.max(0.115, m.ball.y));
        const through = o.clone().addScaledVector(dir, 0.3 + 0.35 * hard).setY(Math.max(0.28 + 0.55 * hard, m.ball.y + 0.15));
        const v = s < 0 ? back.lerp(hit, Math.pow(smooth(-0.15, 0, s), 1.3)) : hit.lerp(through, 1 - Math.pow(1 - clamp(s / (0.14 + 0.05 * hard), 0, 1), 2));
        pin(foot(side), v, bump(s, -0.34, -0.15, 0.14 + 0.05 * hard, 0.44));
        // The other foot stands still beside the ball while he swings.
        const plant = { x: m.ball.x, z: m.ball.z }, wy = m.yaw ?? yaw;
        plant.x += -Math.sin(wy) * 0.08 - Math.cos(wy) * side * 0.23; plant.z += -Math.cos(wy) * 0.08 + Math.sin(wy) * side * 0.23;
        pin(foot(-side), spot(plant).setY(ANKLE), bump(s, -0.22, -0.1, 0.08, 0.2));
        const w = bump(s, -0.32, -0.12, 0.12, 0.42);
        q.pitch += w * (s < 0 ? -0.1 * hard : 0.06) + hard * 0.2 * bump(s, -0.06, 0.06, 0.12, 0.4);
        q.hy -= 0.045 * w; q.yaw += side * 0.3 * hard * (smooth(-0.1, 0.1, s) * 2 - 1) * w;
        q[foot(side) + "w"] = hard ? 0 : m.heel ? 0 : side * 1.1 * w;
        const spread = w * (0.45 + 0.5 * hard);
        const front = [-side * 0.42, -0.1, 0.28], rear = [side * 0.5, -0.16, -0.22];
        arms(spread, side > 0 ? rear : front, side > 0 ? front : rear);
      } else if (m.k === "header" && s > -0.5 && s < 0.6) {
        // Up to meet it, neck back, then through the ball.
        const up = clamp(m.ball.y - 1.72, 0, 0.5) * bump(s, -0.28, -0.02, 0.02, 0.3), w = bump(s, -0.4, -0.12, 0.1, 0.45), nod = smooth(-0.08, 0.05, s);
        q.hy += up - 0.1 * bump(s, -0.45, -0.3, -0.28, -0.15); q.lfy += up * 0.9; q.rfy += up * 0.9 + 0.12 * up; q.rfz -= 0.35 * up;
        q.bp += w * (-0.3 + 0.75 * nod); q.lp += w * (-0.25 + 0.6 * nod);
        arms(w * 0.8, [0.48, -0.02, 0.16], [-0.48, -0.02, 0.16]);
      } else if (m.k === "fall" && s > -0.05 && s < 2) {
        const w = bump(s, 0.02, 0.3, 0.9, 1.7);
        down = Math.max(down, w);
        Body.mix(q, { hx: 0, hy: 0.2, hz: 0.25, yaw: 0, pitch: 1.2, roll: 0.25, bp: -0.1, by: 0, br: 0, lp: -0.6, ly: 0 }, w);
        for (const f of [1, -1]) pin(foot(f), new V(f * 0.15, 0.1, -0.5 - f * 0.1), w);
        for (const h of [1, -1]) pin(hand(h), new V(h * 0.34, 0.06, 0.82), w);
      } else if (m.k === "trap" && s > -0.25 && s < 0.35) {
        const side = m.foot = m.foot ?? (o.x > 0 ? 1 : -1);
        pin(foot(side), o.clone().setY(0.13).add(new V(0, 0, -0.1)), bump(s, -0.22, -0.02, 0.06, 0.28));
        q.hy -= 0.04 * bump(s, -0.2, 0, 0.1, 0.3);
      } else if (m.k === "tackle" && !m.slide && s > -0.3 && s < 0.5) {
        const w = bump(s, -0.28, -0.03, 0.08, 0.42), side = m.foot;
        pin(foot(side), o.clone().setY(0.12).addScaledVector(new V(o.x, 0, o.z).normalize(), -0.1), w);
        q.hy -= 0.14 * w; q.pitch += 0.12 * w;
        arms(0.7 * w, [0.5, -0.12, 0.12], [-0.5, -0.12, 0.12]);
      } else if (m.k === "tackle" && m.slide && s > -0.42 && s < 0.95) {
        const w = bump(s, -0.38, -0.1, 0.36, 0.85), side = m.foot, push = smooth(-0.15, 0.2, s);
        down = Math.max(down, w);
        Body.mix(q, { hx: 0, hy: 0.19, hz: -0.42, yaw: -side * 0.25, pitch: -0.95, roll: -side * 0.42, bp: 0.55, by: side * 0.2, br: 0, lp: 0.15 }, w);
        pin(foot(side), new V(o.x * 0.7 + side * 0.04, 0.13, Math.max(0.34, o.z) + 0.02 + 0.06 * push), w);
        pin(foot(-side), new V(-side * 0.26, 0.09, 0.02), w);
        pin(hand(-side), new V(-side * 0.5, 0.06, -0.62), w * 0.95);
        arms(w * 0.8, [0.55, 0.12, 0.1], [-0.55, 0.12, 0.1]);
      } else if (m.k === "stumble" && s > -0.05 && s < 0.9) {
        const trip = m.by && study(m.by, m.by.by).slide ? 1 : 0.35, w = bump(s, 0, 0.16, 0.3, 0.6 + 0.3 * trip) * trip;
        q.pitch += 0.6 * w; q.hy -= 0.2 * w; q.roll += 0.25 * w * (dice(m.t) - 0.5) * 2; q.lp -= 0.3 * w;
        arms(w, [0.45, -0.1, 0.45], [-0.45, -0.1, 0.45]);
      } else if (m.k === "throw" && !m.flat && s > -0.6 && s < 0.5) {
        const w = bump(s, -0.5, -0.25, 0.1, 0.45), swing = smooth(-0.22, 0.02, s);
        const path = new V(-0.34, 0.8, -0.42).lerp(o.clone().setY(0.6).add(new V(-0.05, 0, 0.02)), swing).lerp(new V(-0.1, 1.25, 0.6), smooth(0.02, 0.25, s));
        path.y -= 0.22 * Math.sin(Math.PI * swing);
        pin("rh", path, w); q.pitch += 0.38 * w; q.hy -= 0.13 * w; q.lhx += (0.5 - q.lhx) * w; q.lhy += 0.3 * w;
        pin("lf", new V(0.12, ANKLE, 0.38), w * 0.8 * (1 - smooth(0.5, 2, vel.v))); pin("rf", new V(-0.12, ANKLE + 0.05, -0.36), w * 0.8 * (1 - smooth(0.5, 2, vel.v)));
        if (s < 0) grip = { w, one: true };
      } else if ((m.k === "dive" || m.k === "beaten" || m.k === "catch") && s > -0.45 && s < 2) {
        const keep = m.k !== "beaten", side = m.foot = m.foot || (o.x > 0 ? 1 : -1), wide = Math.max(0, o.x * side), y = m.ball.y;
        const far = m.far = m.far ?? (!keep && wide > 0.4), end = far ? (m.free < 0.9 ? 1.25 : clamp(m.free - 0.35, 0.65, 1.55)) : m.free - 0.35;
        if (far) {
          const w = bump(s, -0.32, -0.06, Math.max(0.35, end - 0.6), end), fall = smooth(0.02, 0.26, s);
          down = Math.max(down, w);
          const roll = side * (1.15 + 0.3 * fall) * smooth(-0.28, 0.05, s), hx = side * clamp(wide - 0.72, 0.12, 1.2), hy = (clamp(y * 0.8, 0.28, 1.05)) * (1 - fall) + 0.17 * fall;
          const tilt = new THREE.Quaternion().setFromEuler(new THREE.Euler(0.1, 0, -roll, "YXZ"));
          Body.mix(q, { hx, hy, hz: 0.1, yaw: 0, pitch: 0.1, roll, bp: 0.12, by: 0, br: 0.15 * side, lp: -0.15, ly: 0 }, w);
          for (const f of [1, -1]) pin(foot(f), new V(f * 0.12, f === side ? -0.76 : -0.62, f === side ? -0.1 : 0.22).applyQuaternion(tilt).add(new V(hx, hy, 0.1)), w);
          const reach = bump(s, -0.26, -0.03, keep ? 0.1 : 0.2, keep ? 0.34 : 0.5);
          for (const h of [1, -1]) pin(hand(h), new V(o.x, y, o.z).add(new V(-side * 0.04, h * side * -0.11, 0.02)), reach);
          arms(w, [0.16, 0.2, 0.36], [-0.16, 0.2, 0.36]);
        } else {
          const w = bump(s, -0.3, -0.04, 0.12, clamp(end, 0.4, 0.75)), low = 1 - smooth(0.35, 0.95, y);
          q.hy -= w * 0.42 * low; q.pitch += w * 0.62 * low; q.hx += w * clamp(o.x, -0.4, 0.4) * 0.6; q.bp += 0.25 * w * low;
          for (const h of [1, -1]) pin(hand(h), new V(o.x + h * 0.11, Math.max(y, 0.1), o.z), bump(s, -0.22, -0.02, 0.05, 0.3));
          if (keep) grip = grip || { w: 0 };
        }
      } else if (m.k === "smother" && s > -0.4 && s < 1.4) {
        const end = clamp(m.free - 0.3, 0.45, 1.2), w = bump(s, -0.3, -0.02, Math.max(0.15, end - 0.6), end);
        down = Math.max(down, w);
        Body.mix(q, { hx: 0, hy: 0.24, hz: clamp(o.z - 0.75, -0.3, 0.8), yaw: 0, pitch: 1.25, roll: 0.2, bp: 0.1, by: 0, br: 0, lp: -0.7, ly: 0 }, w);
        for (const f of [1, -1]) pin(foot(f), new V(f * 0.16, 0.1, clamp(o.z - 0.75, -0.3, 0.8) - 0.66 - f * 0.08), w);
        for (const h of [1, -1]) pin(hand(h), new V(o.x + h * 0.11, 0.14, o.z), bump(s, -0.22, -0.02, 0.2, 0.5));
        arms(w, [0.14, 0.15, 0.34], [-0.14, 0.15, 0.34]);
      } else if (m.k === "joy" && s > 0.1 && s < 4.6) {
        const w = bump(s, 0.15, 0.4, 3.7, 4.5), hop = bump(s, 0.15, 0.3, 1.1, 1.3), h = Math.abs(Math.sin((s - 0.2) * 5.2)) * hop, fly = smooth(1, 1.5, s), tip = Math.sin(s * 3) * 0.22 * fly * w;
        q.hy += 0.3 * h; q.lfy += 0.3 * h + 0.12 * h; q.rfy += 0.3 * h + 0.2 * h; q.rfz -= 0.2 * h; q.roll += tip; q.lp -= 0.25 * w;
        const wing = (a, b) => a.map((v, i) => v + (b[i] - v) * fly);
        arms(w, wing([0.36, 0.1, 0.25], [0.56, 0.02 , -0.05]), wing([-0.2, 0.56, 0.12 + 0.1 * Math.sin(s * 16)], [-0.56, 0.02, -0.05]));
      } else if (m.k === "cheer" && s > 0.1 && s < 3.2) {
        const w = bump(s, 0.2, 0.5, 2, 3), wave = Math.sin(s * 9 + p) * 0.05;
        arms(w, [0.3 + wave, 0.5, 0.05], [-0.3 + wave, 0.5, 0.05]); q.lp -= 0.2 * w;
      } else if (m.k === "sad" && s > 0.2 && s < 4.4) {
        const w = bump(s, 0.5, 1, 2.6, 3.8), head = dice(p + m.t) < 0.5;
        q.lp += 0.45 * w; q.bp += 0.12 * w;
        if (head) arms(w, [0.15, 0.27, 0.0], [-0.15, 0.27, 0.0]); else arms(w, [0.24, -0.42, 0.02], [-0.24, -0.42, 0.02]);
      }
    }

    // A keeper with the ball in his hands.
    const hold = inHands(tick);
    const held = hold && hold.p === p ? smooth(0.05, 0.4, (tick - hold.from) / R.tps) : 0, free = held * (1 - down) * (grip && grip.one ? 1 - grip.w : 1);
    const chest = new V(0.02, 1.02, 0.36);
    if (free > 0) for (const h of [1, -1]) pin(hand(h), chest.clone().add(new V(h * 0.115, 0, 0)), free);

    P.root.position.set(me.x, 0, me.z); P.root.rotation.y = yaw;
    const real = Body.apply(P, q, fix), k = P.root.scale.x;
    P.me = me; P.vel = vel; P.hips = q.hy;
    if (hold && hold.p === p) {
      const both = real.lh.clone().add(real.rh).multiplyScalar(0.5), one = real.rh.clone().add(new V(0, 0.02, 0.06));
      const v = both.lerp(one, grip && grip.one ? smooth(0, 0.6, grip.w) : 0).multiplyScalar(k);
      const world = new V(me.x + v.x * Math.cos(yaw) + v.z * Math.sin(yaw), Math.max(R_BALL, v.y), me.z - v.x * Math.sin(yaw) + v.z * Math.cos(yaw));
      P.ball = world; left = { at: world, to: hold.to, seen: tick };
    } else P.ball = null;
  }

  const spin = new THREE.Quaternion(), axis = new V(), raw = { x: 0, z: 0 }, slip = { x: 0, z: 0 };
  function moveBall(tick, dt) {
    const b = ballAt(tick), owner = ownerAt(tick), old = { ...shown };
    if (owner >= 0 && !goalNow(tick)) {
      const P = players[owner];
      if (P.ball) { b.x = P.ball.x; b.y = P.ball.y; b.z = P.ball.z; }
      else {  // dribbling: he pushes it on and catches up, twice in every cycle
        const dx = b.x - P.me.x, dz = b.z - P.me.z, l = Math.hypot(dx, dz) || 1, calm = calmAround(owner, tick);
        const on = 0.34 * Math.abs(Math.sin(stepsAt(owner, tick) * TAU)) * clamp((P.vel.v - 0.8) / 3, 0, 1) * calm;
        b.x += dx / l * on; b.z += dz / l * on;
      }
    }
    if (left && tick >= left.to && tick < left.to + 8 && left.to - left.seen < 4) {  // it leaves from his hands
      const from = ballAt(left.to), w = 1 - smooth(0, 0.35, (tick - left.to) / R.tps);
      b.x += (left.at.x - from.x) * w; b.y = Math.max(R_BALL, b.y + (left.at.y - from.y) * w); b.z += (left.at.z - from.z) * w;
    }
    // Put down somewhere else (a kick-in, say): it rolls there.
    if (dt) {
      const d = Math.hypot(raw.x - b.x, raw.z - b.z);
      if (d > 0.3 + 30 * dt && d < 6) { slip.x += raw.x - b.x; slip.z += raw.z - b.z; }
      const k = Math.exp(-7 * dt); slip.x *= k; slip.z *= k;
    } else slip.x = slip.z = 0;
    raw.x = b.x; raw.z = b.z; b.x += slip.x; b.z += slip.z;
    Object.assign(shown, b);
    ball.position.set(b.x, b.y, b.z);
    const dx = b.x - old.x, dz = b.z - old.z, d = Math.hypot(dx, dz);
    if (dt && d > 1e-4 && d < 1.5) ball.quaternion.premultiply(spin.setFromAxisAngle(axis.set(dz / d, 0, -dx / d), d / R_BALL));
  }
  // No pushing it ahead right before or after somebody touches it.
  function calmAround(p, tick) {
    let w = 1;
    for (const e of R.events) { if (e.t > tick + 12) break; if (e.t < tick - 12) continue; if (e.p === p || e.k === "tackle") w = Math.min(w, smooth(2, 10, Math.abs(tick - e.t))); }
    return w;
  }

  // ---------- cameras
  const CAMS = ["player", "TV", "goal"];
  let cam = +(ask.get("cam") || 0), follow = +(ask.get("side") || 0), star = follow * 5 + 4, orbit = 0, tiltUp = 0, zoom = 1;
  const eye = new V(), look = new V(), wantEye = new V(), wantLook = new V();
  let heading = follow ? -Math.PI / 2 : Math.PI / 2;
  function pickStar(tick) {
    const owner = ownerAt(tick);
    if (owner >= 0 && team(owner) === follow) { star = owner; return; }
    const d = p => Math.hypot(players[p].me.x - shown.x, players[p].me.z - shown.z);
    let best = team(star) === follow && !keeper(star) ? star : follow * 5 + 1;
    for (let p = follow * 5 + 1; p < follow * 5 + 5; p++) if (d(p) < d(best) - 0.9) best = p;
    star = best;
  }
  function film(tick, dt) {
    if (goalNow(tick) === undefined) pickStar(tick);
    const me = players[star].me;
    let pull = 5;
    if (cam === 0) {
      const toward = follow ? -Math.PI / 2 : Math.PI / 2, dx = shown.x - me.x, dz = shown.z - me.z, far = Math.hypot(dx, dz);
      const way = toward + angle(Math.atan2(dx, dz) - toward) * 0.55 * smooth(1, 5, far) * (Math.abs(angle(Math.atan2(dx, dz) - toward)) > 2.4 ? 0.4 : 1);
      heading += angle(way - heading) * (dt === null ? 1 : 1 - Math.exp(-2.2 * dt));
      // Further back when the ball is between him and the camera.
      const h = heading + orbit, behind = Math.max(0, -(dx * Math.sin(h) + dz * Math.cos(h))), d = (5.9 + Math.min(4, behind * 1.3)) * zoom;
      wantEye.set(clamp(me.x - Math.sin(h) * d, -22.6, 22.6), (3.1 + 0.25 * Math.min(4, behind)) * zoom + tiltUp * 5, clamp(me.z - Math.cos(h) * d, -12.6, 12.6));
      wantLook.set(me.x + Math.sin(h) * 2.6 + dx * 0.3, 0.25, me.z + Math.cos(h) * 2.6 + dz * 0.3);
      camera.fov = 52; pull = 4.5;
    } else if (cam === 1) {
      const x = clamp(shown.x, -15, 15);
      wantEye.set(x * 0.8 + orbit * 8, 9 * zoom + tiltUp * 8, 19.5 * zoom); wantLook.set(x, 0, shown.z * 0.35 - 0.5);
      camera.fov = 38; pull = 2.6;
    } else {
      const s = shown.x > 0 ? 1 : -1;
      wantEye.set(s * 24.5, 4.2 * zoom + tiltUp * 5, clamp(shown.z * 0.3, -3, 3) + orbit * 6); wantLook.set(s * 13.5, 0, shown.z * 0.6);
      camera.fov = 55; pull = 3;
    }
    const jump = dt === null || eye.distanceTo(wantEye) > 26, k = jump ? 1 : 1 - Math.exp(-pull * dt);
    eye.lerp(wantEye, k); look.lerp(wantLook, jump ? 1 : 1 - Math.exp(-(pull + 1.5) * dt));
    camera.position.copy(eye); camera.lookAt(look);
    if (camera.userData.fov !== camera.fov) { camera.userData.fov = camera.fov; camera.updateProjectionMatrix(); }
  }

  function map(tick) {
    const c = $("map").getContext("2d"), S = 9.4, X = x => (x + 20) * S + 12, Y = z => (z + 10) * S + 14;
    c.clearRect(0, 0, 400, 216);
    c.strokeStyle = "rgba(255,255,255,.45)"; c.lineWidth = 2;
    c.strokeRect(X(-20), Y(-10), 40 * S, 20 * S); c.beginPath(); c.moveTo(X(0), Y(-10)); c.lineTo(X(0), Y(10)); c.stroke();
    c.beginPath(); c.arc(X(0), Y(0), 3 * S, 0, 7); c.stroke();
    players.forEach((P, p) => {
      c.fillStyle = COLORS[team(p)]; c.beginPath(); c.arc(X(P.me.x), Y(P.me.z), keeper(p) ? 6 : 8, 0, 7); c.fill();
      if (p === star && cam === 0) { c.strokeStyle = "#fff"; c.lineWidth = 3; c.stroke(); }
    });
    c.fillStyle = "#fff"; c.beginPath(); c.arc(X(shown.x), Y(shown.z), 5, 0, 7); c.fill();
  }

  function render(tick, dt) {
    if (!F.length) return;
    for (let p = 0; p < 10; p++) pose(p, tick, dt);
    moveBall(tick, dt);
    film(tick, dt);
    const owner = ownerAt(tick), marked = owner >= 0 ? owner : star;
    ring.visible = !goalNow(tick) && (owner >= 0 || cam === 0);
    ring.position.x = players[marked].me.x; ring.position.z = players[marked].me.z;
    ring.material.color.set(owner >= 0 ? "#ffffff" : COLORS[team(marked)]);
    const g = goalNow(tick), n = g ? goals.indexOf(g) : -1, age = g ? (tick - g.t) / R.tps : 9;
    hall.goals.forEach((net, i) => net.shake(g && (shown.x > 0) === (i === 1) ? { y: heightAt(g.t - 0.01), z: shown.z } : null, age - 0.1));
    const happy = g ? bump(age, 0.1, 0.5, 3.2, 5) : 0;
    hall.shake.joy.value.set(n >= 0 && scorerOf(n) === 0 ? happy : 0, n >= 0 && scorerOf(n) === 1 ? happy : 0);
    hall.shake.clock.value = tick / R.tps;
    gl.render(scene, camera);
    map(tick);
  }

  // ---------- words and numbers
  function words(e) {
    const who = R.names[team(e.p)] + ": " + ROLE[e.p % 5], m = moves[e.p].find(m => m.t === e.t);
    if (e.k === "shot") return who + " shoots!";
    if (e.k === "save") return who + " makes the save!";
    if (e.k === "goalkick") return "Off! Goal clearance to " + R.names[team(e.p)];
    if (e.k === "kickin") return "Out. Kick-in to " + R.names[team(e.p)];
    if (e.k === "corner") return "Corner to " + R.names[team(e.p)];
    if (e.k === "foul") return "Foul by " + R.names[team(e.p)];
    if (e.k === "freekick") return "Free kick to " + R.names[team(e.p)];
    if (e.k === "indirect") return "Indirect free kick to " + R.names[team(e.p)];
    if (e.k === "tenmetres") return "Sixth foul! Free shot for " + R.names[team(e.p)];
    if (e.k === "penalty") return "PENALTY to " + R.names[team(e.p)];
    if (e.k === "header") return who + " heads it";
    if (e.k === "volley") return who + " hits it on the volley!";
    if (e.k === "tackle") return who + (m && m.slide ? " slides in and wins the ball" : " wins the ball");
    return "";
  }
  let textAt = -1;
  function text(tick) {
    if (Math.floor(tick) === textAt) return;
    textAt = Math.floor(tick);
    const past = R.events.filter(e => e.t <= tick), n = past.filter(e => e.k === "goal").length;
    const s = n ? goals[n - 1].s : R.startScore || [0, 0], sec = Math.floor(tick / R.tps), say = $("say");
    $("score").textContent = s[0] + " - " + s[1];
    $("clock").textContent = Math.floor(sec / 60) + ":" + String(sec % 60).padStart(2, "0") + (tick >= last ? " full time" : tick * 2 < R.ticks ? " 1st half" : " 2nd half");
    const fresh = n && tick - goals[n - 1].t < 90;
    say.className = fresh && tick < last ? "goal" : "";
    if (tick >= last) say.textContent = s[0] === s[1] ? "Full time: it's a draw" : "Full time: " + R.names[s[0] > s[1] ? 0 : 1] + " win!";
    else if (fresh) {
      const e = goals[n - 1], own = team(e.p) !== scorerOf(n - 1);
      say.textContent = "GOAL for " + R.names[scorerOf(n - 1)] + "! " + (own ? "Last touch: " : "Scored by ") + ROLE[e.p % 5];
    } else { const e = past.filter(e => tick - e.t < 40 && words(e)).pop(); say.textContent = e ? words(e) : ""; }
    const c = (k, t) => past.filter(e => e.k === k && team(e.p) === t).length;
    // Completed: a teammate controls the ball, and the last kick was meant as a pass.
    const ok = t => past.filter((e, i) => e.k === "control" && i && past[i - 1].k === "pass" && e.p !== e.o && team(e.p) === t && team(e.o) === t).length;
    $("stats").innerHTML = [["Shots", c("shot", 0), c("shot", 1)], ["Saves", c("save", 0), c("save", 1)], ["Tackles", c("tackle", 0), c("tackle", 1)], ["Passes", ok(0) + "/" + c("pass", 0), ok(1) + "/" + c("pass", 1)]]
      .map(r => `<tr><td>${r[1]}</td><td>${r[0]}</td><td>${r[2]}</td></tr>`).join("");
  }
  function marks() {
    document.querySelectorAll(".mark").forEach(m => m.remove());
    goals.forEach((e, i) => {
      const d = document.createElement("span");
      d.className = "mark"; d.style.left = 100 * e.t / last + "%"; d.style.background = COLORS[scorerOf(i)]; d.title = "Goal: " + R.names[scorerOf(i)];
      $("track").append(d);
    });
  }

  // ---------- controls
  const SPEEDS = [1, 2, 4, 0.25, 0.5];
  let tick = +(ask.get("t") || 0), playing = !ask.has("pause"), si = 0, before = performance.now(), cut = true;
  $("nameA").textContent = R.names[0]; $("nameB").textContent = R.names[1]; $("seek").max = last;
  const go = t => { tick = t; cut = true; textAt = -1; };
  const setPlaying = on => { playing = on; $("play").textContent = on ? "Pause" : "Play"; };
  const showCam = () => { $("cam").textContent = "Camera: " + CAMS[cam]; $("side").hidden = cam !== 0; $("side").textContent = "Follow: " + ["C3", "C6"][follow]; };
  $("play").onclick = () => { if (tick >= last) go(0); setPlaying(!playing); };
  $("speed").onclick = () => { si = (si + 1) % SPEEDS.length; $("speed").textContent = "Speed " + SPEEDS[si] + "x"; };
  $("goal").onclick = () => { const e = goals.find(e => e.t > tick + 81) || goals[0]; if (e) { go(Math.max(0, e.t - 80)); setPlaying(true); } };
  $("cam").onclick = () => { cam = (cam + 1) % CAMS.length; orbit = tiltUp = 0; zoom = 1; cut = true; showCam(); };
  $("side").onclick = () => { follow = 1 - follow; star = follow * 5 + 4; orbit = 0; cut = true; showCam(); };
  $("seek").oninput = e => go(+e.target.value);
  addEventListener("keydown", e => {
    if (e.target.tagName === "BUTTON" && e.code === "Space") return;
    if (e.code === "Space" && !LIVE) { e.preventDefault(); $("play").click(); }
    if (e.key === "c") $("cam").click();
    if (e.key === "f") $("side").click();
  });
  let drag = null;
  cv.onpointerdown = e => { drag = [e.clientX, e.clientY]; cv.setPointerCapture(e.pointerId); };
  cv.onpointermove = e => { if (!drag) return; orbit -= (e.clientX - drag[0]) * 0.006; tiltUp = clamp(tiltUp + (e.clientY - drag[1]) * 0.003, -0.3, 1); drag = [e.clientX, e.clientY]; };
  cv.onpointerup = cv.onpointercancel = () => { drag = null; };
  cv.addEventListener("wheel", e => { e.preventDefault(); zoom = clamp(zoom * (1 + Math.sign(e.deltaY) * 0.08), 0.5, 1.8); }, { passive: false });
  function size() { const w = innerWidth, h = innerHeight; gl.setSize(w, h, false); camera.aspect = w / h; camera.updateProjectionMatrix(); }
  addEventListener("resize", size); size();

  // ---------- live from the chips
  function watchLive() {
    for (const id of ["play", "speed", "goal"]) $(id).hidden = true;
    $("seek").disabled = true;
    $("say").textContent = "Waiting for the chips to kick off";
    const source = new EventSource("/live");
    source.onmessage = msg => {
      const d = JSON.parse(msg.data);
      if (d.type === "start") {
        F.length = R.events.length = 0; R.startScore = d.score; R.seed = d.seed;
        steps.forEach((s, p) => { s.length = 1; s[0] = p * 0.37; });
        go(0); compile(); marks();
      } else if (d.type === "frame") {
        if (!F.length) go(d.i * R.tpf);
        while (F.length < d.i) F.push(F.length ? F[F.length - 1] : d.f);  // joined late, or a lost line
        F[d.i] = d.f;
      } else if (d.type === "event") { R.events.push(d.e); compile(); if (d.e.k === "goal") marks(); }
    };
    source.onerror = () => { $("say").textContent = "Lost contact with the laptop program. Run: make live3d"; };
  }

  compile(); marks(); showCam(); setPlaying(playing);
  if (LIVE) watchLive();
  // Too slow for this computer? Draw fewer pixels, and then no shadows.
  let frames = 0, spent = 0, level = 0;
  function keepUp(ms) {
    if (document.hidden || ms > 1500 || level > 2) return;
    spent += ms;
    if (++frames < 45) return;
    if (spent / frames > 30) {
      level++;
      if (level === 3) gl.shadowMap.enabled = false, scene.traverse(o => { if (o.material) [].concat(o.material).forEach(m => { m.needsUpdate = true; }); });
      else gl.setPixelRatio(level === 1 ? Math.min(devicePixelRatio, 1) : 0.7), size();
    }
    frames = spent = 0;
  }
  function loop(now) {
    keepUp(now - before);
    const dt = clamp(now - before, 0, 100) / 1000; before = now;
    let step = 0;
    if (LIVE) {
      if (F.length) {
        const newest = (F.length - 1) * R.tpf, target = newest >= R.ticks - 2 ? R.ticks : newest - DELAY;
        if (Math.abs(target - tick) > 60 && newest < R.ticks - 2) go(Math.max(0, target));
        const t = clamp(tick + dt * R.tps * clamp(1 + (target - tick) * 0.04, 0.5, 1.6), tick, newest);
        step = t - tick; tick = t;
      }
    } else if (playing) {
      const t = Math.min(last, tick + dt * R.tps * SPEEDS[si]);
      step = t - tick; tick = t;
      if (tick >= last) setPlaying(false);
    }
    // After a jump in time nothing is smoothed from where it was.
    const camDt = cut ? null : Math.max(step / R.tps, playing ? 0 : dt);
    if (F.length) { $("seek").value = tick; render(tick, camDt); text(tick); }
    cut = false;
    requestAnimationFrame(loop);
  }

  // For checking the moves: #sheet=player,firstTick,step,count draws one player
  // at several moments next to each other.
  if (ask.has("sheet")) {
    const [p, from, by, count, dist = 2.6, turn = 1.1] = ask.get("sheet").split(",").map(Number), cols = Math.ceil(count / 2);
    for (const id of ["bar", "map", "stats", "say", "board"]) $(id).style.display = "none";
    gl.setScissorTest(true); camera.fov = 42; camera.aspect = innerWidth / cols / (innerHeight / 2); camera.updateProjectionMatrix();
    for (let t = from - 20; t < from; t++) pose(p, t, t === from - 20 ? null : 0.05);
    const way = players[p].yaw + turn;
    for (let i = 0; i < count; i++) {
      for (let k = 0; k < 10; k++) for (let j = 1; j <= 4; j++) pose(k, from + (i - 1 + j / 4) * by, by / 4 / R.tps);
      moveBall(from + i * by, 0.05);
      const me = players[p].me, w = innerWidth / cols, h = innerHeight / 2;
      camera.position.set(me.x + Math.sin(way) * dist, 1.15, me.z + Math.cos(way) * dist); camera.lookAt(me.x, 0.8, me.z);
      gl.setViewport(i % cols * w, i < cols ? h : 0, w, h); gl.setScissor(i % cols * w, i < cols ? h : 0, w, h);
      gl.render(scene, camera);
    }
    document.title = "sheet ready";
    return;
  }
  window.CF3D = { moves: () => moves, study, go, players, shown, pose, moveBall, level: () => level };
  requestAnimationFrame(loop);
})();
