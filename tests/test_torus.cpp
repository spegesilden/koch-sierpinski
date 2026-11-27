// The figure on a torus (ks/torus.hpp): the conformal coordinate w(u) and its inverse, the claim
// that (w, v) is conformal, and the consequence the whole thing is for -- every Koch bump on the
// surface keeps its 60-degree angles, anywhere on the torus, at any size, across the inner
// equator where w wraps.
//
// The angle check has a CONTROL: the same figure through the naive chart u = 2 pi w / W, which is
// what option 1 in the planning discussion was. It must miss 60 degrees by a visible margin, or the
// conformal result would not be measuring anything.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>

#include "check.hpp"
#include "ks/model.hpp"
#include "ks/torus.hpp"

using namespace ks;

namespace {

constexpr double kPi = 3.14159265358979323846;

Vec3 Sub(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
double Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
double Norm(Vec3 a) { return std::sqrt(Dot(a, a)); }
double Angle(Vec3 a, Vec3 b) { return std::acos(std::clamp(Dot(a, b) / (Norm(a) * Norm(b)), -1.0, 1.0)); }

void CheckCoordinate() {
  const Torus t{2, 1};
  CHECK_NEAR(ConformalPeriod(t), 2 * kPi / std::sqrt(3.0), 1e-15);
  CHECK_NEAR(ConformalW(t, 0), 0, 0);
  CHECK_NEAR(ConformalW(t, kPi - 1e-12), ConformalPeriod(t) / 2, 1e-9);
  double worst = 0;
  for (int i = -999; i <= 999; i++) {
    const double u = kPi * i / 1000;
    worst = std::max(worst, std::abs(ConformalU(t, ConformalW(t, u)) - u));
  }
  CHECK_NEAR(worst, 0, 1e-12);
  // wrapping: a whole period in w is a whole turn of the tube
  CHECK_NEAR(ConformalU(t, 0.3 + ConformalPeriod(t)), ConformalU(t, 0.3), 1e-12);
  std::printf("  W = %.12f, round trip within %.1e\n", ConformalPeriod(t), worst);
}

/// X(w, v) = TorusPoint(u(w), v) has X_w . X_v = 0 and |X_w| = |X_v| = rho: the definition of
/// conformal, by central differences, over the whole rectangle and for a fat and a thin torus.
void CheckConformal() {
  for (Torus t : {Torus{2, 1}, Torus{3, 0.5}, Torus{1.2, 1}}) {
    const double W = ConformalPeriod(t), h = 1e-6;
    double worst = 0;
    for (int i = 0; i < 40; i++)
      for (int j = 0; j < 8; j++) {
        const double w = -W / 2 + W * (i + 0.5) / 40, v = 2 * kPi * j / 8;
        const auto x = [&](double ww, double vv) { return TorusPoint(t, ConformalU(t, ww), vv); };
        const Vec3 xw = Sub(x(w + h, v), x(w - h, v)), xv = Sub(x(w, v + h), x(w, v - h));
        const double rho = t.R + t.a * std::cos(ConformalU(t, w));
        worst = std::max({worst, std::abs(Dot(xw, xv)) / (4 * h * h * rho * rho),
                          std::abs(Norm(xw) / (2 * h) - rho) / rho,
                          std::abs(Norm(xv) / (2 * h) - rho) / rho});
      }
    CHECK_NEAR(worst, 0, 1e-6);
    std::printf("  R = %g, a = %g: conformal to %.1e\n", t.R, t.a, worst);
  }
}

/// The angle at every Koch apex, measured on the surface from the tangents of the two strips that
/// meet there. `chart` maps a figure through some (w, v) -> (u, v); returns the worst miss.
double WorstApexMiss(const Figure& f, const std::function<SurfaceFigure(const Figure&)>& chart) {
  const SurfaceFigure s = chart(f);
  double worst = 0;
  // Koch output comes in fours per original segment: a-P, P-V, V-Q, Q-b.
  for (std::size_t i = 0; i + 3 < f.segments.size(); i += 4) {
    const std::size_t pv = i + 1, vq = i + 2;
    const Vec3 v = s.points[s.starts[pv + 1] - 1];  // end of P-V
    const Vec3 into = Sub(s.points[s.starts[pv + 1] - 2], v);
    const Vec3 out = Sub(s.points[s.starts[vq] + 1], v);
    worst = std::max(worst, std::abs(Angle(into, out) - kPi / 3));
  }
  return worst;
}

void CheckAnglesSurvive() {
  const Torus t{2, 1};
  const double W = ConformalPeriod(t);
  const Figure f = Koch(Koch(InitialFigure(3), 1), 2);
  const double step = 1e-4;
  // outer equator, inner equator (straddling the w seam), top of the tube, large and rotated
  for (Placement p : {Placement{0, 0, 0.6, 0}, Placement{W / 2, 1, 0.6, 0},
                      Placement{W / 4, 2, 0.6, 0.4}, Placement{0.2, 3, 1.5, 1.0}}) {
    const double conformal = WorstApexMiss(f, [&](const Figure& g) {
      return MapOntoTorus(g, t, p, step);
    });
    // control: u proportional to w instead of u(w)
    const double naive = WorstApexMiss(f, [&](const Figure& g) {
      SurfaceFigure s = MapOntoTorus(g, t, p, step);
      SurfaceFigure n = s;
      std::size_t k = 0;
      for (const Segment& seg : g.segments) {
        const double c = std::cos(p.angle) * p.scale, sn = std::sin(p.angle) * p.scale;
        const auto wv = [&](Point q) {
          return std::pair<double, double>{p.w0 + sn * q.x + c * q.y, p.v0 + c * q.x - sn * q.y};
        };
        const auto [w0, v0] = wv(seg.a);
        const auto [w1, v1] = wv(seg.b);
        const std::size_t m = s.starts[k + 1] - s.starts[k] - 1;
        for (std::size_t j = 0; j <= m; j++) {
          const double h = static_cast<double>(j) / m;
          n.points[s.starts[k] + j] =
              TorusPoint(t, 2 * kPi * (w0 + h * (w1 - w0)) / W, v0 + h * (v1 - v0));
        }
        k++;
      }
      return n;
    });
    CHECK_NEAR(conformal, 0, 1e-3);
    CHECK(naive > 0.05);  // about 3 degrees
    std::printf("  at w = %.2f, v = %.0f: apex off 60 deg by %.1e rad (naive chart: %.3f rad)\n",
                p.w0, p.v0, conformal, naive);
  }
}

void CheckStrips() {
  const Torus t{2, 1};
  const BuildResult b = Build(MakeOps("SK", "SK", 2).ops, false, 3, 0.5);
  const Figure& f = b.states.back();
  // straddles the inner equator, where w wraps
  const Placement p{ConformalPeriod(t) / 2, 0, 0.8, 0};
  const double step = 0.02;
  const SurfaceFigure s = MapOntoTorus(f, t, p, step);
  CHECK(s.StripCount() == f.segments.size());
  CHECK(s.starts.size() == f.segments.size() + 1 && s.starts.back() == s.points.size());
  CHECK(s.ages == f.ages);
  // continuity: no jump at the seam, every piece at most (R + a) * step long
  double longest = 0;
  for (std::size_t i = 0; i < s.StripCount(); i++)
    for (std::size_t j = s.starts[i] + 1; j < s.starts[i + 1]; j++)
      longest = std::max(longest, Norm(Sub(s.points[j], s.points[j - 1])));
  CHECK(longest <= (t.R + t.a) * step * 1.0001);
  // every point is on the torus: (rho - R)^2 + z^2 = a^2
  double off = 0;
  for (Vec3 q : s.points) off = std::max(off, std::abs(std::hypot(std::hypot(q.x, q.y) - t.R, q.z) - t.a));
  CHECK_NEAR(off, 0, 1e-12);
}

}  // namespace

int main() {
  CheckCoordinate();
  CheckConformal();
  CheckAnglesSurvive();
  CheckStrips();
  return test::Finish();
}
