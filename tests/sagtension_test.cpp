#include "spanwright/sagtension.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

sw::Line kettle() {
    return sw::parse_line(
        "[line]\nconductor = Drake\nspans = 250, 300, 400\n"
        "[stringing]\ntemperature = 15 C\ntension = 28 kN\n"
        "[weather heavy]\ndistrict = heavy\n"
        "[weather hot]\ntemperature = 75 C\n"
        "[weather cold]\ntemperature = -30 C\n");
}

}  // namespace

TEST_CASE("the strung state comes first and gives its own tension back") {
    sw::SagTension st = sw::sag_tension(kettle());
    REQUIRE(st.cases.size() == 4);
    const sw::Case& strung = st.cases[0];
    CHECK(strung.weather.name == "strung");
    CHECK_THAT(strung.horizontal, WithinRel(28000, 1e-10));
    CHECK_THAT(strung.load.resultant, WithinRel(sw::find_conductor("Drake").weight(), 1e-12));
    CHECK_THAT(st.section.ruling(), WithinAbs(335.0177, 1e-4));
}

TEST_CASE("each case changes state on the ruling span and hangs every span at its tension") {
    sw::SagTension st = sw::sag_tension(kettle());
    const sw::Conductor& drake = st.strung.conductor();
    for (const sw::Case& c : st.cases) {
        INFO(c.weather.name);
        REQUIRE(c.sags.size() == 3);
        CHECK(c.sags[0] < c.sags[1]);
        CHECK(c.sags[1] < c.sags[2]);
        CHECK(c.ruling_sag > c.sags[1]);
        CHECK(c.ruling_sag < c.sags[2]);
        CHECK(c.greatest > c.horizontal);
        CHECK_THAT(st.strung.horizontal(c.load.resultant, c.weather.temperature),
                   WithinRel(c.horizontal, 1e-12));
        // the greatest tension is at the supports of the longest span, level here
        sw::catenary::Curve longest({400, 0}, c.horizontal, c.load.resultant);
        CHECK_THAT(c.greatest, WithinRel(longest.near_tension(), 1e-12));
        CHECK_THAT(c.share(drake), WithinRel(c.greatest / 140100, 1e-12));
    }
    const auto& heavy = st.cases[1];
    const auto& hot = st.cases[2];
    const auto& cold = st.cases[3];
    CHECK(heavy.horizontal > cold.horizontal);
    CHECK(cold.horizontal > st.cases[0].horizontal);
    CHECK(hot.horizontal < st.cases[0].horizontal);
    CHECK(hot.ruling_sag > st.cases[0].ruling_sag);
}

TEST_CASE("a weather case that cannot be is refused as it is worked") {
    sw::SagTension st = sw::sag_tension(kettle());
    sw::Weather bad;
    bad.name = "bad";
    bad.ice = -1;
    CHECK_THROWS_AS(sw::work_case(st.section, st.strung, bad), sw::DesignError);
}
