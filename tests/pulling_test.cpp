#include "spanwright/pulling.hpp"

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

TEST_CASE("a pull over level ground gains only the blocks' friction") {
    sw::Line l = sw::parse_line(
        "[line]\nconductor = Drake\n[stringing]\ntension = 28 kN\n"
        "[structure a]\nchainage = 0\nground = 100\nheight = 20\nhold = dead end\n"
        "[structure b]\nchainage = 300\nground = 100\nheight = 20\n"
        "[structure c]\nchainage = 600\nground = 100\nheight = 20\n"
        "[structure d]\nchainage = 900\nground = 100\nheight = 20\nhold = dead end\n");
    sw::Pull p = sw::pull(l, 20000, 0.015, sw::Direction::forward);
    REQUIRE(p.blocks.size() == 2);
    CHECK(p.blocks[0].structure == 1);
    CHECK_THAT(p.blocks[0].in, WithinRel(20000, 1e-12));
    CHECK_THAT(p.blocks[0].out, WithinRel(20300, 1e-12));
    CHECK_THAT(p.puller, WithinRel(20000 * 1.015 * 1.015, 1e-12));
    CHECK_THAT(p.greatest(), WithinRel(p.puller, 1e-12));
}

TEST_CASE("pulling up the ridge costs the conductor's weight times the climb") {
    sw::Line l = ridge();
    double w = l.conductor.weight();
    sw::Pull frictionless = sw::pull(l, 15000, 0, sw::Direction::forward);
    double climb = l.structures.back().attachment() - l.structures.front().attachment();
    CHECK_THAT(frictionless.puller, WithinRel(15000 + w * climb, 1e-12));
    // the top of the ridge is the tightest place
    CHECK_THAT(frictionless.greatest(),
               WithinRel(15000 + w * (l.structures[2].attachment() - l.structures[0].attachment()),
                         1e-12));
}

TEST_CASE("pulled back the other way, the blocks come in the other order") {
    sw::Line l = ridge();
    sw::Pull back = sw::pull(l, 15000, 0.015, sw::Direction::back);
    REQUIRE(back.blocks.size() == 3);
    CHECK(back.blocks[0].structure == 3);
    CHECK(back.blocks[2].structure == 1);
    sw::Pull forward = sw::pull(l, 15000, 0.015, sw::Direction::forward);
    CHECK(back.direction == sw::Direction::back);
    CHECK(back.puller != forward.puller);
}

TEST_CASE("a pull that cannot be made is refused") {
    sw::Line l = ridge();
    CHECK_THROWS_AS(sw::pull(l, 0, 0.015, sw::Direction::forward), sw::DesignError);
    CHECK_THROWS_AS(sw::pull(l, 15000, 0.5, sw::Direction::forward), sw::DesignError);
    // held back too lightly, the conductor runs slack down the far side of the ridge
    CHECK_THROWS_WITH(sw::pull(l, 50, 0, sw::Direction::back),
                      "the conductor would go slack running down to structure 10; hold it back "
                      "harder");
    sw::Line bare =
        sw::parse_line("[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n");
    CHECK_THROWS_AS(sw::pull(bare, 15000, 0.015, sw::Direction::forward), sw::DesignError);
}
