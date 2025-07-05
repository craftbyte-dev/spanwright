#include <catch2/catch_test_macros.hpp>

#include "cli_support.hpp"

using cli_test::has;
using cli_test::run;

TEST_CASE("one level span of a library conductor at a tension") {
    auto r = run({"catenary", "--span", "300m", "--tension", "28kN", "--conductor", "drake"});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out ==
          "300.00 m span, level, ACSR Drake at 15.97 N/m\n"
          "horizontal tension 28.00 kN, catenary constant 1753.81 m\n"
          "sag 6.42 m at 150.00 m, midspan sag 6.42 m\n"
          "low point 150.00 m from the near support\n"
          "conductor length 300.37 m, 0.37 m more than the chord\n"
          "tension 28.10 kN at the near support, 28.10 kN at the far\n");
}

TEST_CASE("a steep span in US units, its low point outside it and the near support pulled up") {
    auto r = run({"catenary", "--span", "300m", "--rise", "40m", "--tension", "28kN", "--conductor",
                  "Drake", "--us"});
    CHECK(r.out.starts_with("984.25 ft span, rising 131.23 ft, ACSR Drake at 1.094 lb/ft\n"));
    CHECK(has(r.out, "low point 271.89 ft beyond the near support, outside the span\n"));
    CHECK(has(r.out, "tension 6302 lb at the near support, 6445 lb at the far\n"));
    CHECK(has(r.out, "uplift: the near support holds the conductor down by 298 lb\n"));
    auto down = run({"catenary", "--span", "300m", "--rise", "-40m", "--tension", "28kN",
                     "--conductor", "Drake"});
    CHECK(down.out.starts_with("300.00 m span, falling 40.00 m"));
    CHECK(has(down.out, "beyond the far support"));
    CHECK(has(down.out, "uplift: the far support holds the conductor down by"));
}

TEST_CASE("the tension for a sag, of a conductor given by its weight") {
    auto r =
        run({"catenary", "--span", "1000ft", "--sag", "30ft", "--weight", "1.094lb/ft", "--us"});
    CHECK(r.status == sw::cli::ok);
    CHECK(
        r.out.starts_with("1000.00 ft span, level, a conductor of 1.094 lb/ft\n"
                          "horizontal tension 4564 lb, catenary constant 4171.66 ft\n"
                          "sag 30.00 ft at 500.00 ft"));
    CHECK_FALSE(has(r.out, "uplift"));
}

TEST_CASE("a span asked for wrongly") {
    auto none = run({"catenary", "--tension", "28kN", "--conductor", "Drake"});
    CHECK(none.status == sw::cli::usage);
    CHECK(none.err.starts_with("spanwright catenary: give the --span\n"));
    CHECK(
        run({"catenary", "--span", "300", "--conductor", "Drake"})
            .err.starts_with("spanwright catenary: give the --tension or the --sag, one of them"));
    CHECK(run({"catenary", "--span", "300", "--sag", "6", "--tension", "2kN", "--weight", "16"})
              .status == sw::cli::usage);
    CHECK(run({"catenary", "--span", "300", "--sag", "6"})
              .err.starts_with("spanwright catenary: give the --conductor or its --weight"));
    CHECK(run({"catenary", "--span", "300", "--sag", "6", "--weight", "16", "--conductor", "Drake"})
              .status == sw::cli::usage);
    CHECK(run({"catenary", "--span", "long", "--sag", "6", "--weight", "16"})
              .err.starts_with("spanwright catenary: --span: \"long\" is not a length"));
    auto ostrich = run({"catenary", "--span", "300", "--sag", "6", "--conductor", "Ostrich"});
    CHECK(ostrich.status == sw::cli::failed);
    CHECK(ostrich.err.starts_with("spanwright catenary: no conductor called Ostrich"));
    auto slack = run({"catenary", "--span", "300", "--tension", "0", "--weight", "16"});
    CHECK(slack.status == sw::cli::failed);
    CHECK(slack.err ==
          "spanwright catenary: a conductor needs a horizontal tension greater than nothing\n");
}

TEST_CASE("any command takes US units and the overview says so") {
    CHECK(has(run({"help"}).out, "Any command given --us shows\nits quantities in US customary"));
    CHECK(run({"districts", "--us"}).status == sw::cli::ok);
}

TEST_CASE("one span as JSON") {
    auto r = run({"catenary", "--span", "300m", "--rise", "40m", "--tension", "28kN", "--conductor",
                  "Drake", "--json"});
    CHECK(r.status == sw::cli::ok);
    CHECK(has(r.out, "  \"kind\": \"catenary\",\n  \"span_m\": 300.0,\n  \"rise_m\": 40.0,\n"));
    CHECK(has(r.out, "  \"horizontal_n\": 28000.0,\n"));
    CHECK(has(r.out, "  \"near_lift_n\": -"));
}
