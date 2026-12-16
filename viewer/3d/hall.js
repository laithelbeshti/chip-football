// Chip Football 3D: the futsal hall. Court, lines, goals, stands and crowd.
// Units are metres. The middle of the court is (0, 0, 0); goals are at x = -20 and 20.
// Loaded by viewer/3d/index.html after three.min.js; game.js calls Hall.build.
"use strict";
const Hall = (() => {
  const L = 40, W = 20, OUT = 3;  // space around the court

  function court(teams) {
    const S = 44, cv = document.createElement("canvas");
    cv.width = (L + 2 * OUT) * S; cv.height = (W + 2 * OUT) * S;
    const g = cv.getContext("2d");
    g.fillStyle = "#173a4f"; g.fillRect(0, 0, cv.width, cv.height);
    g.scale(S, S); g.translate(OUT, OUT);
    // Wooden boards.
    g.save(); g.beginPath(); g.rect(0, 0, L, W); g.clip();
    let r = 7;
    const rnd = () => (r = (r * 16807) % 2147483647) / 2147483647;
    for (let y = 0; y < W; y += 0.25)
      for (let x = -rnd() * 3; x < L; x += 3) {
        g.fillStyle = `hsl(${31 + rnd() * 3}, ${50 + rnd() * 6}%, ${59 + rnd() * 5}%)`;
        g.fillRect(x, y, 3, 0.26);
      }
    g.strokeStyle = "rgba(80,45,15,.16)"; g.lineWidth = 0.02;
    for (let y = 0; y < W; y += 0.25) { g.beginPath(); g.moveTo(0, y); g.lineTo(L, y); g.stroke(); }
    g.restore();
    // Penalty areas: quarter circles of 6 m from each post, joined by 3.16 m.
    const area = (x, dir) => {
      g.beginPath(); g.moveTo(x, W / 2 - 7.5);
      for (let a = 0; a <= 90; a += 3) g.lineTo(x + dir * 6 * Math.sin(a * Math.PI / 180), W / 2 - 1.5 - 6 * Math.cos(a * Math.PI / 180));
      for (let a = 90; a >= 0; a -= 3) g.lineTo(x + dir * 6 * Math.sin(a * Math.PI / 180), W / 2 + 1.5 + 6 * Math.cos(a * Math.PI / 180));
    };
    for (const [x, dir, c] of [[0, 1, teams[0]], [L, -1, teams[1]]]) { area(x, dir); g.globalAlpha = 0.3; g.fillStyle = c; g.fill(); g.globalAlpha = 1; }
    g.fillStyle = "rgba(23,58,79,.35)"; g.beginPath(); g.arc(L / 2, W / 2, 3, 0, 7); g.fill();
    g.strokeStyle = g.fillStyle = "#fbfbf6"; g.lineWidth = 0.08;  // every line is 8 cm wide
    g.strokeRect(0.04, 0.04, L - 0.08, W - 0.08);
    g.beginPath(); g.moveTo(L / 2, 0); g.lineTo(L / 2, W); g.stroke();
    g.beginPath(); g.arc(L / 2, W / 2, 3, 0, 7); g.stroke();
    const dot = (x, y) => { g.beginPath(); g.arc(x, y, 0.1, 0, 7); g.fill(); };
    dot(L / 2, W / 2);
    for (const [x, dir] of [[0, 1], [L, -1]]) {
      area(x, dir); g.stroke();
      dot(x + dir * 6, W / 2); dot(x + dir * 10, W / 2);               // penalty and 10 m marks
      for (const y of [-5, 5]) dot(x + dir * 10, W / 2 + y);
      for (const y of [0, W]) { const a = (x ? (y ? 2 : 1) : y ? 3 : 0) * Math.PI / 2; g.beginPath(); g.arc(x, y, 0.25, a, a + Math.PI / 2); g.stroke(); }
    }
    for (const x of [L / 2 - 10, L / 2 - 5, L / 2 + 5, L / 2 + 10]) { g.beginPath(); g.moveTo(x, W - 0.4); g.lineTo(x, W + 0.4); g.stroke(); }  // substitution zones
    const t = new THREE.CanvasTexture(cv);
    t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 8;
    const m = new THREE.Mesh(new THREE.PlaneGeometry(L + 2 * OUT, W + 2 * OUT), new THREE.MeshStandardMaterial({ map: t, roughness: 0.42, metalness: 0.02 }));
    m.rotation.x = -Math.PI / 2; m.receiveShadow = true;
    return m;
  }

  // A 3 x 2 m goal with striped posts. Its net moves when the ball hits it.
  function goal(side) {
    const g = new THREE.Group(), red = new THREE.MeshStandardMaterial({ color: "#d8343a", roughness: 0.4 }), white = new THREE.MeshStandardMaterial({ color: "#f6f6f2", roughness: 0.4 });
    const bar = (a, b, stripes, r = 0.04) => {
      const A = new THREE.Vector3(...a), D = new THREE.Vector3(...b).sub(A), n = stripes || 1, len = D.length();
      for (let i = 0; i < n; i++) {
        const m = new THREE.Mesh(new THREE.CylinderGeometry(r, r, len / n, 12), stripes && i % 2 === 0 ? red : white);
        m.position.copy(A).addScaledVector(D, (i + 0.5) / n);
        m.quaternion.setFromUnitVectors(new THREE.Vector3(0, 1, 0), D.clone().normalize());
        m.castShadow = true; g.add(m);
      }
    };
    const x = side * 20.04, b = side * 21.1, t = side * 20.85;
    for (const z of [-1.54, 1.54]) { bar([x, 0, z], [x, 2.04, z], 9); bar([x, 2.04, z], [t, 2.0, z], 0, 0.02); bar([t, 2.0, z], [b, 0.02, z], 0, 0.02); bar([x, 0.02, z], [b, 0.02, z], 0, 0.02); }
    bar([x, 2.04, -1.54], [x, 2.04, 1.54], 13);
    bar([b, 0.02, -1.54], [b, 0.02, 1.54], 0, 0.02); bar([t, 2.0, -1.54], [t, 2.0, 1.54], 0, 0.02);
    const pts = [], step = 0.11;
    const face = (p, nu, nv) => {
      const q = [];
      for (let i = 0; i <= nu; i++) for (let j = 0; j <= nv; j++) q.push(p(i / nu, j / nv));
      const at = (i, j) => q[i * (nv + 1) + j];
      for (let i = 0; i <= nu; i++) for (let j = 0; j <= nv; j++) {
        if (i < nu) pts.push(...at(i, j), ...at(i + 1, j));
        if (j < nv) pts.push(...at(i, j), ...at(i, j + 1));
      }
    };
    const nz = Math.round(3.08 / step), ny = Math.round(2 / step);
    face((u, v) => [b + (t - b) * v, 0.02 + 1.98 * v, -1.54 + 3.08 * u], nz, ny);
    face((u, v) => [x + (t - x) * v, 2.03, -1.54 + 3.08 * u], nz, 8);
    for (const z of [-1.54, 1.54]) face((u, v) => [x + (b + (t - b) * v - x) * u, 0.02 + 2 * v, z], 10, ny);
    const geo = new THREE.BufferGeometry(), rest = new Float32Array(pts);
    geo.setAttribute("position", new THREE.Float32BufferAttribute(pts, 3));
    const net = new THREE.LineSegments(geo, new THREE.LineBasicMaterial({ color: "#ffffff", transparent: true, opacity: 0.42 }));
    net.frustumCulled = false;
    g.add(net);
    let still = true;
    // hit: where the ball touches the net; age: seconds since then.
    g.shake = (hit, age) => {
      const quiet = !hit || age < 0 || age > 2.5;
      if (quiet && still) return;
      still = quiet;
      const p = geo.attributes.position.array, k = quiet ? 0 : 0.3 * Math.exp(-age * 2.2) * Math.cos(age * 11);
      for (let i = 0; i < p.length; i += 3) {
        const dx = rest[i] - x, dy = rest[i + 1] - (hit ? hit.y : 0), dz = rest[i + 2] - (hit ? hit.z : 0);
        const loose = Math.min(1, Math.abs(dx) / 0.5);
        p[i] = rest[i] + side * k * loose * Math.exp(-(dy * dy + dz * dz) / 0.35);
      }
      geo.attributes.position.needsUpdate = true;
    };
    return g;
  }

  function boards(texts, colors) {
    const g = new THREE.Group(), cv = document.createElement("canvas");
    cv.width = 2048; cv.height = 64;
    const c = cv.getContext("2d");
    texts.forEach((t, i) => {
      const w = cv.width / texts.length;
      c.fillStyle = colors[i % colors.length][0]; c.fillRect(i * w, 0, w, 64);
      c.fillStyle = colors[i % colors.length][1]; c.font = "800 38px system-ui, sans-serif"; c.textAlign = "center"; c.textBaseline = "middle";
      c.fillText(t, (i + 0.5) * w, 35);
    });
    const make = repeat => {
      const t = new THREE.CanvasTexture(cv);
      t.colorSpace = THREE.SRGBColorSpace; t.wrapS = THREE.RepeatWrapping; t.repeat.x = repeat; t.anisotropy = 4;
      return new THREE.MeshStandardMaterial({ map: t, roughness: 0.6, emissive: "#ffffff", emissiveMap: t, emissiveIntensity: 0.35 });
    };
    const dark = new THREE.MeshStandardMaterial({ color: "#0c1a24" });
    const board = (len, x, z, turn, rep) => {
      const front = make(rep), m = new THREE.Mesh(new THREE.BoxGeometry(len, 0.85, 0.12), [dark, dark, dark, dark, front, dark]);
      m.position.set(x, 0.425, z); m.rotation.y = turn; m.castShadow = m.receiveShadow = true; g.add(m);
    };
    board(L + 2 * OUT, 0, -W / 2 - OUT, 0, 1.3); board(L + 2 * OUT, 0, W / 2 + OUT, Math.PI, 1.3);
    board(W + 2 * OUT, -L / 2 - OUT, 0, Math.PI / 2, 0.75); board(W + 2 * OUT, L / 2 + OUT, 0, -Math.PI / 2, 0.75);
    return g;
  }

  // Four stands of steps, with one little shape per fan. The shader makes them jump.
  function stands(teams, shake) {
    const g = new THREE.Group(), seats = [], step = new THREE.MeshStandardMaterial({ color: "#22323d", roughness: 0.95 });
    const ROWS = 7;
    for (const [len, x, z, turn] of [[L + 6, 0, -W / 2 - OUT - 0.9, 0], [L + 6, 0, W / 2 + OUT + 0.9, Math.PI], [W + 5, -L / 2 - OUT - 0.9, 0, Math.PI / 2], [W + 5, L / 2 + OUT + 0.9, 0, -Math.PI / 2]]) {
      const s = new THREE.Group(); s.position.set(x, 0, z); s.rotation.y = turn; g.add(s);
      for (let i = 0; i < ROWS; i++) {
        const h = 0.75 + i * 0.5, m = new THREE.Mesh(new THREE.BoxGeometry(len, h, 0.85), step);
        m.position.set(0, h / 2, -i * 0.85); m.receiveShadow = true; s.add(m);
        for (let a = -len / 2 + 0.5; a < len / 2 - 0.3; a += 0.62)
          if (Math.random() < 0.86) seats.push(new THREE.Vector3(a + (Math.random() - 0.5) * 0.16, h, -i * 0.85 + 0.05).applyAxisAngle(new THREE.Vector3(0, 1, 0), turn).add(s.position).setComponent(1, h));
      }
    }
    const body = new THREE.CapsuleGeometry(0.19, 0.42, 3, 8), head = new THREE.SphereGeometry(0.115, 8, 6);
    body.translate(0, 0.4, 0); head.translate(0, 0.92, 0);
    const jump = (color, geo) => {
      const m = new THREE.MeshStandardMaterial({ color, roughness: 0.9 });
      m.onBeforeCompile = s => {
        s.uniforms.joy = shake.joy; s.uniforms.clock = shake.clock;
        s.vertexShader = "uniform vec2 joy; uniform float clock;\n" + s.vertexShader.replace("#include <begin_vertex>", `#include <begin_vertex>
          float seat = fract(sin(dot(instanceMatrix[3].xz, vec2(12.9898, 78.233))) * 43758.5453);
          float mine = instanceMatrix[3].x < 0.0 ? joy.x : joy.y;
          transformed.y += abs(sin(clock * (6.0 + seat * 3.0) + seat * 6.28)) * 0.38 * mine + sin(clock * 1.5 + seat * 40.0) * 0.012;`);
      };
      const im = new THREE.InstancedMesh(geo, m, seats.length);
      im.frustumCulled = false;
      return im;
    };
    const bodies = jump("#ffffff", body), heads = jump("#ffffff", head), m = new THREE.Matrix4(), c = new THREE.Color();
    const skins = ["#f0c8a4", "#d9a273", "#a86f44", "#6f4527", "#f3d3b8"], other = ["#e8e8e4", "#40505c", "#7a2f3a", "#2d4a6b", "#c9b26a"];
    seats.forEach((p, i) => {
      m.makeTranslation(p.x, p.y, p.z); bodies.setMatrixAt(i, m); heads.setMatrixAt(i, m);
      const fan = p.x < 0 ? teams[0] : teams[1];  // each half supports one team
      bodies.setColorAt(i, c.set(Math.random() < 0.62 ? fan : other[i % other.length]).multiplyScalar(0.55 + Math.random() * 0.35));
      heads.setColorAt(i, c.set(skins[(i * 7) % skins.length]).multiplyScalar(0.8));
    });
    g.add(bodies, heads);
    return g;
  }

  function build(scene, names, teams) {
    const shake = { joy: { value: new THREE.Vector2(0, 0) }, clock: { value: 0 } };
    scene.background = new THREE.Color("#0a141c");
    scene.fog = new THREE.Fog("#0a141c", 45, 95);
    scene.add(court(teams));
    const under = new THREE.Mesh(new THREE.PlaneGeometry(120, 90), new THREE.MeshStandardMaterial({ color: "#101d26" }));
    under.rotation.x = -Math.PI / 2; under.position.y = -0.02; scene.add(under);
    const goals = [goal(-1), goal(1)];
    scene.add(...goals, stands(teams, shake),
      boards([names[0].toUpperCase(), "CHIP FOOTBALL", names[1].toUpperCase(), "BRAINS BY RADIO"], [[teams[0], "#15120a"], ["#10202b", "#f4f6f2"], [teams[1], "#07151f"], ["#f4f6f2", "#10202b"]]));
    // Roof beams with lamps.
    const beam = new THREE.MeshStandardMaterial({ color: "#1b2a34" }), lamp = new THREE.MeshBasicMaterial({ color: "#fffbea", fog: false });
    for (let x = -20; x <= 20; x += 10) {
      const b = new THREE.Mesh(new THREE.BoxGeometry(0.4, 0.5, 44), beam); b.position.set(x, 13.5, 0); scene.add(b);
      for (const z of [-7, 0, 7]) { const l = new THREE.Mesh(new THREE.BoxGeometry(1.1, 0.1, 2.6), lamp); l.position.set(x, 13.2, z); scene.add(l); }
    }
    scene.add(new THREE.HemisphereLight("#eaf3ff", "#b08a5e", 1.5));
    const sun = new THREE.DirectionalLight("#fff6e0", 2.1);
    sun.position.set(6, 24, 9); sun.castShadow = true;
    sun.shadow.mapSize.set(4096, 4096);
    Object.assign(sun.shadow.camera, { left: -23, right: 23, top: 14, bottom: -14, near: 5, far: 45 });
    sun.shadow.bias = -0.0004; sun.shadow.normalBias = 0.02;
    scene.add(sun);
    const fill = new THREE.DirectionalLight("#cfe4ff", 0.6); fill.position.set(-14, 12, -10); scene.add(fill);
    return { goals, shake };
  }
  return { build };
})();
