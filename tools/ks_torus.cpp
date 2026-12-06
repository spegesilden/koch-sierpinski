// Command-line front end for ks/torus.hpp: build a sequence, put it on a torus conformally, and
// write an SVG preview and/or an OBJ for a real 3D viewer (f3d, Blender).
//
//     ks_torus [sequence options as ks_svg] [--R 2] [--a 1] [--at-u DEG] [--at-v DEG]
//              [--angle DEG] [--size F] [--copies N] [--elevation DEG] [--azimuth DEG]
//              [-o preview.svg] [--obj figure.obj]
//
// The preview is a painter's-algorithm drawing: back-facing patches and pieces are dropped and the
// rest sorted far to near. Good enough to see the figure; torus-geodesics does the real rendering.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "ks/model.hpp"
#include "ks/torus.hpp"

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDegree = kPi / 180;

void Usage() {
  std::fprintf(stderr,
               "usage: ks_torus [--first SEQ] [--nth SEQ[|SEQ...]] [--iterations N] [--sides N]\n"
               "                [--rho R] [--into-solid] [--cut R] [--cut-at S] [--tilt DEG] [--apex H]\n"
               "                [--R 2] [--a 1] [--at-u DEG] [--at-v DEG] [--angle DEG]\n"
               "                [--size F] [--copies N] [--elevation DEG] [--azimuth DEG]\n"
               "                [-o preview.svg] [--obj figure.obj]\n"
               "--at-u 0 is the outer equator, 180 the inner. --size is the figure's diameter as a\n"
               "fraction of the tube's conformal height (default 0.5). --copies repeats it evenly\n"
               "around the ring.\n"
               "Koch bump: --cut R (removed piece, fraction of the segment, default 1/3),\n"
               "  --cut-at S (0 at the start .. 1 at the end, default 0.5), --tilt DEG (apex\n"
               "  leaning from straight out, + toward the end), --apex H (apex height over the\n"
               "  removed piece, default 0.866 = equilateral)\n");
}

struct Item {
  double depth;
  bool line;
  double x[4], y[4];
  double shade;  // quads: 0..1 lambert; lines: hue
};

}  // namespace

int main(int argc, char** argv) {
  std::string first = "SK", nth = "SK", svg, obj;
  int iterations = 3, sides = 3, copies = 1;
  double rho = -1, at_u = 0, at_v = 0, angle = 0, size = 0.5, elevation = 35, azimuth = 0;
  ks::Torus torus{2, 1};
  ks::KochShape koch;
  bool into_solid = false;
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
    else if (a == "--R") torus.R = std::atof(value());
    else if (a == "--a") torus.a = std::atof(value());
    else if (a == "--at-u") at_u = std::atof(value());
    else if (a == "--at-v") at_v = std::atof(value());
    else if (a == "--angle") angle = std::atof(value());
    else if (a == "--size") size = std::atof(value());
    else if (a == "--copies") copies = std::atoi(value());
    else if (a == "--elevation") elevation = std::atof(value());
    else if (a == "--azimuth") azimuth = std::atof(value());
    else if (a == "-o") svg = value();
    else if (a == "--obj") obj = value();
    else {
      Usage();
      return a == "-h" || a == "--help" ? 0 : 2;
    }
  }
  if (sides < 3 || sides > 12 || !(torus.a > 0 && torus.a < torus.R) || copies < 1) {
    std::fprintf(stderr, "need 3 <= --sides <= 12, 0 < --a < --R, --copies >= 1\n");
    return 2;
  }
  if (svg.empty() && obj.empty()) {
    Usage();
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

  const double W = ks::ConformalPeriod(torus), deg = kPi / 180;
  ks::SurfaceFigure all;
  for (int c = 0; c < copies; c++) {
    const ks::Placement p{ks::ConformalW(torus, at_u * deg), at_v * deg + 2 * kPi * c / copies,
                          size * W / (2 * ks::FigureRadius(f)), angle * deg};
    const ks::SurfaceFigure s = ks::MapOntoTorus(f, torus, p);
    const std::size_t base = all.points.size();
    all.points.insert(all.points.end(), s.points.begin(), s.points.end());
    for (std::size_t i = 1; i < s.starts.size(); i++) all.starts.push_back(base + s.starts[i]);
    all.ages.insert(all.ages.end(), s.ages.begin(), s.ages.end());
  }
  std::fprintf(stderr, "%zu of %zu steps, %zu segments x %d, %zu points on the surface%s\n",
               b.Done(), ops.ops.size(), f.segments.size(), copies, all.points.size(),
               b.capped ? " (stopped at the size cap)" : "");
  const int steps = std::max<int>(1, static_cast<int>(b.Done()));

  if (!obj.empty()) {
    FILE* fp = std::fopen(obj.c_str(), "w");
    if (!fp) {
      std::perror(obj.c_str());
      return 1;
    }
    std::fprintf(fp, "# ks_torus: %s then %s, %d iterations, n = %d, R = %g, a = %g\no torus\n",
                 first.c_str(), nth.c_str(), iterations, sides, torus.R, torus.a);
    const int nu = 48, nv = 128;
    for (int j = 0; j < nv; j++)
      for (int i = 0; i < nu; i++) {
        const ks::Vec3 q = ks::TorusPoint(torus, 2 * kPi * i / nu, 2 * kPi * j / nv);
        std::fprintf(fp, "v %.9g %.9g %.9g\n", q.x, q.y, q.z);
      }
    for (int j = 0; j < nv; j++)
      for (int i = 0; i < nu; i++) {
        const int a = j * nu + i + 1, bb = j * nu + (i + 1) % nu + 1;
        const int c = ((j + 1) % nv) * nu + (i + 1) % nu + 1, d = ((j + 1) % nv) * nu + i + 1;
        std::fprintf(fp, "f %d %d %d %d\n", a, d, c, bb);
      }
    std::fprintf(fp, "o figure\n");
    const std::size_t base = static_cast<std::size_t>(nu) * nv;
    for (const ks::Vec3& q : all.points) {
      // lifted a hair off the surface so a viewer does not z-fight it against the torus
      const double r = std::hypot(q.x, q.y), lift = 1 + 0.004;
      const double cx = q.x / r * torus.R, cy = q.y / r * torus.R;
      std::fprintf(fp, "v %.9g %.9g %.9g\n", cx + (q.x - cx) * lift, cy + (q.y - cy) * lift,
                   q.z * lift);
    }
    for (std::size_t i = 0; i < all.StripCount(); i++) {
      std::fprintf(fp, "l");
      for (std::size_t j = all.starts[i]; j < all.starts[i + 1]; j++)
        std::fprintf(fp, " %zu", base + j + 1);
      std::fprintf(fp, "\n");
    }
    std::fclose(fp);
  }

  if (!svg.empty()) {
    // Orthographic camera looking at the origin from (azimuth, elevation); z is up.
    const double el = elevation * deg, az = azimuth * deg;
    const ks::Vec3 eye{std::cos(el) * std::cos(az), std::cos(el) * std::sin(az), std::sin(el)};
    const ks::Vec3 right{-std::sin(az), std::cos(az), 0};
    const ks::Vec3 up{-std::sin(el) * std::cos(az), -std::sin(el) * std::sin(az), std::cos(el)};
    const auto dot = [](ks::Vec3 a, ks::Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; };
    const auto normal_at = [&](ks::Vec3 q) {
      const double r = std::hypot(q.x, q.y);
      return ks::Vec3{(q.x / r) * (r - torus.R) / torus.a, (q.y / r) * (r - torus.R) / torus.a,
                      q.z / torus.a};
    };
    const ks::Vec3 light{0.4, -0.3, 0.87};
    std::vector<Item> items;
    const int nu = 64, nv = 160;
    for (int j = 0; j < nv; j++)
      for (int i = 0; i < nu; i++) {
        const double u = 2 * kPi * (i + 0.5) / nu, v = 2 * kPi * (j + 0.5) / nv;
        const ks::Vec3 n = ks::TorusNormal(torus, u, v);
        if (dot(n, eye) <= 0) continue;
        Item it{dot(ks::TorusPoint(torus, u, v), eye), false, {}, {}, 0};
        const double us[4] = {u - kPi / nu, u + kPi / nu, u + kPi / nu, u - kPi / nu};
        const double vs[4] = {v - kPi / nv, v - kPi / nv, v + kPi / nv, v + kPi / nv};
        for (int k = 0; k < 4; k++) {
          const ks::Vec3 q = ks::TorusPoint(torus, us[k], vs[k]);
          it.x[k] = dot(q, right);
          it.y[k] = -dot(q, up);
        }
        it.shade = 0.25 + 0.75 * std::max(0.0, dot(n, light) / std::sqrt(dot(light, light)));
        items.push_back(it);
      }
    for (std::size_t s = 0; s < all.StripCount(); s++)
      for (std::size_t j = all.starts[s] + 1; j < all.starts[s + 1]; j++) {
        const ks::Vec3 a = all.points[j - 1], c = all.points[j];
        const ks::Vec3 mid{(a.x + c.x) / 2, (a.y + c.y) / 2, (a.z + c.z) / 2};
        const ks::Vec3 n = normal_at(mid);
        if (dot(n, eye) <= 0) continue;
        // sorted as if lifted off the surface by about a patch's size, so a line wins against the
        // patches it lies on, which can be that much nearer at their centres
        Item it{dot(mid, eye) + 3 * kPi * (torus.R + torus.a) / nv, true, {dot(a, right), dot(c, right)},
                {-dot(a, up), -dot(c, up)}, 220 - 200.0 * all.ages[s] / steps};
        items.push_back(it);
      }
    std::sort(items.begin(), items.end(),
              [](const Item& p, const Item& q) { return p.depth < q.depth; });

    FILE* fp = std::fopen(svg.c_str(), "w");
    if (!fp) {
      std::perror(svg.c_str());
      return 1;
    }
    const double e = torus.R + torus.a + 0.2;
    std::fprintf(fp,
                 "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"%g %g %g %g\" width=\"1000\" "
                 "height=\"1000\">\n<rect x=\"%g\" y=\"%g\" width=\"%g\" height=\"%g\" "
                 "fill=\"#111\"/>\n<g stroke-linecap=\"round\">\n",
                 -e, -e, 2 * e, 2 * e, -e, -e, 2 * e, 2 * e);
    const double stroke = e / 700;
    for (const Item& it : items) {
      if (it.line) {
        std::fprintf(fp,
                     "<line x1=\"%.5f\" y1=\"%.5f\" x2=\"%.5f\" y2=\"%.5f\" "
                     "stroke=\"hsl(%.0f,85%%,60%%)\" stroke-width=\"%.5f\"/>\n",
                     it.x[0], it.y[0], it.x[1], it.y[1], it.shade, stroke * 2.2);
      } else {
        const int g = static_cast<int>(25 + 70 * it.shade);
        std::fprintf(fp,
                     "<polygon points=\"%.5f,%.5f %.5f,%.5f %.5f,%.5f %.5f,%.5f\" "
                     "fill=\"rgb(%d,%d,%d)\" stroke=\"rgb(%d,%d,%d)\" stroke-width=\"%.5f\"/>\n",
                     it.x[0], it.y[0], it.x[1], it.y[1], it.x[2], it.y[2], it.x[3], it.y[3], g, g,
                     g + 8, g, g, g + 8, stroke);
      }
    }
    std::fprintf(fp, "</g>\n</svg>\n");
    std::fclose(fp);
  }
  return 0;
}
