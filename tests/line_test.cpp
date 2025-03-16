#include "spanwright/line.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

const char* kettle =
    "[line]\n"
    "name = Kettle Creek tap\n"
    "conductor = Drake\n"
    "spans = 250, 300 m, 1312 ft\n"
    "\n"
    "[stringing]\n"
    "temperature = 60 F\n"
    "tension = 6300 lb\n"
    "\n"
    "[weather heavy]\n"
    "district = heavy\n"
    "\n"
    "[weather hot]\n"
    "temperature = 75 C\n"
    "\n"
    "[weather Gale]\n"
    "temperature = 10\n"
    "wind speed = 30 m/s\n";

std::string message(const std::string& text) {
    try {
        sw::parse_line(text);
    } catch (const sw::InputError& e) {
        return e.what();
    }
    return "";
}

}  // namespace

TEST_CASE("a line file names its conductor, stringing, weather and spans") {
    sw::Line l = sw::parse_line(kettle);
    CHECK(l.name == "Kettle Creek tap");
    CHECK(l.conductor.title() == "ACSR Drake");
    CHECK_THAT(l.stringing.temperature, WithinAbs(15.5556, 1e-4));
    CHECK_THAT(l.stringing.horizontal, WithinRel(28023.8, 1e-5));
    REQUIRE(l.spans.size() == 3);
    CHECK_THAT(l.spans[2].length, WithinAbs(399.8976, 1e-4));
    REQUIRE(l.weather.size() == 3);
    CHECK(l.weather[0].name == "heavy");
    CHECK_THAT(l.weather[0].ice, WithinAbs(0.0127, 1e-12));
    CHECK_THAT(l.weather[1].temperature, WithinAbs(75, 1e-12));
    CHECK(l.weather[1].ice == 0);
    // a gale of 30 m/s presses at half the air's density by its square
    CHECK_THAT(l.weather_case("gale").wind, WithinAbs(551.25, 1e-9));
}

TEST_CASE("a conductor of its own, from a library one or from nothing") {
    sw::Line l = sw::parse_line(
        "[line]\nspans = 300\n[stringing]\ntension = 20 kN\n"
        "[conductor]\nbase = Drake\nname = Drake, restrung\nmodulus = 70 GPa\n"
        "hot resistance = 0.0880 ohm/km at 80 C\n");
    CHECK(l.conductor.name == "Drake, restrung");
    CHECK_THAT(l.conductor.modulus, WithinAbs(70e9, 1));
    CHECK_THAT(l.conductor.initial_modulus, WithinAbs(0.82 * 70e9, 1));
    CHECK_THAT(l.conductor.creep, WithinAbs(0.00045, 1e-15));
    CHECK_THAT(l.conductor.hot_resistance, WithinAbs(8.8e-5, 1e-15));
    CHECK_THAT(l.conductor.hot_temperature, WithinAbs(80, 1e-12));
    CHECK_THAT(l.conductor.diameter, WithinAbs(0.02814, 1e-12));

    sw::Line own = sw::parse_line(
        "[line]\nspans = 120, 140\n[stringing]\ntension = 4 kN\n"
        "[conductor]\nname = Raven\nfamily = acsr\nstranding = 6/1\narea = 62.4\n"
        "diameter = 10.11 mm\nmass = 0.2163 kg/m\nstrength = 19.5 kN\nmodulus = 79 GPa\n"
        "expansion = 19.1e-6\nresistance = 0.5426 ohm/km at 25 C\n"
        "hot resistance = 0.6530 ohm/km at 75 C\n");
    CHECK(own.conductor.title() == "ACSR Raven");
    CHECK_THAT(own.conductor.area, WithinAbs(62.4e-6, 1e-15));
    CHECK_THAT(own.conductor.expansion, WithinAbs(19.1e-6, 1e-15));
    CHECK_THAT(own.conductor.creep, WithinAbs(sw::ten_year_creep(sw::Family::acsr), 1e-15));
    sw::Line set = sw::parse_line(
        "[line]\nspans = 300\n[stringing]\ntension = 20 kN\n"
        "[conductor]\nbase = Arbutus\ninitial modulus = 40 GPa\ncreep = 0.001\n");
    CHECK_THAT(set.conductor.initial_modulus, WithinAbs(40e9, 1));
    CHECK_THAT(set.conductor.creep, WithinAbs(0.001, 1e-15));
}

TEST_CASE("a weather case may start from a district and change it") {
    sw::Line l = sw::parse_line(
        "[line]\nconductor = Hawk\nspans = 200\n[stringing]\ntension = 15 kN\n"
        "[weather rime]\ndistrict = medium\nice = 25 mm\nice density = 600\n");
    const sw::Weather& w = l.weather_case("Rime");
    CHECK_THAT(w.ice, WithinAbs(0.025, 1e-12));
    CHECK_THAT(w.ice_density, WithinAbs(600, 1e-12));
    CHECK_THAT(w.wind, WithinAbs(sw::district("medium").wind, 1e-12));
    CHECK_THAT(w.temperature, WithinAbs(sw::district("medium").temperature, 1e-12));
}

TEST_CASE("a mistake in a line file says where it is") {
    std::string base = "[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n";
    CHECK(message("[line]\nconductor = Ostrich\nspans = 300\n[stringing]\ntension = 2 kN\n")
              .rfind("line 2: no conductor called Ostrich", 0) == 0);
    CHECK(message("[line]\nconductor = Drake\nspans = 300, -40\n[stringing]\ntension = 2 kN\n") ==
          "line 3: spans: a span is longer than nothing, not -40");
    CHECK(message("[line]\nconductor = Drake\nspans = 300, 2 kN\n[stringing]\ntension = 2 kN\n") ==
          "line 3: spans: \"2 kN\" is not a length");
    CHECK(message(base + "[weather ice]\nice = 2 in\nwind = 9 psf\nwind speed = 40 mph\n") ==
          "line 9: give wind or wind speed, not both");
    CHECK(message(base + "[weather ice]\nice = 9 in\n") ==
          "line 6: ice: ice from nothing to under 200 mm thick");
    CHECK(message(base + "[weather ice]\ndistrict = arctic\n") ==
          "line 7: no loading district arctic; there are heavy, medium and light");
    CHECK(message(base + "[weather ice]\n[weather ice]\n") == "line 7: weather ice is given twice");
    CHECK(message(base + "[stringing]\ntension = 3 kN\n") == "line 6: [stringing] is given twice");
    CHECK(message(base + "[towers]\n") ==
          "line 6: no section [towers]; a line file has [line], [conductor], [stringing], [limits] "
          "and [weather NAME]");
    CHECK(message("[stringing]\ntension = 3 kN\n") == "a line file needs a [line] section");
    CHECK(message("[line]\nconductor = Drake\nspans = 300\n") ==
          "a line file needs a [stringing] section");
    CHECK(message("[line]\nspans = 300\n[stringing]\ntension = 3 kN\n") ==
          "line 1: [line] needs a conductor");
    CHECK(message("[line]\nconductor = Drake\n[stringing]\ntension = 3 kN\n") ==
          "line 1: [line] needs its spans");
    CHECK(message("[line]\nconductor = Drake\nspans = 1\n[stringing]\ntemperature = 5\n") ==
          "line 1: [stringing] needs the tension it is strung to, or [limits] to find it by");
    CHECK(message("[line]\nconductor = Drake\nspans = 1\n[stringing]\ntension = 0\n") ==
          "line 5: tension: a conductor is strung to more than nothing");
    CHECK(message(base + "[conductor]\nbase = Hawk\n") ==
          "line 2: give the conductor in [line] or in [conductor], not both");
}

TEST_CASE("a conductor of its own is checked as it is read") {
    std::string head = "[line]\nspans = 300\n[stringing]\ntension = 28 kN\n[conductor]\n";
    CHECK(message(head + "base = Drake\nfamily = copper\n") ==
          "line 7: family is acsr, aac or aaac, not copper");
    CHECK(message(head + "base = Drake\nexpansion = lots\n") ==
          "line 7: expansion is a number per degree, as 18.9e-6");
    CHECK(message(head + "base = Drake\nresistance = 0.07 ohm/km\n") ==
          "line 7: resistance is written as a resistance at a temperature, as 0.0728 ohm/km at "
          "25 C");
    CHECK(message(head + "base = Drake\nresistance = 0.07 ohm/km at warm\n") ==
          "line 7: resistance: \"warm\" is not a temperature");
    CHECK(message(head + "base = Drake\nmass = heavy\n") ==
          "line 7: mass: \"heavy\" is not a mass per length");
    CHECK(message(head + "base = Drake\ncreep = slow\n") == "line 7: creep is a strain, as 0.0005");
    CHECK(message(head + "base = Drake\ninitial modulus = 90 GPa\n") ==
          "line 5: ACSR Drake: its initial modulus must be above nothing and no more than its "
          "final modulus");
    CHECK(message(head + "base = Drake\ncreep = 0.01\n") ==
          "line 5: ACSR Drake: its creep must be a strain from nothing to under 0.005");
    CHECK(message(head + "name = Thing\n") ==
          "line 5: ACSR Thing: a conductor needs an area and a diameter greater than nothing");
    CHECK(message(head + "base = Drake\ncolour = black\n")
              .rfind("line 7: [conductor] has no key colour", 0) == 0);
    CHECK(message(head + "base = Drake\n[weather x]\nice density = thick\n") ==
          "line 8: ice density is a number of kg/m3");
}

TEST_CASE("a weather case not in the file is named among those that are") {
    sw::Line l = sw::parse_line(kettle);
    try {
        l.weather_case("blizzard");
        FAIL("no blizzard");
    } catch (const sw::InputError& e) {
        CHECK(std::string(e.what()) == "no weather case blizzard; there are heavy, hot, gale");
    }
    sw::Line bare =
        sw::parse_line("[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n");
    CHECK_THROWS_WITH(bare.weather_case("hot"), "no weather case hot; the line has none");
}

TEST_CASE("a line file that is not there is named") {
    CHECK_THROWS_WITH(sw::read_line("no/such/line.ini"), "no/such/line.ini: cannot read the file");
}
