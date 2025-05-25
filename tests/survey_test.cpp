#include "spanwright/survey.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"
#include "spanwright/units.hpp"

using Catch::Matchers::WithinAbs;

namespace {

std::string message(std::string_view text) {
    try {
        sw::parse_structures(text);
    } catch (const sw::InputError& e) {
        return e.what();
    }
    return "";
}

}  // namespace

TEST_CASE("a survey of structures in feet, with their holds and turns") {
    auto s = sw::parse_structures(
        "# surveyed\nname,station (ft),height (ft),hold,angle (deg),ground (ft)\n"
        "A,0,38,dead end,,2214.5\nB,640,40,suspension,3,\nC,1205,45,Dead-End,,2152.9\n");
    REQUIRE(s.size() == 3);
    CHECK(s[0].name == "A");
    CHECK(s[0].hold == sw::Hold::dead_end);
    CHECK_THAT(s[0].ground, WithinAbs(2214.5 * 0.3048, 1e-9));
    CHECK_THAT(s[1].chainage, WithinAbs(640 * 0.3048, 1e-9));
    CHECK_THAT(s[1].height, WithinAbs(40 * 0.3048, 1e-9));
    CHECK_THAT(s[1].angle, WithinAbs(3 * sw::units::pi / 180, 1e-12));
    CHECK(std::isnan(s[1].ground));
    CHECK(s[1].hold == sw::Hold::suspension);
    CHECK(s[2].hold == sw::Hold::dead_end);
}

TEST_CASE("a survey in metres needs only names, chainages and heights") {
    auto s = sw::parse_structures("\xEF\xBB\xBFname,chainage,height\r\nT1,0,18\r\nT2,300.5,21\r\n");
    REQUIRE(s.size() == 2);
    CHECK_THAT(s[1].chainage, WithinAbs(300.5, 1e-12));
    CHECK(s[1].hold == sw::Hold::suspension);
}

TEST_CASE("a survey that cannot be read says where") {
    CHECK(message("name,chainage\nA,0\n") ==
          "line 1: the heading names a name, a chainage and a height column");
    CHECK(message("name,chainage,height\nA,0\n") ==
          "line 2: a row has as many cells as the heading");
    CHECK(message("name,chainage,height\nA,far,18\n") == "line 2: chainage is a length, not far");
    CHECK(message("name,chainage,height\nA,0,0\n") ==
          "line 2: a conductor is attached above the ground");
    CHECK(message("name,chainage,height\n,0,18\n") == "line 2: a structure needs its name");
    CHECK(message("name,chainage,height,hold\nA,0,18,guyed\n") ==
          "line 2: hold is suspension or dead end, not guyed");
    CHECK(message("name,chainage,height,angle\nA,0,18,sharp\n") ==
          "line 2: angle is an angle, not sharp");
    CHECK(message("# empty\n") == "a structure survey needs a heading and a structure");
    CHECK_THROWS_WITH(sw::read_structures("no/such/towers.csv"),
                      "no/such/towers.csv: cannot read the file");
}
