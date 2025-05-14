// Properties of the change of state and the design that hold for any conductor of the library
// strung across any section, checked over many drawn at random from a fixed seed.

#include <cmath>
#include <random>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/design.hpp"
#include "spanwright/error.hpp"
#include "spanwright/sagtension.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

/// A conductor of the library, a level span and a stringing tension of 10% to 30% of its rated
/// strength.
struct Draw {
    const sw::Conductor* conductor;
    sw::catenary::Span span;
    double horizontal;
};

std::vector<Draw> draws(unsigned seed, int count) {
    std::mt19937 rng(seed);
    std::uniform_int_distribution<std::size_t> pick(0, sw::library().size() - 1);
    std::uniform_real_distribution<double> length(60, 700);
    std::uniform_real_distribution<double> share(0.10, 0.30);
    std::vector<Draw> out;
    for (int i = 0; i < count; ++i) {
        const sw::Conductor& c = sw::library()[pick(rng)];
        out.push_back({&c, {length(rng), 0}, share(rng) * c.strength});
    }
    return out;
}

}  // namespace

TEST_CASE("strung at a state, a conductor gives that state back from any other") {
    for (const Draw& d : draws(11, 120)) {
        const sw::Conductor& c = *d.conductor;
        INFO(c.title() << " across " << d.span.length << " m at " << d.horizontal << " N");
        sw::Strung s(c, d.span, d.horizontal, c.weight(), 15);
        CHECK_THAT(s.horizontal(c.weight(), 15), WithinRel(d.horizontal, 1e-9));
        // restrung from the state at 60 C, it is the same conductor
        double hot = s.horizontal(c.weight(), 60);
        sw::Strung again(c, d.span, hot, c.weight(), 60);
        CHECK_THAT(again.horizontal(c.weight(), -10),
                   WithinRel(s.horizontal(c.weight(), -10), 1e-8));
    }
}

TEST_CASE("the tension falls as it warms and rises as it is loaded, and less once final") {
    for (const Draw& d : draws(12, 120)) {
        const sw::Conductor& c = *d.conductor;
        sw::Strung s(c, d.span, d.horizontal, c.weight(), 15);
        // made final by the worst it meets, as a section is, and below that never tighter than new;
        // a short span pulled up by the cold can pass any figure given beforehand
        double worst = 0;
        for (double t = -30; t <= 90; t += 30) {
            for (double load : {c.weight(), 2 * c.weight()}) {
                worst = std::max(worst, s.curve(load, t).average_tension());
            }
        }
        sw::Strung f = s.final(worst, d.horizontal);
        INFO(c.title() << " across " << d.span.length << " m at " << d.horizontal << " N");
        double before = INFINITY;
        for (double t = -30; t <= 90; t += 30) {
            double h = s.horizontal(c.weight(), t);
            CHECK(h < before);
            CHECK(f.horizontal(c.weight(), t) < h);
            CHECK(s.horizontal(2 * c.weight(), t) > h);
            before = h;
        }
    }
}

TEST_CASE("the design meets its governing limit exactly and keeps every other") {
    std::mt19937 rng(13);
    std::uniform_real_distribution<double> heavy(0.40, 0.60);
    std::uniform_real_distribution<double> everyday(0.15, 0.25);
    std::uniform_real_distribution<double> length(120, 450);
    for (int i = 0; i < 25; ++i) {
        char text[512];
        std::snprintf(text, sizeof text,
                      "[line]\nconductor = %s\nspans = %.1f, %.1f, %.1f\n[stringing]\n"
                      "temperature = 15 C\n[limits]\nheavy = %.1f%%\nstrung = %.1f%%\n"
                      "strung final = %.1f%%\n[weather heavy]\ndistrict = heavy\n",
                      sw::library()[static_cast<std::size_t>(i) % 7].name.c_str(), length(rng),
                      length(rng), length(rng), 100 * heavy(rng), 100 * everyday(rng),
                      100 * everyday(rng) * 0.8);
        INFO(text);
        sw::Line line = sw::parse_line(text);
        sw::Design d = sw::design(line);
        sw::SagTension st = sw::sag_tension(line);
        for (std::size_t k = 0; k < d.allowances.size(); ++k) {
            const sw::Allowance& a = d.allowances[k];
            double got = st.find(a.limit.weather)
                             .at(a.limit.final ? sw::Stage::final : sw::Stage::initial)
                             .greatest;
            if (k == d.governing) {
                CHECK_THAT(got, WithinRel(a.allowed, 1e-8));
            } else {
                CHECK(got <= a.allowed * (1 + 1e-9));
            }
        }
    }
}

TEST_CASE("every section's spans hang at its one horizontal tension") {
    std::mt19937 rng(14);
    std::uniform_real_distribution<double> length(80, 600);
    for (int i = 0; i < 30; ++i) {
        std::vector<sw::catenary::Span> spans;
        for (int k = 0; k < 2 + i % 5; ++k) {
            spans.push_back({length(rng), 0});
        }
        sw::Section s(spans);
        double shortest = INFINITY;
        double longest = 0;
        for (const auto& span : spans) {
            shortest = std::min(shortest, span.length);
            longest = std::max(longest, span.length);
        }
        CHECK(s.ruling() >= shortest - 1e-9);
        CHECK(s.ruling() <= longest + 1e-9);
        for (const auto& c : s.curves(20000, 15)) {
            CHECK(c.horizontal() == 20000);
        }
    }
}
