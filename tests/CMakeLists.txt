# One executable per test group, each with its own main(); tests/check.hpp is the whole framework.
function(ks_add_test name)
  add_executable(${name} ${name}.cpp)
  target_link_libraries(${name} PRIVATE ks_core)
  target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic -Wunused-const-variable)
  add_test(NAME ${name} COMMAND ${name})
endfunction()

ks_add_test(test_model)       # counts, parsing, rho, polygon, Koch bump, caps

# The JS model's own output, extracted before the JS was deleted. The oracle for the port; the
# test reads it from the source tree, so the build directory needs no copy.
ks_add_test(test_reference)
target_compile_definitions(test_reference PRIVATE
                           KS_REFERENCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/reference")

ks_add_test(test_torus)       # the conformal map: w(u), conformality, 60-degree apexes on the surface
ks_add_test(test_animate)     # stage 3: frames at fractional tau meet the states exactly at both ends
