// ks_view: the figure in a window, flat and interactive.
//
//     ks_view
//
// The browser page's controls (git show 2e95351^:index.html) and the koch explorer's bump shape
// (PLAN.md, stage 5), drawn with SDL3, OpenGL 3.3 and Dear ImGui -- torus-viewer's stack, so
// nothing here is new to the project. torus-viewer draws the figure ON the torus; this draws it
// in the plane, which is where a shape is easiest to judge.
//
// Every value is built by ks::Build and every in-between frame is ks::FrameAt's: this file only
// draws what the model gives it and holds the controls.
//
// Mouse: drag to pan, wheel to zoom about the cursor. The wheel over a slider steps its value
// instead, a tenth as far with shift held. Keys: space play / pause, f fit, q quit.

#include <SDL3/SDL.h>
#include <epoxy/gl.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_sdl3.h"
#include "ks/animate.hpp"
#include "ks/model.hpp"

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDegree = kPi / 180;
/// The browser's cell cap: above this many cells none are drawn.
constexpr std::size_t kMaxDrawnCells = 300000;
/// A build slower than this is too slow to redo on every slider movement: the sliders then
/// rebuild when let go instead. About three frames at 60 Hz.
constexpr double kLiveBuildSeconds = 0.05;
/// tau within this of an integer is a still frame -- ks::FrameAt's own threshold.
constexpr double kStill = 1e-9;
/// A build too slow to follow the wheel waits for it to rest this long, in seconds, rather than
/// rebuilding at every notch.
constexpr double kWheelRestSeconds = 0.3;

/// The browser's presets, in its order (README.md, "Sequences").
struct Preset {
  const char* name;
  const char* first;
  const char* nth;
};
constexpr Preset kPresets[] = {
    {"Koch-first", "K", "SK"},        {"Sierpinski-first", "SK", "SK"},
    {"SKK then SK", "SKK", "SK"},     {"pure Koch", "K", "K"},
    {"pure Sierpinski", "S", "S"},    {"alternating", "S", "K|S"},
    {"SK then SK|KK", "SK", "SK|KK"},
};

struct Vertex {
  float x, y, r, g, b;
};

/// What the figure is built from: a change here is a rebuild.
struct Model {
  int sides = 3;
  bool touching = true;  ///< rho follows ks::TouchingRho(sides)
  double rho = 0.5;
  char first[64] = "K";
  char nth[64] = "SK";
  int iterations = 4;
  bool into_solid = false;
  double cut = ks::KochShape{}.cut;
  double cut_at = ks::KochShape{}.cut_at;
  double tilt_deg = 0;
  double apex = ks::KochShape{}.apex;

  ks::KochShape Shape() const { return {cut, cut_at, tilt_deg * kDegree, apex}; }
};

struct App {
  Model model;
  std::vector<ks::Op> ops;
  ks::BuildResult built;
  std::string error;  ///< why the last attempt did not build; the previous build is kept
  double build_seconds = 0;

  double tau = 0;
  bool playing = false;
  bool loop = false;
  double speed = 0.6;  ///< steps per second, the browser's default

  bool by_age = true;
  bool cells = false;
  bool auto_fit = true;

  /// The view: the model point at the window's centre, and pixels (points) per model unit.
  double cx = 0, cy = 0, zoom = 300;
  /// Nobody has panned or zoomed since the last fit, so a resize may fit again. A window manager
  /// that tiles resizes the window after it opens, and the first fit was to the size asked for.
  bool fitted = false;

  bool redraw = true;  ///< the vertex buffers are stale
  /// ImGui::GetTime() at which a wheeled slider's rebuild is due, or negative for none.
  double rebuild_at = -1;
};

/// hsl(h, s, l) to RGB in [0, 1], CSS's definition, h in degrees.
void Hsl(double h, double s, double l, float out[3]) {
  const double c = (1 - std::abs(2 * l - 1)) * s;
  const double hp = std::fmod(h / 60, 6);
  const double x = c * (1 - std::abs(std::fmod(hp, 2) - 1));
  double r = 0, g = 0, b = 0;
  if (hp < 1)
    r = c, g = x;
  else if (hp < 2)
    r = x, g = c;
  else if (hp < 3)
    g = c, b = x;
  else if (hp < 4)
    g = x, b = c;
  else if (hp < 5)
    r = x, b = c;
  else
    r = c, b = x;
  const double m = l - c / 2;
  out[0] = static_cast<float>(r + m), out[1] = static_cast<float>(g + m);
  out[2] = static_cast<float>(b + m);
}

void Fit(App& app, int width, int height) {
  const ks::Figure& f = app.built.states.back();
  double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
  for (const ks::Segment& s : f.segments)
    for (const ks::Point p : {s.a, s.b}) {
      x0 = std::min(x0, p.x), y0 = std::min(y0, p.y);
      x1 = std::max(x1, p.x), y1 = std::max(y1, p.y);
    }
  if (!(x1 > x0) || !(y1 > y0)) return;
  app.cx = (x0 + x1) / 2, app.cy = (y0 + y1) / 2;
  app.zoom = 0.9 * std::min(width / (x1 - x0), height / (y1 - y0));
  app.fitted = true;
}

/// Builds from `app.model`. As the browser: tau goes to the last step and playback stops. A
/// sequence or shape that cannot be built sets `error` and keeps the previous build.
void Rebuild(App& app) {
  app.rebuild_at = -1;
  Model& m = app.model;
  if (m.touching) m.rho = ks::TouchingRho(m.sides);
  const ks::OpsResult ops = ks::MakeOps(m.first, m.nth, m.iterations);
  if (!ops.error.empty()) {
    app.error = ops.error;
    return;
  }
  const ks::KochShape shape = m.Shape();
  if (const std::string bad = ks::KochShapeError(shape); !bad.empty()) {
    app.error = bad;
    return;
  }
  const auto start = std::chrono::steady_clock::now();
  app.built = ks::Build(ops.ops, m.into_solid, m.sides, m.rho, shape);
  app.build_seconds =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  app.ops = ops.ops;
  app.error.clear();
  app.tau = static_cast<double>(app.built.Done());
  app.playing = false;
  app.redraw = true;
}

/// The browser's play button: pressing play at the end starts again from 0.
void TogglePlay(App& app) {
  if (!app.playing && app.tau >= app.built.Done()) app.tau = 0;
  app.playing = !app.playing;
}

/// The browser's tick: tau += dt * speed, stopping at the end or wrapping under `loop`.
void Advance(App& app, double dt) {
  if (!app.playing) return;
  const double done = static_cast<double>(app.built.Done());
  app.tau += dt * app.speed;
  if (app.tau >= done) {
    if (app.loop && done > 0) {
      app.tau = std::fmod(app.tau, done);
    } else {
      app.tau = done;
      app.playing = false;
    }
  }
  app.redraw = true;
}

/// The frame at app.tau as line vertices, and the cells of a still frame as triangle vertices.
void Geometry(const App& app, std::vector<Vertex>& lines, std::vector<Vertex>& fills) {
  lines.clear();
  fills.clear();
  const double r = std::round(app.tau);
  const bool still = std::abs(app.tau - r) < kStill;
  // A still frame is a state as it stands; FrameAt would copy it only to hand it back.
  ks::Figure moving;
  if (!still) moving = ks::FrameAt(app.built, app.ops, app.tau);
  const ks::Figure& f = still ? app.built.states[static_cast<std::size_t>(r)] : moving;

  const double steps = std::max<std::size_t>(1, app.built.Done());
  float plain[3];
  Hsl(200, 0.8, 0.75, plain);
  lines.reserve(2 * f.segments.size());
  for (std::size_t i = 0; i < f.segments.size(); i++) {
    float c[3] = {plain[0], plain[1], plain[2]};
    if (app.by_age) Hsl(220 - 200 * f.ages[i] / steps, 0.7, 0.65, c);  // blue old, orange new
    const ks::Segment& s = f.segments[i];
    lines.push_back({float(s.a.x), float(s.a.y), c[0], c[1], c[2]});
    lines.push_back({float(s.b.x), float(s.b.y), c[0], c[1], c[2]});
  }

  // The browser drew cells on still frames only, and none past its cap. Every cell is convex (a
  // regular polygon, a triangle, or a copy of one scaled about a vertex), so a fan fills it.
  if (!app.cells || !still || f.CellCount() > kMaxDrawnCells) return;
  const float cell[3] = {0.10f, 0.13f, 0.20f};
  const auto fan = [&](const std::vector<ks::Point>& v, int m) {
    for (std::size_t c = 0; c + m <= v.size(); c += m)
      for (int j = 1; j + 1 < m; j++)
        for (const ks::Point& p : {v[c], v[c + j], v[c + j + 1]})
          fills.push_back({float(p.x), float(p.y), cell[0], cell[1], cell[2]});
  };
  fan(f.polygons, f.sides);
  fan(f.triangles, 3);
}

GLuint Compile(GLenum type, const char* source) {
  const GLuint s = glCreateShader(type);
  glShaderSource(s, 1, &source, nullptr);
  glCompileShader(s);
  GLint ok = 0;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[1024];
    glGetShaderInfoLog(s, sizeof log, nullptr, log);
    std::fprintf(stderr, "shader: %s\n", log);
  }
  return s;
}

GLuint Program() {
  const GLuint vs = Compile(GL_VERTEX_SHADER, R"(#version 330 core
layout(location = 0) in vec2 position;
layout(location = 1) in vec3 colour;
uniform vec2 centre;
uniform vec2 scale;  // model units to clip space
out vec3 v_colour;
void main() {
  gl_Position = vec4((position - centre) * scale, 0.0, 1.0);
  v_colour = colour;
})");
  const GLuint fs = Compile(GL_FRAGMENT_SHADER, R"(#version 330 core
in vec3 v_colour;
out vec4 frag;
void main() { frag = vec4(v_colour, 1.0); })");
  const GLuint p = glCreateProgram();
  glAttachShader(p, vs);
  glAttachShader(p, fs);
  glLinkProgram(p);
  glDeleteShader(vs);
  glDeleteShader(fs);
  return p;
}

/// One vertex array and its buffer, holding Vertex records.
struct Mesh {
  GLuint vao = 0, vbo = 0;
  GLsizei count = 0;

  void Create() {
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<void*>(2 * sizeof(float)));
  }
  void Upload(const std::vector<Vertex>& v) {
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(v.size() * sizeof(Vertex)), v.data(),
                 GL_DYNAMIC_DRAW);
    count = static_cast<GLsizei>(v.size());
  }
  void Draw(GLenum mode) const {
    if (count == 0) return;
    glBindVertexArray(vao);
    glDrawArrays(mode, 0, count);
  }
};

/// The wheel over the item just drawn, in notches (+ away from the user), or 0 when it is not
/// hovered. Taking the wheel's ownership stops the same turn also scrolling the control window.
float WheelOnItem() {
  if (!ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY)) return 0;
  return ImGui::GetIO().MouseWheel;
}

/// A slider that the wheel also moves, `step` per notch, or a tenth of it with shift held.
/// Returns true when the value changed, by either.
bool SliderDouble(const char* label, double* v, double lo, double hi, const char* format,
                  double step) {
  bool changed = ImGui::SliderScalar(label, ImGuiDataType_Double, v, &lo, &hi, format);
  if (const float notches = WheelOnItem(); notches != 0) {
    const double fine = ImGui::GetIO().KeyShift ? 0.1 : 1;
    const double next = std::clamp(*v + notches * step * fine, lo, hi);
    if (next != *v) *v = next, changed = true;
  }
  return changed;
}

/// An integer slider that the wheel also moves, one per notch. A touchpad scrolls in fractions
/// of a notch, so they are summed per slider (in ImGui's storage, under the slider's id) until
/// they make a whole one.
bool SliderInt(const char* label, int* v, int lo, int hi) {
  bool changed = ImGui::SliderInt(label, v, lo, hi);
  if (const float notches = WheelOnItem(); notches != 0) {
    float& rest = *ImGui::GetStateStorage()->GetFloatRef(ImGui::GetItemID(), 0);
    rest += notches;
    const int whole = static_cast<int>(rest);  // toward zero, so a part notch either way waits
    rest -= static_cast<float>(whole);
    const int next = std::clamp(*v + whole, lo, hi);
    if (next != *v) *v = next, changed = true;
  }
  return changed;
}

/// The control window. Returns true when the model changed enough to rebuild.
bool Controls(App& app) {
  Model& m = app.model;
  // A cheap build follows a slider as it moves; an expensive one waits for it to be let go, or,
  // moved by the wheel (changed while not held), for the wheel to rest.
  const bool live = app.build_seconds < kLiveBuildSeconds;
  bool rebuild = app.rebuild_at >= 0 && ImGui::GetTime() >= app.rebuild_at;
  const auto edited = [&](bool changed) {
    if ((changed && live) || ImGui::IsItemDeactivatedAfterEdit())
      rebuild = true;
    else if (changed && !ImGui::IsItemActive())
      app.rebuild_at = ImGui::GetTime() + kWheelRestSeconds;
  };

  ImGui::SetNextWindowPos(ImVec2(10, 10), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(ImVec2(360, 0), ImGuiCond_FirstUseEver);
  ImGui::Begin("Koch / Sierpinski");

  ImGui::SeparatorText("figure");
  edited(SliderInt("sides", &m.sides, 3, 12));
  if (ImGui::Checkbox("touching rho", &m.touching)) rebuild = true;
  ImGui::BeginDisabled(m.touching);
  edited(SliderDouble("rho", &m.rho, 0.05, 0.95, "%.4f", 0.01));
  ImGui::EndDisabled();
  edited(ImGui::InputText("first", m.first, sizeof m.first));
  edited(ImGui::InputText("every next", m.nth, sizeof m.nth));
  edited(SliderInt("iterations", &m.iterations, 1, 12));
  ImGui::TextDisabled("presets");
  int on_line = 0;
  for (const Preset& p : kPresets) {
    if (on_line++ % 3 != 0) ImGui::SameLine();
    if (ImGui::SmallButton(p.name)) {
      std::snprintf(m.first, sizeof m.first, "%s", p.first);
      std::snprintf(m.nth, sizeof m.nth, "%s", p.nth);
      rebuild = true;
    }
  }
  if (ImGui::Checkbox("bumps on inner lines go into the solid", &m.into_solid)) rebuild = true;

  ImGui::SeparatorText("Koch bump");
  edited(SliderDouble("cut", &m.cut, 0.02, 0.98, "%.3f", 0.01));
  ImGui::SetItemTooltip("length of the removed piece, as a fraction of the segment");
  edited(SliderDouble("cut at", &m.cut_at, 0, 1, "%.3f", 0.01));
  ImGui::SetItemTooltip("where the removed piece sits: 0 at the start, 1 at the end");
  edited(SliderDouble("tilt", &m.tilt_deg, -89, 89, "%.1f deg", 1));
  ImGui::SetItemTooltip("the apex's lean from straight out, + toward the segment's end");
  edited(SliderDouble("apex", &m.apex, 0.05, 2.5, "%.3f", 0.01));
  ImGui::SetItemTooltip("the apex's distance from the removed piece's middle, over its length");
  if (ImGui::Button("classic")) {
    const ks::KochShape k;
    m.cut = k.cut, m.cut_at = k.cut_at, m.tilt_deg = 0, m.apex = k.apex;
    rebuild = true;
  }
  ImGui::SameLine();
  ImGui::TextDisabled(m.Shape().Classic() ? "the classic curve" : "");

  ImGui::SeparatorText("animation");
  const double done = static_cast<double>(app.built.Done());
  if (ImGui::Button(app.playing ? "pause" : "play")) TogglePlay(app);
  ImGui::SameLine();
  ImGui::Checkbox("loop", &app.loop);
  SliderDouble("speed", &app.speed, 0.1, 10, "%.1f steps/s", 0.1);
  if (SliderDouble("step", &app.tau, 0, done, "%.2f", 0.1)) {
    app.playing = false;
    app.redraw = true;
  }

  ImGui::SeparatorText("view");
  app.redraw |= ImGui::Checkbox("colour by step", &app.by_age);
  ImGui::SameLine();
  app.redraw |= ImGui::Checkbox("cells", &app.cells);
  ImGui::Checkbox("fit on rebuild", &app.auto_fit);

  ImGui::Separator();
  const ks::Figure& f = app.built.states.back();
  ImGui::Text("%zu of %zu steps%s", app.built.Done(), app.ops.size(),
              app.built.capped ? " (size cap)" : "");
  ImGui::Text("%zu segments, %zu cells", f.segments.size(), f.CellCount());
  if (app.cells && f.CellCount() > kMaxDrawnCells)
    ImGui::TextDisabled("too many cells to draw (over %zu)", kMaxDrawnCells);
  ImGui::Text("built in %.0f ms%s", app.build_seconds * 1000,
              live ? "" : ": sliders rebuild when let go");
  if (!app.error.empty()) ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "%s", app.error.c_str());
  ImGui::TextDisabled("drag to pan, wheel to zoom, f fit, space play");
  ImGui::TextDisabled("wheel over a slider steps it, shift for finer");
  ImGui::End();
  return rebuild;
}

}  // namespace

int main() {
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
    return 1;
  }
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  const SDL_WindowFlags flags =
      SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
  // Multisampling smooths the lines; a machine that will not give it still gets a window.
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);
  SDL_Window* window = SDL_CreateWindow("ks_view", 1280, 860, flags);
  if (!window) {
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0);
    window = SDL_CreateWindow("ks_view", 1280, 860, flags);
  }
  if (!window) {
    std::fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
    return 1;
  }
  SDL_GLContext context = SDL_GL_CreateContext(window);
  if (!context) {
    std::fprintf(stderr, "SDL_GL_CreateContext: %s\n", SDL_GetError());
    return 1;
  }
  SDL_GL_SetSwapInterval(1);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::GetIO().IniFilename = nullptr;  // no imgui.ini dropped in whatever directory this ran in
  ImGui::StyleColorsDark();
  if (!ImGui_ImplSDL3_InitForOpenGL(window, context) ||
      !ImGui_ImplOpenGL3_Init("#version 330 core")) {
    std::fprintf(stderr, "ImGui backend initialisation failed\n");
    return 1;
  }

  const GLuint program = Program();
  const GLint centre_at = glGetUniformLocation(program, "centre");
  const GLint scale_at = glGetUniformLocation(program, "scale");
  Mesh lines, fills;
  lines.Create();
  fills.Create();
  std::vector<Vertex> line_vertices, fill_vertices;

  App app;
  Rebuild(app);
  int w = 0, h = 0;
  SDL_GetWindowSize(window, &w, &h);
  Fit(app, w, h);

  Uint64 last = SDL_GetTicksNS();
  bool running = true;
  while (running) {
    // Idle, wait for something to happen rather than redraw the same picture at 60 Hz.
    // A rebuild waiting for the wheel to rest must not wait long past it.
    if (!app.playing) SDL_WaitEventTimeout(nullptr, app.rebuild_at >= 0 ? 30 : 250);
    const ImGuiIO& io = ImGui::GetIO();
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      ImGui_ImplSDL3_ProcessEvent(&e);
      switch (e.type) {
        case SDL_EVENT_QUIT: running = false; break;
        case SDL_EVENT_MOUSE_MOTION:
          if (!io.WantCaptureMouse && (e.motion.state & SDL_BUTTON_LMASK)) {
            app.fitted = false;
            app.cx -= e.motion.xrel / app.zoom;
            app.cy += e.motion.yrel / app.zoom;  // y is up in the model, down on screen
          }
          break;
        case SDL_EVENT_MOUSE_WHEEL:
          if (!io.WantCaptureMouse) {
            // Zoom about the cursor: the model point under it stays under it.
            float mx = 0, my = 0;
            SDL_GetMouseState(&mx, &my);
            const double px = app.cx + (mx - w / 2.0) / app.zoom;
            const double py = app.cy - (my - h / 2.0) / app.zoom;
            app.fitted = false;
            app.zoom *= std::pow(1.15, e.wheel.y);
            app.cx = px - (mx - w / 2.0) / app.zoom;
            app.cy = py + (my - h / 2.0) / app.zoom;
          }
          break;
        case SDL_EVENT_KEY_DOWN:
          if (io.WantCaptureKeyboard) break;
          if (e.key.key == SDLK_SPACE) TogglePlay(app);
          if (e.key.key == SDLK_F) Fit(app, w, h);
          if (e.key.key == SDLK_Q || e.key.key == SDLK_ESCAPE) running = false;
          break;
        case SDL_EVENT_WINDOW_RESIZED:
          if (app.fitted) {
            SDL_GetWindowSize(window, &w, &h);
            Fit(app, w, h);
          }
          break;
        default: break;
      }
    }
    const Uint64 now = SDL_GetTicksNS();
    Advance(app, (now - last) / 1e9);
    last = now;
    SDL_GetWindowSize(window, &w, &h);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    if (Controls(app)) {
      Rebuild(app);
      if (app.auto_fit) Fit(app, w, h);
    }
    ImGui::Render();

    if (app.redraw) {
      Geometry(app, line_vertices, fill_vertices);
      lines.Upload(line_vertices);
      fills.Upload(fill_vertices);
      app.redraw = false;
    }

    int pw = 0, ph = 0;
    SDL_GetWindowSizeInPixels(window, &pw, &ph);
    glViewport(0, 0, pw, ph);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(program);
    glUniform2f(centre_at, float(app.cx), float(app.cy));
    // Window points per model unit, to clip space's 2 across the window.
    glUniform2f(scale_at, float(2 * app.zoom / std::max(w, 1)),
                float(2 * app.zoom / std::max(h, 1)));
    fills.Draw(GL_TRIANGLES);
    lines.Draw(GL_LINES);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    SDL_GL_SwapWindow(window);
  }

  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplSDL3_Shutdown();
  ImGui::DestroyContext();
  SDL_GL_DestroyContext(context);
  SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;
}
