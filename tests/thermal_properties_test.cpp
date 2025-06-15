// Properties of the thermal rating that hold for any conductor of the library in any air, checked
// over draws at random from a fixed seed.

#include <cmath>
#include <random>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"
#include "spanwright/thermal.hpp"
#include "spanwright/units.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace th = sw::thermal;

namespace {

struct Draw {
    const sw::Conductor* conductor;
    th::Conditions conditions;
};

std::vector<Draw> draws(unsigned seed, int count) {
    std::mt19937 rng(seed);
    std::uniform_int_distribution<std::size_t> pick(0, sw::library().size() - 1);
    std::uniform_real_distribution<double> air(-20, 40);
    std::uniform_real_distribution<double> wind(0.2, 6);
    std::uniform_real_distribution<double> angle(0.2, sw::units::pi / 2);
    std::uniform_real_distribution<double> surface(0.3, 0.9);
    std::uniform_int_distribution<int> day(1, 365);
    std::uniform_real_distribution<double> hour(8, 16);
    std::bernoulli_distribution sunny(0.5);
    std::vector<Draw> out;
    for (int i = 0; i < count; ++i) {
        th::Conditions k;
        k.air = {air(rng), wind(rng), angle(rng), 0};
        k.surface = {surface(rng), surface(rng)};
        if (sunny(rng)) {
            th::Sun sun;
            sun.day = day(rng);
            sun.hour = hour(rng);
            k.sun = sun;
        }
        out.push_back({&sw::library()[pick(rng)], k});
    }
    return out;
}

}  // namespace

TEST_CASE("the temperature a rated current runs at is the temperature it was rated for") {
    for (const Draw& d : draws(41, 150)) {
        INFO(d.conductor->title() << " in air at " << d.conditions.air.temperature);
        double t = d.conditions.air.temperature + 45;
        double amps = th::rating(*d.conductor, d.conditions, t);
        CHECK(amps > 0);
        CHECK_THAT(th::temperature(*d.conductor, d.conditions, amps), WithinAbs(t, 1e-6));
    }
}

TEST_CASE("a hotter limit, a strong wind and cooler air all carry more current") {
    for (const Draw& d : draws(42, 150)) {
        const sw::Conductor& c = *d.conductor;
        th::Conditions k = d.conditions;
        double t = k.air.temperature + 50;
        double base = th::rating(c, k, t);
        CHECK(th::rating(c, k, t + 20) > base);
        // more wind never carries less; in a light wind along the conductor natural convection is
        // the larger and the standard takes it, so a little more wind may carry the same
        th::Conditions windier = k;
        windier.air.wind *= 1.5;
        CHECK(th::rating(c, windier, t) >= base);
        th::Conditions gale = k;
        gale.air.wind = 10;
        gale.air.angle = sw::units::pi / 2;
        CHECK(th::rating(c, gale, t) > base);
        th::Conditions cooler = k;
        cooler.air.temperature -= 5;
        CHECK(th::rating(c, cooler, t) > base);
        th::Conditions dark = k;
        dark.sun.reset();
        CHECK(th::rating(c, dark, t) >= base);
    }
}

TEST_CASE("an emergency is never less than the steady rating, and reaches its limit") {
    for (const Draw& d : draws(43, 40)) {
        const sw::Conductor& c = *d.conductor;
        th::Conditions k = d.conditions;
        double limit = k.air.temperature + 60;
        double steady = th::rating(c, k, limit);
        double from = 0.4 * steady;
        double quarter = th::emergency(c, k, from, limit, 900);
        INFO(c.title());
        CHECK(quarter >= steady * (1 - 1e-9));
        CHECK_THAT(th::after(c, k, from, quarter, 900), WithinAbs(limit, 0.05));
    }
}

TEST_CASE("after a step up the conductor warms without passing where it settles") {
    for (const Draw& d : draws(44, 40)) {
        const sw::Conductor& c = *d.conductor;
        th::Conditions k = d.conditions;
        double steady = th::rating(c, k, k.air.temperature + 50);
        auto path = th::transient(c, k, 0.3 * steady, steady, 1800, 30);
        double settles = th::temperature(c, k, steady);
        for (std::size_t i = 1; i < path.size(); ++i) {
            CHECK(path[i].temperature >= path[i - 1].temperature - 1e-9);
            CHECK(path[i].temperature <= settles + 1e-6);
        }
    }
}
