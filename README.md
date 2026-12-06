# koch-sierpinski

Chains of **Koch** and **Sierpinski** steps on regular polygons, as a C++17 library. You give a
sequence such as `SKK` for the first iteration and `SK` for every later one, pick a starting regular
polygon, and get the figure after every step: its line segments, the step each one appeared at, and
the cells the next Sierpinski step will subdivide.

It is built to be linked into [torus-viewer](../torus-viewer) (formerly torus-geodesics) and the library has no dependencies. It began
as a browser tool; see [History](#history).

```
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/tools/ks_svg --first K --nth SK --iterations 3 --cells -o koch.svg
./build/tools/ks_view
```

## The viewer

`ks_view` is the figure in a window, flat and interactive: polygon sides, ρ (or touching), the two
sequences and the presets, iterations, `into_solid`, the Koch bump's shape, play / pause / loop /
speed and a step scrubber, colour by step and cells. Drag to pan, wheel to zoom, `f` to fit, space
to play. A build that takes over 50 ms makes the sliders rebuild when let go instead of while
dragging.

It is the one target with dependencies -- SDL3, libepoxy (both found by pkg-config) and Dear ImGui,
vendored in `third_party/` -- and is skipped, with a message, when they are missing. The library
does not depend on any of them. torus-viewer draws the same figure on a torus.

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

The bump can be any triangle, not just the equilateral one on the middle third: `ks::KochShape`
sets how much is cut out (`cut`, default 1/3), where along the segment (`cut_at`, default 1/2),
which way the apex leans (`tilt`, from straight out, positive toward the segment's end) and how far
out it is (`apex`, as a fraction of the cut piece, default √3/2). Pass it to `Build`, or to the tools
as `--cut`, `--cut-at`, `--tilt DEG` and `--apex`:

```
./build/tools/ks_svg --first K --nth K --iterations 4 --cut 0.4 --cut-at 0.35 --tilt 25 --apex 0.9 -o skew.svg
```

Bumps on interior lines (the ones S adds) go into the hole by default, because every S line is directed
with the hole on its left. `into_solid` sends them into the solid copies instead.

## Sequences

| Argument | Meaning | Example |
|---|---|---|
| `first` | run once | `SKK` |
| `nth` | run for every later iteration (n ≥ 2) | `SK` |
| `a \| b \| …` in `nth` | patterns used in turn (iteration 2 uses `a`, 3 uses `b`, wrapping around) | `SK \| KK` |

Spaces, commas, dots, `-`, `>`, `→` and `·` are ignored, so `S -> K -> K` works. Only `S` and `K` are
valid symbols; anything else comes back as an error string.

Useful presets: Koch-first (`K` then `SK`), Sierpinski-first (`SK` then `SK`), `SKK` then `SK`, pure Koch
(`K`, `K`), pure Sierpinski (`S`, `S`), alternating (`S` then `K|S`), and `SK` then `SK|KK`.

## Polygons and ρ

The start shape is a regular n-gon (n = 3 … 12, side length 1). `TouchingRho(n)` is the n-flake ratio,
`1 / (2 + 2·Σ cos(2πk/n))` for k = 1 … ⌊n/4⌋, at which adjacent copies meet at a vertex (0.5 for n = 3
and 4, 0.382 for n = 5, 1/3 for n = 6, …). Larger ρ makes copies overlap, smaller ρ leaves gaps. For
n = 4 and ρ = 1/2 the four copies tile the square and share edges; duplicate lines are removed and the
bump side of such shared lines is arbitrary.

## Size

Each K multiplies the segment count by 4 and adds a cell per segment; each S adds n·(n−2) lines per
polygon cell and 3 per triangle cell. `Build` stops cleanly, with `capped` set, before passing
`ks::kMaxSegments` (5 000 000) or `ks::kMaxCells` (3 000 000). For the plain triangle, alternating S and K
grows by about 5 + √13 ≈ 8.6 per round. Reaching the cap takes about a second.

## Using the library

The API is `core/include/ks/model.hpp`, namespace `ks`:

```cpp
#include "ks/model.hpp"

ks::OpsResult ops = ks::MakeOps("K", "SK", 3);   // ops.error is non-empty on a bad symbol
ks::BuildResult b = ks::Build(ops.ops, /*into_solid=*/false, /*n=*/3, ks::TouchingRho(3));
const ks::Figure& f = b.states.back();           // states[i] = figure after i steps
for (std::size_t i = 0; i < f.segments.size(); i++) {
  // f.segments[i].a -> .b, appeared at step f.ages[i]
}
```

`Sierpinski()`, `Koch()`, `InitialFigure()`, `PolygonVertices()` and `ParseSequence()` are public too.

From another CMake project, such as torus-viewer:

```cmake
add_subdirectory(path/to/koch-sierpinski koch-sierpinski)   # tests and tools stay off
target_link_libraries(my_target PRIVATE ks::core)
```

The tests and `ks_svg` only build when this is the top-level project; turn them on with
`-DKS_BUILD_TESTS=ON` / `-DKS_BUILD_TOOLS=ON`.

## Animation

Each step can be animated on its own: an S grows its new lines out from their midpoints, a K raises
every bump from its segment. `ks/animate.hpp` gives the figure at any fractional step τ in
[0, `Done()`], eased with smoothstep, as an ordinary `Figure`:

```cpp
ks::Figure frame = ks::FrameAt(b, ops.ops, 2.4);   // 40% of the way through step 3
```

At whole τ it is that state; the last in-between frame of a step equals the next state exactly.
Frames have no cells. Since a frame is a `Figure`, `MapOntoTorus` puts it on the torus as it is.

## On a torus

`ks/torus.hpp` draws a figure on a torus of revolution through **conformal** coordinates, so every
angle survives: a Koch bump is still 60° on the surface, and only the size varies, larger on the
outside of the tube than on the inside. The torus is torus-viewer's chart, `X = (ρ cos v, ρ sin v,
a sin u)` with ρ = R + a cos u, and

    w(u) = 2a/√(R²−a²) · atan( √((R−a)/(R+a)) · tan(u/2) )

turns its metric into ρ²(dw² + dv²): a flat W × 2π rectangle, W = 2πa/√(R²−a²), that wraps onto the
torus with no seam. The figure is placed in that rectangle and every segment subdivided and mapped.

```cpp
ks::Torus t{2, 1};
ks::Placement p{ks::ConformalW(t, 0), 0, 0.4, 0};   // outer equator, v = 0, scale, rotation
ks::SurfaceFigure s = ks::MapOntoTorus(f, t, p);    // strip i: points[starts[i] .. starts[i+1])
```

```
./build/tools/ks_torus --first SK --nth SK --iterations 3 --copies 5 --at-u 40 -o torus.svg
./build/tools/ks_torus --first K --nth SK --iterations 3 --obj torus.obj && f3d torus.obj --up +Z
```

## Layout

```
CMakeLists.txt      the build; core/, tools/ and tests/ each have their own
core/include/ks/    the public headers: model.hpp, torus.hpp, animate.hpp
core/src/           the model. No I/O, no graphics, no dependencies
tests/              check.hpp and one test_*.cpp per header, plus test_reference.cpp
tests/reference/    the JS model's output: the oracle for the port
tools/              ks_svg (flat SVG coloured by step), ks_torus (on a torus: SVG preview, OBJ),
                    ks_view (the flat figure in a window, interactive)
third_party/        Dear ImGui, for ks_view only
docs/DECISIONS.md   decisions made or reversed, and why
PLAN.md             the stage order
CLAUDE.md           working rules for this repo
```

## History

This shipped first as a browser page: `index.html` with the model in `src/model.js`, a canvas viewer
with step-by-step animation in `src/app.js`, and two single-file explorers in `demos/`. The model was
ported to C++ and the JavaScript deleted at `2e95351`. Everything is still in git history:

```
git show 2e95351^:src/app.js
```

The viewer is `ks_view` here, flat, and torus-viewer's panel, on the torus. Of the demos, the Koch explorer's bump shape is `ks::KochShape`; the
Sierpinski explorer has no C++ equivalent yet (`PLAN.md`, stage 5).

No license has been chosen yet.
