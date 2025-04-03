#include "spanwright/thermal.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"
#include "spanwright/units.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace th = sw::thermal;

// The worked example of IEEE 738-2012: a Drake at 100 C in air at 40 C, a 0.61 m/s wind square
// across it, emissivity and absorptivity 0.8, at sea level. The standard rounds as it goes and
// gives forced convection of 81.93 and 77.06 W/m and radiation of 39.1 W/m; the figures pinned
// here were worked without rounding.
namespace {

th::Air example_air() {
    return th::Air{40, 0.61, sw::units::pi / 2, 0};
}

const sw::Conductor& drake() {
    return sw::find_conductor("Drake");
}

}  // namespace

TEST_CASE("the air's film at the example's film temperature") {
    th::Film f = th::film(70, 0);
    CHECK_THAT(f.viscosity, WithinRel(2.0427593e-5, 1e-7));
    CHECK_THAT(f.density, WithinRel(1.0287215, 1e-7));
    CHECK_THAT(f.conductivity, WithinRel(0.0294523, 1e-6));
    // thinner air higher up
    CHECK(th::film(70, 1500).density < f.density);
}

TEST_CASE("forced convection of the example, the larger of the two formulas") {
    double q = th::convection(drake(), example_air(), 100);
    CHECK_THAT(q, WithinRel(82.08310, 1e-6));
    CHECK_THAT(q, WithinRel(81.93, 3e-3));
    CHECK_THAT(th::natural_convection(drake(), example_air(), 100), WithinRel(42.41589, 1e-6));
}

TEST_CASE("radiation of the example") {
    double q = th::radiation(drake(), {0.8, 0.8}, example_air(), 100);
    CHECK_THAT(q, WithinRel(39.10545, 1e-6));
}

TEST_CASE("a wind along the conductor cools it less than one across it") {
    CHECK_THAT(th::wind_direction_factor(sw::units::pi / 2), WithinAbs(1.0, 1e-12));
    CHECK_THAT(th::wind_direction_factor(0), WithinAbs(0.388, 1e-12));
    th::Air along = example_air();
    along.angle = 0;
    CHECK(th::convection(drake(), along, 100) < th::convection(drake(), example_air(), 100));
}

TEST_CASE("in still air only natural convection is left") {
    th::Air still = example_air();
    still.wind = 0;
    CHECK_THAT(th::convection(drake(), still, 100),
               WithinRel(th::natural_convection(drake(), still, 100), 1e-12));
}

TEST_CASE("a conductor no warmer than the air loses nothing to it by convection") {
    CHECK(th::convection(drake(), example_air(), 40) == 0);
    CHECK(th::natural_convection(drake(), example_air(), 30) == 0);
    // but radiates less than it takes back
    CHECK(th::radiation(drake(), {}, example_air(), 30) < 0);
}

TEST_CASE("the heat lost rises with the conductor's temperature") {
    double before = 0;
    for (double t = 50; t <= 250; t += 25) {
        double lost = th::convection(drake(), example_air(), t) +
                      th::radiation(drake(), {}, example_air(), t);
        CHECK(lost > before);
        before = lost;
    }
}

TEST_CASE("air and surfaces that cannot be are refused") {
    th::Air air = example_air();
    CHECK_THROWS_AS(th::convection(drake(), air, NAN), sw::DesignError);
    CHECK_THROWS_AS(th::convection(drake(), air, 2000), sw::DesignError);
    air.temperature = 90;
    CHECK_THROWS_AS(th::convection(drake(), air, 100), sw::DesignError);
    air = example_air();
    air.wind = -1;
    CHECK_THROWS_AS(th::convection(drake(), air, 100), sw::DesignError);
    air = example_air();
    air.elevation = 12000;
    CHECK_THROWS_AS(th::natural_convection(drake(), air, 100), sw::DesignError);
    CHECK_THROWS_AS(th::radiation(drake(), {0, 0.5}, example_air(), 100), sw::DesignError);
}
