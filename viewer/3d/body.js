// Chip Football 3D: one player's body, and how it moves.
//
// A pose is a short list of numbers (where the hips, hands and feet are). Poses
// can be mixed by averaging them. Elbows and knees are then worked out from
// where the hands and feet must be, so a boot really meets the ball.
// Units are metres. A body looks along +z, its left side is +x.
"use strict";
const Body = (() => {
  const V = THREE.Vector3, Q = THREE.Quaternion;
  const THIGH = 0.43, SHIN = 0.42, ARM = 0.29, FOREARM = 0.27, ANKLE = 0.085;
  const BONES = ["pelvis", "spine", "chest", "head", "thighL", "shinL", "footL", "thighR", "shinR", "footR", "armL", "foreL", "armR", "foreR"];
  const HIP = 0.91, KNEE = HIP - THIGH, FOOT = KNEE - SHIN;
  const REST = {
    pelvis: [0, 0.95, 0], spine: [0, 1.06, 0], chest: [0, 1.22, 0], head: [0, 1.52, 0],
    thighL: [0.095, HIP, 0], shinL: [0.095, KNEE, 0], footL: [0.095, FOOT, 0],
    thighR: [-0.095, HIP, 0], shinR: [-0.095, KNEE, 0], footR: [-0.095, FOOT, 0],
    armL: [0.2, 1.43, 0], foreL: [0.2, 1.43 - ARM, 0], armR: [-0.2, 1.43, 0], foreR: [-0.2, 1.43 - ARM, 0],
  };
  const B = Object.fromEntries(BONES.map((n, i) => [n, i]));

  // ---------- the mesh: tubes of rings around the bones, so joints bend smoothly
  function build(look) {
    const pos = [], col = [], si = [], sw = [], index = [], c = new THREE.Color();
    const vertex = (x, y, z, color, w) => {
      pos.push(x, y, z);
      c.set(color); col.push(c.r, c.g, c.b);
      const k = Object.entries(w).slice(0, 2), s = k[0][1] + (k[1] ? k[1][1] : 0);
      si.push(B[k[0][0]], k[1] ? B[k[1][0]] : 0, 0, 0);
      sw.push(k[0][1] / s, k[1] ? k[1][1] / s : 0, 0, 0);
      return pos.length / 3 - 1;
    };
    // rings: [x, y, z, halfWidth, halfDepth, colour, weights], from top to bottom
    const tube = (rings, n = 14) => {
      let before = null, old = null;
      for (const r of rings) {
        const ring = [];
        for (let i = 0; i < n; i++) {
          const a = i / n * 2 * Math.PI;
          ring.push(vertex(r[0] + Math.cos(a) * r[3], r[1], r[2] + Math.sin(a) * r[4], r[5], r[6]));
        }
        // A new colour starts a new ring in the same place: a clean edge.
        if (before && old[5] === r[5])
          for (let i = 0; i < n; i++) {
            const j = (i + 1) % n;
            index.push(before[i], before[j], ring[i], before[j], ring[j], ring[i]);
          }
        before = ring; old = r;
      }
    };
    const solid = (geo, m, color, bone) => {
      geo.applyMatrix4(m);
      const p = geo.attributes.position, base = pos.length / 3, ix = geo.index;
      for (let i = 0; i < p.count; i++) vertex(p.getX(i), p.getY(i), p.getZ(i), color, { [bone]: 1 });
      for (let i = 0; i < ix.count; i++) index.push(base + ix.getX(i));
    };
    const at = (x, y, z, sx = 1, sy = 1, sz = 1, rx = 0) =>
      new THREE.Matrix4().compose(new V(x, y, z), new Q().setFromEuler(new THREE.Euler(rx, 0, 0)), new V(sx, sy, sz));
    const ball = (bone, color, m, a = 12, b = 8) => solid(new THREE.SphereGeometry(1, a, b), m, color, bone);
    const { shirt, trim, shorts, socks, skin, hair, boots, gloves } = look;

    // Torso: shirt from the neck to the hips, then shorts.
    const CH = { chest: 1 }, SP = { spine: 1 }, PE = { pelvis: 1 }, CS = { chest: 1, spine: 1 }, SPE = { spine: 1, pelvis: 1 };
    tube([
      [0, 1.5, 0, 0.066, 0.062, trim, CH], [0, 1.478, -0.002, 0.083, 0.072, trim, CH],
      [0, 1.478, -0.002, 0.083, 0.072, shirt, CH], [0, 1.455, -0.004, 0.152, 0.09, shirt, CH], [0, 1.42, -0.004, 0.192, 0.106, shirt, CH],
      [0, 1.36, 0.004, 0.2, 0.122, shirt, CH], [0, 1.28, 0.008, 0.188, 0.123, shirt, CH], [0, 1.2, 0.006, 0.172, 0.113, shirt, CS],
      [0, 1.12, 0.004, 0.161, 0.105, shirt, SP], [0, 1.04, 0.002, 0.162, 0.108, shirt, SPE], [0, 0.97, 0, 0.173, 0.118, shirt, PE],
      [0, 0.915, 0, 0.18, 0.126, shirt, PE], [0, 0.915, 0, 0.18, 0.126, trim, PE], [0, 0.9, 0, 0.181, 0.127, trim, PE],
    ], 20);
    tube([[0, 0.94, 0, 0.165, 0.112, shorts, PE], [0, 0.88, 0, 0.172, 0.12, shorts, PE], [0, 0.83, 0, 0.15, 0.11, shorts, PE], [0, 0.8, 0, 0.02, 0.04, shorts, PE]], 20);
    for (const s of [1, -1]) {
      const k = s > 0 ? "L" : "R", T = { ["thigh" + k]: 1 }, S = { ["shin" + k]: 1 }, TS = { ["thigh" + k]: 1, ["shin" + k]: 1 }, TP = { ["thigh" + k]: 1, pelvis: 1 };
      const A = { ["arm" + k]: 1 }, F = { ["fore" + k]: 1 }, AF = { ["arm" + k]: 1, ["fore" + k]: 1 }, AC = { ["arm" + k]: 1, chest: 1 }, FT = { ["foot" + k]: 1, ["shin" + k]: 1 };
      const x = s * 0.095, a = s * 0.2;
      tube([
        [x, 0.92, 0, 0.07, 0.085, shorts, TP], [x, 0.86, 0, 0.096, 0.108, shorts, TP], [x, 0.78, 0, 0.1, 0.106, shorts, T], [x * 1.04, 0.625, 0, 0.098, 0.101, shorts, T],
        [x * 1.04, 0.625, 0, 0.098, 0.101, trim, T], [x * 1.04, 0.608, 0, 0.098, 0.101, trim, T],
        [x, 0.66, 0, 0.074, 0.08, skin, T], [x, 0.58, 0.002, 0.064, 0.069, skin, T], [x, 0.52, 0.005, 0.055, 0.06, skin, TS], [x, 0.48, 0.006, 0.052, 0.058, skin, TS],
        [x, 0.44, 0, 0.049, 0.054, skin, TS], [x, 0.41, -0.004, 0.05, 0.055, skin, S],
        [x, 0.425, -0.003, 0.053, 0.058, trim, S], [x, 0.395, -0.006, 0.055, 0.06, trim, S],
        [x, 0.395, -0.006, 0.055, 0.06, socks, S], [x, 0.33, -0.012, 0.056, 0.064, socks, S], [x, 0.24, -0.008, 0.046, 0.052, socks, S],
        [x, 0.15, 0, 0.036, 0.04, socks, S], [x, 0.09, 0, 0.037, 0.043, socks, FT], [x, 0.06, 0, 0.037, 0.045, socks, FT],
      ]);
      ball("foot" + k, boots, at(x, 0.048, 0.05, 0.047, 0.045, 0.132), 14, 10);
      ball("foot" + k, boots, at(x, 0.07, -0.012, 0.045, 0.045, 0.062));
      solid(new THREE.BoxGeometry(0.078, 0.016, 0.225), at(x, 0.012, 0.045), "#f3f3ee", "foot" + k);
      // Keepers have long sleeves.
      const arm = gloves ? shirt : skin, cuff = gloves ? shirt : trim;
      tube([
        [a * 0.8, 1.468, 0, 0.026, 0.03, shirt, AC], [a * 0.92, 1.452, 0, 0.046, 0.054, shirt, AC], [a, 1.41, 0, 0.053, 0.06, shirt, AC], [a, 1.35, 0, 0.055, 0.06, shirt, A],
        [a, 1.25, 0, 0.057, 0.059, shirt, A], [a, 1.25, 0, 0.057, 0.059, cuff, A], [a, 1.235, 0, 0.057, 0.059, cuff, A],
        [a, 1.28, 0, 0.044, 0.046, arm, A], [a, 1.19, 0, 0.04, 0.042, arm, AF], [a, 1.14, 0, 0.038, 0.04, arm, AF],
        [a, 1.09, 0, 0.039, 0.041, arm, AF], [a, 1.02, 0, 0.036, 0.037, arm, F], [a, 0.92, 0, 0.026, 0.029, arm, F], [a, 0.885, 0, 0.025, 0.028, arm, F],
      ], 12);
      const g = gloves ? 1.35 : 1;
      ball("fore" + k, gloves || skin, at(a, 0.845, 0.004, 0.022 * g, 0.055 * g, 0.038 * g));
      ball("fore" + k, gloves || skin, at(a, 0.865, 0.034, 0.013 * g, 0.03 * g, 0.014 * g, -0.5));
      ball("head", skin, at(s * 0.083, 1.655, 0, 0.011, 0.026, 0.018));                   // ear
      ball("head", "#ffffff", at(s * 0.032, 1.668, 0.083, 0.015, 0.011, 0.009));         // eye
      ball("head", "#1c120c", at(s * 0.032, 1.668, 0.089, 0.0075, 0.009, 0.006));
      solid(new THREE.BoxGeometry(0.036, 0.007, 0.012), at(s * 0.033, 1.69, 0.088), hair, "head");
    }
    tube([[0, 1.58, 0, 0.05, 0.053, skin, { head: 1 }], [0, 1.53, -0.002, 0.051, 0.054, skin, { head: 1, chest: 1 }], [0, 1.47, -0.004, 0.06, 0.06, skin, CH]], 12);
    ball("head", skin, at(0, 1.675, 0, 0.083, 0.108, 0.097), 20, 16);
    ball("head", skin, at(0, 1.61, 0.022, 0.058, 0.055, 0.066), 14, 10);
    ball("head", skin, at(0, 1.647, 0.097, 0.012, 0.019, 0.015));
    solid(new THREE.BoxGeometry(0.036, 0.006, 0.008), at(0, 1.612, 0.085), "#8a4a3c", "head");
    if (look.style !== "bald") {
      const top = look.style === "afro" ? 1.24 : look.style === "flat" ? 1.1 : 1.07;
      solid(new THREE.SphereGeometry(1, 20, 10, 0, 2 * Math.PI, 0, 1.45), at(0, 1.685, -0.008, 0.083 * top, 0.106 * top, 0.097 * top, -0.28), hair, "head");
      if (look.style === "bun") ball("head", hair, at(0, 1.755, -0.09, 0.035, 0.035, 0.035));
    }
    if (look.beard) solid(new THREE.SphereGeometry(1, 14, 8, 0, Math.PI, 1.6, 1.3), at(0, 1.622, 0.02, 0.063, 0.064, 0.073), hair, "head");

    const geo = new THREE.BufferGeometry();
    geo.setAttribute("position", new THREE.Float32BufferAttribute(pos, 3));
    geo.setAttribute("color", new THREE.Float32BufferAttribute(col, 3));
    geo.setAttribute("skinIndex", new THREE.Uint16BufferAttribute(si, 4));
    geo.setAttribute("skinWeight", new THREE.Float32BufferAttribute(sw, 4));
    geo.setIndex(index);
    geo.computeVertexNormals();

    const root = new THREE.Group();
    const bones = BONES.map(n => { const b = new THREE.Bone(); b.position.set(...REST[n]); root.add(b); return b; });
    root.updateMatrixWorld(true);
    const mesh = new THREE.SkinnedMesh(geo, new THREE.MeshStandardMaterial({ vertexColors: true, roughness: 0.72 }));
    mesh.castShadow = mesh.receiveShadow = true;
    mesh.frustumCulled = false;
    root.add(mesh);
    mesh.bind(new THREE.Skeleton(bones));

    // The number on the back and on the front.
    const cv = document.createElement("canvas"); cv.width = cv.height = 128;
    const g = cv.getContext("2d");
    g.font = "900 104px system-ui, sans-serif"; g.textAlign = "center"; g.textBaseline = "middle";
    g.fillStyle = look.ink; g.fillText(look.number, 64, 70);
    const tex = new THREE.CanvasTexture(cv); tex.colorSpace = THREE.SRGBColorSpace; tex.anisotropy = 4;
    const ink = new THREE.MeshStandardMaterial({ map: tex, transparent: true, roughness: 0.8, polygonOffset: true, polygonOffsetFactor: -2 });
    const patch = (arc, size, y, back) => {
      const n = new THREE.Mesh(new THREE.CylinderGeometry(0.205, 0.194, size, 10, 1, true, -arc / 2, arc), ink);
      n.scale.z = 0.64; n.rotation.y = back ? Math.PI : 0;
      n.position.set(0, y - REST.chest[1], 0.006);
      bones[B.chest].add(n);
    };
    patch(1.15, 0.22, 1.32, true);
    patch(0.5, 0.1, 1.36, false);
    return { root, bones };
  }

  // ---------- poses
  // hips: x y z, then turn (yaw), lean forward (pitch), lean left (roll).
  // b..: chest against hips. l..: head against chest. Hands: from shoulder
  // height in the middle of the chest. Feet: in body space, with pitch
  // (+ = toes down) and yaw.
  const KEYS = ["hx", "hy", "hz", "yaw", "pitch", "roll", "bp", "by", "br", "lp", "ly",
    "lhx", "lhy", "lhz", "rhx", "rhy", "rhz", "lfx", "lfy", "lfz", "lfp", "lfw", "rfx", "rfy", "rfz", "rfp", "rfw"];
  const blank = () => Object.fromEntries(KEYS.map(k => [k, 0]));
  const mix = (a, b, w) => { if (w > 0) for (const k in b) a[k] += (b[k] - a[k]) * w; return a; };
  const clamp = (x, a, b) => Math.max(a, Math.min(b, x));
  const smooth = (a, b, x) => { x = clamp((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); };

  // Distance covered in one full cycle (two steps), at a given speed.
  const cycle = v => 0.85 + 0.52 * v;

  // Standing, walking, running, side-stepping and running backwards.
  // (vx, vz): speed as the body sees it. phase: steps taken so far.
  function move(phase, vx, vz, opt) {
    const v = Math.hypot(vx, vz), go = smooth(0.12, 0.9, v), run = smooth(1.6, 4.2, v), p = blank();
    const dx = v > 0.01 ? vx / v : 0, dz = v > 0.01 ? vz / v : 1;
    const ready = opt.ready * (1 - 0.75 * run), duty = 0.6 - 0.32 * run, reach = Math.min(duty * cycle(v), 1.25);
    const lift = 0.07 + 0.3 * run * clamp(v / 5, 0, 1), wide = 0.1 + 0.03 * (1 - run) + ready * 0.12;
    // A foot on the floor moves back exactly as fast as the body moves forward,
    // so it does not slide. Then it swings to the front again.
    const foot = (ph, side) => {
      ph = ((ph % 1) + 1) % 1;
      let along, up = 0, pitch;
      if (ph < duty) {
        const u = ph / duty;
        along = reach * (0.5 - u);
        pitch = -0.28 * (1 - smooth(0, 0.3, u)) + 0.7 * smooth(0.6, 1, u) * (0.6 + 0.4 * run);
        up = 0.07 * smooth(0.65, 1, u);
      } else {
        const u = (ph - duty) / (1 - duty);
        along = reach * (-0.5 + smooth(0, 1, u)) + run * 0.1 * Math.sin(Math.PI * u);
        up = lift * Math.pow(Math.sin(Math.PI * Math.pow(u, 0.75)), 1.2) + 0.07 * (1 - smooth(0, 0.25, u));
        pitch = 0.7 * (1 - u) * (0.6 + 0.4 * run) - 0.28 * u;
      }
      return [side * wide + dx * along * go, ANKLE + up * go, dz * along * go - 0.02, pitch * go * dz];
    };
    [p.lfx, p.lfy, p.lfz, p.lfp] = foot(phase, 1);
    [p.rfx, p.rfy, p.rfz, p.rfp] = foot(phase + 0.5, -1);
    p.lfw = 0.12 + ready * 0.25; p.rfw = -p.lfw;
    const s = Math.sin(phase * 2 * Math.PI), c = Math.cos(phase * 2 * Math.PI), bob = Math.cos(phase * 4 * Math.PI - 0.6);
    const breath = Math.sin(opt.time * 1.7 + opt.id);
    p.hy = 0.966 - 0.05 * go - 0.03 * run + bob * (0.012 + 0.022 * run) * go - ready * 0.12 + breath * 0.003;
    p.hx = -s * 0.015 * go;
    p.yaw = -c * 0.16 * go * dz;
    p.pitch = (0.03 + 0.13 * run) * dz * go + ready * 0.22 + opt.lean * 0.16;
    p.roll = -dx * 0.07 * run + opt.bank;
    p.bp = 0.03 + 0.05 * run + ready * 0.16 + breath * 0.008;
    p.by = c * (0.2 + 0.22 * run) * go * dz;
    p.lp = -p.pitch * 0.7 - p.bp * 0.6;
    // Arms swing against the legs, with bent elbows when running.
    const arm = (side, k) => {
      const swing = k * go * (0.16 + 0.12 * run) * (dz < -0.2 ? 0.5 : 1);
      return [side * (0.27 - 0.03 * run + ready * 0.14) - side * Math.max(0, swing) * 0.3,
        -0.51 + run * 0.34 + Math.max(0, swing) * 0.6 * run + ready * 0.22, 0.04 + run * 0.1 + swing + ready * 0.18];
    };
    [p.lhx, p.lhy, p.lhz] = arm(1, -c);
    [p.rhx, p.rhy, p.rhz] = arm(-1, c);
    return p;
  }

  // ---------- from a pose to bones
  const X = new V(1, 0, 0), UP = new V(0, 1, 0), e = new THREE.Euler(0, 0, 0, "YXZ");
  const t1 = new V(), t2 = new V(), t3 = new V(), m4 = new THREE.Matrix4();
  const turn = (x, y, z) => new Q().setFromEuler(e.set(x, y, z, "YXZ"));
  // Points a bone's -y along `dir`, with its front towards `front`.
  function aim(bone, dir, front) {
    t1.copy(dir).negate().normalize();
    t3.copy(front).addScaledVector(t1, -front.dot(t1));
    if (t3.lengthSq() < 1e-6) t3.set(0, 0.01, 1).addScaledVector(t1, -t1.z);
    t3.normalize();
    t2.crossVectors(t1, t3);
    bone.quaternion.setFromRotationMatrix(m4.makeBasis(t2, t1, t3));
  }
  const d = new V(), mid = new V(), pole = new V(), seg = new V();
  // Two bones from `from` to `to`, bending towards `bendTo`. Returns where it really ends.
  function limb(upper, lower, from, to, l1, l2, bendTo, front) {
    d.copy(to).sub(from);
    let len = d.length();
    if (len < 1e-4) { d.set(0, -1, 0); len = 1e-4; } else d.divideScalar(len);
    len = clamp(len, Math.abs(l1 - l2) + 0.02, (l1 + l2) * 0.999);
    const a = (l1 * l1 + len * len - l2 * l2) / (2 * len), h = Math.sqrt(Math.max(0, l1 * l1 - a * a));
    pole.copy(bendTo).addScaledVector(d, -bendTo.dot(d));
    if (pole.lengthSq() < 1e-6) pole.set(0, 1, 0.01);
    pole.normalize();
    mid.copy(from).addScaledVector(d, a).addScaledVector(pole, h);
    const end = new V().copy(from).addScaledVector(d, len);
    upper.position.copy(from); lower.position.copy(mid);
    aim(upper, seg.copy(mid).sub(from), front);
    aim(lower, seg.copy(end).sub(mid), front);
    return end;
  }

  // fix: {lh, rh, lf, rf}: [Vector3 in body space, weight] pins a hand or foot.
  function apply(body, p, fix = {}) {
    const b = body.bones, get = n => b[B[n]];
    const qp = turn(p.pitch, p.yaw, -p.roll), half = turn(p.bp / 2, p.by / 2, -p.br / 2);
    const qs = qp.clone().multiply(half), qc = qs.clone().multiply(half);
    const hips = new V(p.hx, p.hy, p.hz);
    const spine = new V(0, 0.11, 0).applyQuaternion(qp).add(hips);
    const chest = new V(0, 0.16, 0).applyQuaternion(qs).add(spine);
    const neck = new V(0, 0.283, 0).applyQuaternion(qc).add(chest);
    get("pelvis").position.copy(hips); get("pelvis").quaternion.copy(qp);
    get("spine").position.copy(spine); get("spine").quaternion.copy(qs);
    get("chest").position.copy(chest); get("chest").quaternion.copy(qc);
    get("head").position.copy(neck); get("head").quaternion.copy(qc).multiply(turn(p.lp, p.ly, 0));

    const out = { chest }, front = new V(0, 0, 1).applyQuaternion(qp);
    for (const [k, s] of [["L", 1], ["R", -1]]) {
      const f = k === "L" ? "lf" : "rf", h = k === "L" ? "lh" : "rh";
      const hip = new V(s * 0.095, -0.04, 0).applyQuaternion(qp).add(hips);
      const ankle = new V(p[f + "x"], p[f + "y"], p[f + "z"]);
      if (fix[f]) ankle.lerp(fix[f][0], fix[f][1]);
      ankle.y = Math.max(ankle.y, 0.05);
      const knee = front.clone().addScaledVector(UP, 0.35).addScaledVector(X, s * 0.12);
      const end = limb(get("thigh" + k), get("shin" + k), hip, ankle, THIGH, SHIN, knee, knee);
      const foot = get("foot" + k);
      foot.position.copy(end);
      // On the floor the foot is flat. In the air, or lying down, it follows the shin.
      const flat = turn(p[f + "p"], p.yaw + p[f + "w"], 0);
      const hang = get("shin" + k).quaternion.clone().multiply(turn(0.55, 0, 0));
      foot.quaternion.copy(flat).slerp(hang, clamp(0.8 * clamp((end.y - 0.16) / 0.3, 0, 1) + clamp((0.6 - p.hy) / 0.2, 0, 1), 0, 1));
      out[f] = end;

      const shoulder = new V(s * 0.2, 0.21, 0).applyQuaternion(qc).add(chest);
      const hand = new V(p[h + "x"], p[h + "y"] + 0.21, p[h + "z"]).applyQuaternion(qc).add(chest);
      if (fix[h]) hand.lerp(fix[h][0], fix[h][1]);
      hand.y = Math.max(hand.y, 0.05);
      const elbow = new V(s * 0.45, -0.35, -1).applyQuaternion(qc);
      out[h] = limb(get("arm" + k), get("fore" + k), shoulder, hand, ARM, FOREARM, elbow, elbow.clone().negate());
    }
    return out;
  }
  return { build, move, apply, mix, blank, cycle, smooth, clamp, ANKLE };
})();
