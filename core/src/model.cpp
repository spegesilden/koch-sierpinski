#include "ks/model.hpp"

#include <array>
#include <cctype>
#include <cmath>
#include <set>
#include <utility>

namespace ks {

namespace {

constexpr double kPi = 3.14159265358979323846;

std::uint16_t Age(int step) { return static_cast<std::uint16_t>(step); }

/// Runs the Sierpinski step over one list of cells with `m` vertices each.
void SierpinskiCells(const std::vector<Point>& cells, int m, double rho, bool into_solid,
                     std::uint16_t age, std::vector<Point>& out, Figure& g) {
  // For the square at rho = 1/2 the four copies tile it and share edges; drop the duplicates.
  const bool dedupe = m == 4 && std::abs(rho - 0.5) < 1e-9;
  const std::size_t count = cells.size() / m;
  std::vector<Point> copy(m);
  for (std::size_t c = 0; c < count; c++) {
    const Point* v = &cells[c * m];
    std::set<std::array<long long, 4>> seen;
    for (int i = 0; i < m; i++) {
      for (int j = 0; j < m; j++) {
        copy[j] = {v[i].x + rho * (v[j].x - v[i].x), v[i].y + rho * (v[j].y - v[i].y)};
        out.push_back(copy[j]);
      }
      // Inner edges of the copy at vertex i: c_j -> c_{j+1} for j = i+1 .. i+m-2. The copy lies
      // on their left, so the reversed edge has the hole on its left.
      for (int t = 1; t <= m - 2; t++) {
        const int j = (i + t) % m, j2 = (j + 1) % m;
        Segment s{copy[j2], copy[j]};
        if (dedupe) {
          const auto r = [](double x) { return std::llround(x * 1e9); };
          std::pair<long long, long long> p{r(s.a.x), r(s.a.y)}, q{r(s.b.x), r(s.b.y)};
          if (q < p) std::swap(p, q);
          if (!seen.insert({p.first, p.second, q.first, q.second}).second) continue;
        }
        if (into_solid) std::swap(s.a, s.b);
        g.segments.push_back(s);
        g.ages.push_back(age);
      }
    }
  }
}

}  // namespace

double TouchingRho(int n) {
  double s = 0;
  for (int k = 1; k <= n / 4; k++) s += std::cos(2 * kPi * k / n);
  return std::round(1e12 / (2 + 2 * s)) / 1e12;
}

std::vector<Point> PolygonVertices(int n) {
  const double r = 1 / (2 * std::sin(kPi / n));
  std::vector<Point> v(n);
  for (int k = 0; k < n; k++) {
    const double a = -kPi / 2 - kPi / n + 2 * kPi * k / n;
    v[k] = {r * std::cos(a), r * std::sin(a)};
  }
  return v;
}

Figure InitialFigure(int n) {
  Figure f;
  f.sides = n;
  f.polygons = PolygonVertices(n);
  f.segments.reserve(n);
  for (int k = 0; k < n; k++) f.segments.push_back({f.polygons[(k + 1) % n], f.polygons[k]});
  f.ages.assign(n, 0);
  f.first_new = n;
  return f;
}

Figure Sierpinski(const Figure& f, int step, bool into_solid, double rho) {
  const int nv = f.sides;
  Figure g;
  g.sides = nv;
  const std::size_t cap =
      f.segments.size() + f.PolygonCount() * nv * (nv - 2) + f.TriangleCount() * 3;
  g.segments.reserve(cap);
  g.ages.reserve(cap);
  g.segments.assign(f.segments.begin(), f.segments.end());
  g.ages.assign(f.ages.begin(), f.ages.end());
  g.first_new = f.segments.size();
  g.polygons.reserve(f.polygons.size() * nv);
  g.triangles.reserve(f.triangles.size() * 3);
  SierpinskiCells(f.polygons, nv, rho, into_solid, Age(step), g.polygons, g);
  SierpinskiCells(f.triangles, 3, rho, into_solid, Age(step), g.triangles, g);
  return g;
}

std::string KochShapeError(const KochShape& k) {
  if (!(k.cut > 0 && k.cut < 1)) return "the cut must be between 0 and 1";
  if (!(k.cut_at >= 0 && k.cut_at <= 1)) return "the cut's position must be from 0 to 1";
  if (!(std::abs(k.tilt) < kPi / 2)) return "the tilt must be less than 90 degrees either way";
  if (!(k.apex > 0)) return "the apex height must be greater than 0";
  return "";
}

Bump KochBump(Point a, Point b, const KochShape& k, double g) {
  const double dx = b.x - a.x, dy = b.y - a.y;
  if (k.Classic()) {
    // The original arithmetic, kept to the letter: test_reference compares the JS's output with
    // ==, and the general form below lands an ulp away (s(1 - r) is not exactly 1/3). With g = 1,
    // g * kBumpHeight * dy is kBumpHeight * dy exactly, as Koch() always computed it.
    return {{a.x + dx / 3, a.y + dy / 3},
            {a.x + 2 * dx / 3, a.y + 2 * dy / 3},
            {(a.x + b.x) / 2 - g * kBumpHeight * dy,  // left normal = (-dy, dx)
             (a.y + b.y) / 2 + g * kBumpHeight * dx}};
  }
  // Fractions of a -> b. P and Q along it; V is M plus `apex * cut` (|P-Q| over L) along the left
  // normal (-dy, dx) turned by `tilt` toward the direction (dx, dy). Neither is normalised: both
  // have length L, so the offset comes out in units of L as the fractions are.
  const double p = k.cut_at * (1 - k.cut), q = p + k.cut, m = p + k.cut / 2;
  const double out = g * k.apex * k.cut;
  const double normal = out * std::cos(k.tilt), along = out * std::sin(k.tilt);
  return {{a.x + p * dx, a.y + p * dy},
          {a.x + q * dx, a.y + q * dy},
          {a.x + m * dx - normal * dy + along * dx, a.y + m * dy + normal * dx + along * dy}};
}

Figure Koch(const Figure& f, int step, const KochShape& k) {
  const std::size_t n = f.segments.size();
  Figure g;
  g.sides = f.sides;
  g.polygons = f.polygons;
  g.segments.reserve(4 * n);
  g.ages.reserve(4 * n);
  g.triangles.reserve(f.triangles.size() + 3 * n);
  g.triangles.assign(f.triangles.begin(), f.triangles.end());
  for (std::size_t i = 0; i < n; i++) {
    const Point a = f.segments[i].a, b = f.segments[i].b;
    const auto [p, q, v] = KochBump(a, b, k);
    g.segments.insert(g.segments.end(), {{a, p}, {p, v}, {v, q}, {q, b}});
    const std::uint16_t old = f.ages[i];
    g.ages.insert(g.ages.end(), {old, Age(step), Age(step), old});
    // Its base P-Q is the deleted line. V is on the left of P -> Q (|tilt| < 90 degrees), so
    // P, Q, V is counter-clockwise, as every cell is.
    g.triangles.insert(g.triangles.end(), {p, q, v});
  }
  g.first_new = g.segments.size();
  return g;
}

ParsedSequence ParseSequence(const std::string& text) {
  ParsedSequence r;
  for (std::size_t i = 0; i < text.size(); i++) {
    const unsigned char c = text[i];
    if (std::isspace(c) || c == ',' || c == '.' || c == '>' || c == '-') continue;
    // UTF-8 separators: U+2192 RIGHTWARDS ARROW (E2 86 92) and U+00B7 MIDDLE DOT (C2 B7).
    if (text.compare(i, 3, "\xE2\x86\x92") == 0) { i += 2; continue; }
    if (text.compare(i, 2, "\xC2\xB7") == 0) { i += 1; continue; }
    const char u = static_cast<char>(std::toupper(c));
    if (u != 'S' && u != 'K') {
      // Report the whole UTF-8 character, not its first byte.
      std::size_t len = 1;
      while (i + len < text.size() && (static_cast<unsigned char>(text[i + len]) & 0xC0) == 0x80)
        len++;
      r.error = "unknown symbol \"" + text.substr(i, len) + "\" (use S and K)";
      r.ops.clear();
      return r;
    }
    r.ops += u;
  }
  return r;
}

OpsResult MakeOps(const std::string& first, const std::string& nth, int iterations) {
  OpsResult r;
  const ParsedSequence f = ParseSequence(first);
  if (!f.error.empty()) {
    r.error = "first iteration: " + f.error;
    return r;
  }
  std::vector<std::string> bodies;
  std::size_t start = 0;
  while (true) {
    const std::size_t bar = nth.find('|', start);
    const ParsedSequence p = ParseSequence(nth.substr(start, bar - start));
    if (!p.error.empty()) {
      r.error = "n-th iteration: " + p.error;
      return r;
    }
    bodies.push_back(p.ops);
    if (bar == std::string::npos) break;
    start = bar + 1;
  }
  const auto push = [&](const std::string& body, int iteration) {
    for (std::size_t j = 0; j < body.size(); j++)
      r.ops.push_back({body[j], iteration, static_cast<int>(j + 1), static_cast<int>(body.size())});
  };
  push(f.ops, 1);
  for (int n = 2; n <= iterations; n++) push(bodies[(n - 2) % bodies.size()], n);
  return r;
}

BuildResult Build(const std::vector<Op>& ops, bool into_solid, int n, double rho,
                  const KochShape& k) {
  BuildResult r;
  r.koch = k;
  r.states.push_back(InitialFigure(n));
  for (std::size_t i = 0; i < ops.size(); i++) {
    const Figure& f = r.states.back();
    const std::size_t segs = f.segments.size(), np = f.PolygonCount(), nt = f.TriangleCount();
    const std::size_t nv = f.sides;
    const int step = static_cast<int>(i + 1);
    if (ops[i].type == 'S') {
      if (segs + np * nv * (nv - 2) + 3 * nt > kMaxSegments || np * nv + 3 * nt > kMaxCells) {
        r.capped = true;
        break;
      }
      r.states.push_back(Sierpinski(f, step, into_solid, rho));
    } else {
      if (4 * segs > kMaxSegments || np + nt + segs > kMaxCells) {
        r.capped = true;
        break;
      }
      r.states.push_back(Koch(f, step, k));
    }
  }
  return r;
}

}  // namespace ks
