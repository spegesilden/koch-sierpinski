cmake_minimum_required(VERSION 3.16)
project(koch_sierpinski LANGUAGES CXX)

# Same settings as torus-geodesics, so this can be pulled in there with add_subdirectory().
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(KS_TOP_LEVEL ON)
else()
  set(KS_TOP_LEVEL OFF)
endif()
if(KS_TOP_LEVEL AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(KS_BUILD_TESTS "Build the koch-sierpinski tests" ${KS_TOP_LEVEL})
option(KS_BUILD_TOOLS "Build the koch-sierpinski command-line tools" ${KS_TOP_LEVEL})

# The model. No windowing, no graphics, no file I/O; no dependencies.
add_library(ks_core STATIC core/src/model.cpp)
add_library(ks::core ALIAS ks_core)
target_include_directories(ks_core PUBLIC core/include)
target_compile_options(ks_core PRIVATE -Wall -Wextra -Wpedantic -Wunused-const-variable)

if(KS_BUILD_TOOLS)
  add_executable(ks_svg tools/ks_svg.cpp)
  target_link_libraries(ks_svg PRIVATE ks_core)
  target_compile_options(ks_svg PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(KS_BUILD_TESTS)
  enable_testing()
  add_executable(ks_test_model tests/test_model.cpp)
  target_link_libraries(ks_test_model PRIVATE ks_core)
  target_compile_options(ks_test_model PRIVATE -Wall -Wextra -Wpedantic)
  add_test(NAME ks_test_model COMMAND ks_test_model)
endif()
