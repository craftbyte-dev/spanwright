include(FetchContent)

FetchContent_Declare(Catch2
  URL https://github.com/catchorg/Catch2/archive/refs/tags/v3.8.0.tar.gz
  URL_HASH SHA256=1ab2de20460d4641553addfdfe6acd4109d871d5531f8f519a52ea4926303087
  SYSTEM)
FetchContent_MakeAvailable(Catch2)

list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)

add_executable(spanwright_tests
  catenary_test.cpp
  chart_test.cpp
  clearance_test.cpp
  cli_line_test.cpp
  cli_profile_test.cpp
  cli_span_test.cpp
  cli_test.cpp
  cli_thermal_test.cpp
  clipping_test.cpp
  conductor_test.cpp
  design_test.cpp
  drawing_test.cpp
  edges_test.cpp
  examples_test.cpp
  fuzz_test.cpp
  ground_test.cpp
  ini_test.cpp
  json_output_test.cpp
  json_test.cpp
  line_test.cpp
  loading_test.cpp
  profile_properties_test.cpp
  properties_test.cpp
  pulling_test.cpp
  readme_test.cpp
  reels_test.cpp
  report_test.cpp
  sagging_test.cpp
  sagtension_test.cpp
  section_test.cpp
  shield_test.cpp
  state_properties_test.cpp
  state_test.cpp
  structures_test.cpp
  survey_test.cpp
  text_test.cpp
  thermal_properties_test.cpp
  thermal_test.cpp
  unbalanced_test.cpp
  units_test.cpp
  vibration_test.cpp)
target_link_libraries(spanwright_tests PRIVATE spanwright::cli Catch2::Catch2WithMain)
target_include_directories(spanwright_tests PRIVATE ${PROJECT_SOURCE_DIR}/src/cli)
target_compile_definitions(spanwright_tests PRIVATE
  SPANWRIGHT_EXAMPLES="${PROJECT_SOURCE_DIR}/examples")
spanwright_warnings(spanwright_tests)
spanwright_coverage(spanwright_tests)
spanwright_sanitize(spanwright_tests)

catch_discover_tests(spanwright_tests)
