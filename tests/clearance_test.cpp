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
    CHECK_THAT(worst[1].clearance(), WithinAbs(6.45, 0.005));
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

TEST_CASE("a crossing is cleared over its own stretch and its own surface") {
    sw::Line l = ridge();
    sw::SagTension st = sw::sag_tension(l);
    REQUIRE(l.crossings.size() == 2);
    const sw::Crossing& road = l.crossings[0];
    const sw::Crossing& brook = l.crossings[1];
    CHECK(road.name == "county road 14");
    CHECK(std::isnan(road.surface));
    CHECK(brook.name == "Hollow Brook");
    CHECK_THAT(brook.surface, WithinAbs(237.6, 1e-12));
    const sw::Case& hot = st.find("hot");
    sw::Lowest r = sw::over_crossing(l, road, hot, sw::Stage::final);
    CHECK(r.chainage >= 88);
    CHECK(r.chainage <= 102);
    CHECK_THAT(r.ground, WithinAbs(l.ground.at(r.chainage), 1e-9));
    sw::Lowest b = sw::over_crossing(l, brook, hot, sw::Stage::final);
    CHECK_THAT(b.ground, WithinAbs(237.6, 1e-12));
    // over a level surface the lowest is where the conductor is lowest along the stretch
    for (double x = 1004; x <= 1016; x += 0.5) {
        CHECK(sw::conductor_elevation(l, 3, hot.final.horizontal, hot.load, x - 861) >=
              b.conductor - 1e-9);
    }
    auto checks = sw::crossings(l, st);
    REQUIRE(checks.size() == 2);
    CHECK(checks[0].enough());
    CHECK(checks[1].enough());
    CHECK(checks[1].lowest.clearance() <= b.clearance() + 1e-12);
}

TEST_CASE("a crossing over two spans takes the lower of them") {
    sw::Line l = ridge();
    sw::Crossing wide{"pasture", 200, 400, 3, NAN};
    sw::SagTension st = sw::sag_tension(l);
    const sw::Case& hot = st.find("hot");
    sw::Lowest w = sw::over_crossing(l, wide, hot, sw::Stage::final);
    // a fine scan of the crossing's stretch, across the structure between its two spans
    double least = INFINITY;
    for (double at = 200; at <= 400; at += 0.01) {
        std::size_t i = at < l.structures[1].chainage ? 0 : 1;
        double x = at - l.structures[i].chainage;
        least = std::min(least, sw::conductor_elevation(l, i, hot.final.horizontal, hot.load, x) -
                                    l.ground.at(at));
    }
    CHECK_THAT(w.clearance(), WithinAbs(least, 1e-5));
    CHECK(w.chainage >= 200);
    CHECK(w.chainage <= 400);
    sw::Crossing off{"off", 1100, 1200, 3, NAN};
    CHECK_THROWS_WITH(sw::over_crossing(l, off, st.find("hot"), sw::Stage::final),
                      "crossing off is not under the line");
}

TEST_CASE("a clearance needs structures and ground") {
    sw::Line bare =
        sw::parse_line("[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n");
    sw::SagTension st = sw::sag_tension(bare);
    CHECK_THROWS_AS(sw::lowest(bare, st.cases[0], sw::Stage::final), sw::DesignError);
    CHECK_THROWS_AS(sw::clearances(bare, st), sw::DesignError);
}

TEST_CASE("the wind blows the conductor out toward an object beside the line") {
    sw::Line l = ridge();
    REQUIRE(l.objects.size() == 1);
    const sw::Object& barn = l.objects[0];
    CHECK(barn.name == "Hollow Brook barn");
    sw::SagTension st = sw::sag_tension(l);
    // still air hangs the conductor straight down, so it is the offset and the height apart
    const sw::Case& hot = st.find("hot");
    sw::Nearness still = sw::near_object(l, barn, hot);
    CHECK(still.blown == 0);
    CHECK_THAT(still.distance,
               WithinRel(std::hypot(barn.offset, barn.top - still.elevation), 1e-12));
    // a wind blows it out by the sag times the sine of the swing
    const sw::Case& gale = st.find("gale");
    sw::Nearness blown = sw::near_object(l, barn, gale);
    double x = barn.chainage - l.structures[3].chainage;
    double sag =
        sw::catenary::Curve(l.spans[3], gale.final.horizontal, gale.load.resultant).below_chord(x);
    CHECK_THAT(blown.blown, WithinRel(sag * std::sin(gale.load.swing()), 1e-12));
    CHECK(blown.distance < std::hypot(barn.offset, barn.top - blown.elevation));
    auto checks = sw::objects(l, st);
    REQUIRE(checks.size() == 1);
    CHECK(checks[0].nearest.weather == "heavy");
    CHECK(checks[0].enough());
    // an object the wind blows the conductor into is no distance away
    sw::Object hedge{"hedge", barn.chainage, 1.0, 400, 2};
    CHECK(sw::near_object(l, hedge, gale).distance == 0);
    sw::Object far{"far", 5000, 3, 200, 2};
    CHECK_THROWS_WITH(sw::near_object(l, far, gale), "object far is not beside the line");
}
