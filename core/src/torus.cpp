#include "ks/torus.hpp"

#include <algorithm>
#include <cmath>

namespace ks {

namespace {

constexpr double kPi = 3.14159265358979323846;

}  // namespace

Vec3 TorusPoint(const Torus& t, double u, double v) {
  const double rho = t.R + t.a * std::cos(u);
  return {rho * std::cos(v), rho * std::sin(v), t.a * std::sin(u)};
}

Vec3 TorusNormal(const Torus&, double u, double v) {
  return {std::cos(u) * std::cos(v), std::cos(u) * std::sin(v), std::sin(u)};
}

double ConformalPeriod(const Torus& t) { return 2 * kPi * t.a / std::sqrt(t.R * t.R - t.a * t.a); }

// w(u) = 2a/s * atan(k tan(u/2)), s = sqrt(R^2 - a^2), k = sqrt((R - a)/(R + a)). atan of tan
// stays on the principal branch for u in (-pi, pi), which is the whole of one turn; tan(u/2)
// blows up only at u = +-pi, the inner equator, where w is +-W/2 and atan(+-inf) gives exactly
// that.
double ConformalW(const Torus& t, double u) {
  const double s = std::sqrt(t.R * t.R - t.a * t.a), k = std::sqrt((t.R - t.a) / (t.R + t.a));
  u = std::remainder(u, 2 * kPi);
  return 2 * t.a / s * std::atan(k * std::tan(u / 2));
}

double ConformalU(const Torus& t, double w) {
  const double s = std::sqrt(t.R * t.R - t.a * t.a), k = std::sqrt((t.R - t.a) / (t.R + t.a));
  w = std::remainder(w, ConformalPeriod(t));
  return 2 * std::atan(std::tan(w * s / (2 * t.a)) / k);
}

double FigureRadius(const Figure& f) {
  double r = 0;
  for (const Segment& s : f.segments)
    r = std::max({r, std::hypot(s.a.x, s.a.y), std::hypot(s.b.x, s.b.y)});
  return r;
}

SurfaceFigure MapOntoTorus(const Figure& f, const Torus& t, const Placement& p, double max_step) {
  const double c = std::cos(p.angle) * p.scale, s = std::sin(p.angle) * p.scale;
  // Figure (x, y) -> rotate -> (x', y') -> (w, v) = (w0 + y', v0 + x'). Swapping the axes is what
  // puts the figure's x around the ring and its y around the tube.
  const auto to_wv = [&](Point q, double& w, double& v) {
    const double x = c * q.x - s * q.y, y = s * q.x + c * q.y;
    w = p.w0 + y;
    v = p.v0 + x;
  };
  SurfaceFigure out;
  out.ages = f.ages;
  out.starts.reserve(f.segments.size() + 1);
  out.points.reserve(2 * f.segments.size());
  for (const Segment& seg : f.segments) {
    double w0, v0, w1, v1;
    to_wv(seg.a, w0, v0);
    to_wv(seg.b, w1, v1);
    const int pieces =
        std::max(1, static_cast<int>(std::ceil(std::hypot(w1 - w0, v1 - v0) / max_step)));
    for (int k = 0; k <= pieces; k++) {
      const double h = static_cast<double>(k) / pieces;
      const double w = w0 + h * (w1 - w0), v = v0 + h * (v1 - v0);
      out.points.push_back(TorusPoint(t, ConformalU(t, w), v));
    }
    out.starts.push_back(out.points.size());
  }
  return out;
}

}  // namespace ks
