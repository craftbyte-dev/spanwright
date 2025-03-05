cmake_minimum_required(VERSION 3.25)

project(spanwright
  VERSION 0.1.0
  DESCRIPTION "Sag and tension for overhead power lines"
  LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SPANWRIGHT_BUILD_TESTS "Build the test suite" ${PROJECT_IS_TOP_LEVEL})
option(SPANWRIGHT_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

include(cmake/Warnings.cmake)
include(cmake/Coverage.cmake)
include(cmake/Sanitizers.cmake)
include(GNUInstallDirs)

add_library(spanwright_core
  src/catenary.cpp
  src/conductor.cpp
  src/ini.cpp
  src/line.cpp
  src/loading.cpp
  src/section.cpp
  src/state.cpp
  src/text.cpp
  src/units.cpp)
add_library(spanwright::core ALIAS spanwright_core)
configure_file(cmake/templates/version.hpp.in
  ${PROJECT_BINARY_DIR}/generated/spanwright/version.hpp @ONLY)
target_include_directories(spanwright_core PUBLIC
  $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
  $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/generated>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_compile_features(spanwright_core PUBLIC cxx_std_20)
spanwright_warnings(spanwright_core)
spanwright_coverage(spanwright_core)
spanwright_sanitize(spanwright_core)

if(SPANWRIGHT_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
