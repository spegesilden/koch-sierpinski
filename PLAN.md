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

## Stage 2a — the figure on a torus, conformally (done)

Built before stage 3, because where the figure is drawn decided stage 4's open question.

| port | from | notes |
|---|---|---|
| `core/include/ks/torus.hpp`, `core/src/torus.cpp` | — | the conformal chart and `MapOntoTorus` |
| `tools/ks_torus.cpp` | — | SVG preview and OBJ (f3d, Blender) |

- The symmetric torus in torus-geodesics' chart, `X = (ρ cos v, ρ sin v, a sin u)`, `u = 0` outer.
- `w(u) = 2a/√(R²−a²) · atan(√((R−a)/(R+a)) · tan(u/2))` makes `(w, v)` conformal: metric
  `ρ²(dw² + dv²)`. The figure is placed in that `W × 2π` rectangle (`Placement`), each segment
  subdivided, and mapped through `u(w)`. Angles survive exactly; size scales with `ρ`, so a figure
  is `(R+a)/(R−a)` times larger on the outside of the tube than on the inside.
- `SurfaceFigure` is flat arrays (`points`, `starts`, `ages`) so a GL viewer can upload it as line
  strips without reshaping.

Gating, `tests/test_torus.cpp`: `u(w(u)) = u`; the chart is conformal by central differences on
three tori (`X_w·X_v = 0`, `|X_w| = |X_v| = ρ`, to 1e-6); every Koch apex measures 60° on the
surface to 1e-3 rad at four placements, one straddling the inner-equator seam, while the naive
chart `u = 2πw/W` misses by more than 0.05 rad (measured: 0.25–0.50) -- the control that makes the
60° a measurement; strips are continuous across the seam and every point lies on the torus.

## Stage 3 — the animation, as geometry (done)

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

As built:

- Two functions. `StepFrame(before, after, type, step, g)` is one step at eased progress `g`;
  `FrameAt(build, ops, tau)` clamps `tau`, returns a still frame within 1e-9 of an integer (the
  browser's rule), and otherwise calls `StepFrame` with `g = Ease(tau − floor(tau))`. `Ease` is the
  browser's smoothstep, `u²(3 − 2u)`.
- A frame is a `Figure`, so `MapOntoTorus` takes it unchanged. It has no cells: the browser drew
  cells on still frames only, and copying millions of cells per frame to then not draw them is
  waste. A viewer that wants cells draws `states[round(tau)]`'s.
- **One deliberate change from `app.js`.** The browser grew an S line as `mid ∓ g·(b − a)/2`; here
  each end is pulled toward the midpoint by `1 − g`. Same line, but at `g = 1` the pull is exactly
  zero, so the last frame of a step is the next state to the bit; the browser's form misses `a` and
  `b` by an ulp, and with it 9 of the gate's checks fail (measured). The K apex needed no change:
  `1 · kBumpHeight · dy` is `kBumpHeight · dy` exactly.
- Frame order and ages are `after`'s: K emits `a–P, P–V, V–Q, Q–b` as `Koch()` does, so ages stay
  parallel to segments and the torus strips keep their colours through a step.

Gated on four builds (both step kinds, both cell kinds, `into_solid`, n = 3, 4, 5, 6): both ends of
every step as above, the K pieces collinear and summing to the original at `g = 0`, every integer
`tau` a still frame, clamping, and continuity -- the largest endpoint move between 200 frames per
step is 0.0022, under the 0.0075 smoothstep bound.

## Stage 4 — the viewer, in torus-geodesics (done there, stage 79)

The browser page's controls, in torus-geodesics' own stack (SDL3, OpenGL 3.3, Dear ImGui): polygon
sides (3–12), ρ with a "touching" button, the two sequence fields, iterations (1–12), the presets
listed in `README.md`, `into_solid`, colour by age, show cells, play/pause, loop, speed (0.1–10
steps/s) and a τ scrubber. The browser drew a single colour above 300 000 segments and skipped cells
above 300 000; with GL that limit may not be needed.

**Decided:** on the surface, conformally (stage 2a, `docs/DECISIONS.md`). torus-geodesics draws
`MapOntoTorus`'s strips over its own torus mesh, with the controls above plus the `Placement`
(where on the torus, size, rotation) and a copies count around the ring.

Not yet handled, and torus-geodesics' to decide: its tori are not all symmetric. `R(v)`, `a(v)` and
the registry's other surfaces have no closed-form conformal chart; `tg/flatten.hpp`'s harmonic map
to the flat torus is the candidate replacement for `w(u)` there. Until then the figure is offered on
the symmetric torus only.

Built in torus-geodesics, so its `PLAN.md` gets the stage and this one only points there: **done there
as its stage 79** (`app/figure.hpp`).

## Stage 4b — a flat viewer here (done)

Asked for after stage 5's bump shape: a 2D, interactive view, standalone. `tools/ks_view` (SDL3,
OpenGL 3.3, Dear ImGui vendored in `third_party/`), with stage 4's controls plus the bump shape.
Built after stage 5's Koch half; numbered 4b because it is stage 4's viewer, flat. No gate of its
own -- it draws `Build` and `FrameAt` and computes nothing -- and it was checked by running it.
`docs/DECISIONS.md`, "A flat viewer here".

## Stage 5 — the demos (second wing)

Not on the path to torus-geodesics; ported only if wanted.

| port | from | notes |
|---|---|---|
| generalised Koch step (done) | `demos/koch-explorer.html` | removed piece size r, tilt θ from the normal, apex height h, position s |
| Sierpinski with a moving cut | `demos/sierpinski-explorer.html` | cut position s |

Their output was not extracted into `tests/reference/`. A port would need its own acceptance tests,
for example that r = 1/3, θ = 0, h = √3/2, s = 1/2 reproduces `Koch()` exactly.

### The generalised Koch step, as built

- `ks::KochShape {cut, cut_at, tilt, apex}` is the demo's `{r, s, θ, h}`, with θ in radians. The
  defaults are the classic curve. `Koch()`, `Build()` and `StepFrame()` take it as a last argument
  defaulting to them, so every existing caller -- torus-viewer's included -- is unchanged.
- `KochBump()` is the one place a bump's points are computed; `Koch()` and the animation both call
  it, so a shaped step's last frame is still the next state to the bit.
- The defaults run the original arithmetic, not the general form (`docs/DECISIONS.md`), so
  `test_reference` stays `==`.
- `BuildResult::koch` records the shape, and `FrameAt` animates with it: a viewer that passes the
  shape to `Build` gets the animation right without passing it again.
- `KochShapeError()` gives the ranges: 0 < cut < 1, 0 ≤ cut_at ≤ 1, |tilt| < 90°, apex > 0. Inside
  them the apex is on the left and every cell counter-clockwise. Crossings are not checked, as the
  demo did not.
- `ks_svg` and `ks_torus` take `--cut`, `--cut-at`, `--tilt DEG`, `--apex`. The demo's open curve,
  flip and dimension estimate were not ported.

Gating: `test_model` (a skew bump worked by hand, the same bump on a rotated segment, the general
form within 1e-12 of the classic, counts and ages unchanged by the shape, every cell
counter-clockwise, the range errors), `test_animate` (every build again with a skew bump: both ends
of each step exact, continuity), `test_reference` unchanged.

Not done: the controls in torus-viewer's Koch / Sierpinski panel. That is torus-viewer's to build,
as stage 4 was.
