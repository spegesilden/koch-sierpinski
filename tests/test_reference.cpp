// The C++ model against the JS model's own output (tests/reference/, written by generate.js before
// the JS was deleted). That directory is the oracle: a disagreement with it is the port's bug
// until shown otherwise, and it cannot be regenerated from the working tree any more.
//
// Each case is rebuilt from the parameters on its `case` line and compared record by record: the
// (segments, cells) count after every step, then every segment, age and cell vertex of the final
// figure, in order. Order matters -- ages drive the colouring and the S-step's new lines are
// addressed by index -- so a port that produced the same set of lines shuffled would fail here.

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "ks/model.hpp"

using namespace ks;

namespace {

struct Reference {
  std::string first, nth;
  int iterations = 0, sides = 0;
  double rho = 0;
  bool into_solid = false;
  std::vector<std::pair<std::size_t, std::size_t>> counts;
  std::vector<Segment> segments;
  std::vector<int> ages;
  std::vector<Point> polygons, triangles;
};

bool Load(const std::string& path, Reference& r) {
  std::ifstream in(path);
  if (!in) return false;
  std::string line, tag;
  while (std::getline(in, line)) {
    std::istringstream s(line);
    s >> tag;
    if (tag == "case") {
      int solid = 0;
      s >> r.first >> r.nth >> r.iterations >> r.sides >> r.rho >> solid;
      r.into_solid = solid != 0;
    } else if (tag == "counts") {
      std::size_t a = 0, b = 0;
      s >> a >> b;
      r.counts.emplace_back(a, b);
    } else if (tag == "s") {
      Segment g;
      int age = 0;
      s >> g.a.x >> g.a.y >> g.b.x >> g.b.y >> age;
      r.segments.push_back(g);
      r.ages.push_back(age);
    } else if (tag == "p" || tag == "t") {
      Point p;
      s >> p.x >> p.y;
      (tag == "p" ? r.polygons : r.triangles).push_back(p);
    }
  }
  return true;
}

/// Index of the first point that differs, or -1. EXACT equality: the port reproduces the JS to the
/// bit (glibc's cos/sin and V8's agree on every polygon vertex here), and == is what keeps it that
/// way. If a libm change ever moves a vertex by an ulp, that is the moment to argue for a
/// tolerance, in docs/DECISIONS.md -- not quietly here.
long FirstMismatch(const std::vector<Point>& got, const std::vector<Point>& want) {
  for (std::size_t i = 0; i < want.size(); i++)
    if (!(got[i].x == want[i].x && got[i].y == want[i].y)) return static_cast<long>(i);
  return -1;
}

void CheckCase(const std::string& name) {
  Reference ref;
  const std::string path = std::string(KS_REFERENCE_DIR) + "/" + name + ".txt";
  if (!Load(path, ref)) {
    std::fprintf(stderr, "cannot read %s\n", path.c_str());
    CHECK(false);
    return;
  }
  const OpsResult ops = MakeOps(ref.first, ref.nth, ref.iterations);
  CHECK(ops.error.empty());
  const BuildResult b = Build(ops.ops, ref.into_solid, ref.sides, ref.rho);
  CHECK(!b.capped);

  std::vector<std::pair<std::size_t, std::size_t>> counts;
  for (const Figure& f : b.states) counts.emplace_back(f.segments.size(), f.CellCount());
  CHECK(counts == ref.counts);

  const Figure& f = b.states.back();
  CHECK(f.segments.size() == ref.segments.size());
  CHECK(f.polygons.size() == ref.polygons.size());
  CHECK(f.triangles.size() == ref.triangles.size());
  if (f.segments.size() != ref.segments.size() || f.polygons.size() != ref.polygons.size() ||
      f.triangles.size() != ref.triangles.size())
    return;

  std::vector<Point> got, want;
  long bad_age = -1;
  for (std::size_t i = 0; i < f.segments.size(); i++) {
    got.insert(got.end(), {f.segments[i].a, f.segments[i].b});
    want.insert(want.end(), {ref.segments[i].a, ref.segments[i].b});
    if (bad_age < 0 && f.ages[i] != ref.ages[i]) bad_age = static_cast<long>(i);
  }
  const long bad_seg = FirstMismatch(got, want);
  const long bad_poly = FirstMismatch(f.polygons, ref.polygons);
  const long bad_tri = FirstMismatch(f.triangles, ref.triangles);
  CHECK(bad_seg < 0);
  CHECK(bad_age < 0);
  CHECK(bad_poly < 0);
  CHECK(bad_tri < 0);
  if (bad_seg >= 0) std::fprintf(stderr, "  %s: segment %ld differs\n", name.c_str(), bad_seg / 2);
  if (bad_age >= 0) std::fprintf(stderr, "  %s: age %ld differs\n", name.c_str(), bad_age);
  if (bad_poly >= 0) std::fprintf(stderr, "  %s: polygon vertex %ld differs\n", name.c_str(), bad_poly);
  if (bad_tri >= 0) std::fprintf(stderr, "  %s: triangle vertex %ld differs\n", name.c_str(), bad_tri);

  std::printf("  %-17s %zu steps, %zu segments, %zu cells\n", name.c_str(), b.Done(),
              f.segments.size(), f.CellCount());
}

}  // namespace

int main() {
  for (const char* name : {"triangle_sk", "pentagon_koch", "square_dedupe", "hexagon_patterns",
                           "dodecagon_solid", "octagon_rho"})
    CheckCase(name);
  return test::Finish();
}
