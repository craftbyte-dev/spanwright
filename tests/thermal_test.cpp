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

// The example's sun: 30 degrees north on the tenth of June at eleven, the line running east and
// west under a clear sky. The standard gives the sun at 74.88 degrees and an azimuth of 114.1,
// rays at 76.2 degrees to the conductor, 1027 W/m2 and 22.44 W/m taken in.
TEST_CASE("the sun of the example") {
    th::Sun sun;
    th::SunPosition p = th::position(sun);
    double degree = sw::units::pi / 180;
    CHECK_THAT(p.altitude / degree, WithinAbs(74.8912, 1e-4));
    CHECK_THAT(p.azimuth / degree, WithinAbs(113.9521, 1e-4));
    CHECK_THAT(p.incidence / degree, WithinAbs(76.2193, 1e-4));
    CHECK_THAT(th::solar_flux(sun, 0), WithinRel(1027.2725, 1e-6));
    double q = th::solar(drake(), {0.8, 0.8}, sun, 0);
    CHECK_THAT(q, WithinRel(22.46027, 1e-6));
    CHECK_THAT(q, WithinRel(22.44, 2e-3));
}

TEST_CASE("the sun is strongest at noon, high up, and gone at night") {
    th::Sun sun;
    sun.hour = 12;
    double noon = th::solar_flux(sun, 0);
    sun.hour = 9;
    CHECK(th::solar_flux(sun, 0) < noon);
    sun.hour = 12;
    CHECK(th::solar_flux(sun, 2000) > noon);
    sun.hour = 23;
    CHECK(th::solar_flux(sun, 0) == 0);
    CHECK(th::solar(drake(), {}, sun, 0) == 0);
    sun.hour = 12;
    sun.clear = false;
    CHECK(th::solar_flux(sun, 0) < noon);
}

TEST_CASE("the sun's azimuth swings through every quadrant of the day") {
    th::Sun sun;
    double degree = sw::units::pi / 180;
    sun.day = 355;
    sun.latitude = 45 * degree;
    sun.hour = 9;
    double morning = th::position(sun).azimuth / degree;
    sun.hour = 15;
    double afternoon = th::position(sun).azimuth / degree;
    // in a northern winter the sun is east of south in the morning and west of it after
    CHECK(morning > 90);
    CHECK(morning < 180);
    CHECK(afternoon > 180);
    CHECK(afternoon < 270);
    CHECK_THAT(morning + afternoon, WithinAbs(360, 1e-9));
    // and in a southern summer, high in the north at noon
    sun.latitude = -10 * degree;
    sun.day = 172;
    sun.hour = 11;
    double south = th::position(sun).azimuth / degree;
    CHECK((south < 90 || south > 270));
}

TEST_CASE("a line square to the sun takes in more than one running toward it") {
    th::Sun sun;
    sun.hour = 12;
    th::Sun along = sun;
    along.azimuth = 0;
    sun.azimuth = sw::units::pi / 2;
    CHECK(th::solar(drake(), {}, sun, 0) > th::solar(drake(), {}, along, 0));
}

TEST_CASE("a sun that cannot be is refused") {
    th::Sun sun;
    sun.day = 0;
    CHECK_THROWS_AS(th::position(sun), sw::DesignError);
    sun = th::Sun{};
    sun.hour = 25;
    CHECK_THROWS_AS(th::solar_flux(sun, 0), sw::DesignError);
    sun = th::Sun{};
    sun.latitude = 2;
    CHECK_THROWS_AS(th::position(sun), sw::DesignError);
    CHECK_THROWS_AS(th::solar(drake(), {0.5, 0}, th::Sun{}, 0), sw::DesignError);
}

TEST_CASE("the example's Drake carries 1025 A at 100 C") {
    th::Conditions k{example_air(), {0.8, 0.8}, th::Sun{}};
    th::HeatBalance b = th::balance(drake(), k, 100);
    CHECK_THAT(b.net(), WithinRel(82.08310 + 39.10545 - 22.46027, 1e-6));
    CHECK_THAT(drake().resistance(100), WithinRel(9.3905e-5, 1e-9));
    double amps = th::rating(drake(), k, 100);
    CHECK_THAT(amps, WithinRel(1025.360, 1e-6));
    CHECK_THAT(amps, WithinAbs(1025, 1));
}

TEST_CASE("the temperature a current runs it at is the rating's inverse") {
    th::Conditions k{example_air(), {0.8, 0.8}, th::Sun{}};
    for (double t : {60.0, 75.0, 100.0, 150.0, 200.0}) {
        INFO(t);
        CHECK_THAT(th::temperature(drake(), k, th::rating(drake(), k, t)), WithinAbs(t, 1e-6));
    }
    // with no current the sun alone warms it above the air, so no rating is below that
    double idle = th::temperature(drake(), k, 0);
    CHECK_THAT(idle, WithinAbs(51.875, 1e-3));
    CHECK_THROWS_WITH(
        th::rating(drake(), k, 50),
        "the sun alone holds the conductor above 50 C: it can carry no current there");
    k.sun.reset();
    CHECK_THAT(th::temperature(drake(), k, 0), WithinAbs(40, 1e-6));
}

TEST_CASE("more wind carries more current, a hotter day less") {
    th::Conditions k{example_air(), {}, std::nullopt};
    double base = th::rating(drake(), k, 75);
    k.air.wind = 2;
    CHECK(th::rating(drake(), k, 75) > base);
    k.air.wind = 0.61;
    k.air.temperature = 30;
    CHECK(th::rating(drake(), k, 75) > base);
    CHECK(th::rating(sw::find_conductor("Hawk"), {example_air(), {}, std::nullopt}, 75) < base);
}

TEST_CASE("a rating the sun has already spent, or a current past melting, is refused") {
    th::Conditions k{example_air(), {0.9, 0.9}, th::Sun{}};
    k.sun->hour = 12;
    k.air.wind = 0;
    CHECK_THROWS_AS(th::rating(drake(), k, 41), sw::DesignError);
    CHECK_THROWS_AS(th::temperature(drake(), k, 20000), sw::DesignError);
    CHECK_THROWS_AS(th::temperature(drake(), k, -5), sw::DesignError);
}

TEST_CASE("a Drake's heat capacity is its aluminium's and its steel's") {
    const sw::Conductor& d = drake();
    double steel = 65.67e-6 * 7780;
    CHECK_THAT(d.heat_capacity(20), WithinRel((1.628 - steel) * 897 + steel * 481, 1e-12));
    CHECK(d.heat_capacity(100) > d.heat_capacity(20));
    // an all aluminium conductor is aluminium through
    const sw::Conductor& a = sw::find_conductor("Arbutus");
    CHECK_THAT(a.heat_capacity(20), WithinRel(a.mass * 897, 1e-12));
}

TEST_CASE("after a step in current the conductor warms toward its new steady temperature") {
    th::Conditions k{example_air(), {0.8, 0.8}, th::Sun{}};
    auto path = th::transient(drake(), k, 600, 1025.36, 3 * 3600, 30);
    REQUIRE(path.size() == 361);
    CHECK_THAT(path.front().temperature, WithinAbs(th::temperature(drake(), k, 600), 1e-9));
    for (std::size_t i = 1; i < path.size(); ++i) {
        CHECK(path[i].temperature > path[i - 1].temperature);
        CHECK(path[i].temperature < 100);
    }
    // three hours is many time constants, so it has all but arrived
    CHECK_THAT(path.back().temperature, WithinAbs(100, 0.05));
    CHECK_THAT(path.back().time, WithinAbs(3 * 3600, 1e-9));
    // and stepping down it cools back to where it started
    double cooled = th::after(drake(), k, 1025.36, 600, 3 * 3600);
    CHECK_THAT(cooled, WithinAbs(path.front().temperature, 0.05));
}

TEST_CASE("the step's length does not change the answer") {
    th::Conditions k{example_air(), {}, std::nullopt};
    double coarse = th::transient(drake(), k, 400, 1400, 900, 60).back().temperature;
    double fine = th::transient(drake(), k, 400, 1400, 900, 1).back().temperature;
    CHECK_THAT(coarse, WithinAbs(fine, 1e-3));
    CHECK_THAT(th::after(drake(), k, 400, 1400, 900), WithinAbs(fine, 1e-3));
}

TEST_CASE("a short emergency carries more than the steady rating, and reaches its limit") {
    th::Conditions k{example_air(), {0.8, 0.8}, th::Sun{}};
    double steady = th::rating(drake(), k, 100);
    double fifteen = th::emergency(drake(), k, 600, 100, 900);
    double hour = th::emergency(drake(), k, 600, 100, 3600);
    CHECK(fifteen > hour);
    CHECK(hour > steady);
    CHECK_THAT(th::after(drake(), k, 600, fifteen, 900), WithinAbs(100, 0.01));
    CHECK_THROWS_AS(th::emergency(drake(), k, 1100, 100, 900), sw::DesignError);
}

TEST_CASE("a transient that cannot be run is refused") {
    th::Conditions k{example_air(), {}, std::nullopt};
    CHECK_THROWS_AS(th::transient(drake(), k, 0, 500, 0), sw::DesignError);
    CHECK_THROWS_AS(th::transient(drake(), k, 0, 500, 60, 0), sw::DesignError);
    CHECK_THROWS_AS(th::transient(drake(), k, 0, -5, 60), sw::DesignError);
    CHECK_THROWS_AS(th::transient(drake(), k, 0, 20000, 3600), sw::DesignError);
}

TEST_CASE("a bundle carries its subconductors' currents, each at the same temperature") {
    th::Conditions k{example_air(), {0.8, 0.8}, th::Sun{}};
    sw::Conductor twin = sw::bundle(drake(), 2, 0.457);
    CHECK_THAT(th::rating(twin, k, 100), WithinRel(2 * th::rating(drake(), k, 100), 1e-12));
    CHECK_THAT(th::temperature(twin, k, 2 * 900),
               WithinAbs(th::temperature(drake(), k, 900), 1e-6));
    CHECK_THAT(th::after(twin, k, 1200, 2400, 900),
               WithinAbs(th::after(drake(), k, 600, 1200, 900), 1e-6));
}
