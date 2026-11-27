'use strict';
// Run with:  node --test
const test = require('node:test');
const assert = require('node:assert/strict');
const M = require('../src/model.js');

// helper: (segments, cells) after every step of a sequence
function counts(first, nth, iterations, { n = 3, rho = 0.5, intoSolid = false } = {}) {
  const { ops, err } = M.makeOps(first, nth, iterations);
  assert.equal(err, undefined);
  const { states } = M.build(ops, intoSolid, n, rho);
  return states.map(s => [s.S, M.cellCount(s)]);
}

test('Koch-first: K, then SK, SK', () => {
  assert.deepEqual(counts('K', 'SK', 3),
    [[3, 1], [12, 4], [24, 12], [96, 36], [204, 108], [816, 312]]);
});

test('Sierpinski-first: SK, SK, SK', () => {
  assert.deepEqual(counts('SK', 'SK', 3),
    [[3, 1], [6, 3], [24, 9], [51, 27], [204, 78], [438, 234], [1752, 672]]);
});

test('pure Koch multiplies segments by 4 and adds one cell per segment', () => {
  assert.deepEqual(counts('K', 'K', 3), [[3, 1], [12, 4], [48, 16], [192, 64]]);
});

test('pure Sierpinski adds 3 lines per cell and triples the cells', () => {
  assert.deepEqual(counts('S', 'S', 3), [[3, 1], [6, 3], [15, 9], [42, 27]]);
});

test('square at rho = 1/2: copies tile the square, shared lines are deduplicated', () => {
  // 4 boundary segments + the 4 arms of the cross, then 4 more arms in each quarter
  assert.deepEqual(counts('S', 'S', 2, { n: 4 }), [[4, 1], [8, 4], [24, 16]]);
});

test('n-th iteration patterns separated by | are used in turn', () => {
  const { ops } = M.makeOps('S', 'K|S', 4);
  assert.equal(ops.map(o => o.t).join(''), 'SKSK');           // 1: S, 2: K, 3: S, 4: K
  const { ops: o2 } = M.makeOps('SK', 'SK|KK', 4);
  assert.equal(o2.map(o => o.t).join(''), 'SKSKKKSK');        // 1: SK, 2: SK, 3: KK, 4: SK
});

test('separators are ignored, bad symbols are reported', () => {
  assert.deepEqual(M.parseSeq('S -> K, K').ops, ['S', 'K', 'K']);
  assert.match(M.parseSeq('SXK').err, /unknown symbol "X"/);
  assert.match(M.makeOps('SK', 'S|Q', 2).err, /n-th iteration/);
});

test('touchingRho gives the n-flake ratios', () => {
  assert.equal(M.touchingRho(3), 0.5);
  assert.equal(M.touchingRho(4), 0.5);
  assert.ok(Math.abs(M.touchingRho(5) - 0.381966) < 1e-6);
  assert.ok(Math.abs(M.touchingRho(6) - 1 / 3) < 1e-9);
});

test('at the touching rho, adjacent copies share a vertex (n = 3..12)', () => {
  for (let n = 3; n <= 12; n++) {
    const rho = M.touchingRho(n), v = M.polygonVerts(n);
    const copy = i => v.map(p => [v[i][0] + rho * (p[0] - v[i][0]), v[i][1] + rho * (p[1] - v[i][1])]);
    let best = Infinity;
    for (const a of copy(0)) for (const b of copy(1)) best = Math.min(best, Math.hypot(a[0] - b[0], a[1] - b[1]));
    assert.ok(best < 1e-9, `n = ${n}: gap ${best}`);
  }
});

test('regular polygon: side length 1, counter-clockwise, horizontal bottom edge', () => {
  for (let n = 3; n <= 12; n++) {
    const v = M.polygonVerts(n);
    let area = 0;
    for (let k = 0; k < n; k++) {
      const a = v[k], b = v[(k + 1) % n];
      assert.ok(Math.abs(Math.hypot(b[0] - a[0], b[1] - a[1]) - 1) < 1e-12);
      area += a[0] * b[1] - b[0] * a[1];
    }
    assert.ok(area > 0, `n = ${n} should be counter-clockwise`);
    assert.ok(Math.abs(v[0][1] - v[1][1]) < 1e-12, `n = ${n}: bottom edge horizontal`);
  }
});

test('Koch step: first bump is an equilateral triangle on the outer (left) side', () => {
  const st = M.koch(M.initState(3), 1);
  // segment 0 runs v1 -> v0 (clockwise), so its 4 pieces are segs 0..3; piece 1 is P -> V, piece 2 is V -> Q
  const seg = i => Array.from(st.segs.subarray(i * 4, i * 4 + 4));
  const len = s => Math.hypot(s[2] - s[0], s[3] - s[1]);
  for (let i = 0; i < 4; i++) assert.ok(Math.abs(len(seg(i)) - 1 / 3) < 1e-12, `piece ${i}`);
  // The triangle is centred at the origin with circumradius R = 1/sqrt(3). The apex sits at
  // inradius + bump height = R/2 + sqrt(3)/6 = R, i.e. the star tips lie on the circumcircle.
  const [, , vx, vy] = seg(1);
  assert.ok(Math.abs(Math.hypot(vx, vy) - 1 / Math.sqrt(3)) < 1e-12);
});

test('size caps stop the build instead of running away', () => {
  const { ops } = M.makeOps('K'.repeat(20), 'K', 1);
  const m = M.build(ops, false, 3, 0.5);
  assert.equal(m.capped, true);
  assert.ok(m.states[m.done].S <= M.CAP);
});
