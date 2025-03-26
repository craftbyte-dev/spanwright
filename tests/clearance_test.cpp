#include "spanwright/clearance.hpp"

#include <cmath>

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

TEST_CASE("the conductor leaves and reaches each structure at its attachment") {
    sw::Line l = ridge();
    sw::SagTension st = sw::sag_tension(l);
    const sw::Case& hot = st.find("hot");
    for (std::size_t i = 0; i < l.spans.size(); ++i) {
        double h = hot.final.horizontal;
        CHECK_THAT(sw::conductor_elevation(l, i, h, hot.load, 0),
                   WithinAbs(l.structures[i].attachment(), 1e-9));
        CHECK_THAT(sw::conductor_elevation(l, i, h, hot.load, l.spans[i].length),
                   WithinAbs(l.structures[i + 1].attachment(), 1e-9));
    }
}

TEST_CASE("the lowest point found is the lowest a fine scan of the span finds") {
    sw::Line l = ridge();
    sw::SagTension st = sw::sag_tension(l);
    for (const sw::Case& c : st.cases) {
        auto low = sw::lowest(l, c, sw::Stage::final);
        REQUIRE(low.size() == l.spans.size());
        for (std::size_t i = 0; i < low.size(); ++i) {
            double start = l.structures[i].chainage;
            double least = INFINITY;
            for (double x = 0; x <= l.spans[i].length; x += 0.01) {
                double gap = sw::conductor_elevation(l, i, c.final.horizontal, c.load, x) -
                             l.ground.at(start + x);
                least = std::min(least, gap);
            }
            INFO(c.weather.name << " span " << i);
            CHECK(low[i].clearance() <= least + 1e-9);
            CHECK_THAT(low[i].clearance(), WithinAbs(least, 1e-5));
            CHECK(low[i].chainage >= start);
            CHECK(low[i].chainage <= l.structures[i + 1].chainage);
            CHECK(low[i].weather == c.weather.name);
        }
    }
}

TEST_CASE("each span's clearance is the least over every case, final") {
    sw::Line l = ridge();
    sw::SagTension st = sw::sag_tension(l);
    auto worst = sw::clearances(l, st);
    for (const sw::Case& c : st.cases) {
        auto each = sw::lowest(l, c, sw::Stage::final);
        auto fresh = sw::lowest(l, c, sw::Stage::initial);
        for (std::size_t i = 0; i < each.size(); ++i) {
            CHECK(worst[i].clearance() <= each[i].clearance());
            CHECK(fresh[i].clearance() > each[i].clearance());
        }
    }
    // the hot conductor sags lowest in every span of the ridge
    for (const sw::Lowest& w : worst) {
        CHECK(w.weather == "hot");
    }
    CHECK_THAT(worst[1].clearance(), WithinAbs(6.36, 0.005));
}

TEST_CASE("a wind swings the sag out, so the conductor hangs higher than its weight alone would") {
    sw::Line l = ridge();
    // a still conductor as heavy as the wind and weight together, against the swung one
    sw::Load heavy{std::hypot(11.2, 11.2), 0, std::hypot(11.2, 11.2)};
    sw::Load windy{11.2, 11.2, std::hypot(11.2, 11.2)};
    double h = 20000;
    double mid = l.spans[0].length / 2;
    double chord = l.structures[0].attachment() + l.spans[0].rise / 2;
    double drop_heavy = chord - sw::conductor_elevation(l, 0, h, heavy, mid);
    double drop_windy = chord - sw::conductor_elevation(l, 0, h, windy, mid);
    CHECK_THAT(drop_windy, WithinRel(drop_heavy / std::sqrt(2.0), 1e-12));
    sw::catenary::Curve swung(l.spans[0], h, windy.resultant);
    CHECK_THAT(drop_heavy, WithinRel(swung.below_chord(mid), 1e-12));
}

TEST_CASE("a clearance needs structures and ground") {
    sw::Line bare =
        sw::parse_line("[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n");
    sw::SagTension st = sw::sag_tension(bare);
    CHECK_THROWS_AS(sw::lowest(bare, st.cases[0], sw::Stage::final), sw::DesignError);
    CHECK_THROWS_AS(sw::clearances(bare, st), sw::DesignError);
}
