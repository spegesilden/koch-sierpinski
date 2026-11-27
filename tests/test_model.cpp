// The model (ks/model.hpp): segment and cell counts for the presets, sequence parsing, the
// n-flake ratio, the polygon, the Koch bump's geometry and the size caps. A port of the JS
// test/model.test.js, with the same expected numbers.

#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "ks/model.hpp"

using namespace ks;

namespace {

using Counts = std::vector<std::pair<std::size_t, std::size_t>>;

/// (segments, cells) after every step of a sequence.
Counts CountsOf(const std::string& first, const std::string& nth, int iterations, int n = 3,
                double rho = 0.5, bool into_solid = false) {
  const OpsResult o = MakeOps(first, nth, iterations);
  CHECK(o.error.empty());
  Counts c;
  for (const Figure& f : Build(o.ops, into_solid, n, rho).states)
    c.emplace_back(f.segments.size(), f.CellCount());
  return c;
}

std::string Types(const std::vector<Op>& ops) {
  std::string s;
  for (const Op& o : ops) s += o.type;
  return s;
}

double Dist(Point a, Point b) { return std::hypot(b.x - a.x, b.y - a.y); }

void CheckPresets() {
  CHECK((CountsOf("K", "SK", 3) ==
         Counts{{3, 1}, {12, 4}, {24, 12}, {96, 36}, {204, 108}, {816, 312}}));
  CHECK((CountsOf("SK", "SK", 3) ==
         Counts{{3, 1}, {6, 3}, {24, 9}, {51, 27}, {204, 78}, {438, 234}, {1752, 672}}));
  // pure Koch multiplies segments by 4 and adds one cell per segment
  CHECK((CountsOf("K", "K", 3) == Counts{{3, 1}, {12, 4}, {48, 16}, {192, 64}}));
  // pure Sierpinski adds 3 lines per cell and triples the cells
  CHECK((CountsOf("S", "S", 3) == Counts{{3, 1}, {6, 3}, {15, 9}, {42, 27}}));
  // square at rho = 1/2: the copies tile it and shared lines are deduplicated
  CHECK((CountsOf("S", "S", 2, 4) == Counts{{4, 1}, {8, 4}, {24, 16}}));
}

void CheckSequences() {
  CHECK(Types(MakeOps("S", "K|S", 4).ops) == "SKSK");
  CHECK(Types(MakeOps("SK", "SK|KK", 4).ops) == "SKSKKKSK");
  const OpsResult o = MakeOps("SK", "KK", 2);
  CHECK(o.ops.size() == 4 && o.ops[3].iteration == 2 && o.ops[3].index == 2 &&
        o.ops[3].length == 2);

  CHECK(ParseSequence("S -> K, K").ops == "SKK");
  CHECK(ParseSequence("s\xE2\x86\x92k \xC2\xB7 k").ops == "SKK");  // arrow and middle dot
  CHECK(ParseSequence("SXK").error.find("unknown symbol \"X\"") != std::string::npos);
  CHECK(MakeOps("SK", "S|Q", 2).error.find("n-th iteration") == 0);
  CHECK(MakeOps("Z", "S", 2).error.find("first iteration") == 0);
}

void CheckTouchingRho() {
  CHECK(TouchingRho(3) == 0.5);
  CHECK(TouchingRho(4) == 0.5);
  CHECK_NEAR(TouchingRho(5), 0.381966, 1e-6);
  CHECK_NEAR(TouchingRho(6), 1.0 / 3, 1e-9);

  // at the touching rho, adjacent copies share a vertex
  for (int n = 3; n <= 12; n++) {
    const double rho = TouchingRho(n);
    const std::vector<Point> v = PolygonVertices(n);
    const auto copy = [&](int i) {
      std::vector<Point> c;
      for (Point p : v) c.push_back({v[i].x + rho * (p.x - v[i].x), v[i].y + rho * (p.y - v[i].y)});
      return c;
    };
    double best = std::numeric_limits<double>::infinity();
    for (Point a : copy(0))
      for (Point b : copy(1)) best = std::min(best, Dist(a, b));
    CHECK_NEAR(best, 0, 1e-9);
  }
}

void CheckPolygon() {
  for (int n = 3; n <= 12; n++) {
    const std::vector<Point> v = PolygonVertices(n);
    double area = 0;
    for (int k = 0; k < n; k++) {
      const Point a = v[k], b = v[(k + 1) % n];
      CHECK_NEAR(Dist(a, b), 1, 1e-12);
      area += a.x * b.y - b.x * a.y;
    }
    CHECK(area > 0);                          // counter-clockwise
    CHECK_NEAR(v[0].y, v[1].y, 1e-12);        // horizontal bottom edge
  }
}

void CheckKochBump() {
  const Figure f = Koch(InitialFigure(3), 1);
  // Segment 0 runs v1 -> v0 (clockwise), so its four pieces are 0..3: piece 1 is P -> V.
  for (int i = 0; i < 4; i++) CHECK_NEAR(Dist(f.segments[i].a, f.segments[i].b), 1.0 / 3, 1e-12);
  // The triangle is centred at the origin with circumradius R = 1/sqrt(3); the apex sits at
  // inradius + bump height = R/2 + sqrt(3)/6 = R, so the star tips lie on the circumcircle.
  const Point v = f.segments[1].b;
  CHECK_NEAR(std::hypot(v.x, v.y), 1 / std::sqrt(3.0), 1e-12);
  CHECK(f.ages[0] == 0 && f.ages[1] == 1 && f.ages[2] == 1 && f.ages[3] == 0);
  CHECK(f.TriangleCount() == 3);
}

void CheckIntoSolidReversesNewLines() {
  const Figure base = InitialFigure(3);
  const Figure hole = Sierpinski(base, 1, false, 0.5), solid = Sierpinski(base, 1, true, 0.5);
  CHECK(hole.first_new == 3 && hole.segments.size() == 6 && solid.segments.size() == 6);
  for (std::size_t i = 3; i < 6; i++) {
    CHECK_NEAR(Dist(hole.segments[i].a, solid.segments[i].b), 0, 1e-15);
    CHECK(hole.ages[i] == 1);
  }
}

void CheckCaps() {
  const BuildResult r = Build(MakeOps(std::string(20, 'K'), "K", 1).ops, false, 3, 0.5);
  CHECK(r.capped);
  CHECK(r.states[r.Done()].segments.size() <= kMaxSegments);
  CHECK(r.states[r.Done()].CellCount() <= kMaxCells);
}

}  // namespace

int main() {
  CheckPresets();
  CheckSequences();
  CheckTouchingRho();
  CheckPolygon();
  CheckKochBump();
  CheckIntoSolidReversesNewLines();
  CheckCaps();
  return test::Finish();
}
