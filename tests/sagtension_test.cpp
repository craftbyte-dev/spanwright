#include "spanwright/sagtension.hpp"

#include <cmath>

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
    CHECK(&st.find("strung") == &strung);
    CHECK_THAT(strung.initial.horizontal, WithinRel(28000, 1e-10));
    CHECK_THAT(strung.load.resultant, WithinRel(sw::find_conductor("Drake").weight(), 1e-12));
    CHECK_THAT(st.section.ruling(), WithinAbs(335.0177, 1e-4));
    CHECK(st.initial.stage() == sw::Stage::initial);
    CHECK(st.final.stage() == sw::Stage::final);
    CHECK_THROWS_WITH(st.find("blizzard"), "no weather case blizzard");
}

TEST_CASE("each case changes state on the ruling span and hangs every span at its tension") {
    sw::SagTension st = sw::sag_tension(kettle());
    for (const sw::Case& c : st.cases) {
        for (const sw::Hang* h : {&c.initial, &c.final}) {
            INFO(c.weather.name);
            REQUIRE(h->sags.size() == 3);
            CHECK(h->sags[0] < h->sags[1]);
            CHECK(h->sags[1] < h->sags[2]);
            CHECK(h->ruling_sag > h->sags[1]);
            CHECK(h->ruling_sag < h->sags[2]);
            CHECK(h->greatest > h->horizontal);
            CHECK(h->average > h->horizontal);
            CHECK(h->average < h->greatest);
            // the greatest tension is at the supports of the longest span, level here
            sw::catenary::Curve longest({400, 0}, h->horizontal, c.load.resultant);
            CHECK_THAT(h->greatest, WithinRel(longest.near_tension(), 1e-12));
        }
        CHECK_THAT(st.initial.horizontal(c.load.resultant, c.weather.temperature),
                   WithinRel(c.initial.horizontal, 1e-12));
        CHECK_THAT(st.final.horizontal(c.load.resultant, c.weather.temperature),
                   WithinRel(c.final.horizontal, 1e-12));
    }
    const auto& heavy = st.find("heavy");
    const auto& hot = st.find("hot");
    const auto& cold = st.find("cold");
    CHECK(heavy.initial.horizontal > cold.initial.horizontal);
    CHECK(cold.initial.horizontal > st.cases[0].initial.horizontal);
    CHECK(hot.initial.horizontal < st.cases[0].initial.horizontal);
    CHECK(hot.initial.ruling_sag > st.cases[0].initial.ruling_sag);
}

TEST_CASE("a final conductor is longer, so it hangs slacker and lower in every case") {
    sw::SagTension st = sw::sag_tension(kettle());
    CHECK(st.final.unstressed() > st.initial.unstressed());
    for (const sw::Case& c : st.cases) {
        INFO(c.weather.name);
        CHECK(c.final.horizontal < c.initial.horizontal);
        CHECK(c.final.ruling_sag > c.initial.ruling_sag);
    }
}

TEST_CASE("a conductor is made final by the longer of its creep and its worst load's stretch") {
    const sw::Conductor& d = sw::find_conductor("Drake");
    sw::Strung s(d, {300, 0}, 28000, d.weight(), 15);
    double soft = d.initial_modulus * d.area;
    double stiff = d.modulus * d.area;
    // the stretch at a tension is the gap between the first loading and the final modulus
    double t = 120000;
    CHECK_THAT(s.set_by(t), WithinRel(t / soft - t / stiff, 1e-12));
    // a heavy enough worst load stretches it past where creep would take it
    sw::Strung stretched = s.final(t, 28000);
    CHECK_THAT(stretched.unstressed() / s.unstressed(),
               WithinRel((1 + t / soft) / (1 + t / stiff), 1e-12));
    // and at that tension the final conductor springs back to where the first loading took it
    CHECK_THAT(stretched.stretched(t, 15) * stretched.unstressed(),
               WithinRel(s.stretched(t, 15) * s.unstressed(), 1e-12));
    // a light worst load leaves the creep, which at the everyday tension lengthens it by the creep
    sw::Strung crept = s.final(30000, 28000);
    CHECK_THAT(crept.stretched(28000, 15) * crept.unstressed(),
               WithinRel(s.stretched(28000, 15) * s.unstressed() * (1 + d.creep), 1e-12));
    // either way the final conductor is never shorter than the new one below its worst tension
    for (double tension : {0.0, 10000.0, 28000.0, 29999.0}) {
        CHECK(crept.stretched(tension, 15) * crept.unstressed() >
              s.stretched(tension, 15) * s.unstressed());
    }
    CHECK_THROWS_AS(crept.final(t, 28000), sw::DesignError);
    CHECK_THROWS_AS(s.set_by(-1), sw::DesignError);
    CHECK_THROWS_AS(s.final(t, -1), sw::DesignError);
}

TEST_CASE("a weather case that cannot be is refused as it is worked") {
    sw::Line l = kettle();
    l.weather[0].ice = -1;
    CHECK_THROWS_AS(sw::sag_tension(l), sw::DesignError);
}

TEST_CASE("a conductor creeps on past ten years, ever more slowly") {
    CHECK_THAT(sw::creep_after(0.00045, 10), WithinRel(0.00045, 1e-12));
    CHECK_THAT(sw::creep_after(0.00045, 40), WithinRel(0.00045 * std::pow(4.0, 0.16), 1e-12));
    // the second ten years add less than the first
    double ten = sw::creep_after(0.00045, 10);
    double twenty = sw::creep_after(0.00045, 20);
    CHECK(twenty - ten < ten);
    CHECK(sw::creep_after(0.00045, 1) < ten);
    CHECK_THROWS_AS(sw::creep_after(0.00045, 0), sw::DesignError);
    // a line that has crept for forty years hangs lower than one of ten, new alike
    sw::Line ten_years = kettle();
    sw::Line forty = kettle();
    forty.stringing.creep_years = 40;
    sw::SagTension a = sw::sag_tension(ten_years);
    sw::SagTension b = sw::sag_tension(forty);
    CHECK_THAT(b.cases[0].initial.horizontal, WithinRel(a.cases[0].initial.horizontal, 1e-12));
    CHECK(b.cases[0].final.ruling_sag > a.cases[0].final.ruling_sag);
}
