'use strict';
// Writes tests/reference/*.txt from the JS model (src/model.js). Run from the repo root:
//     node tests/reference/generate.js
// Kept for provenance: the JS was deleted after this ran, and these files are now the oracle
// for the C++ port (tests/test_reference.cpp).
//
// Format, one record per line:
//   case <first> <nth> <iterations> <sides> <rho> <into_solid>
//   counts <segments> <cells>        one per state, states[0] .. states[done]
//   s <ax> <ay> <bx> <by> <age>      the final figure's segments, in order
//   p <x> <y>                        its polygon cells' vertices, in order
//   t <x> <y>                        its triangle cells' vertices, in order
// Numbers are JS's shortest round-trip form, so they parse back to the identical double.
const fs = require('fs');
const path = require('path');
const M = require('../../src/model.js');

const cases = [
  ['triangle_sk',      'SK',  'SK',    2, 3,  null, false],
  ['pentagon_koch',    'K',   'SK',    2, 5,  null, true ],
  ['square_dedupe',    'S',   'S',     3, 4,  null, false],
  ['hexagon_patterns', 'SKK', 'SK|KK', 2, 6,  null, false],
  ['dodecagon_solid',  'S',   'KS',    2, 12, null, true ],
  ['octagon_rho',      'SK',  'S',     2, 8,  0.25, false],
];

for (const [name, first, nth, iterations, n, rhoIn, intoSolid] of cases) {
  const rho = rhoIn === null ? M.touchingRho(n) : rhoIn;
  const { ops, err } = M.makeOps(first, nth, iterations);
  if (err) throw new Error(err);
  const { states, done, capped } = M.build(ops, intoSolid, n, rho);
  if (capped) throw new Error(name + ' hit the cap');
  const out = [`case ${first} ${nth} ${iterations} ${n} ${rho} ${intoSolid ? 1 : 0}`];
  for (const s of states) out.push(`counts ${s.S} ${M.cellCount(s)}`);
  const f = states[done];
  for (let i = 0; i < f.S; i++) {
    const k = i * 4;
    out.push(`s ${f.segs[k]} ${f.segs[k + 1]} ${f.segs[k + 2]} ${f.segs[k + 3]} ${f.ages[i]}`);
  }
  for (let i = 0; i < f.NP * f.nv * 2; i += 2) out.push(`p ${f.P[i]} ${f.P[i + 1]}`);
  for (let i = 0; i < f.NT * 6; i += 2) out.push(`t ${f.Tc[i]} ${f.Tc[i + 1]}`);
  fs.writeFileSync(path.join(__dirname, name + '.txt'), out.join('\n') + '\n');
  console.log(name, out.length, 'lines');
}
