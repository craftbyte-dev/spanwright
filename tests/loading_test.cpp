#include "spanwright/loading.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"
#include "spanwright/units.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

TEST_CASE("a Drake in the heavy district carries its ice, the wind and the constant") {
    const sw::Conductor& d = sw::find_conductor("Drake");
    const sw::Weather& heavy = sw::district("heavy");
    CHECK_THAT(heavy.ice, WithinAbs(0.0127, 1e-12));
    CHECK_THAT(heavy.temperature, WithinAbs(-17.7778, 1e-4));
    CHECK_THAT(sw::ice_weight(d, heavy), WithinRel(14.589, 1e-4));
    sw::Load l = sw::load(d, heavy);
    CHECK_THAT(l.vertical, WithinRel(30.554, 1e-4));
    CHECK_THAT(l.horizontal, WithinRel(10.254, 1e-4));
    // about 2.51 lb/ft, as the NESC heavy loading of a Drake is usually quoted
    CHECK_THAT(l.resultant, WithinRel(36.607, 1e-4));
    CHECK_THAT(sw::units::express(l.resultant, "lb/ft", sw::units::Kind::load),
               WithinAbs(2.508, 1e-3));
}

TEST_CASE("the light district has no ice and the strongest wind") {
    const sw::Conductor& d = sw::find_conductor("Drake");
    sw::Load l = sw::load(d, sw::district("Light"));
    CHECK_THAT(l.vertical, WithinRel(d.weight(), 1e-12));
    CHECK_THAT(l.horizontal, WithinRel(430.92 * 0.02814, 1e-4));
    CHECK_THAT(l.resultant, WithinRel(std::hypot(d.weight(), l.horizontal) + 0.7297, 1e-4));
    CHECK(sw::districts().size() == 3);
    CHECK(sw::district("medium").ice < sw::district("heavy").ice);
}

TEST_CASE("still bare weather is the conductor's weight alone, hanging straight down") {
    const sw::Conductor& h = sw::find_conductor("Hawk");
    sw::Weather calm;
    calm.name = "calm";
    sw::Load l = sw::load(h, calm);
    CHECK_THAT(l.resultant, WithinRel(h.weight(), 1e-12));
    CHECK_THAT(l.swing(), WithinAbs(0, 1e-15));
}

TEST_CASE("the wind swings the conductor out by the ratio of the loads") {
    const sw::Conductor& h = sw::find_conductor("Hawk");
    sw::Weather w;
    w.wind = h.weight() / h.diameter;
    CHECK_THAT(sw::load(h, w).swing(), WithinAbs(sw::units::pi / 4, 1e-12));
}

TEST_CASE("a wind's pressure goes as its speed squared") {
    CHECK_THAT(sw::wind_pressure(0), WithinAbs(0, 1e-15));
    CHECK_THAT(sw::wind_pressure(10), WithinAbs(61.25, 1e-12));
    // the NESC's 0.00256 V^2 psf with V in miles an hour
    double v = sw::units::parse("40 mph", sw::units::Kind::speed);
    CHECK_THAT(sw::wind_pressure(v, 1.2250, 1.0),
               WithinRel(sw::units::parse("4.096 psf", sw::units::Kind::pressure), 2e-3));
    CHECK_THAT(sw::wind_pressure(20, 1.1, 1.2), WithinAbs(264, 1e-9));
    CHECK_THROWS_AS(sw::wind_pressure(-1), sw::DesignError);
    CHECK_THROWS_AS(sw::wind_pressure(NAN), sw::DesignError);
    CHECK_THROWS_AS(sw::wind_pressure(10, 0), sw::DesignError);
    CHECK_THROWS_AS(sw::wind_pressure(10, 1.2, 5), sw::DesignError);
}

TEST_CASE("weather that cannot be is refused by its name") {
    sw::Weather w;
    w.name = "storm";
    CHECK_NOTHROW(w.check());
    for (auto change :
         {+[](sw::Weather& x) { x.temperature = -120; }, +[](sw::Weather& x) { x.ice = -0.001; },
          +[](sw::Weather& x) { x.wind = NAN; }, +[](sw::Weather& x) { x.constant = -1; },
          +[](sw::Weather& x) { x.ice_density = 2000; }}) {
        sw::Weather bad = w;
        change(bad);
        try {
            bad.check();
            FAIL("refused");
        } catch (const sw::DesignError& e) {
            CHECK(std::string(e.what()).rfind("storm: ", 0) == 0);
        }
    }
    try {
        sw::district("extreme");
        FAIL("no such district");
    } catch (const sw::InputError& e) {
        CHECK(std::string(e.what()) ==
              "no loading district extreme; there are heavy, medium and light");
    }
}

TEST_CASE("a bundle carries the ice, wind and constant on every subconductor") {
    const sw::Conductor& d = sw::find_conductor("Drake");
    sw::Conductor quad = sw::bundle(d, 4, 0.457);
    const sw::Weather& heavy = sw::district("heavy");
    sw::Load one = sw::load(d, heavy);
    sw::Load four = sw::load(quad, heavy);
    CHECK_THAT(four.vertical, WithinRel(4 * one.vertical, 1e-12));
    CHECK_THAT(four.horizontal, WithinRel(4 * one.horizontal, 1e-12));
    CHECK_THAT(four.resultant, WithinRel(4 * one.resultant, 1e-12));
}
