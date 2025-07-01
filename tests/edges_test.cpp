// The edges the other tests pass by: options written with an equals sign, errors that name the
// file they came from, and refusals deep in the working of a line.

#include <cmath>
#include <filesystem>
#include <fstream>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "args.hpp"
#include "spanwright/clearance.hpp"
#include "spanwright/error.hpp"
#include "spanwright/shield.hpp"
#include "spanwright/survey.hpp"
#include "spanwright/unbalanced.hpp"
#include "spanwright/units.hpp"

using Catch::Matchers::WithinAbs;

namespace {

std::filesystem::path scratch_dir() {
    auto dir = std::filesystem::temp_directory_path() / "spanwright-edges";
    std::filesystem::create_directories(dir);
    return dir;
}

sw::Line ridge() {
    return sw::read_line(std::string(SPANWRIGHT_EXAMPLES) + "/ridge-crossing.ini");
}

}  // namespace

TEST_CASE("an option may be written with an equals sign, and needs a value either way") {
    sw::cli::Args a({"--span=11-12", "--sag", "7m", "file.ini"});
    CHECK(a.option("span") == "11-12");
    CHECK(a.quantity("sag", sw::units::Kind::length) == 7.0);
    CHECK(a.finish(1, 1) == std::vector<std::string>{"file.ini"});
    sw::cli::Args empty({"--span="});
    CHECK_THROWS_AS(empty.option("span"), sw::cli::UsageError);
    sw::cli::Args last({"--span"});
    CHECK_THROWS_AS(last.option("span"), sw::cli::UsageError);
    sw::cli::Args number({"--returns", "three"});
    CHECK_THROWS_AS(number.number("returns"), sw::cli::UsageError);
}

TEST_CASE("every kind of quantity has a name for people") {
    using K = sw::units::Kind;
    for (K k : {K::length, K::area, K::force, K::load, K::pressure, K::temperature, K::speed,
                K::angle, K::linear_mass, K::current, K::resistance, K::time}) {
        CHECK_FALSE(std::string(sw::units::name(k)).empty());
        CHECK_FALSE(std::string(sw::units::unit_of(k)).empty());
    }
}

TEST_CASE("a survey's units may follow its column names after a space") {
    auto s = sw::parse_structures("name,station ft,height ft,angle deg\nA,100,40,2\n");
    REQUIRE(s.size() == 1);
    CHECK_THAT(s[0].chainage, WithinAbs(30.48, 1e-9));
    CHECK_THAT(s[0].angle, WithinAbs(2 * sw::units::pi / 180, 1e-12));
}

TEST_CASE("an error in a survey or a profile names the file it is in") {
    auto dir = scratch_dir();
    std::ofstream(dir / "towers.csv", std::ios::binary) << "name,chainage,height\nA,far,18\n";
    std::ofstream(dir / "ground.csv", std::ios::binary) << "chainage,elevation\n0,high\n";
    CHECK_THROWS_WITH(sw::read_structures((dir / "towers.csv").string()),
                      (dir / "towers.csv").string() + ", line 2: chainage is a length, not far");
    CHECK_THROWS_WITH(
        sw::read_ground((dir / "ground.csv").string()),
        (dir / "ground.csv").string() + ", line 2: a chainage and an elevation are numbers");
}

TEST_CASE("a conductor cut to no length, or hung across no span, is refused") {
    const sw::Conductor& d = sw::find_conductor("Drake");
    sw::Strung s(d, {300, 0}, 28000, d.weight(), 15);
    CHECK_THROWS_AS(s.across({300, 0}, 0), sw::DesignError);
    CHECK_THROWS_AS(s.across({0, 0}, 300), sw::DesignError);
    CHECK_THROWS_AS(s.across({300, NAN}, 300), sw::DesignError);
    // a very long conductor still hangs, from a tension found by halving
    CHECK(s.across({300, 0}, 330).horizontal(d.weight(), 15) < 28000);
}

TEST_CASE("work beside or under the line needs its structures") {
    sw::Line bare =
        sw::parse_line("[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n");
    sw::SagTension st = sw::sag_tension(bare);
    sw::Object barn{"barn", 100, 5, 200, 3};
    CHECK_THROWS_AS(sw::near_object(bare, barn, st.cases[0]), sw::DesignError);
    sw::Crossing road{"road", 100, 110, 7, NAN};
    CHECK_THROWS_AS(sw::over_crossing(bare, road, st.cases[0], sw::Stage::final), sw::DesignError);
}

TEST_CASE("a shield compared at a temperature of its own") {
    sw::Line l = ridge();
    auto at15 = sw::coordinate(l);
    l.shield->temperature = 50;
    auto at50 = sw::coordinate(l);
    REQUIRE(at50.size() == at15.size());
    CHECK(at50[1].phase_sag > at15[1].phase_sag);
}

TEST_CASE("an insulator too short to swing level refuses the balance") {
    sw::Line l = ridge();
    for (sw::Structure& s : l.structures) {
        s.insulator = 0.0;
    }
    sw::SagTension st = sw::sag_tension(l);
    double w = l.conductor.weight();
    CHECK_THROWS_AS(sw::settle(l, st, {w, 3 * w, w, w}, 15), sw::DesignError);
}
