cmake_minimum_required(VERSION 3.16)
project(koch_sierpinski LANGUAGES CXX)

# The same settings as torus-geodesics, so this tree can be pulled into it with
# add_subdirectory() and compile under its rules unchanged.
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Top level means someone ran cmake on this directory itself; otherwise a parent project such as
# torus-geodesics included it, and it wants the library and nothing else -- not our tests in its
# ctest, not our tools in its build directory.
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

add_subdirectory(core)

if(KS_BUILD_TOOLS)
  add_subdirectory(tools)
endif()

if(KS_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
