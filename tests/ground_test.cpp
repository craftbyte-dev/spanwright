#include "spanwright/ground.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"

using Catch::Matchers::WithinAbs;

namespace {

std::string message(std::string_view text) {
    try {
        sw::parse_ground(text);
    } catch (const sw::InputError& e) {
        return e.what();
    }
    return "";
}

}  // namespace

TEST_CASE("a profile in metres, its elevation straight between the points") {
    sw::Ground g = sw::parse_ground("chainage,elevation\n0,214.6\n100,220.6\n250,214.6\n");
    REQUIRE(g.points().size() == 3);
    CHECK(g.points()[1].line == 3);
    CHECK(g.first() == 0);
    CHECK(g.last() == 250);
    CHECK_THAT(g.at(0), WithinAbs(214.6, 1e-12));
    CHECK_THAT(g.at(50), WithinAbs(217.6, 1e-12));
    CHECK_THAT(g.at(100), WithinAbs(220.6, 1e-12));
    CHECK_THAT(g.at(175), WithinAbs(217.6, 1e-12));
    CHECK_THAT(g.at(250), WithinAbs(214.6, 1e-12));
    CHECK(g.between(0, 250).size() == 1);
    CHECK(g.between(0, 100).empty());
    CHECK_THROWS_AS(g.at(-1), sw::DesignError);
    CHECK_THROWS_AS(g.at(250.5), sw::DesignError);
}

TEST_CASE("columns in any order, with their units, comments and a byte order mark") {
    sw::Ground g = sw::parse_ground(
        "\xEF\xBB\xBF# from the 2024 survey\r\nnote,elevation ft,station ft\r\n"
        "fence,700,0\r\n\r\ncreek,690.5,1000\r\n");
    CHECK_THAT(g.at(0), WithinAbs(213.36, 1e-9));
    CHECK_THAT(g.last(), WithinAbs(304.8, 1e-9));
    sw::Ground mixed = sw::parse_ground("ground (m),chainage (km)\n200,0\n210,1.5\n");
    CHECK_THAT(mixed.at(750), WithinAbs(205, 1e-9));
}

TEST_CASE("a profile that cannot be read says where") {
    CHECK(message("x,y\n0,1\n") ==
          "line 1: the heading names a chainage column and an elevation column");
    CHECK(message("chainage (furlong),elevation\n") ==
          "line 1: the column chainage (furlong) is not in a unit of length");
    CHECK(message("chainage,elevation\n0,1\n5\n") ==
          "line 3: a row has as many cells as the heading");
    CHECK(message("chainage,elevation\n0,high\n") ==
          "line 2: a chainage and an elevation are numbers");
    CHECK(message("chainage,elevation\n0,1\n0,2\n") ==
          "line 3: the ground's chainages run forward, and this one does not");
    CHECK(message("chainage,elevation\n0,1\n") == "a ground profile needs two points at least");
    CHECK(message("# nothing\n") == "a ground profile needs a heading");
    CHECK_THROWS_WITH(sw::read_ground("no/such/ground.csv"),
                      "no/such/ground.csv: cannot read the file");
    CHECK_THROWS_AS(sw::Ground().at(0), sw::DesignError);
}
