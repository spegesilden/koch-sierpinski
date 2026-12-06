// The animation as geometry (ks/animate.hpp, PLAN.md stage 3). The gate: a step's frame at g = 1 is
// the next state exactly, and at g = 0 it is the previous state -- with the S step's new lines at
// zero length and the K step's segments cut in four, collinear. In between the frames move
// continuously, and FrameAt lands on still frames at integers and clamps outside [0, Done()].
//
// Run over a build that has both kinds of step, both kinds of cell, into_solid and a non-triangle,
// so the S frames grow lines on polygons and on triangles; and each with a skew Koch bump too, so
// FrameAt is seen to animate the shape the build was made with.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <tuple>

#include "check.hpp"
#include "ks/animate.hpp"
#include "ks/model.hpp"

using namespace ks;

namespace {

bool SameSegments(const Figure& f, const Figure& g) {
  if (f.segments.size() != g.segments.size() || f.ages != g.ages) return false;
  for (std::size_t i = 0; i < f.segments.size(); i++) {
    const Segment& s = f.segments[i];
    const Segment& t = g.segments[i];
    if (!(s.a.x == t.a.x && s.a.y == t.a.y && s.b.x == t.b.x && s.b.y == t.b.y)) return false;
  }
  return true;
}

double Len(const Segment& s) { return std::hypot(s.b.x - s.a.x, s.b.y - s.a.y); }

/// Largest distance any endpoint moves between two frames with the same segment count.
double MaxMove(const Figure& f, const Figure& g) {
  double m = 0;
  for (std::size_t i = 0; i < f.segments.size(); i++) {
    const Segment& s = f.segments[i];
    const Segment& t = g.segments[i];
    m = std::max({m, std::hypot(s.a.x - t.a.x, s.a.y - t.a.y),
                  std::hypot(s.b.x - t.b.x, s.b.y - t.b.y)});
  }
  return m;
}

void CheckEase() {
  CHECK(Ease(0) == 0);
  CHECK(Ease(1) == 1);
  CHECK(Ease(0.5) == 0.5);
  bool increasing = true;
  for (int k = 1; k <= 1000; k++) increasing &= Ease(k / 1000.0) > Ease((k - 1) / 1000.0);
  CHECK(increasing);
}

void CheckEnds(const BuildResult& b, const std::vector<Op>& ops) {
  for (std::size_t i = 0; i < b.Done(); i++) {
    const Figure& before = b.states[i];
    const Figure& after = b.states[i + 1];
    const char type = ops[i].type;
    const int step = static_cast<int>(i + 1);

    // g = 1: the next state, to the bit
    const Figure one = StepFrame(before, after, type, step, 1, b.koch);
    CHECK(SameSegments(one, after));
    CHECK(one.first_new == after.first_new);

    // g = 0
    const Figure zero = StepFrame(before, after, type, step, 0, b.koch);
    CHECK(zero.segments.size() == after.segments.size() && zero.ages == after.ages);
    if (type == 'S') {
      bool old_kept = true;
      for (std::size_t k = 0; k < before.segments.size(); k++)
        old_kept &= zero.segments[k].a.x == before.segments[k].a.x &&
                    zero.segments[k].a.y == before.segments[k].a.y &&
                    zero.segments[k].b.x == before.segments[k].b.x &&
                    zero.segments[k].b.y == before.segments[k].b.y;
      CHECK(old_kept);
      double longest = 0;
      for (std::size_t k = after.first_new; k < zero.segments.size(); k++)
        longest = std::max(longest, Len(zero.segments[k]));
      CHECK_NEAR(longest, 0, 1e-15);
    } else {
      // each four pieces lie along the original segment and add up to it
      double off = 0, sum_miss = 0;
      for (std::size_t k = 0; k < before.segments.size(); k++) {
        const Segment& s = before.segments[k];
        const double dx = s.b.x - s.a.x, dy = s.b.y - s.a.y, L = Len(s);
        double sum = 0;
        for (int j = 0; j < 4; j++) {
          const Segment& t = zero.segments[4 * k + j];
          off = std::max(off, std::abs((t.b.x - s.a.x) * dy - (t.b.y - s.a.y) * dx) / L);
          sum += Len(t);
        }
        sum_miss = std::max(sum_miss, std::abs(sum - L));
      }
      CHECK_NEAR(off, 0, 1e-14);
      CHECK_NEAR(sum_miss, 0, 1e-14);
    }
  }
}

void CheckFrameAt(const BuildResult& b, const std::vector<Op>& ops) {
  const auto done = static_cast<double>(b.Done());
  for (std::size_t i = 0; i <= b.Done(); i++) {
    const Figure still = FrameAt(b, ops, static_cast<double>(i));
    CHECK(SameSegments(still, b.states[i]));
    CHECK(still.CellCount() == 0);
  }
  CHECK(SameSegments(FrameAt(b, ops, -3), b.states[0]));
  CHECK(SameSegments(FrameAt(b, ops, done + 3), b.states.back()));

  // continuity: within each step, small tau moves give small endpoint moves, and the end of a step
  // meets the next still frame
  double worst = 0;
  const int per_step = 200;
  for (std::size_t i = 0; i < b.Done(); i++) {
    Figure prev = FrameAt(b, ops, i + 1e-6);
    for (int k = 1; k <= per_step; k++) {
      const double tau = i + std::min(k / double(per_step), 1 - 1e-6);
      const Figure f = FrameAt(b, ops, tau);
      worst = std::max(worst, MaxMove(prev, f));
      prev = f;
    }
    CHECK(MaxMove(prev, b.states[i + 1]) < 1e-5);
  }
  // the fastest point moves at most 1.5 (smoothstep's peak slope) * longest travel / per_step;
  // every travel here is under a polygon side, 1
  CHECK(worst < 1.5 / per_step);
  std::printf("  %zu steps, largest move between frames %.4f (bound %.4f)\n", b.Done(), worst,
              1.5 / per_step);
}

}  // namespace

int main() {
  CheckEase();
  for (const auto& [first, nth, iterations, n, solid] :
       {std::tuple<const char*, const char*, int, int, bool>{"SK", "SK", 3, 3, false},
        {"K", "SK|KS", 3, 5, true}, {"S", "S", 3, 4, false}, {"SKK", "SK", 2, 6, false}}) {
    const OpsResult o = MakeOps(first, nth, iterations);
    // Each build twice: the classic bump, and a skew one (stage 5) -- every apex travels at most
    // apex * cut = 0.63 of a side, so the continuity bound below still holds.
    const KochShape skew{0.45, 0.2, 35 * 3.14159265358979323846 / 180, 1.4};
    for (const KochShape& k : {KochShape{}, skew}) {
      const BuildResult b = Build(o.ops, solid, n, TouchingRho(n), k);
      CheckEnds(b, o.ops);
      CheckFrameAt(b, o.ops);
    }
  }
  return test::Finish();
}
