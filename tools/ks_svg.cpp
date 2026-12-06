// Command-line front end: build a sequence and write the final figure as SVG.
//
//     ks_svg [--first SKK] [--nth SK] [--iterations 3] [--sides 3] [--rho R] [--into-solid]
//            [--cut R] [--cut-at S] [--tilt DEG] [--apex H] [--cells] [--light] [-o out.svg]
//
// Lines are coloured by the step that created them, on black (white with --light, for print).
// Writes to stdout without -o.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "ks/model.hpp"

namespace {

constexpr double kDegree = 3.14159265358979323846 / 180;

void Usage() {
  std::fprintf(stderr,
               "usage: ks_svg [--first SEQ] [--nth SEQ[|SEQ...]] [--iterations N] [--sides N]\n"
               "              [--rho R] [--into-solid] [--cells] [--light] [-o FILE]\n"
               "              [--cut R] [--cut-at S] [--tilt DEG] [--apex H]\n"
               "defaults: --first SK --nth SK --iterations 3 --sides 3 --rho <touching ratio>\n"
               "Koch bump: --cut R (removed piece, fraction of the segment, default 1/3),\n"
               "  --cut-at S (0 at the start .. 1 at the end, default 0.5), --tilt DEG (apex\n"
               "  leaning from straight out, + toward the end), --apex H (apex height over the\n"
               "  removed piece, default 0.866 = equilateral)\n");
}

}  // namespace

int main(int argc, char** argv) {
  std::string first = "SK", nth = "SK", out;
  int iterations = 3, sides = 3;
  double rho = -1;
  ks::KochShape koch;
  bool into_solid = false, cells = false, light = false;
  for (int i = 1; i < argc; i++) {
    const std::string a = argv[i];
    const auto value = [&]() -> const char* {
      if (i + 1 >= argc) {
        std::fprintf(stderr, "%s needs a value\n", a.c_str());
        std::exit(2);
      }
      return argv[++i];
    };
    if (a == "--first") first = value();
    else if (a == "--nth") nth = value();
    else if (a == "--iterations") iterations = std::atoi(value());
    else if (a == "--sides") sides = std::atoi(value());
    else if (a == "--rho") rho = std::atof(value());
    else if (a == "--into-solid") into_solid = true;
    else if (a == "--cut") koch.cut = std::atof(value());
    else if (a == "--cut-at") koch.cut_at = std::atof(value());
    else if (a == "--tilt") koch.tilt = std::atof(value()) * kDegree;
    else if (a == "--apex") koch.apex = std::atof(value());
    else if (a == "--cells") cells = true;
    else if (a == "--light") light = true;
    else if (a == "-o") out = value();
    else {
      Usage();
      return a == "-h" || a == "--help" ? 0 : 2;
    }
  }
  if (sides < 3 || sides > 12) {
    std::fprintf(stderr, "--sides must be 3..12\n");
    return 2;
  }
  if (const std::string bad = ks::KochShapeError(koch); !bad.empty()) {
    std::fprintf(stderr, "%s\n", bad.c_str());
    return 2;
  }
  if (rho <= 0) rho = ks::TouchingRho(sides);

  const ks::OpsResult ops = ks::MakeOps(first, nth, iterations);
  if (!ops.error.empty()) {
    std::fprintf(stderr, "%s\n", ops.error.c_str());
    return 2;
  }
  const ks::BuildResult b = ks::Build(ops.ops, into_solid, sides, rho, koch);
  const ks::Figure& f = b.states.back();
  std::fprintf(stderr, "%zu of %zu steps, %zu segments, %zu cells%s\n", b.Done(), ops.ops.size(),
               f.segments.size(), f.CellCount(), b.capped ? " (stopped at the size cap)" : "");

  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  for (const ks::Segment& s : f.segments)
    for (ks::Point p : {s.a, s.b}) {
      x0 = std::min(x0, p.x), y0 = std::min(y0, p.y);
      x1 = std::max(x1, p.x), y1 = std::max(y1, p.y);
    }
  const double pad = 0.05 * std::max(x1 - x0, y1 - y0);
  x0 -= pad, y0 -= pad, x1 += pad, y1 += pad;
  const double w = x1 - x0, h = y1 - y0, stroke = std::max(w, h) / 1500;

  FILE* fp = out.empty() ? stdout : std::fopen(out.c_str(), "w");
  if (!fp) {
    std::perror(out.c_str());
    return 1;
  }
  // Line lightness is tied to the background: 40% reads on white but is too dim on black.
  const char* background = light ? "white" : "black";
  const char* cell_fill = light ? "#e8eef8" : "#1a2233";
  const int line_lightness = light ? 40 : 65;
  // y is flipped so the figure is drawn with y up, as in the model.
  std::fprintf(fp,
               "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"%.9g %.9g %.9g %.9g\" "
               "width=\"1000\" height=\"%.0f\">\n<rect x=\"%.9g\" y=\"%.9g\" width=\"%.9g\" "
               "height=\"%.9g\" fill=\"%s\"/>\n<g transform=\"scale(1,-1)\" "
               "stroke-width=\"%.9g\" stroke-linecap=\"round\" fill=\"none\">\n",
               x0, -y1, w, h, 1000 * h / w, x0, -y1, w, h, background, stroke);
  if (cells) {
    const auto poly = [&](const std::vector<ks::Point>& v, int m) {
      for (std::size_t c = 0; c + m <= v.size(); c += m) {
        std::fprintf(fp, "<polygon fill=\"%s\" stroke=\"none\" points=\"", cell_fill);
        for (int j = 0; j < m; j++) std::fprintf(fp, "%.9g,%.9g ", v[c + j].x, v[c + j].y);
        std::fprintf(fp, "\"/>\n");
      }
    };
    poly(f.polygons, f.sides);
    poly(f.triangles, 3);
  }
  const int steps = std::max<std::size_t>(1, b.Done());
  for (std::size_t i = 0; i < f.segments.size(); i++) {
    const ks::Segment& s = f.segments[i];
    const double hue = 220 - 200.0 * f.ages[i] / steps;  // blue (oldest) to orange (newest)
    std::fprintf(fp, "<line x1=\"%.9g\" y1=\"%.9g\" x2=\"%.9g\" y2=\"%.9g\" stroke=\"hsl(%.0f,70%%,%d%%)\"/>\n",
                 s.a.x, s.a.y, s.b.x, s.b.y, hue, line_lightness);
  }
  std::fprintf(fp, "</g>\n</svg>\n");
  if (fp != stdout) std::fclose(fp);
  return 0;
}
