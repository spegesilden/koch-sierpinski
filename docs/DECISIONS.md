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

- **Tests and tools build only at top level.** When torus-geodesics includes this with
  `add_subdirectory`, it gets `ks::core` and nothing else -- no `ks_*` tests in its `ctest`, no
  `ks_svg` in its build. `KS_BUILD_TESTS` and `KS_BUILD_TOOLS` turn them on from a parent.

- **Ages widened to 16 bits.** The JS stored them in a `Uint8Array`. The caps keep every build under
  about 14 steps, so 8 bits never wrapped in practice and the reference output is unaffected; 16 bits
  means the caps are the only limit and nobody has to remember the other one.
