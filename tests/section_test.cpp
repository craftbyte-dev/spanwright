#include "spanwright/section.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using sw::catenary::Span;

TEST_CASE("the ruling span of level spans is the root of the cubes over the lengths") {
    // 250, 300 and 400 m: (250^3 + 300^3 + 400^3) / 950 = 112.24e3, whose root is 335.02
    CHECK_THAT(sw::ruling_span({{250, 0}, {300, 0}, {400, 0}}), WithinAbs(335.0177, 1e-4));
    CHECK_THAT(sw::ruling_span({{300, 0}}), WithinAbs(300, 1e-12));
    CHECK_THAT(sw::ruling_span({{300, 0}, {300, 0}, {300, 0}}), WithinAbs(300, 1e-12));
}

TEST_CASE("the ruling span leans to the longest span, and lies within the spans") {
    std::vector<Span> spans{{120, 0}, {180, 0}, {460, 0}, {210, 0}};
    double r = sw::ruling_span(spans);
    double mean = (120 + 180 + 460 + 210) / 4.0;
    CHECK(r > mean);
    CHECK(r < 460);
    CHECK(r > 120);
}

TEST_CASE("a steep span counts for less than a level one of the same length") {
    double level = sw::ruling_span({{300, 0}, {500, 0}});
    double steep = sw::ruling_span({{300, 0}, {500, 150}});
    CHECK(steep < level);
    // a single steep span rules at the root of S^5 / C^3, its length by (S / C)^1.5
    Span s{400, 90};
    CHECK_THAT(sw::ruling_span({s}), WithinRel(400 * std::pow(400 / s.chord(), 1.5), 1e-12));
}

TEST_CASE("a section hangs every span at the ruling tension") {
    sw::Section section({{250, 0}, {300, 12}, {400, -8}});
    CHECK_THAT(section.length(), WithinAbs(950, 1e-12));
    CHECK(section.ruling_span().rise == 0);
    auto curves = section.curves(28000, 15.965);
    REQUIRE(curves.size() == 3);
    for (const auto& c : curves) {
        CHECK_THAT(c.horizontal(), WithinAbs(28000, 1e-12));
    }
    CHECK(curves[2].sag() > curves[1].sag());
    CHECK(curves[1].sag() > curves[0].sag());
}

TEST_CASE("sags scale from the ruling span by the square of the lengths") {
    sw::Section section({{250, 0}, {300, 0}, {400, 0}});
    double r = section.ruling();
    double ruling_sag = sw::catenary::Curve(section.ruling_span(), 28000, 15.965).sag();
    auto curves = section.curves(28000, 15.965);
    for (const auto& c : curves) {
        INFO(c.span().length);
        // the scaling is the parabola's, close to the catenary for spans this taut
        CHECK_THAT(sw::scaled_sag(ruling_sag, r, c.span().length), WithinRel(c.sag(), 2e-3));
    }
    CHECK_THAT(sw::scaled_sag(4, 300, 600), WithinAbs(16, 1e-12));
}

TEST_CASE("a section with no spans, or one of nothing, is refused") {
    CHECK_THROWS_AS(sw::Section({}), sw::DesignError);
    try {
        sw::ruling_span({{300, 0}, {0, 0}});
        FAIL("span 2 is of nothing");
    } catch (const sw::DesignError& e) {
        CHECK(std::string(e.what()) == "span 2 needs a length greater than nothing");
    }
    CHECK_THROWS_AS(sw::ruling_span({{300, NAN}}), sw::DesignError);
    CHECK_THROWS_AS(sw::scaled_sag(4, 0, 300), sw::DesignError);
    CHECK_THROWS_AS(sw::scaled_sag(-1, 300, 300), sw::DesignError);
}
