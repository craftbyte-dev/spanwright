#include "spanwright/catenary.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using sw::catenary::Curve;
using sw::catenary::Span;

// A Drake, 15.97 N/m, strung at 28 kN horizontal; the figures were worked separately from
// y = c (cosh(x / c) - 1).
constexpr double drake = 15.97;

TEST_CASE("a level span sags by the catenary, a little more than the parabola") {
    Curve c({300, 0}, 28000, drake);
    CHECK_THAT(c.constant(), WithinRel(1753.2874, 1e-7));
    CHECK_THAT(c.midspan_sag(), WithinAbs(6.420433, 1e-6));
    CHECK_THAT(c.sag(), WithinAbs(6.420433, 1e-6));
    CHECK_THAT(c.sag_point(), WithinAbs(150, 1e-9));
    CHECK_THAT(c.low_point(), WithinAbs(150, 1e-9));
    CHECK_THAT(c.arc_length(), WithinAbs(300.366105, 1e-6));
    CHECK_THAT(c.near_tension(), WithinAbs(28102.5343, 1e-3));
    CHECK_THAT(c.far_tension(), WithinAbs(c.near_tension(), 1e-9));
    double parabola = sw::catenary::parabolic_sag(300, 28000, drake);
    CHECK_THAT(parabola, WithinAbs(6.416518, 1e-6));
    CHECK(c.sag() > parabola);
}

TEST_CASE("the tension at a support is the horizontal plus the weight of the sag") {
    Curve c({450, 0}, 31000, drake);
    CHECK_THAT(c.near_tension(), WithinRel(31000 + drake * c.sag(), 1e-12));
    CHECK_THAT(c.tension(c.low_point()), WithinRel(31000, 1e-12));
}

TEST_CASE("an inclined span sags at its middle and hangs its low point toward the lower end") {
    Curve c({300, 40}, 28000, drake);
    CHECK_THAT(c.midspan_sag(), WithinAbs(6.477114, 1e-6));
    CHECK_THAT(c.sag(), WithinAbs(6.477137, 1e-6));
    CHECK(c.sag() >= c.midspan_sag());
    CHECK_THAT(c.arc_length(), WithinAbs(303.017816, 1e-6));
    CHECK_THAT(c.near_tension(), WithinAbs(28031.2309, 1e-3));
    CHECK_THAT(c.far_tension(), WithinAbs(28670.0309, 1e-3));
    // this one is so steep the lowest point lies before the near attachment
    CHECK_THAT(c.low_point(), WithinAbs(-82.802043, 1e-6));
    CHECK(c.near_lift() < 0);
    CHECK(c.far_lift() > 0);
}

TEST_CASE("the attachments together hold up the conductor's whole weight") {
    for (Span s : {Span{300, 0}, Span{300, 40}, Span{520, -65}, Span{90, 3}}) {
        Curve c(s, 22000, drake);
        INFO(s.length << " m rising " << s.rise);
        CHECK_THAT(c.near_lift() + c.far_lift(), WithinRel(drake * c.arc_length(), 1e-10));
        CHECK_THAT(c.height(0), WithinAbs(0, 1e-9));
        CHECK_THAT(c.height(s.length), WithinAbs(s.rise, 1e-9));
        CHECK(c.arc_length() > s.chord());
    }
}

TEST_CASE("the slope is the height's rate of change, and level at the low point") {
    Curve c({380, 25}, 26000, drake);
    for (double x : {0.0, 60.0, 190.0, 380.0}) {
        double h = 1e-4;
        CHECK_THAT(c.slope(x), WithinAbs((c.height(x + h) - c.height(x - h)) / (2 * h), 1e-7));
    }
    CHECK_THAT(c.slope(c.low_point()), WithinAbs(0, 1e-12));
    CHECK_THAT(c.slope(c.sag_point()), WithinAbs(25.0 / 380, 1e-12));
}

TEST_CASE("the length run along the conductor, and the place it runs to") {
    Curve c({380, 25}, 26000, drake);
    CHECK_THAT(c.length_to(0), WithinAbs(0, 1e-12));
    CHECK_THAT(c.length_to(380), WithinAbs(c.arc_length(), 1e-9));
    for (double x : {10.0, 150.0, 377.5}) {
        CHECK_THAT(c.at_length(c.length_to(x)), WithinAbs(x, 1e-9));
        CHECK(c.length_to(x) > std::hypot(x, c.height(x)) - 1e-12);
    }
}

TEST_CASE("a span falling away is the mirror of one rising") {
    Curve up({380, 25}, 26000, drake);
    Curve down({380, -25}, 26000, drake);
    CHECK_THAT(up.sag(), WithinAbs(down.sag(), 1e-9));
    CHECK_THAT(up.near_tension(), WithinAbs(down.far_tension(), 1e-6));
    CHECK_THAT(up.low_point(), WithinAbs(380 - down.low_point(), 1e-9));
    CHECK_THAT(up.below_chord(100), WithinAbs(down.below_chord(280), 1e-9));
}

TEST_CASE("the tension for a sag gives that sag back") {
    for (Span s : {Span{300, 0}, Span{300, 40}, Span{150, -12}, Span{800, 0}}) {
        for (double sag : {2.0, 6.42, 18.0}) {
            double h = sw::catenary::horizontal_for_sag(s, drake, sag);
            INFO(s.length << " m, " << sag << " m sag");
            CHECK_THAT(Curve(s, h, drake).midspan_sag(), WithinAbs(sag, 1e-9));
        }
    }
    CHECK_THAT(sw::catenary::horizontal_for_sag({300, 0}, drake, 6.420433), WithinRel(28000, 1e-6));
}

TEST_CASE("a span, tension or weight of nothing is refused") {
    CHECK_THROWS_AS(Curve({0, 0}, 28000, drake), sw::DesignError);
    CHECK_THROWS_AS(Curve({300, NAN}, 28000, drake), sw::DesignError);
    CHECK_THROWS_AS(Curve({300, 0}, -1, drake), sw::DesignError);
    CHECK_THROWS_AS(Curve({300, 0}, 28000, 0), sw::DesignError);
    CHECK_THROWS_AS(Curve({300, 0}, INFINITY, drake), sw::DesignError);
    CHECK_THROWS_AS(Curve({3000, 0}, 1, drake), sw::DesignError);
    CHECK_THROWS_AS(sw::catenary::parabolic_sag(300, 0, drake), sw::DesignError);
    CHECK_THROWS_AS(sw::catenary::horizontal_for_sag({300, 0}, drake, 0), sw::DesignError);
    CHECK_THROWS_AS(sw::catenary::horizontal_for_sag({300, 0}, 0, 5), sw::DesignError);
}
