#include "ks/animate.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ks {

double Ease(double u) { return u * u * (3 - 2 * u); }

Figure StepFrame(const Figure& before, const Figure& after, char type, int step, double g) {
  Figure out;
  out.sides = after.sides;
  const auto age = static_cast<std::uint16_t>(step);
  if (type == 'S') {
    out.segments.reserve(after.segments.size());
    out.segments.assign(before.segments.begin(), before.segments.end());
    out.ages.assign(after.ages.begin(), after.ages.end());
    out.first_new = after.first_new;
    // The browser drew mid -/+ g (b - a)/2. Written instead as each end pulled toward the
    // midpoint by (1 - g): the same line, but at g = 1 the pull is exactly zero and the ends are
    // `after`'s to the bit, where (a + b)/2 - (b - a)/2 is a only to within an ulp.
    const double pull = 1 - g;
    for (std::size_t i = after.first_new; i < after.segments.size(); i++) {
      const Point a = after.segments[i].a, b = after.segments[i].b;
      const Point m{(a.x + b.x) / 2, (a.y + b.y) / 2};
      out.segments.push_back({{a.x + pull * (m.x - a.x), a.y + pull * (m.y - a.y)},
                              {b.x + pull * (m.x - b.x), b.y + pull * (m.y - b.y)}});
    }
    return out;
  }
  // K, as Koch() computes it with the apex height scaled by g. g * kBumpHeight * dy with g = 1 is
  // kBumpHeight * dy exactly, so g = 1 reproduces Koch() to the bit.
  const std::size_t n = before.segments.size();
  out.segments.reserve(4 * n);
  out.ages.reserve(4 * n);
  for (std::size_t i = 0; i < n; i++) {
    const Point a = before.segments[i].a, b = before.segments[i].b;
    const double dx = b.x - a.x, dy = b.y - a.y;
    const Point p{a.x + dx / 3, a.y + dy / 3}, q{a.x + 2 * dx / 3, a.y + 2 * dy / 3};
    const Point v{(a.x + b.x) / 2 - g * kBumpHeight * dy, (a.y + b.y) / 2 + g * kBumpHeight * dx};
    out.segments.insert(out.segments.end(), {{a, p}, {p, v}, {v, q}, {q, b}});
    const std::uint16_t old = before.ages[i];
    out.ages.insert(out.ages.end(), {old, age, age, old});
  }
  out.first_new = out.segments.size();
  return out;
}

Figure FrameAt(const BuildResult& b, const std::vector<Op>& ops, double tau) {
  const double done = static_cast<double>(b.Done());
  tau = std::clamp(tau, 0.0, done);
  const double r = std::round(tau);
  if (std::abs(tau - r) < 1e-9) {
    const Figure& s = b.states[static_cast<std::size_t>(r)];
    Figure out;
    out.sides = s.sides;
    out.segments = s.segments;
    out.ages = s.ages;
    out.first_new = s.first_new;
    return out;
  }
  const auto i = static_cast<std::size_t>(std::floor(tau));
  return StepFrame(b.states[i], b.states[i + 1], ops[i].type, static_cast<int>(i + 1),
                   Ease(tau - std::floor(tau)));
}

}  // namespace ks
