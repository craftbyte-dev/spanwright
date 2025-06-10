#include "spanwright/structures.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"
#include "spanwright/units.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

sw::Line ridge() {
    return sw::read_line(std::string(SPANWRIGHT_EXAMPLES) + "/ridge-crossing.ini");
}

/// A line of three level spans on flat ground, and one whose middle structure sits in a hollow.
sw::Line flat(double hollow) {
    std::string text =
        "[line]\nconductor = Drake\n[stringing]\ntension = 28 kN\n"
        "[weather cold]\ntemperature = -30 C\n"
        "[weather heavy]\ndistrict = heavy\n";
    const double at[] = {0, 300, 600, 900};
    for (int i = 0; i < 4; ++i) {
        text += "[structure " + std::to_string(i + 1) + "]\nchainage = " + std::to_string(at[i]) +
                "\nground = " + std::to_string(i == 2 ? 200 - hollow : 200.0) + "\nheight = 20\n";
        if (i == 0 || i == 3) {
            text += "hold = dead end\n";
        }
    }
    return sw::parse_line(text);
}

}  // namespace

TEST_CASE("level spans put half of each span's weight on the structures between them") {
    sw::Line l = flat(0);
    sw::SagTension st = sw::sag_tension(l);
    const sw::Case& cold = st.find("cold");
    auto s = sw::supports(l, cold, sw::Stage::final);
    REQUIRE(s.size() == 4);
    CHECK_THAT(s[0].wind_span, WithinAbs(150, 1e-9));
    CHECK_THAT(s[1].wind_span, WithinAbs(300, 1e-9));
    for (std::size_t j = 0; j < 4; ++j) {
        INFO(j);
        // a level span's conductor is a little longer than the span, so a little more weight
        double length = j == 0 || j == 3 ? 150 : 300;
        CHECK(s[j].weight_span > length);
        CHECK_THAT(s[j].weight_span, WithinRel(length, 1e-3));
        CHECK_FALSE(s[j].uplift());
        CHECK(s[j].transverse == 0);
    }
}

TEST_CASE("the structures hold up the conductor's whole weight between them") {
    sw::Line l = ridge();
    sw::SagTension st = sw::sag_tension(l);
    for (const sw::Case& c : st.cases) {
        auto s = sw::supports(l, c, sw::Stage::final);
        double held = 0;
        for (const sw::Support& x : s) {
            held += x.weight_span;
        }
        double length = 0;
        for (std::size_t i = 0; i < l.spans.size(); ++i) {
            length +=
                sw::catenary::Curve(l.spans[i], c.final.horizontal, c.load.resultant).arc_length();
        }
        INFO(c.weather.name);
        CHECK_THAT(held, WithinRel(length, 1e-10));
    }
}

TEST_CASE("the wind's push is its load across the wind span") {
    sw::Line l = flat(0);
    sw::SagTension st = sw::sag_tension(l);
    const sw::Case& heavy = st.find("heavy");
    auto s = sw::supports(l, heavy, sw::Stage::initial);
    CHECK_THAT(s[1].transverse, WithinRel(heavy.load.horizontal * 300, 1e-12));
    CHECK_THAT(s[1].vertical, WithinRel(s[1].weight_span * heavy.load.vertical, 1e-12));
}

TEST_CASE("a structure in a hollow is pulled up when the conductor is cold") {
    sw::Line l = flat(40);
    sw::SagTension st = sw::sag_tension(l);
    auto cold = sw::supports(l, st.find("cold"), sw::Stage::final);
    CHECK(cold[2].uplift());
    CHECK(cold[2].weight_span < 0);
    // its neighbours carry the weight it does not
    CHECK(cold[1].weight_span > 300);
    CHECK(cold[3].weight_span > 150);
    // the heavy ice pulls it down less badly, or not at all
    auto heavy = sw::supports(l, st.find("heavy"), sw::Stage::final);
    CHECK(heavy[2].weight_span > cold[2].weight_span);
}

TEST_CASE("supports need structures") {
    sw::Line bare =
        sw::parse_line("[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n");
    sw::SagTension st = sw::sag_tension(bare);
    CHECK_THROWS_AS(sw::supports(bare, st.cases[0], sw::Stage::final), sw::DesignError);
}

TEST_CASE("an insulator swings by the push across the line over the pull down") {
    CHECK_THAT(sw::insulator_swing(1000, 800, 400), WithinAbs(std::atan(1.0), 1e-12));
    CHECK_THAT(sw::insulator_swing(-1000, 800, 400), WithinAbs(std::atan(1.0), 1e-12));
    CHECK(sw::insulator_swing(0, 800, 400) == 0);
    CHECK_THAT(sw::insulator_swing(100, -500, 400), WithinAbs(sw::units::pi / 2, 1e-12));
}

TEST_CASE("a turn in the line pulls its structure inward by twice the tension's share") {
    sw::Line l = flat(0);
    l.structures[1].angle = 10 * sw::units::pi / 180;
    sw::SagTension st = sw::sag_tension(l);
    const sw::Case& cold = st.find("cold");
    auto s = sw::supports(l, cold, sw::Stage::final);
    double pull = 2 * cold.final.horizontal * std::sin(5 * sw::units::pi / 180);
    CHECK_THAT(s[1].transverse, WithinRel(pull, 1e-12));
    CHECK(s[1].swing > 0);
    CHECK(s[2].swing == 0);
    // dead ends hold the conductor and do not swing
    CHECK(s[0].swing == 0);
}

TEST_CASE("factored loads: the weight and the wind across, and a dead end's pull along") {
    sw::Line l = flat(0);
    l.structures[1].angle = 6 * sw::units::pi / 180;
    sw::SagTension st = sw::sag_tension(l);
    const sw::Case& heavy = st.find("heavy");
    auto s = sw::supports(l, heavy, sw::Stage::final);
    sw::LoadFactors f;
    auto loads = sw::structure_loads(l, heavy, f);
    REQUIRE(loads.size() == 4);
    double h = heavy.final.horizontal;
    CHECK_THAT(loads[1].vertical, WithinRel(1.5 * (s[1].vertical + 200), 1e-12));
    CHECK_THAT(loads[1].transverse, WithinRel(2.5 * heavy.load.horizontal * 300 +
                                                  1.65 * 2 * h * std::sin(3 * sw::units::pi / 180),
                                              1e-12));
    CHECK(loads[1].longitudinal == 0);
    CHECK_THAT(loads[0].longitudinal, WithinRel(1.65 * h, 1e-12));
    CHECK_THAT(loads[3].longitudinal, WithinRel(1.65 * h, 1e-12));
    // factors of one are the loads as they are
    auto plain = sw::structure_loads(l, heavy, {1, 1, 1});
    CHECK_THAT(plain[2].transverse, WithinRel(heavy.load.horizontal * 300, 1e-12));
    CHECK_THROWS_AS(sw::structure_loads(l, heavy, {0, 1, 1}), sw::DesignError);
}
