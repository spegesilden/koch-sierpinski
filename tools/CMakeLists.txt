# Small command-line tools. They may do file I/O, which core/ may not, and they depend on core/
# while nothing in core/ depends on them.
add_executable(ks_svg ks_svg.cpp)
target_link_libraries(ks_svg PRIVATE ks_core)
target_compile_options(ks_svg PRIVATE -Wall -Wextra -Wpedantic -Wunused-const-variable)

add_executable(ks_torus ks_torus.cpp)
target_link_libraries(ks_torus PRIVATE ks_core)
target_compile_options(ks_torus PRIVATE -Wall -Wextra -Wpedantic -Wunused-const-variable)

# ks_view: the figure in a window, interactive. The only target with dependencies (SDL3, libepoxy
# and the vendored Dear ImGui in third_party/), so it is built only when they are found; without
# them the rest of the build is unaffected.
find_package(PkgConfig QUIET)
if(PKG_CONFIG_FOUND)
  pkg_check_modules(KS_SDL3 QUIET IMPORTED_TARGET sdl3)
  pkg_check_modules(KS_EPOXY QUIET IMPORTED_TARGET epoxy)
endif()
if(KS_SDL3_FOUND AND KS_EPOXY_FOUND)
  add_subdirectory(${PROJECT_SOURCE_DIR}/third_party ${CMAKE_CURRENT_BINARY_DIR}/third_party)
  add_executable(ks_view ks_view.cpp)
  target_link_libraries(ks_view PRIVATE ks_core ks_imgui)
  target_compile_options(ks_view PRIVATE -Wall -Wextra -Wpedantic -Wunused-const-variable)
else()
  message(STATUS "ks_view not built: needs sdl3 and epoxy (pkg-config)")
endif()
