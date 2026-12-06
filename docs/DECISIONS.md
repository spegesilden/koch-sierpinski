# Decisions and reversals

Design decisions that were made, reversed, or narrowed. Recorded because the reasoning is not
recoverable from the current text, and someone reading the code fresh will otherwise re-propose
things that were already considered.

- **C++, not JavaScript.** The tool was a browser page. It is now a C++17 library because it is to be
  used inside torus-geodesics, which is C++ and has a standing rule against embedding a JavaScript
  engine. The JS was deleted at `2e95351` rather than kept alongside, so there is one model to
  maintain and no question of which one is right. Its output was extracted to `tests/reference/`
  first. (`CLAUDE.md`, "This was a JavaScript tool")

- **The reference test is exact.** `test_reference` compares every coordinate with `==`. The port is
  bit-exact against the JS on every case, including the polygon vertices, which go through `cos`
  and `sin` (glibc and V8 agree on all of them). A tolerance would hide a change in operation order,
  which is the kind of change that later turns into a different dedupe or a different bump side. If
  a platform ever differs by an ulp, the tolerance and its size are decided here first.

- **Order is part of the output.** Segments and cells are returned in the order the JS produced
  them, and the reference test checks it. `ages` is parallel to `segments`; a Sierpinski step's new
  lines are addressed as an index range; and for the square at ρ = 1/2, which of two coincident
  lines survives the dedupe -- and so which side its next Koch bump goes on -- is decided by which
  came first. The README calls that side "arbitrary"; it is arbitrary but fixed.

- **The square's dedupe only runs at n = 4, ρ = 1/2,** and only within one cell's copies. That is the
  one configuration where copies share whole edges. Elsewhere copies touch at a point (the touching
  ρ) or overlap at an angle, and no inner edge can coincide with another, so the check is skipped.
  Copies of *different* cells are never compared: each cell's copies are disjoint from every other
  cell's.

- **On the torus, conformally.** The figure is drawn on the torus surface, not in a flat panel, and
  through conformal coordinates rather than the plain chart. The plain chart `(u, v)` stretches the
  outside of the tube against the inside by `(R+a)/(R−a)` in one direction only, and a Koch apex then
  misses 60° by 14–29° at `test_torus`'s placements (0.25–0.50 rad, measured); the conformal chart keeps every angle and lets only the size vary,
  which is what keeps a Koch star a star. Rejected: building the steps on the surface with
  geodesics, which is the deeper idea but undefined as it stands -- on a curved surface the two sides
  of a bump do not meet at one apex. Revisit if that question gets an answer. (`PLAN.md`, stage 2a)

- **The torus map lives here, not in torus-geodesics.** It is closed-form for the symmetric torus and
  needs nothing from `tg`, so `ks/torus.hpp` restates torus-geodesics' chart convention rather than
  linking it. The two must agree: `TorusPoint` is `tg::Embed` on a symmetric surface. Non-symmetric
  surfaces need torus-geodesics' own machinery, and that part will live there.

- **An animation frame is a Figure, and the last frame of a step is the next state exactly.** Frames
  reuse the type everything else takes, so the torus map and any viewer need nothing new. The
  browser's S growth `mid ∓ g·(b − a)/2` was rewritten as ends pulled toward the midpoint by `1 − g`
  so that `g = 1` lands on the next state to the bit rather than within an ulp; a viewer that
  switches from the last in-between frame to the still frame then shows no flicker, and the test can
  say `==`. Frames carry no cells, as the browser drew none while a step was in progress.
  (`PLAN.md`, stage 3)

- **The classic Koch bump keeps its own arithmetic.** `KochBump` has two branches: the general
  shape (`P = a + s(1 − r)·d`, `V = M + h·r·(cos θ·n + sin θ·d)`) and, when the shape is exactly the
  defaults, the original `a + d/3`, `a + 2d/3`, `mid + (√3/6)·n`. One formula would be simpler, but
  `0.5 · (1 − 1/3)` is not `1/3` to the bit, so the general form puts the classic curve an ulp off
  and `test_reference`'s `==` fails. The alternative was a tolerance there, which is the thing the
  entry above says to decide first; keeping the branch costs one comparison. `test_model` checks the
  two agree to 1e-12 next to the defaults. (`PLAN.md`, stage 5)

- **A flat viewer here, as well as the torus one there.** Stage 4 put the viewer in torus-viewer,
  on the torus. A flat, interactive view was then asked for, standalone, and it lives in `tools/`
  as `ks_view` rather than as a flat mode in torus-viewer's panel: the plane is where a shape is
  easiest to judge, and a small program here starts in a moment. Its cost is this repo's first
  dependencies, kept to that one target: SDL3 and libepoxy are optional (`ks_view` is skipped
  without them), Dear ImGui is vendored as torus-viewer vendors it, and `core/` and anything a
  parent project gets are unchanged. Not a web page: the JavaScript stays gone.

- **Tests and tools build only at top level.** When torus-geodesics includes this with
  `add_subdirectory`, it gets `ks::core` and nothing else -- no `ks_*` tests in its `ctest`, no
  `ks_svg` in its build. `KS_BUILD_TESTS` and `KS_BUILD_TOOLS` turn them on from a parent.

- **Ages widened to 16 bits.** The JS stored them in a `Uint8Array`. The caps keep every build under
  about 14 steps, so 8 bits never wrapped in practice and the reference output is unaffected; 16 bits
  means the caps are the only limit and nobody has to remember the other one.
