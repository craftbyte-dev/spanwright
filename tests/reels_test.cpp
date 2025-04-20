#include "spanwright/reels.hpp"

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

TEST_CASE("one reel long enough for the whole line needs no splice") {
    sw::Line l = ridge();
    sw::SagTension st = sw::sag_tension(l);
    sw::ReelPlan p = sw::plan_reels(l, st, {3000, 30, 15});
    CHECK(p.splices.empty());
    REQUIRE(p.reels.size() == 1);
    CHECK_THAT(p.reels[0].used, WithinAbs(p.needed, 1e-9));
    CHECK_THAT(p.reels[0].left, WithinAbs(3000 - p.needed, 1e-9));
    // the conductor is longer than the line by its sags, and by a tail at each end
    CHECK(p.needed > 1148 + 60);
    CHECK(p.needed < 1148 + 60 + 5);
}

TEST_CASE("splices go only where they may, as far along as each reel reaches") {
    sw::Line l = ridge();
    sw::SagTension st = sw::sag_tension(l);
    sw::ReelPlan p = sw::plan_reels(l, st, {500, 30, 15});
    REQUIRE(p.splices.size() == 2);
    REQUIRE(p.reels.size() == 3);
    // the road and the brook keep splices out of the first and last spans
    CHECK(p.splices[0].span == 1);
    CHECK(p.splices[1].span == 2);
    // the first reel runs out in span 11-12 and is spliced there, using all of it
    CHECK_THAT(p.reels[0].used, WithinAbs(500, 1e-9));
    CHECK_THAT(p.reels[0].left, WithinAbs(0, 1e-9));
    // the second cannot reach the brook's span, so it is cut short of its end at structure 13
    CHECK(p.reels[1].left > 0);
    CHECK_THAT(p.splices[1].along, WithinAbs(l.spans[2].length - 15, 0.5));
    double used = 0;
    for (const sw::Reel& r : p.reels) {
        used += r.used;
        CHECK_THAT(r.used + r.left, WithinAbs(500, 1e-9));
    }
    CHECK_THAT(used, WithinRel(p.needed, 1e-12));
    for (const sw::Splice& s : p.splices) {
        CHECK(s.along >= 15 - 1e-9);
        CHECK(s.along <= l.spans[s.span].length - 15 + 1e-9);
    }
}

TEST_CASE("a reel too short to reach a place for a splice is refused") {
    sw::Line l = ridge();
    sw::SagTension st = sw::sag_tension(l);
    CHECK_THROWS_WITH(sw::plan_reels(l, st, {300, 30, 15}),
                      "a reel of 300 m cannot reach the next place a splice may go");
    CHECK_THROWS_AS(sw::plan_reels(l, st, {0, 30, 15}), sw::DesignError);
    sw::Line bare =
        sw::parse_line("[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n");
    CHECK_THROWS_AS(sw::plan_reels(bare, sw::sag_tension(bare), {}), sw::DesignError);
}
