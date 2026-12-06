# Working in this repo

A C++17 library that builds chains of Koch (K) and Sierpinski (S) steps on regular polygons. Read this
file before touching anything.

## Commands

    cmake -S . -B build
    cmake --build build -j
    ctest --test-dir build --output-on-failure

## What this is for

Figures for **torus-geodesics** (`../torus-geodesics`), which links `ks::core` through
`add_subdirectory`. This repo is the model and its tests; the picture people look at is drawn in the
torus project, not here. `tools/ks_svg` and `tools/ks_view` (flat, in a window) exist to see a
figure without it.

## The one structural rule

**`core/` must be free of windowing, graphics and file I/O.** No GL, no window handle, no `fstream`.
It is what every test links against directly, and what torus-geodesics links into its own `core/`
rules -- a dependency here becomes a dependency there.

Everything above it may depend on it; it may never depend on anything above. Tests and `tools/` may do
file I/O.

## Layout

    CMakeLists.txt    the build. C++17. The library and tests have no dependencies; only
                      tools/ks_view does (SDL3, libepoxy, third_party/'s Dear ImGui), and it is
                      skipped when they are missing. Tests and tools build only when this is the
                      top-level project (KS_BUILD_TESTS / KS_BUILD_TOOLS), so a parent project gets
                      the library and nothing else.
    PLAN.md           the stage order. Follow it.
    core/             the model.
      include/ks/     the public headers. model.hpp is the figure; torus.hpp puts it on a torus
                      through conformal coordinates (stage 2a); animate.hpp is the figure at a
                      fractional step, for animation (stage 3). Includes read `ks/model.hpp`.
      src/            the sources.
    tests/            check.hpp is the whole framework; one main() per test, added with
                      ks_add_test() in tests/CMakeLists.txt.
      reference/      the JS model's output. The oracle -- see below.
    tools/            ks_svg: a sequence as flat SVG. ks_torus: on a torus, as an SVG preview or
                      an OBJ for f3d / Blender. ks_view: the flat figure in a window, interactive.
    third_party/      Dear ImGui, byte-identical to torus-viewer's copy. For ks_view only.
    docs/DECISIONS.md decisions that were made, reversed or narrowed, and why.

## This was a JavaScript tool

It shipped as a browser page (`index.html`, `src/model.js`, `src/app.js`) with two single-file
explorers in `demos/`. The C++ began as a port of `src/model.js`. The JS was deleted at `2e95351`; it
is still in git history and nothing about it is lost:

    git show 2e95351^:src/app.js

The numbers the JS produced were extracted first, into `tests/reference/`, by a generator that is
itself in history (`git show 0c53bd3:tests/reference/generate.js`). That directory is the oracle: a
C++ result disagreeing with it is the port's bug until shown otherwise. `tests/test_reference`
compares with `==`, because the port reproduces the JS to the bit.

## Workflow

1. Open `PLAN.md` and find the current stage.
2. Read what it names -- for a port stage, the JS it came from, via `git show 2e95351^:<path>`.
3. Implement.
4. `ctest` must pass, including every test the stage lists as gating.
5. Stop at the end of the stage and report. Do not begin the next one.
6. If a stage is built in a different order than `PLAN.md` says, edit `PLAN.md`. A stale plan is
   worse than none.

Commit to `main` and push to `origin/main` when asked; no branches or PRs unless asked.

## Never

- **Never edit `tests/reference/` to make a test pass.** Those numbers came from the JS, which is
  gone; they cannot be regenerated from the working tree.
- **Never loosen `test_reference`'s `==` to a tolerance quietly.** If a libm change moves a vertex by
  an ulp, record the decision in `docs/DECISIONS.md` first.
- **Never reorder segments or cells.** Order is part of the output: `ages` are parallel to
  `segments`, a Sierpinski step's new lines are addressed as `segments[first_new..]`, and the
  square's dedupe keeps whichever duplicate came first, which decides its bump side.
- **Never put I/O, graphics or a dependency in `core/`.** It ends up inside torus-geodesics.
- **Never let `ks::TorusPoint` drift from `tg::Embed`.** `ks/torus.hpp` restates torus-geodesics'
  chart (`u = 0` the outer equator, `z = a sin u`) so the strips land on the torus it draws. Change
  one, change both.
- **Never map onto the torus through the plain `(u, v)` chart.** It does not preserve angles; the
  conformal `w(u)` is the point (`docs/DECISIONS.md`, "On the torus, conformally").
- **Never bring back a JavaScript engine.** Getting out of the browser is the point of the port, as it
  was for torus-geodesics.

## Style

The same as torus-geodesics. C++17. `namespace ks`. Headers under `core/include/ks/`, sources under
`core/src/`, snake_case filenames, PascalCase functions, `kPi`-style constants. File-local helpers go
in an anonymous namespace. Sizes and indices are `std::size_t`; small quantities with their own
meaning (sides, step, iteration) are `int`.

`.clang-format` (Google, 100 columns) settles the mechanical part and is a copy of torus-geodesics'.

Comments explain *why*, especially orientation: which way a segment runs decides which side its Koch
bump goes, and that is the convention everything else depends on.

There is no test framework, only `tests/check.hpp` (shared with torus-geodesics) and a `main()` per
test.
