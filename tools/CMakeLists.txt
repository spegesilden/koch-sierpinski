# Small command-line tools. They may do file I/O, which core/ may not, and they depend on core/
# while nothing in core/ depends on them.
add_executable(ks_svg ks_svg.cpp)
target_link_libraries(ks_svg PRIVATE ks_core)
target_compile_options(ks_svg PRIVATE -Wall -Wextra -Wpedantic -Wunused-const-variable)
