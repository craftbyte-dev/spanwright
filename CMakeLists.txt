cmake_minimum_required(VERSION 3.25)

project(spanwright
  VERSION 0.2.0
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
  src/chart.cpp
  src/clearance.cpp
  src/clipping.cpp
  src/conductor.cpp
  src/design.cpp
  src/drawing.cpp
  src/ground.cpp
  src/ini.cpp
  src/json.cpp
  src/line.cpp
  src/loading.cpp
  src/pulling.cpp
  src/reels.cpp
  src/report.cpp
  src/sagging.cpp
  src/sagtension.cpp
  src/section.cpp
  src/shield.cpp
  src/state.cpp
  src/structures.cpp
  src/survey.cpp
  src/text.cpp
  src/thermal.cpp
  src/unbalanced.cpp
  src/units.cpp
  src/vibration.cpp)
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

add_library(spanwright_cli
  src/cli/args.cpp
  src/cli/cli.cpp
  src/cli/common.cpp
  src/cli/field_commands.cpp
  src/cli/line_commands.cpp
  src/cli/profile_commands.cpp
  src/cli/reference_commands.cpp
  src/cli/span_commands.cpp
  src/cli/thermal_commands.cpp
  src/cli/whole_commands.cpp)
add_library(spanwright::cli ALIAS spanwright_cli)
target_link_libraries(spanwright_cli PUBLIC spanwright::core)
spanwright_warnings(spanwright_cli)
spanwright_coverage(spanwright_cli)
spanwright_sanitize(spanwright_cli)

add_executable(spanwright src/cli/main.cpp)
target_link_libraries(spanwright PRIVATE spanwright::cli)
spanwright_warnings(spanwright)
spanwright_coverage(spanwright)
spanwright_sanitize(spanwright)

install(TARGETS spanwright RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS spanwright_core EXPORT spanwrightTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/spanwright DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(FILES ${PROJECT_BINARY_DIR}/generated/spanwright/version.hpp
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/spanwright)
install(EXPORT spanwrightTargets NAMESPACE spanwright::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/spanwright)
install(FILES cmake/spanwrightConfig.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/spanwright)

if(SPANWRIGHT_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
