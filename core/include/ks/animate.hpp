#pragma once

#include <vector>

#include "ks/model.hpp"

// The animation as geometry (PLAN.md, stage 3): the figure at a fractional step tau, so a viewer
// draws what it is given and a test can check the in-betweens. Ported from the browser's draw(),
// drawGrowing(), drawKoch() and ease() (git show 2e95351^:src/app.js), which computed this inline
// while drawing.
//
// Every frame is a Figure, so anything that takes one -- MapOntoTorus included -- takes a frame.

namespace ks {

/// The browser's easing, smoothstep: u^2 (3 - 2u). 0 -> 0, 1 -> 1, flat at both ends.
double Ease(double u);

/// One step in progress, at eased progress `g` in [0, 1], from `before` to `after` (which must be
/// `after = Sierpinski(before, ...)` or `Koch(before, ...)` as `type` says, with `step` its age).
///
///   S: `before`'s segments, then `after`'s new lines grown out from their midpoints to a fraction
///      `g` of their length. Same count and order as `after`; `first_new` as in `after`.
///   K: every segment of `before` as a-P, P-V, V-Q, Q-b with the apex V raised from M, the middle
///      of P-Q, by g of its full offset (KochBump, shaped by `k`, which must be what `after` was
///      built with); a-P and Q-b keep their age, the bump sides get `step`. Same count and order as
///      `after`.
///
/// At g = 1 the segments and ages equal `after`'s EXACTLY (bit for bit), so the last frame of a step
/// is the next still frame with no jump. At g = 0 an S frame has the new lines at zero length and a
/// K frame has every segment cut in four, collinear.
///
/// Cells are not animated and the frame has none: the browser drew cells on still frames only.
Figure StepFrame(const Figure& before, const Figure& after, char type, int step, double g,
                 const KochShape& k = {});

/// The figure at tau in [0, b.Done()], clamped. Within 1e-9 of an integer it is that state's
/// segments and ages (still frame, no cells, like the browser); otherwise StepFrame between
/// floor(tau) and the next state at g = Ease(tau - floor(tau)), with the bump shape `b` was built
/// with. `ops` is what `b` was built from.
Figure FrameAt(const BuildResult& b, const std::vector<Op>& ops, double tau);

}  // namespace ks
