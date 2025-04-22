#include "spanwright/vibration.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace vb = sw::vibration;
using vb::Terrain;

TEST_CASE("the safe design tension rises as the ground shelters the conductor") {
    CHECK(vb::safe_constant(Terrain::open_flat) == 1000);
    CHECK(vb::safe_constant(Terrain::few_obstacles) == 1125);
    CHECK(vb::safe_constant(Terrain::obstacles) == 1225);
    CHECK(vb::safe_constant(Terrain::sheltered) == 1425);
}

TEST_CASE("a Drake sings at 6.6 hertz in a 1 m/s wind") {
    const sw::Conductor& d = sw::find_conductor("Drake");
    CHECK_THAT(vb::frequency(d, 1), WithinRel(0.185 / 0.02814, 1e-12));
    CHECK_THAT(vb::frequency(d, 7), WithinRel(7 * vb::frequency(d, 1), 1e-12));
    // the wave speed at 25 kN is 123.9 m/s, so the loop at 6.574 Hz is 9.42 m
    CHECK_THAT(vb::loop_length(d, 25000, vb::frequency(d, 1)), WithinRel(9.4241, 1e-4));
}

TEST_CASE("dampers by the span's length, set between the shortest and longest loops") {
    const sw::Conductor& d = sw::find_conductor("Drake");
    CHECK(vb::dampers(d, 25000, 300).count == 1);
    CHECK(vb::dampers(d, 25000, 351).count == 2);
    CHECK(vb::dampers(d, 25000, 701).count == 3);
    vb::Dampers x = vb::dampers(d, 25000, 300);
    double shortest = vb::loop_length(d, 25000, vb::frequency(d, 7));
    double longest = vb::loop_length(d, 25000, vb::frequency(d, 1));
    CHECK_THAT(x.placement, WithinRel(shortest * longest / (shortest + longest), 1e-12));
    CHECK(x.placement > shortest / 2);
    CHECK(x.placement < shortest);
    // a tighter conductor runs its waves faster and wants its damper farther out
    CHECK(vb::dampers(d, 35000, 300).placement > x.placement);
}

TEST_CASE("winds and tensions that cannot be are refused") {
    const sw::Conductor& d = sw::find_conductor("Drake");
    CHECK_THROWS_AS(vb::frequency(d, 0), sw::DesignError);
    CHECK_THROWS_AS(vb::loop_length(d, 0, 5), sw::DesignError);
    CHECK_THROWS_AS(vb::dampers(d, 25000, 300, 5, 2), sw::DesignError);
    CHECK_THROWS_AS(vb::dampers(d, 25000, 0), sw::DesignError);
}
