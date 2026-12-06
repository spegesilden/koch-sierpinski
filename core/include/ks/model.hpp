#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Koch / Sierpinski model: pure functions, no windowing, no graphics, no file I/O -- the same rule
// as torus-viewer's core/, so this library can be linked into it or into a test directly.
//
// A figure is two lists: the line SEGMENTS that are drawn, and CELLS (polygons and triangles)
// that are only bookkeeping for the Sierpinski step. See README.md, "The two steps".

namespace ks {

/// Maximum number of segments a build will produce.
inline constexpr std::size_t kMaxSegments = 5000000;
/// Maximum number of cells a build will produce.
inline constexpr std::size_t kMaxCells = 3000000;
/// Koch bump height as a fraction of the segment length: sqrt(3)/6.
inline constexpr double kBumpHeight = 0.28867513459481288225;
/// The equilateral bump's apex height as a fraction of its base: sqrt(3)/2.
inline constexpr double kEquilateralApex = 0.86602540378443864676;

struct Point {
  double x = 0, y = 0;
};

/// A directed line a -> b. The Koch bump goes to the LEFT of the direction.
struct Segment {
  Point a, b;
};

struct Figure {
  std::vector<Segment> segments;
  /// ages[i] is the step (1-based; 0 = the starting polygon) at which segments[i] appeared.
  std::vector<std::uint16_t> ages;
  /// segments[first_new ..] are the lines added by the last Sierpinski step. After a Koch step
  /// (which replaces every line) and for the start polygon this equals segments.size().
  std::size_t first_new = 0;

  /// Polygon cells, `sides` vertices each, counter-clockwise, flattened.
  std::vector<Point> polygons;
  /// Triangle cells (Koch bumps and their Sierpinski copies), 3 vertices each, counter-clockwise.
  std::vector<Point> triangles;
  int sides = 0;

  std::size_t PolygonCount() const { return sides ? polygons.size() / sides : 0; }
  std::size_t TriangleCount() const { return triangles.size() / 3; }
  std::size_t CellCount() const { return PolygonCount() + TriangleCount(); }
};

/// Largest rho at which the n copies (scaled by rho about each vertex) do not overlap: the
/// n-flake ratio 1 / (2 + 2 sum_{k=1}^{floor(n/4)} cos(2 pi k / n)), rounded to 12 decimals.
double TouchingRho(int n);

/// Regular n-gon with side 1 and a horizontal bottom edge, counter-clockwise.
std::vector<Point> PolygonVertices(int n);

/// The starting figure: the n-gon's boundary traversed clockwise (so "left" is outward) and the
/// n-gon itself as the one polygon cell.
Figure InitialFigure(int n);

/// Sierpinski step. Every cell is replaced by one copy per vertex, scaled by rho about it; each
/// copy's inner edges are appended as new lines with the hole on their left (or the solid copy,
/// if `into_solid`). `step` is stored as the new lines' age.
Figure Sierpinski(const Figure& f, int step, bool into_solid, double rho);

/// The shape of a Koch bump, for a segment a -> b of length L (PLAN.md, stage 5; the controls of
/// the browser's demos/koch-explorer.html). The defaults are the classic curve.
///
///   cut     length of the removed piece P-Q, as a fraction of L. 0 < cut < 1.
///   cut_at  where P-Q sits: the gaps a-P and Q-b are cut_at and 1 - cut_at of what is left, so
///           0 puts P at a, 1/2 centres it, 1 puts Q at b. 0 <= cut_at <= 1.
///   tilt    the apex's direction from M, the middle of P-Q, in radians away from the left normal,
///           positive toward b. |tilt| < pi/2, so the apex stays on the left.
///   apex    the apex's distance from M, as a fraction of |P-Q|. > 0.
///
/// The bump P-V-Q is then a triangle on the left of a -> b with any shape: tilt and apex choose
/// its two side lengths and angles, cut its size, cut_at where it stands. Nothing stops the four
/// pieces from crossing each other, or a later step's, at extreme settings.
struct KochShape {
  double cut = 1.0 / 3;
  double cut_at = 0.5;
  double tilt = 0;
  double apex = kEquilateralApex;

  /// True for the defaults, which Koch() computes with the original arithmetic (see Bump).
  bool Classic() const {
    return cut == 1.0 / 3 && cut_at == 0.5 && tilt == 0 && apex == kEquilateralApex;
  }
};

/// Empty if `k` is in range; otherwise says which value is out of it.
std::string KochShapeError(const KochShape& k);

/// The three new points of one Koch bump on a -> b: the removed piece P-Q and the apex V, with V
/// raised from M by `g` of its full offset (g = 1 the step, g < 1 the animation in between).
/// Koch() and the animation both call this, so their g = 1 agree to the bit.
struct Bump {
  Point p, q, v;
};
Bump KochBump(Point a, Point b, const KochShape& k, double g = 1);

/// Koch step: every segment a -> b becomes four, a-P, P-V, V-Q, Q-b: the piece P-Q is removed and
/// replaced by two sides of the triangle P-V-Q on its left, shaped by `k` (the default: the middle
/// third and an equilateral triangle). Each bump becomes a new triangle cell P, Q, V.
Figure Koch(const Figure& f, int step, const KochShape& k = {});

// ---- sequences ----

struct ParsedSequence {
  std::string ops;    ///< only 'S' and 'K'
  std::string error;  ///< empty on success
};

/// Uppercases and strips whitespace and the separators , . > - -> · ; anything else that is not
/// S or K is an error.
ParsedSequence ParseSequence(const std::string& text);

struct Op {
  char type;      ///< 'S' or 'K'
  int iteration;  ///< 1-based
  int index;      ///< 1-based position within its iteration
  int length;     ///< number of ops in its iteration
};

struct OpsResult {
  std::vector<Op> ops;
  std::string error;  ///< empty on success
};

/// `first` runs once; `nth` runs for every iteration 2..iterations. `nth` may hold several
/// patterns separated by '|', used in turn.
OpsResult MakeOps(const std::string& first, const std::string& nth, int iterations);

struct BuildResult {
  std::vector<Figure> states;  ///< states[i] = figure after i steps; states[0] is the polygon
  bool capped = false;         ///< true if a size cap stopped the build early
  KochShape koch;              ///< the bump every K step used; FrameAt animates with it
  std::size_t Done() const { return states.size() - 1; }
};

/// `k` must be in range (KochShapeError empty); the default is the classic curve.
BuildResult Build(const std::vector<Op>& ops, bool into_solid, int n, double rho,
                  const KochShape& k = {});

}  // namespace ks
