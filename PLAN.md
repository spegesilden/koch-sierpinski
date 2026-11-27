# The port's staging

This repo was a browser tool and is now a C++ library for torus-geodesics (`CLAUDE.md`, "What this is
for"). The stages below are the order the C++ is built in. Each keeps the rules of stage 1: `core/`
stays free of windowing, graphics and file I/O, and `tests/reference/` is the gate.

The `from` column is provenance. The JS was deleted at `2e95351`; read it with
`git show 2e95351^:<path>`.

## Stage 1 — the model (done)

| port | from | notes |
|---|---|---|
| `core/include/ks/model.hpp`, `core/src/model.cpp` | `src/model.js` | the whole model |
| `tests/test_model.cpp` | `test/model.test.js` | every JS test, same expected numbers |
| `tools/ks_svg.cpp` | — | so a figure can be seen without a viewer |

How it was ported, where a choice was open:

- **Flat arrays became structs.** `Float64Array [ax,ay,bx,by]*S` is `std::vector<Segment>`, cells are
  `std::vector<Point>` with `sides` (or 3) points each. `S0` is `first_new`; `S`, `NP`, `NT` are
  derived from the vectors' sizes instead of being stored.
- **Ages are `uint16_t`, not `uint8_t`.** The JS's `Uint8Array` would wrap at step 256. The caps stop
  every build long before that (about 14 steps), so the output is the same, but the wider type means
  the cap is the only limit.
- **Errors are strings in the result** (`OpsResult::error`, `ParsedSequence::error`), with the JS's
  wording, rather than exceptions.
- **`ParseSequence` handles UTF-8.** `→` and `·` are multi-byte; an unknown symbol is reported as the
  whole character, not its first byte.

Gating: `test_model`.

## Stage 2 — the oracle, and the JS goes (done)

- `tests/reference/*.txt`: six cases written by the JS model (`0c53bd3`, `generate.js`): counts after
  every step and the whole final figure, in order. They cover n = 3, 4, 5, 6, 8, 12, the square's
  dedupe, `into_solid`, `|` patterns and a non-touching ρ.
- `tests/test_reference.cpp` rebuilds each and compares with `==`. The port is bit-exact.
- The build split into `core/`, `tools/`, `tests/` with `ks_add_test()`, as torus-geodesics has.
- The JS deleted at `2e95351`: `index.html`, `src/`, `demos/`, `package.json`, the node tests.

Gating: `test_model`, `test_reference`.

## Stage 3 — the animation, as geometry

The browser animated each step on its own, and the drawing code computed the in-between geometry
inline. That geometry belongs in `core/`, so any viewer (stage 4) draws it without re-deriving it and a
test can check it.

| port | from | notes |
|---|---|---|
| `core/include/ks/animate.hpp`, `core/src/animate.cpp` | `src/app.js` `draw`, `drawGrowing`, `drawKoch`, `ease` | segments at fractional step τ |

- `τ` runs from 0 to `Done()`. At an integer it is `states[τ]`.
- Between `i` and `i+1`, with `u = ease(τ − i)`:
  - **S**: `states[i]`'s segments, plus `states[i+1]`'s new lines (`first_new..`) grown from their
    midpoints to half-length `u`.
  - **K**: every segment of `states[i]` as `a–P`, `P–V(u)`, `V(u)–Q`, `Q–b`, with the apex raised
    from the segment's midpoint by `u` times the bump height. The new pieces carry age `i+1`.
- Take `ease` from `app.js` as it was.

Gating, new `tests/test_animate.cpp`: at `u = 0` the S frame is `states[i]` plus zero-length lines and
the K frame is `states[i]`'s lines subdivided; at `u = 1` both equal `states[i+1]`'s segments exactly.

## Stage 4 — the viewer, in torus-geodesics

The browser page's controls, in torus-geodesics' own stack (SDL3, OpenGL 3.3, Dear ImGui): polygon
sides (3–12), ρ with a "touching" button, the two sequence fields, iterations (1–12), the presets
listed in `README.md`, `into_solid`, colour by age, show cells, play/pause, loop, speed (0.1–10
steps/s) and a τ scrubber. The browser drew a single colour above 300 000 segments and skipped cells
above 300 000; with GL that limit may not be needed.

**Open, decide before starting:** whether the figure is drawn flat in a panel, or mapped onto the
surface. That changes which torus-geodesics files this touches, and is the user's call. Record the
answer in `docs/DECISIONS.md`.

Built in torus-geodesics, so its `PLAN.md` gets the stage and this one only points there.

## Stage 5 — the demos (second wing)

Not on the path to torus-geodesics; ported only if wanted.

| port | from | notes |
|---|---|---|
| generalised Koch step | `demos/koch-explorer.html` | removed piece size r, tilt θ from the normal, apex height h, position s |
| Sierpinski with a moving cut | `demos/sierpinski-explorer.html` | cut position s |

Their output was not extracted into `tests/reference/`. A port would need its own acceptance tests,
for example that r = 1/3, θ = 0, h = √3/6, s = 1/2 reproduces `Koch()` exactly.
