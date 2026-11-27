#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "ks/model.hpp"

// A figure drawn on a torus of revolution through CONFORMAL coordinates, so every angle of the flat
// figure survives: a Koch bump is still a 60-degree triangle on the surface, a Sierpinski copy keeps
// its shape, and only the size changes from place to place (docs/DECISIONS.md, "On the torus").
//
// The torus is torus-geodesics' chart, symmetric case, so the points agree with tg::Embed:
//
//     X(u, v) = ( rho cos v, rho sin v, a sin u ),   rho = R + a cos u
//
// u runs around the tube, u = 0 the OUTER equator; v runs around the z-axis. Its metric is
// a^2 du^2 + rho^2 dv^2 = rho^2 (dw^2 + dv^2) with dw = a du / rho, so in (w, v) the surface is a
// flat rectangle scaled by rho -- conformal -- and
//
//     w(u) = 2a / sqrt(R^2 - a^2) * atan( sqrt((R - a) / (R + a)) * tan(u / 2) )
//
// The rectangle is w in [-W/2, W/2) by v in [0, 2 pi), W = 2 pi a / sqrt(R^2 - a^2), and it wraps
// onto the torus with no seam in either direction.

namespace ks {

struct Vec3 {
  double x = 0, y = 0, z = 0;
};

/// A symmetric torus: centre-circle radius R, tube radius a, 0 < a < R.
struct Torus {
  double R = 2, a = 1;
};

/// The torus point at chart coordinates (u, v); tg::Embed for a symmetric torus.
Vec3 TorusPoint(const Torus& t, double u, double v);

/// Outward unit normal at (u, v).
Vec3 TorusNormal(const Torus& t, double u, double v);

/// The conformal rectangle's extent in w: 2 pi a / sqrt(R^2 - a^2). Its extent in v is 2 pi.
double ConformalPeriod(const Torus& t);

/// w(u), odd and increasing, taking (-pi, pi) onto (-W/2, W/2).
double ConformalW(const Torus& t, double u);

/// u(w), the inverse. Any w is accepted: it is first wrapped into [-W/2, W/2).
double ConformalU(const Torus& t, double w);

/// Where the flat figure goes in the conformal rectangle. A figure point (x, y) lands at
///     (w, v) = (w0, v0) + scale * rotate(angle) * (y, x)
/// so the figure's x runs around the ring (v) and its y around the tube (w), and the figure's
/// "up" points from the inner equator toward the top of the tube.
struct Placement {
  double w0 = 0;     ///< 0 is the outer equator
  double v0 = 0;
  double scale = 1;  ///< conformal units per figure unit
  double angle = 0;  ///< radians, counter-clockwise in the figure's plane
};

/// Polylines on the surface, flattened: strip i is points[starts[i] .. starts[i+1]), and
/// ages[i] is the step its segment appeared at. starts has one more entry than ages.
struct SurfaceFigure {
  std::vector<Vec3> points;
  std::vector<std::size_t> starts{0};
  std::vector<std::uint16_t> ages;
  std::size_t StripCount() const { return ages.size(); }
};

/// Maps every segment of `f` onto the torus. A straight segment in the rectangle is a curve on the
/// surface, so it is subdivided until each piece spans at most `max_step` in (w, v). A piece is
/// then at most (R + a) * max_step long on the surface; the default looks smooth at screen size.
SurfaceFigure MapOntoTorus(const Figure& f, const Torus& t, const Placement& p,
                           double max_step = 0.02);

/// The largest distance of any segment endpoint from the figure's origin, for choosing a scale.
double FigureRadius(const Figure& f);

}  // namespace ks
