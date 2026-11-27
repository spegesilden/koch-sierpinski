# tests/reference

The JS model's output, written by `generate.js` before the JavaScript was deleted. It is the oracle
for the C++ port: `tests/test_reference.cpp` rebuilds every case and compares with `==`.

**Do not edit these files to make a test pass.** The JS is gone, so they cannot be regenerated from
the working tree. The generator and the model it ran are in history:

    git show 0c53bd3:tests/reference/generate.js
    git show 0c53bd3:src/model.js

Format, one record per line:

    case <first> <nth> <iterations> <sides> <rho> <into_solid>
    counts <segments> <cells>        one per state, states[0] .. states[done]
    s <ax> <ay> <bx> <by> <age>      the final figure's segments, in order
    p <x> <y>                        its polygon cells' vertices, in order
    t <x> <y>                        its triangle cells' vertices, in order

Numbers are JS's shortest round-trip form, so `>>` into a `double` gives back the identical value.

| file | first | nth | iterations | n | ρ | into_solid | covers |
|---|---|---|---|---|---|---|---|
| triangle_sk | SK | SK | 2 | 3 | touching | no | the classic case |
| pentagon_koch | K | SK | 2 | 5 | touching | yes | Koch first, golden-ratio ρ |
| square_dedupe | S | S | 3 | 4 | touching | no | the n = 4, ρ = 1/2 dedupe |
| hexagon_patterns | SKK | SK\|KK | 2 | 6 | touching | no | `|` patterns, cells of both kinds |
| dodecagon_solid | S | KS | 2 | 12 | touching | yes | the largest polygon |
| octagon_rho | SK | S | 2 | 8 | 0.25 | no | a non-touching ρ |
