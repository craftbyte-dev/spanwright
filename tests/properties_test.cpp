// Properties that hold for any span, tension and load, checked over many drawn at random from a
// fixed seed, so a failure names the draw that broke it and comes back the same every run.

#include <cmath>
#include <random>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/catenary.hpp"
#include "spanwright/error.hpp"
#include "spanwright/units.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using sw::catenary::Curve;
using sw::catenary::Span;

namespace {

/// A span, tension and weight such as lines are built with: 30 m to 1.2 km, rising or falling up
/// to a third of its length, a catenary constant of a fifth of the span to ten spans.
struct Draw {
    Span span;
    double horizontal;
    double weight;
};

std::vector<Draw> draws(unsigned seed, int count) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> length(30, 1200);
    std::uniform_real_distribution<double> slope(-0.33, 0.33);
    std::uniform_real_distribution<double> constant(0.2, 10);
    std::uniform_real_distribution<double> weight(1, 80);
    std::vector<Draw> out;
    for (int i = 0; i < count; ++i) {
        double s = length(rng);
        double w = weight(rng);
        out.push_back({{s, s * slope(rng)}, constant(rng) * s * w, w});
    }
    return out;
}

}  // namespace

TEST_CASE("a curve meets both attachments and holds up its own weight") {
    for (const Draw& d : draws(1, 400)) {
        Curve c(d.span, d.horizontal, d.weight);
        INFO(d.span.length << " m rising " << d.span.rise << " at " << d.horizontal << " N under "
                           << d.weight << " N/m");
        CHECK_THAT(c.height(0), WithinAbs(0, 1e-9 * d.span.length));
        CHECK_THAT(c.height(d.span.length), WithinAbs(d.span.rise, 1e-9 * d.span.length));
        CHECK_THAT(c.near_lift() + c.far_lift(), WithinRel(d.weight * c.arc_length(), 1e-9));
        CHECK(c.arc_length() >= d.span.chord() * (1 - 1e-12));
        CHECK(c.sag() >= c.midspan_sag() - 1e-9);
        CHECK(c.sag() >= 0);
        CHECK(c.average_tension() >= d.horizontal * (1 - 1e-12));
        CHECK(c.average_tension() <= std::max(c.near_tension(), c.far_tension()) * (1 + 1e-12));
    }
}

TEST_CASE("the whole tension rises by the weight times the height climbed") {
    for (const Draw& d : draws(2, 400)) {
        Curve c(d.span, d.horizontal, d.weight);
        double a = d.span.length * 0.17;
        double b = d.span.length * 0.83;
        CHECK_THAT(c.tension(b) - c.tension(a),
                   WithinAbs(d.weight * (c.height(b) - c.height(a)), 1e-7 * c.near_tension()));
    }
}

TEST_CASE("the length run along the conductor and the place it reaches undo each other") {
    for (const Draw& d : draws(3, 300)) {
        Curve c(d.span, d.horizontal, d.weight);
        for (double share : {0.0, 0.25, 0.5, 0.9}) {
            double x = share * d.span.length;
            CHECK_THAT(c.at_length(c.length_to(x)), WithinAbs(x, 1e-6 * d.span.length));
        }
    }
}

TEST_CASE("the tension for a sag gives the sag back, and a tighter conductor sags less") {
    for (const Draw& d : draws(4, 200)) {
        Curve c(d.span, d.horizontal, d.weight);
        double back = sw::catenary::horizontal_for_sag(d.span, d.weight, c.midspan_sag());
        CHECK_THAT(back, WithinRel(d.horizontal, 1e-7));
        CHECK(Curve(d.span, d.horizontal * 1.1, d.weight).sag() < c.sag());
    }
}

TEST_CASE("a span falling is the mirror of the same span rising") {
    for (const Draw& d : draws(5, 200)) {
        Curve up(d.span, d.horizontal, d.weight);
        Curve down({d.span.length, -d.span.rise}, d.horizontal, d.weight);
        CHECK_THAT(up.sag(), WithinRel(down.sag(), 1e-9));
        CHECK_THAT(up.near_tension(), WithinRel(down.far_tension(), 1e-9));
        CHECK_THAT(up.arc_length(), WithinRel(down.arc_length(), 1e-12));
    }
}

TEST_CASE("a quantity expressed in any unit of its kind reads back as itself") {
    using K = sw::units::Kind;
    std::mt19937 rng(6);
    std::uniform_real_distribution<double> value(-500, 500);
    const std::pair<K, std::vector<const char*>> kinds[] = {
        {K::length, {"m", "km", "mm", "ft", "in", "mi"}},
        {K::force, {"N", "kN", "lb", "kip", "kgf", "daN"}},
        {K::load, {"N/m", "lb/ft", "kN/m"}},
        {K::pressure, {"Pa", "psf", "kPa", "MPa", "psi"}},
        {K::temperature, {"C", "F", "K"}},
        {K::speed, {"m/s", "km/h", "mph", "kt"}},
        {K::area, {"mm2", "kcmil", "in2"}},
    };
    for (const auto& [kind, spellings] : kinds) {
        for (const char* unit : spellings) {
            for (int i = 0; i < 20; ++i) {
                double si = value(rng);
                if (kind == K::temperature) {
                    si = std::max(si, -273.0);
                }
                double there = sw::units::express(si, unit, kind);
                char text[64];
                std::snprintf(text, sizeof text, "%.17g %s", there, unit);
                INFO(text);
                CHECK_THAT(sw::units::parse(text, kind), WithinAbs(si, 1e-9 * (1 + std::abs(si))));
            }
        }
    }
}
