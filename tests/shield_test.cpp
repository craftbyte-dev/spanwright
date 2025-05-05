#include "spanwright/shield.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

sw::Line ridge() {
    return sw::read_line(std::string(SPANWRIGHT_EXAMPLES) + "/ridge-crossing.ini");
}

}  // namespace

TEST_CASE("the shield wire is a line of its own above the phase") {
    sw::Line l = ridge();
    REQUIRE(l.shield.has_value());
    CHECK(l.shield->conductor.title() == "steel 3/8 EHS");
    CHECK_THAT(l.shield->ratio, WithinAbs(0.8, 1e-12));
    sw::Line s = sw::shield_line(l);
    CHECK(s.conductor.title() == "steel 3/8 EHS");
    CHECK_THAT(s.stringing.horizontal, WithinAbs(9000, 1e-9));
    CHECK(s.limits.empty());
    for (std::size_t j = 0; j < l.structures.size(); ++j) {
        CHECK_THAT(s.structures[j].attachment(), WithinAbs(l.structures[j].attachment() + 3, 1e-9));
    }
    // the spans keep their lengths and rises, the attachments raised alike
    for (std::size_t i = 0; i < l.spans.size(); ++i) {
        CHECK_THAT(s.spans[i].rise, WithinAbs(l.spans[i].rise, 1e-9));
    }
}

TEST_CASE("a well strung shield sags less than the phase and stays above it") {
    auto spans = sw::coordinate(ridge());
    REQUIRE(spans.size() == 4);
    for (const sw::ShieldSpan& s : spans) {
        CHECK(s.ratio() < 0.8);
        CHECK(s.separation > 3);
        CHECK_FALSE(s.closest.empty());
    }
    CHECK_THAT(spans[1].ratio(), WithinAbs(0.72, 0.005));
}

TEST_CASE("a slack shield sags past its ratio and comes down toward the phase") {
    sw::Line l = ridge();
    l.shield->horizontal = 5000;
    auto spans = sw::coordinate(l);
    for (const sw::ShieldSpan& s : spans) {
        CHECK(s.ratio() > 1);
        CHECK(s.separation < 3);
    }
}

TEST_CASE("a shield in a case heated by current sits at the air, not at the phase's heat") {
    sw::Line l = ridge();
    sw::Weather hot;
    hot.name = "peak";
    hot.current = 600;
    hot.temperature = 85;
    l.weather.push_back(hot);
    sw::Line s = sw::shield_line(l);
    CHECK_THAT(s.weather.back().temperature, WithinAbs(l.rating.air.temperature, 1e-12));
    CHECK(s.weather.back().current == 0);
}

TEST_CASE("a line with no shield, or no structures, has none to coordinate") {
    sw::Line l = ridge();
    l.shield.reset();
    CHECK_THROWS_AS(sw::coordinate(l), sw::DesignError);
    sw::Line bare = sw::parse_line(
        "[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n"
        "[shield]\nconductor = 3/8 EHS\nabove = 3\ntension = 9 kN\n");
    CHECK_THROWS_AS(sw::shield_line(bare), sw::DesignError);
}
