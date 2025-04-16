#include "spanwright/sagging.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"
#include "spanwright/units.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace sg = sw::sagging;

namespace {

// a Dove, 11.18 N/m, at 19 kN across a level 300 m span
constexpr double weight = 11.18;
const double mass = weight / sw::units::gravity;

}  // namespace

TEST_CASE("a wave returns in the time the conductor's tension gives it") {
    sw::catenary::Curve c({300, 0}, 19000, weight);
    // worked separately by integrating along the catenary
    CHECK_THAT(sg::return_time(c, mass), WithinRel(4.650684, 1e-5));
    // and close to the rule of thumb, the root of 32 D / g
    CHECK_THAT(sg::return_time(c, mass),
               WithinRel(std::sqrt(32 * c.sag() / sw::units::gravity), 1e-3));
    CHECK_THAT(sg::stopwatch(c, mass, 3), WithinRel(3 * sg::return_time(c, mass), 1e-12));
}

TEST_CASE("the stopwatch rule gives the sag back") {
    sw::catenary::Curve c({300, 0}, 19000, weight);
    double t = sg::stopwatch(c, mass, 5);
    CHECK_THAT(sg::sag_from_stopwatch(t, 5), WithinRel(c.sag(), 2e-3));
    // the rule of thumb: three returns in 9.3 s is 3.0 m of sag... in feet, 12.075 (t / n)^2 in
    CHECK_THAT(sg::sag_from_stopwatch(3, 1), WithinAbs(2.7581, 1e-4));
}

TEST_CASE("a slacker conductor returns the wave more slowly") {
    sw::catenary::Curve tight({300, 0}, 25000, weight);
    sw::catenary::Curve slack({300, 0}, 12000, weight);
    CHECK(sg::return_time(slack, mass) > sg::return_time(tight, mass));
}

TEST_CASE("the angle of sight just touches the conductor") {
    sw::catenary::Curve c({300, 20}, 19000, weight);
    for (double below : {0.5, 1.5, 4.0}) {
        sg::Sight s = sg::angle_of_sight(c, below);
        INFO(below);
        // the sight line meets the curve where it touches it, and stays above it elsewhere
        double y = -below + std::tan(s.angle) * s.touches;
        CHECK_THAT(c.height(s.touches), WithinAbs(y, 1e-6));
        for (double x = 1; x < 300; x += 7) {
            CHECK(c.height(x) >= -below + std::tan(s.angle) * x - 1e-6);
        }
    }
    // the lower the instrument, the farther along it touches and the steeper it looks up
    CHECK(sg::angle_of_sight(c, 4).touches > sg::angle_of_sight(c, 1).touches);
    CHECK(sg::angle_of_sight(c, 4).angle > sg::angle_of_sight(c, 1).angle);
    // from the attachment itself the sight runs along the conductor as it leaves
    sg::Sight at = sg::angle_of_sight(c, 0);
    CHECK(at.touches == 0);
    CHECK(at.angle < 0);
}

TEST_CASE("sights and stopwatches that cannot be are refused") {
    sw::catenary::Curve c({300, 0}, 19000, weight);
    CHECK_THROWS_AS(sg::angle_of_sight(c, 30), sw::DesignError);
    CHECK_THROWS_AS(sg::angle_of_sight(c, -1), sw::DesignError);
    CHECK_THROWS_AS(sg::stopwatch(c, mass, 0), sw::DesignError);
    CHECK_THROWS_AS(sg::return_time(c, 0), sw::DesignError);
    CHECK_THROWS_AS(sg::sag_from_stopwatch(0, 3), sw::DesignError);
}
