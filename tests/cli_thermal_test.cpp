#include <catch2/catch_test_macros.hpp>

#include "cli_support.hpp"

using cli_test::example;
using cli_test::has;
using cli_test::run;

TEST_CASE("the IEEE 738 example from the command line") {
    auto r = run({"rating", "--conductor", "Drake", "--temperature", "100", "--emissivity", "0.8",
                  "--absorptivity", "0.8", "--latitude", "30", "--day", "161", "--hour", "11",
                  "--azimuth", "90"});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out ==
          "ACSR Drake, air 40.0 C, wind 0.61 m/s at 90.0 deg to the line, emissivity 0.80, "
          "absorptivity 0.80\n"
          "sun at 74.9 deg altitude and 114.0 deg azimuth, 1027 W/m2 under a clear sky\n"
          "at 100.0 C it loses 82.08 W/m by convection and 39.11 W/m by radiation, takes 22.46 "
          "W/m from the sun\n"
          "resistance 0.0939 ohm/km: it carries 1025 A\n");
}

TEST_CASE("the temperature a current runs a line's conductor at") {
    auto r = run({"rating", example("kettle-creek.ini"), "--current", "900A", "--us"});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out.starts_with("ACSR Drake, air 104.0 F, wind 1.4 mph at 90.0 deg to the line"));
    CHECK(has(r.out, "no sun\n900 A runs it at 178.2 F\n"));
    auto hazy = run(
        {"rating", "--conductor", "Hawk", "--latitude", "45", "--hazy", "--elevation", "1200m"});
    CHECK(has(hazy.out, ", 1200.00 m up, "));
    CHECK(has(hazy.out, "under a hazy sky\n"));
}

TEST_CASE("a rating asked for wrongly") {
    CHECK(run({"rating"})
              .err.starts_with(
                  "spanwright rating: give the --conductor or a line file, one of them\n"));
    CHECK(run({"rating", "--conductor", "Drake", example("kettle-creek.ini")}).status ==
          sw::cli::usage);
    CHECK(run({"rating", "--conductor", "Drake", "--temperature", "90", "--current", "500"})
              .err.starts_with("spanwright rating: give the --temperature or the --current, not "
                               "both\n"));
    CHECK(run({"rating", "--conductor", "Drake", "--hour", "12"})
              .err.starts_with("spanwright rating: the sun needs the line's --latitude\n"));
    CHECK(run({"rating", "--conductor", "Drake", "--emissivity", "2"})
              .err.starts_with("spanwright rating: --emissivity is from 0.1 to 1\n"));
    CHECK(run({"rating", "--conductor", "Drake", "--latitude", "30", "--day", "400"})
              .err.starts_with("spanwright rating: --day: a whole number from 1 to 366\n"));
    auto spent = run({"rating", "--conductor", "Drake", "--temperature", "45", "--wind", "0",
                      "--latitude", "30", "--hour", "12", "--absorptivity", "0.9"});
    CHECK(spent.status == sw::cli::failed);
    CHECK(has(spent.err, "it can carry no current there"));
}
