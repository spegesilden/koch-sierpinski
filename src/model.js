// Koch / Sierpinski model: pure functions, no DOM. Loaded by index.html and by the tests.
const CAP = 5000000;              // max segments
const CAP_T = 3000000;            // max cells
const SQ = Math.sqrt(3) / 6;      // Koch bump height = SQ * |segment|

// Largest rho for which the n copies (scaled rho about each vertex) do not overlap
// (the n-flake ratio: 1 / (2 + 2*sum_{k=1}^{floor(n/4)} cos(2*pi*k/n))).
function touchingRho(n) {
  let s = 0;
  for (let k = 1; k <= Math.floor(n / 4); k++) s += Math.cos(2 * Math.PI * k / n);
  return Math.round(1e12 / (2 + 2 * s)) / 1e12;
}

// Regular n-gon with side 1 and a horizontal bottom edge, counter-clockwise.
function polygonVerts(n) {
  const R = 1 / (2 * Math.sin(Math.PI / n)), v = [];
  for (let k = 0; k < n; k++) {
    const a = -Math.PI / 2 - Math.PI / n + 2 * Math.PI * k / n;
    v.push([R * Math.cos(a), R * Math.sin(a)]);
  }
  return v;
}

// State:  segs/ages  - Float64Array [ax,ay,bx,by]*S  (Koch bump goes to the LEFT of a->b)
//         P, NP      - polygon cells, nv vertices each (stride 2*nv), counter-clockwise
//         Tc, NT     - triangle cells (stride 6), counter-clockwise (bump triangles and their copies)
function initState(n) {
  const v = polygonVerts(n);
  const segs = new Float64Array(n * 4), ages = new Uint8Array(n);
  for (let k = 0; k < n; k++) {            // boundary traversed clockwise, so "left" = outward
    const a = v[(k + 1) % n], b = v[k];
    segs.set([a[0], a[1], b[0], b[1]], k * 4);
  }
  const P = new Float64Array(2 * n);
  v.forEach((p, k) => { P[2 * k] = p[0]; P[2 * k + 1] = p[1]; });
  return { segs, ages, S: n, S0: n, P, NP: 1, Tc: new Float64Array(0), NT: 0, nv: n };
}

// Sierpinski step. New lines sit at indices S0..S-1 of the returned state.
function sierpinski(st, step, intoSolid, rho) {
  const { segs, ages, S, P, NP, Tc, NT, nv } = st;
  const cap = S + NP * nv * (nv - 2) + NT * 3;
  const segs2 = new Float64Array(cap * 4), ages2 = new Uint8Array(cap);
  segs2.set(segs.subarray(0, S * 4)); ages2.set(ages.subarray(0, S));
  let si = S;
  const P2 = new Float64Array(NP * nv * nv * 2), T2 = new Float64Array(NT * 3 * 6);
  const vx = new Float64Array(16), vy = new Float64Array(16), cx = new Float64Array(16), cy = new Float64Array(16);
  const add = (ax, ay, bx, by) => {
    if (intoSolid) { [ax, ay, bx, by] = [bx, by, ax, ay]; }
    const k = si * 4; segs2[k] = ax; segs2[k+1] = ay; segs2[k+2] = bx; segs2[k+3] = by;
    ages2[si++] = step;
  };
  const rnd = x => Math.round(x * 1e9);
  function run(cells, N, m, out) {
    const dedupe = (m === 4 && Math.abs(rho - 0.5) < 1e-9);
    for (let c = 0; c < N; c++) {
      for (let j = 0; j < m; j++) { vx[j] = cells[c*2*m + 2*j]; vy[j] = cells[c*2*m + 2*j + 1]; }
      const seen = dedupe ? new Set() : null;
      for (let i = 0; i < m; i++) {
        for (let j = 0; j < m; j++) { cx[j] = vx[i] + rho * (vx[j] - vx[i]); cy[j] = vy[i] + rho * (vy[j] - vy[i]); }
        const o = (c * m + i) * 2 * m;                         // the copy at vertex i
        for (let j = 0; j < m; j++) { out[o + 2*j] = cx[j]; out[o + 2*j + 1] = cy[j]; }
        // inner edges of the copy: c_j -> c_{j+1} for j = i+1 .. i+m-2. The copy lies on their left,
        // so the reversed edge has the hole on its left.
        for (let t = 1; t <= m - 2; t++) {
          const j = (i + t) % m, j2 = (j + 1) % m;
          const ax = cx[j2], ay = cy[j2], bx = cx[j], by = cy[j];
          if (seen) {
            const p = [rnd(ax), rnd(ay)], q = [rnd(bx), rnd(by)];
            const lo = (p[0] < q[0] || (p[0] === q[0] && p[1] <= q[1])) ? [p, q] : [q, p];
            const key = lo[0] + '|' + lo[1];
            if (seen.has(key)) continue;
            seen.add(key);
          }
          add(ax, ay, bx, by);
        }
      }
    }
  }
  run(P, NP, nv, P2);
  run(Tc, NT, 3, T2);
  return { segs: segs2.subarray(0, si * 4), ages: ages2.subarray(0, si), S: si, S0: S,
           P: P2, NP: NP * nv, Tc: T2, NT: NT * 3, nv };
}

// Koch step on every segment; each bump also becomes a new triangle cell.
function koch(st, step) {
  const { segs, ages, S, P, NP, Tc, NT, nv } = st;
  const S3 = S * 4;
  const segs3 = new Float64Array(S3 * 4), ages3 = new Uint8Array(S3);
  const T3 = new Float64Array((NT + S) * 6);
  T3.set(Tc.subarray(0, NT * 6));
  for (let i = 0; i < S; i++) {
    const k = i * 4;
    const ax = segs[k], ay = segs[k+1], bx = segs[k+2], by = segs[k+3];
    const dx = bx - ax, dy = by - ay;
    const px = ax + dx/3, py = ay + dy/3, qx = ax + 2*dx/3, qy = ay + 2*dy/3;
    const vx = (ax+bx)/2 - SQ * dy, vy = (ay+by)/2 + SQ * dx;   // left normal = (-dy, dx)
    segs3.set([ax,ay,px,py,  px,py,vx,vy,  vx,vy,qx,qy,  qx,qy,bx,by], i * 16);
    const a = ages[i], j = i * 4;
    ages3[j] = a; ages3[j+1] = step; ages3[j+2] = step; ages3[j+3] = a;
    T3.set([px,py, qx,qy, vx,vy], (NT + i) * 6);   // glued triangle; its base P-Q is the deleted line
  }
  return { segs: segs3, ages: ages3, S: S3, S0: S3, P, NP, Tc: T3, NT: NT + S, nv };
}

// ---- sequences ----
function parseSeq(str) {
  const clean = str.toUpperCase().replace(/[\s,.>\-→·]+/g, '');
  const bad = clean.match(/[^SK]/);
  if (bad) return { err: `unknown symbol "${bad[0]}" (use S and K)` };
  return { ops: clean.split('') };
}

function makeOps(first, nth, iterations) {
  const f = parseSeq(first);
  if (f.err) return { err: 'first iteration: ' + f.err };
  const bodies = [];
  for (const part of nth.split('|')) {
    const p = parseSeq(part);
    if (p.err) return { err: 'n-th iteration: ' + p.err };
    bodies.push(p.ops);
  }
  const ops = [];
  f.ops.forEach((t, j) => ops.push({ t, iter: 1, j: j + 1, len: f.ops.length }));
  for (let n = 2; n <= iterations; n++) {
    const b = bodies[(n - 2) % bodies.length];
    b.forEach((t, j) => ops.push({ t, iter: n, j: j + 1, len: b.length }));
  }
  return { ops };
}

const cellCount = st => st.NP + st.NT;

// states[i] = figure after i steps.
function build(ops, intoSolid, n, rho) {
  const states = [initState(n)];
  let capped = false;
  for (let i = 0; i < ops.length; i++) {
    const st = states[i];
    if (ops[i].t === 'S') {
      if (st.S + st.NP * st.nv * (st.nv - 2) + 3 * st.NT > CAP || st.NP * st.nv + 3 * st.NT > CAP_T) { capped = true; break; }
      states.push(sierpinski(st, i + 1, intoSolid, rho));
    } else {
      if (4 * st.S > CAP || cellCount(st) + st.S > CAP_T) { capped = true; break; }
      states.push(koch(st, i + 1));
    }
  }
  return { states, done: states.length - 1, capped };
}

// Node export (ignored in the browser, where `module` is undefined)
if (typeof module !== 'undefined' && module.exports) {
  module.exports = { CAP, CAP_T, SQ, touchingRho, polygonVerts, initState, sierpinski, koch, parseSeq, makeOps, cellCount, build };
}
