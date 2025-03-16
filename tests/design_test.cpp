#include "spanwright/design.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"
#include "spanwright/sagtension.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

std::string marsh(const std::string& limits, const std::string& tension = "") {
    return "[line]\nconductor = Hawk\nspans = 182, 215, 240, 198, 226, 251 m\n"
           "[stringing]\ntemperature = 60 F\n" +
           tension + "[limits]\n" + limits +
           "[weather heavy]\ndistrict = heavy\n[weather cold]\ntemperature = -20 F\n";
}

}  // namespace

TEST_CASE("the least of what the limits allow governs, and meets its limit exactly") {
    sw::Line line = sw::parse_line(marsh("heavy = 50%\ncold = 33.3%\nstrung = 20%\n"));
    sw::Design d = sw::design(line);
    REQUIRE(d.allowances.size() == 3);
    CHECK(d.governing == 2);
    CHECK(d.allowances[2].limit.weather == "strung");
    CHECK_THAT(d.allowances[0].allowed, WithinRel(0.5 * 86700, 1e-12));
    CHECK_THAT(d.stringing(), WithinAbs(17300, 10));
    sw::Line final = sw::parse_line(marsh("heavy = 50%\nstrung final = 16%\n"));
    sw::Design f = sw::design(final);
    CHECK(f.allowances[1].limit.final);
    CHECK(f.governing == 1);
    sw::SagTension fst = sw::sag_tension(final);
    CHECK_THAT(fst.cases[0].final.greatest, WithinRel(0.16 * 86700, 1e-9));
    for (const sw::Allowance& a : d.allowances) {
        CHECK(a.stringing >= d.stringing());
    }
    // strung at what governs, the governing case reaches its limit and the others stay under
    sw::SagTension st = sw::sag_tension(line);
    CHECK_THAT(st.cases[0].initial.horizontal, WithinRel(d.stringing(), 1e-12));
    CHECK_THAT(st.cases[0].initial.greatest, WithinRel(0.2 * 86700, 1e-9));
    CHECK(st.cases[1].initial.greatest < 0.5 * 86700);
    CHECK(st.cases[2].initial.greatest < 0.333 * 86700);
}

TEST_CASE("each limit's own stringing brings its case to the limit") {
    sw::Line line = sw::parse_line(marsh("heavy = 50%\ncold = 30 kN\n"));
    sw::Design d = sw::design(line);
    CHECK_THAT(d.allowances[1].allowed, WithinAbs(30000, 1e-9));
    for (std::size_t i = 0; i < d.allowances.size(); ++i) {
        sw::Line at = line;
        at.stringing.horizontal = d.allowances[i].stringing;
        sw::SagTension st = sw::sag_tension(at);
        INFO(d.allowances[i].limit.weather);
        CHECK_THAT(st.cases[i + 1].initial.greatest, WithinRel(d.allowances[i].allowed, 1e-9));
    }
}

TEST_CASE("a tension the file gives is used, and the limits are only checked against it") {
    sw::Line line = sw::parse_line(marsh("heavy = 50%\n", "tension = 15 kN\n"));
    CHECK_THAT(sw::stringing_tension(line), WithinAbs(15000, 1e-9));
    CHECK(sw::design(line).stringing() > 15000);
}

TEST_CASE("limits that cannot be met, or none at all") {
    sw::Line low = sw::parse_line(marsh("heavy = 5%\n"));
    CHECK_THROWS_WITH(sw::design(low),
                      "heavy: a limit of 5% is less than the conductor puts on its supports "
                      "strung as slack as a catenary constant of one span");
    sw::Line none =
        sw::parse_line("[line]\nconductor = Hawk\nspans = 200\n[stringing]\ntension = 15 kN\n");
    CHECK_THROWS_AS(sw::design(none), sw::DesignError);
}

TEST_CASE("limits are read with the cases they name") {
    auto message = [](const std::string& text) {
        try {
            sw::parse_line(text);
        } catch (const sw::InputError& e) {
            return std::string(e.what());
        }
        return std::string();
    };
    CHECK(message(marsh("blizzard = 50%\n")) ==
          "line 7: limits: no weather case blizzard; there are heavy, cold");
    CHECK(message(marsh("heavy = 150%\n")) ==
          "line 7: heavy: a share of the rated strength above 0% and under 100%");
    CHECK(message(marsh("heavy = half%\n")) ==
          "line 7: heavy: a share of the rated strength above 0% and under 100%");
    CHECK(message(marsh("heavy = 0 kN\n")) ==
          "line 7: heavy: a limit is a tension greater than nothing");
    CHECK(message(marsh("heavy = 2 m\n")) == "line 7: heavy: \"2 m\" is not a force");
    CHECK(message(marsh("")) == "line 6: [limits] names no limit");
}
