# koch-sierpinski

An interactive playground for chains of **Koch** and **Sierpinski** steps. You type a sequence such as
`SKK` for the first iteration and `SK` for every later one, pick a starting regular polygon, and watch
the figure being built (and animated) step by step.

There are two implementations of the model: the original browser version (open `index.html`, no build
step) and a C++17 port in `core/` that is meant to be linked into other C++ projects. See
[C++ library](#c-library).

```
git clone <this repo>
cd koch-sierpinski
xdg-open index.html        # or just double-click it
npm test                   # optional: runs the model tests with Node >= 18
```

## The two steps

The figure is stored as two lists: the **line segments** that are drawn, and **cells** (triangles and
polygons) that are only bookkeeping.

- **S: Sierpinski step.** Every cell is replaced by one copy per vertex, each scaled by ρ about that
  vertex. The copies' inner edges (n−2 per copy) are added as new lines. For a triangle with ρ = 1/2
  this is the classic step: three midpoint lines, three corner triangles, the middle hole dropped.
  Outlines of cells are never redrawn, so a line that Koch has already removed never comes back.
- **K: Koch step.** Every segment becomes four: the middle third is deleted and replaced by two sides of
  an equilateral triangle. That bump triangle becomes a new (triangle) cell, with the deleted middle
  third as its base. The bump goes to the **left** of the segment's direction; the starting polygon is
  traversed clockwise so "left" is outward.

Bumps on interior lines (the ones S adds) go into the hole by default, because every S line is directed
with the hole on its left. A checkbox sends them into the solid copies instead.

## Sequences

| Field | Meaning | Example |
|---|---|---|
| first iteration | run once | `SKK` |
| n-th iteration (n ≥ 2) | run for every later iteration | `SK` |
| `a \| b \| …` in the n-th field | patterns used in turn (iteration 2 uses `a`, 3 uses `b`, wrapping around) | `SK \| KK` |

Spaces, commas, dots and arrows are ignored, so `S -> K -> K` works. Only `S` and `K` are valid symbols.

Presets include Koch-first (`K` then `SK`), Sierpinski-first (`SK` then `SK`), pure Koch and pure
Sierpinski.

## Polygons and ρ

The start shape is a regular n-gon (n = 3 … 12, side length 1). The copy scale ρ defaults to the n-flake
ratio, `1 / (2 + 2·Σ cos(2πk/n))` for k = 1 … ⌊n/4⌋, at which adjacent copies meet at a vertex
(0.5 for n = 3 and 4, 0.382 for n = 5, 1/3 for n = 6, …). Larger ρ makes copies overlap, smaller ρ
leaves gaps. For n = 4 and ρ = 1/2 the four copies tile the square and share edges; duplicate lines are
removed and the bump side of such shared lines is arbitrary.

## Animation

Each step is animated on its own: S grows its new lines outward from their midpoints, K raises every
bump from its segment. Controls: play/pause, loop, speed (up to 10 steps per second) and a scrubber.
Mouse wheel zooms, dragging pans. Above 300 000 segments the figure is drawn in one colour for speed.

## Size

Each K multiplies the segment count by 4 and adds a cell per segment; each S adds
n·(n−2) lines per polygon cell and 3 per triangle cell. The build stops cleanly at 5 000 000 segments or
3 000 000 cells (`CAP`, `CAP_T` in `src/model.js`). For the plain triangle, alternating S and K grows by
about 5 + √13 ≈ 8.6 per round.

## C++ library

`core/` is a port of `src/model.js` into a static library, `ks_core` (alias `ks::core`). It has no
dependencies and does no I/O, windowing or graphics. Its output matches the JS model exactly: the same
segments, ages and cells, in the same order.

```
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/ks_svg --first K --nth SK --iterations 3 --cells -o koch.svg
```

The API is in `core/include/ks/model.hpp`, namespace `ks`:

```cpp
#include "ks/model.hpp"

ks::OpsResult ops = ks::MakeOps("K", "SK", 3);   // ops.error is non-empty on a bad symbol
ks::BuildResult b = ks::Build(ops.ops, /*into_solid=*/false, /*n=*/3, ks::TouchingRho(3));
const ks::Figure& f = b.states.back();           // states[i] = figure after i steps
for (const ks::Segment& s : f.segments) { /* s.a -> s.b, f.ages[i] = step it appeared */ }
```

`Sierpinski()`, `Koch()`, `InitialFigure()`, `PolygonVertices()` and `ParseSequence()` are also public.
The caps are `ks::kMaxSegments` and `ks::kMaxCells`.

To use it from another CMake project, such as torus-geodesics:

```cmake
add_subdirectory(path/to/koch-sierpinski koch-sierpinski)   # tests and tools stay off
target_link_libraries(my_target PRIVATE ks::core)
```

The tests and `ks_svg` only build when this is the top-level project. Turn them on with
`-DKS_BUILD_TESTS=ON` / `-DKS_BUILD_TOOLS=ON`.

## Layout

```
CMakeLists.txt    C++ build
core/include/ks/  C++ model API (model.hpp)
core/src/         C++ model
tests/            test_model.cpp (C++, ctest) and model.test.js (JS, node --test)
tools/ks_svg.cpp  command line: build a sequence, write SVG
index.html        page and controls
src/model.js      pure model (no DOM): sierpinski(), koch(), build(), parseSeq(), ...
src/app.js        canvas drawing, animation, controls
src/style.css
demos/            two earlier single-file explorers
```

`demos/koch-explorer.html` is a one-step Koch generalization with parameters r (size of the removed
piece), θ (tilt from the normal), h (apex height) and s (position of the removed piece).
`demos/sierpinski-explorer.html` is a Sierpinski triangle with a movable cut position s.

## Status

The model is covered by tests (`npm test`). The UI has been exercised headless against a stubbed canvas
but not yet opened in a real browser. No license has been chosen yet.
