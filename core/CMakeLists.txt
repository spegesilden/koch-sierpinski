# The model. No windowing, no graphics, no file I/O, no dependencies -- every test links this
# directly, and so does torus-geodesics (CLAUDE.md, "The one structural rule").
add_library(ks_core STATIC
  src/model.cpp
  src/torus.cpp
  src/animate.cpp
)
add_library(ks::core ALIAS ks_core)
target_include_directories(ks_core PUBLIC include)
# -Wunused-const-variable is not in -Wall -Wextra; it catches a constant left behind when the code
# that used it moved, which otherwise reads as a live design decision.
target_compile_options(ks_core PRIVATE -Wall -Wextra -Wpedantic -Wunused-const-variable)
