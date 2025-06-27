#include "spanwright/line.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"
#include "spanwright/state.hpp"
#include "spanwright/units.hpp"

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
    CHECK(message(base + "[towers]\n")
              .starts_with("line 6: no section [towers]; a line file has [line], [conductor], "));
    CHECK(message("[stringing]\ntension = 3 kN\n") == "a line file needs a [line] section");
    CHECK(message("[line]\nconductor = Drake\nspans = 300\n") ==
          "a line file needs a [stringing] section");
    CHECK(message("[line]\nspans = 300\n[stringing]\ntension = 3 kN\n") ==
          "line 1: [line] needs a conductor");
    CHECK(message("[line]\nconductor = Drake\n[stringing]\ntension = 3 kN\n") ==
          "line 1: [line] needs its spans, or the file its structures");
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
          "line 7: family is acsr, acss, aac, aaac or steel, not copper");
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

TEST_CASE("structures give the spans, rising and falling with the ground") {
    sw::Line l = sw::parse_line(
        "[line]\nconductor = Drake\n[stringing]\ntension = 28 kN\n"
        "[structure 3]\nchainage = 600\nground = 212\nheight = 18\n"
        "[structure 1]\nchainage = 0\nground = 230.5\nheight = 16\nhold = dead end\n"
        "[structure 4]\nchainage = 920 m\nground = 698 ft\nheight = 20\nhold = Dead-End\n"
        "[structure 2]\nchainage = 290\nground = 224\nheight = 18\n");
    REQUIRE(l.structures.size() == 4);
    CHECK(l.structures[0].name == "1");
    CHECK(l.structures[3].name == "4");
    CHECK(l.structures[0].hold == sw::Hold::dead_end);
    CHECK(l.structures[1].hold == sw::Hold::suspension);
    CHECK_THAT(l.structures[2].attachment(), WithinAbs(230, 1e-12));
    REQUIRE(l.spans.size() == 3);
    CHECK_THAT(l.spans[0].length, WithinAbs(290, 1e-12));
    CHECK_THAT(l.spans[0].rise, WithinAbs(242 - 246.5, 1e-12));
    CHECK_THAT(l.spans[1].rise, WithinAbs(-12, 1e-12));
    CHECK_THAT(l.spans[2].length, WithinAbs(320, 1e-12));
    CHECK_THAT(l.spans[2].rise, WithinAbs(698 * 0.3048 + 20 - 230, 1e-9));
}

TEST_CASE("structures that cannot make a section are refused") {
    std::string head = "[line]\nconductor = Drake\n[stringing]\ntension = 28 kN\n";
    std::string a = "[structure a]\nchainage = 0\nground = 200\nheight = 15\nhold = dead end\n";
    std::string b = "[structure b]\nchainage = 300\nground = 200\nheight = 15\nhold = dead end\n";
    CHECK(message(head + a) == "line 5: a line of structures needs two of them at least");
    CHECK(message(head + a + "[structure b]\nchainage = 300\nground = 200\nheight = 15\n") ==
          "line 10: structure b ends the line, so it is a dead end");
    CHECK(message(head + a +
                  "[structure b]\nchainage = 0\nground = 200\nheight = 15\nhold = dead end\n") ==
          "line 11: structures a and b stand at the same chainage");
    CHECK(message(head + a + a) == "line 10: structure a is given twice");
    CHECK(message(head + "[structure a]\nheight = 15\n") ==
          "line 5: structure a needs its chainage");
    CHECK(message(head + "[structure a]\nchainage = 5\n") ==
          "line 5: structure a needs its height");
    CHECK(message(head + "[structure a]\nchainage = 5\nheight = 0\n") ==
          "line 7: height: a conductor is attached above the ground");
    CHECK(message(head + "[structure a]\nchainage = 5\nheight = 9\nhold = guyed\n") ==
          "line 8: hold is suspension or dead end, not guyed");
    CHECK(message("[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n" + a +
                  b) == "line 3: give the spans or the structures, not both");
    CHECK(message(head + "[structure a]\nchainage = 0\nheight = 15\nhold = dead end\n" + b) ==
          "line 5: structure a needs its ground, or the line a profile");
}

TEST_CASE("a structure's turn and insulator, and the swing limit") {
    std::string head = "[line]\nconductor = Drake\n[stringing]\ntension = 28 kN\n";
    std::string a = "[structure a]\nchainage = 0\nground = 200\nheight = 15\nhold = dead end\n";
    std::string b = "[structure b]\nchainage = 600\nground = 200\nheight = 15\nhold = dead end\n";
    sw::Line l = sw::parse_line(head + a +
                                "[structure m]\nchainage = 300\nground = 200\nheight = 15\n"
                                "angle = 12 deg\ninsulator = 2.1 m\ninsulator weight = 120 lb\n" +
                                b + "[clearance]\nswing = 45 deg\n");
    CHECK_THAT(l.structures[1].angle, WithinAbs(12 * sw::units::pi / 180, 1e-12));
    CHECK_THAT(l.structures[1].insulator, WithinAbs(2.1, 1e-12));
    CHECK_THAT(l.structures[1].insulator_weight, WithinAbs(533.787, 1e-3));
    CHECK_THAT(l.swing_limit, WithinAbs(sw::units::pi / 4, 1e-12));
    CHECK_THAT(l.structures[0].insulator_weight, WithinAbs(400, 1e-12));
    CHECK(message(head + "[structure m]\nchainage = 300\nheight = 15\nangle = 95\n") ==
          "line 8: angle: a line turns less than a right angle at a structure");
    CHECK(message(head + "[structure m]\nchainage = 300\nheight = 15\ninsulator = -1\n") ==
          "line 5: an insulator's length and weight are nothing or more");
    CHECK(message(head + a + b + "[clearance]\nswing = 120 deg\n") ==
          "line 16: swing: a limit between nothing and a right angle");
}

TEST_CASE("crossings are read with their names as written") {
    std::string base = "[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n";
    sw::Line l = sw::parse_line(base +
                                "[crossing State Route 9]\nfrom = 120\nto = 131.5\n"
                                "clearance = 7.3\nsurface = 241.2 m\n");
    REQUIRE(l.crossings.size() == 1);
    CHECK(l.crossings[0].name == "State Route 9");
    CHECK_THAT(l.crossings[0].to, WithinAbs(131.5, 1e-12));
    CHECK_THAT(l.crossings[0].surface, WithinAbs(241.2, 1e-12));
    CHECK(message(base + "[crossing x]\nfrom = 5\nto = 9\n") ==
          "line 6: crossing x needs its clearance");
    CHECK(message(base + "[crossing x]\nfrom = 5\nto = 1\nclearance = 6\n") ==
          "line 8: crossing x runs forward from where it starts");
    CHECK(message(base + "[crossing x]\nfrom = 5\nto = 9\nclearance = 0\n") ==
          "line 9: clearance: a clearance is more than nothing");
    CHECK(message(base + "[clearance]\nground = -2\n") ==
          "line 7: ground: a clearance is more than nothing");
    CHECK_THAT(sw::parse_line(base + "[clearance]\nground = 20 ft\n").ground_clearance,
               WithinAbs(6.096, 1e-12));
}

TEST_CASE("structures stand on the ground profile the line names") {
    auto dir = std::filesystem::temp_directory_path() / "spanwright-line-ground";
    std::filesystem::create_directories(dir);
    std::ofstream(dir / "ground.csv", std::ios::binary)
        << "# surveyed in feet\nstation (ft),elevation (ft),note\n0,700,road\n500,720,\n"
           "1000,690,creek\n";
    std::ofstream(dir / "line.ini", std::ios::binary)
        << "[line]\nconductor = Drake\nground = ground.csv\n[stringing]\ntension = 28 kN\n"
           "[structure 1]\nchainage = 10 ft\nheight = 40 ft\nhold = dead end\n"
           "[structure 2]\nchainage = 990 ft\nground = 689 ft\nheight = 40 ft\n"
           "hold = dead end\n";
    sw::Line l = sw::read_line((dir / "line.ini").string());
    REQUIRE(l.ground.points().size() == 3);
    CHECK_THAT(l.structures[0].ground, WithinAbs(700.4 * 0.3048, 1e-9));
    CHECK_THAT(l.structures[1].ground, WithinAbs(689 * 0.3048, 1e-9));
    std::ofstream(dir / "far.ini", std::ios::binary)
        << "[line]\nconductor = Drake\nground = ground.csv\n[stringing]\ntension = 28 kN\n"
           "[structure 1]\nchainage = 10 ft\nheight = 40 ft\nhold = dead end\n"
           "[structure 2]\nchainage = 1200 ft\nheight = 40 ft\nhold = dead end\n";
    auto far = (dir / "far.ini").string();
    CHECK_THROWS_WITH(sw::read_line(far),
                      far +
                          ", line 11: structure 2: chainage 365.76 m is off the ground survey, "
                          "0.00 m to 304.80 m");
    std::ofstream(dir / "lost.ini", std::ios::binary)
        << "[line]\nconductor = Drake\nspans = 300\nground = nowhere.csv\n"
           "[stringing]\ntension = 28 kN\n";
    CHECK_THROWS_WITH(sw::read_line((dir / "lost.ini").string()),
                      (dir / "nowhere.csv").string() + ": cannot read the file");
}

TEST_CASE("a weather case given a current runs at the temperature it heats the conductor to") {
    std::string base =
        "[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n"
        "[rating]\nair = 40 C\nwind = 0.61 m/s\nemissivity = 0.8\nabsorptivity = 0.8\n"
        "latitude = 30\nday = 161\nhour = 11\nazimuth = 90\n";
    sw::Line l = sw::parse_line(base +
                                "[weather peak]\ncurrent = 1025.36 A\n"
                                "[weather evening]\ncurrent = 1025.36 A\nair = 30 C\n");
    REQUIRE(l.rating.sun.has_value());
    CHECK(l.rating.sun->day == 161);
    CHECK_THAT(l.rating.surface.emissivity, WithinAbs(0.8, 1e-12));
    // the IEEE 738 example's current runs its Drake at 100 C
    CHECK_THAT(l.weather_case("peak").temperature, WithinAbs(100, 1e-3));
    CHECK_THAT(l.weather_case("peak").current, WithinAbs(1025.36, 1e-9));
    CHECK(std::isnan(l.weather_case("peak").air));
    CHECK(l.weather_case("evening").temperature < 95);
    // with no [rating] the current runs in IEEE 738's air at 40 C, a 0.61 m/s wind and no sun
    sw::Line plain = sw::parse_line(
        "[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n"
        "[weather peak]\ncurrent = 900 A\n");
    CHECK_FALSE(plain.rating.sun.has_value());
    CHECK(plain.weather_case("peak").temperature > 40);
}

TEST_CASE("a rating or a current that cannot be is refused where it is written") {
    std::string base = "[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n";
    CHECK(message(base + "[weather x]\ncurrent = 900 A\ntemperature = 80\n") ==
          "line 7: give the temperature or the current that heats it, not both");
    CHECK(message(base + "[weather x]\nair = 30 C\n") ==
          "line 7: air is the air a current runs in; give the current too");
    CHECK(message(base + "[weather x]\ncurrent = 0 A\n") ==
          "line 7: current: a current is more than nothing");
    CHECK(message(base + "[weather x]\ncurrent = 40 kA\n") ==
          "line 6: weather x: the current would run the conductor past 1000 C");
    CHECK(message(base + "[rating]\nemissivity = 1.5\n") == "line 7: emissivity is from 0.1 to 1");
    CHECK(message(base + "[rating]\nhour = 12\n") ==
          "line 7: hour places the sun, which needs the latitude");
    CHECK(message(base + "[rating]\nlatitude = 45\nday = 400\n") ==
          "line 8: day is the day of the year, from 1 to 366");
    CHECK(message(base + "[rating]\nlatitude = 45\nhour = noon\n") ==
          "line 8: hour is the hour by the sun, from 0 to 24");
    CHECK(message(base + "[rating]\nlatitude = 45\nsky = grey\n") ==
          "line 8: sky is clear or hazy, not grey");
    CHECK(message(base + "[rating]\nwind = calm\n") == "line 7: wind: \"calm\" is not a speed");
    CHECK_FALSE(sw::parse_line(base + "[rating]\nlatitude = 45\nsky = Hazy\n").rating.sun->clear);
}

TEST_CASE("the terrain and everyday temperature a line's vibration is judged by") {
    std::string base = "[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n";
    sw::Line plain = sw::parse_line(base);
    CHECK(plain.terrain == sw::vibration::Terrain::obstacles);
    CHECK(std::isnan(plain.everyday));
    sw::Line flat = sw::parse_line(base + "[vibration]\nterrain = Open Flat\ntemperature = 0 F\n");
    CHECK(flat.terrain == sw::vibration::Terrain::open_flat);
    CHECK_THAT(flat.everyday, WithinAbs(-17.7778, 1e-4));
    CHECK(sw::parse_line(base + "[vibration]\nterrain = 2\n").terrain ==
          sw::vibration::Terrain::few_obstacles);
    CHECK(message(base + "[vibration]\nterrain = swamp\n") ==
          "line 7: terrain is open flat, few obstacles, obstacles or sheltered, not swamp");
}

TEST_CASE("a dead end between the ends splits the line into tension sections") {
    std::string head = "[line]\nname = Two\nconductor = Drake\n[stringing]\ntension = 28 kN\n";
    auto at = [](const char* name, int chainage, const char* hold) {
        return std::string("[structure ") + name + "]\nchainage = " + std::to_string(chainage) +
               "\nground = 200\nheight = 18\n" + hold;
    };
    sw::Line l = sw::parse_line(head + at("1", 0, "hold = dead end\n") + at("2", 300, "") +
                                at("3", 610, "hold = dead end\n") + at("4", 900, "") +
                                at("5", 1180, "") + at("6", 1500, "hold = dead end\n") +
                                "[crossing river]\nfrom = 590\nto = 640\nclearance = 9\n");
    auto parts = sw::tension_sections(l);
    REQUIRE(parts.size() == 2);
    CHECK(parts[0].structures.size() == 3);
    CHECK(parts[0].structures.back().name == "3");
    CHECK(parts[1].structures.front().name == "3");
    CHECK(parts[1].spans.size() == 3);
    CHECK_THAT(parts[1].spans[0].length, WithinAbs(290, 1e-12));
    // the river runs under the dead end, so each section clears its own stretch of it
    REQUIRE(parts[0].crossings.size() == 1);
    REQUIRE(parts[1].crossings.size() == 1);
    CHECK_THAT(parts[0].crossings[0].to, WithinAbs(610, 1e-12));
    CHECK_THAT(parts[1].crossings[0].from, WithinAbs(610, 1e-12));
    CHECK(parts[1].name == "Two");
    sw::Line spans = sw::parse_line(
        "[line]\nconductor = Drake\nspans = 300, 200\n"
        "[stringing]\ntension = 28 kN\n");
    REQUIRE(sw::tension_sections(spans).size() == 1);
    CHECK(sw::tension_sections(spans)[0].spans.size() == 2);
}

TEST_CASE("a shield wire is read from its own section") {
    std::string base = "[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n";
    sw::Line l = sw::parse_line(base +
                                "[shield]\nconductor = 7/16 EHS\nabove = 10 ft\n"
                                "tension = 2500 lb\nratio = 0.85\ntemperature = 60 F\n");
    REQUIRE(l.shield.has_value());
    CHECK_THAT(l.shield->above, WithinAbs(3.048, 1e-12));
    CHECK_THAT(l.shield->ratio, WithinAbs(0.85, 1e-12));
    CHECK_THAT(l.shield->temperature, WithinAbs(15.5556, 1e-4));
    CHECK_FALSE(sw::parse_line(base).shield.has_value());
    CHECK(message(base + "[shield]\nconductor = 3/8 EHS\nabove = 3\n") ==
          "line 6: [shield] needs its tension");
    CHECK(message(base + "[shield]\nconductor = 3/8 EHS\nabove = 0\ntension = 9 kN\n") ==
          "line 6: a shield wire is attached above the phase and strung to a tension greater than "
          "nothing");
    CHECK(message(base +
                  "[shield]\nconductor = 3/8 EHS\nabove = 3\ntension = 9 kN\nratio = 150%\n") ==
          "line 10: ratio is a share of the phase's sag, as 80%");
    CHECK(message(base + "[shield]\nconductor = rope\nabove = 3\ntension = 9 kN\n")
              .rfind("line 7: no conductor called rope", 0) == 0);
}

TEST_CASE(
    "a bundled phase hangs as one of its subconductors does, at its tension times the count") {
    std::string base = "[line]\nconductor = Drake\nspans = 300\n";
    sw::Line twin =
        sw::parse_line(base + "bundle = 2\nspacing = 18 in\n[stringing]\ntension = 56 kN\n");
    CHECK(twin.conductor.title() == "2 x ACSR Drake");
    CHECK_THAT(twin.conductor.spacing, WithinAbs(0.4572, 1e-12));
    sw::Line one = sw::parse_line(base + "[stringing]\ntension = 28 kN\n");
    sw::Strung a(twin.conductor, twin.spans[0], 56000, twin.conductor.weight(), 15);
    sw::Strung b(one.conductor, one.spans[0], 28000, one.conductor.weight(), 15);
    CHECK_THAT(a.curve(twin.conductor.weight(), 75).sag(),
               WithinRel(b.curve(one.conductor.weight(), 75).sag(), 1e-9));
    CHECK(message(base + "bundle = 2\n[stringing]\ntension = 56 kN\n") ==
          "line 4: a bundle's subconductors are held more than a diameter and less than 2 m apart");
    CHECK(message(base + "bundle = 2.5\nspacing = 0.4\n[stringing]\ntension = 56 kN\n") ==
          "line 4: bundle is the subconductors in a phase, one to eight");
    CHECK(message(base + "spacing = 0.4\n[stringing]\ntension = 56 kN\n") ==
          "line 4: spacing is a bundle's; give the bundle too");
}

TEST_CASE("a conductor of the file's own may be worked as two materials") {
    std::string head = "[line]\nspans = 300\n[stringing]\ntension = 28 kN\n[conductor]\n";
    CHECK(sw::parse_line(head + "base = Drake\nmodel = Bimetallic\n").conductor.bimetallic);
    CHECK_FALSE(sw::parse_line(head + "base = Drake\nmodel = linear\n").conductor.bimetallic);
    CHECK(message(head + "base = Drake\nmodel = elastic\n") ==
          "line 7: model is linear or bimetallic, not elastic");
    CHECK(message(head + "base = Arbutus\nmodel = bimetallic\n") ==
          "line 5: AAC Arbutus: only a conductor with a steel core is bimetallic");
}

TEST_CASE("structures may come from a survey beside the line file") {
    sw::Line l = sw::read_line(std::string(SPANWRIGHT_EXAMPLES) + "/coulee-tap.ini");
    REQUIRE(l.structures.size() == 5);
    CHECK(l.structures[2].name == "3");
    CHECK_THAT(l.structures[2].ground, WithinAbs(2152.9 * 0.3048, 1e-9));
    REQUIRE(l.spans.size() == 4);
    CHECK_THAT(l.spans[0].length, WithinAbs(640 * 0.3048, 1e-9));
    auto dir = std::filesystem::temp_directory_path() / "spanwright-line-survey";
    std::filesystem::create_directories(dir);
    std::ofstream(dir / "towers.csv", std::ios::binary)
        << "name,chainage,height,hold\nA,0,18,dead end\nB,300,18,dead end\n";
    std::ofstream(dir / "both.ini", std::ios::binary)
        << "[line]\nconductor = Drake\nstructures = towers.csv\n[stringing]\ntension = 20 kN\n"
           "[structure C]\nchainage = 600\nground = 0\nheight = 18\nhold = dead end\n";
    CHECK_THROWS_WITH(sw::read_line((dir / "both.ini").string()),
                      (dir / "both.ini").string() +
                          ", line 3: give the structures in a survey or in [structure] sections, "
                          "not both");
    std::ofstream(dir / "bare.ini", std::ios::binary)
        << "[line]\nconductor = Drake\nstructures = towers.csv\n[stringing]\ntension = 20 kN\n";
    CHECK_THROWS_WITH(sw::read_line((dir / "bare.ini").string()),
                      (dir / "bare.ini").string() +
                          ", line 3: structure A needs its ground, or the line a profile");
}

TEST_CASE("a mistyped key or section is answered with the one meant") {
    CHECK(message("[line]\ncondutor = Drake\nspans = 300\n[stringing]\ntension = 2 kN\n") ==
          "line 2: [line] has no key condutor; did you mean conductor?");
    CHECK(message("[line]\nconductor = Drake\nspans = 300\n[stringin]\ntension = 2 kN\n") ==
          "line 4: no section [stringin]; did you mean [stringing]?");
}

TEST_CASE("a line may name a library of its own conductors, searched first") {
    auto dir = std::filesystem::temp_directory_path() / "spanwright-line-library";
    std::filesystem::create_directories(dir / "library");
    std::filesystem::copy_file(std::string(SPANWRIGHT_EXAMPLES) + "/library/yard-stock.ini",
                               dir / "library" / "yard-stock.ini",
                               std::filesystem::copy_options::overwrite_existing);
    std::ofstream(dir / "tap.ini", std::ios::binary)
        << "[line]\nconductor = Waxwing\nlibrary = library/yard-stock.ini\nspans = 400, 380\n"
           "[stringing]\ntension = 6 kN\n"
           "[shield]\nconductor = Drake 2019\nabove = 3\ntension = 9 kN\n";
    sw::Line l = sw::read_line((dir / "tap.ini").string());
    CHECK(l.conductor.title() == "ACSR Waxwing");
    CHECK_THAT(l.conductor.core, WithinAbs(7.5e-6, 1e-15));
    REQUIRE(l.shield.has_value());
    CHECK(l.shield->conductor.title() == "ACSR Drake 2019");
    CHECK_THAT(l.shield->conductor.strength, WithinAbs(136500, 1e-9));
    CHECK_THAT(l.shield->conductor.creep, WithinAbs(0.0002, 1e-15));
    // a library that names something else, or nothing, is refused by name
    std::ofstream(dir / "bad.ini", std::ios::binary) << "[cable X]\nbase = Drake\n";
    std::ofstream(dir / "uses-bad.ini", std::ios::binary)
        << "[line]\nconductor = X\nlibrary = bad.ini\nspans = 300\n[stringing]\ntension = 6 kN\n";
    CHECK_THROWS_WITH(sw::read_line((dir / "uses-bad.ini").string()),
                      (dir / "bad.ini").string() +
                          ", line 1: a library holds [conductor NAME] sections, not [cable x]");
    std::ofstream(dir / "lost.ini", std::ios::binary)
        << "[line]\nconductor = X\nlibrary = none.ini\nspans = 300\n[stringing]\ntension = 6 kN\n";
    CHECK_THROWS_WITH(sw::read_line((dir / "lost.ini").string()),
                      (dir / "none.ini").string() + ": cannot read the file");
}

TEST_CASE("objects beside the line are read with their names as written") {
    std::string base = "[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n";
    sw::Line l = sw::parse_line(base +
                                "[object Grain Bin 3]\nchainage = 120\noffset = 25 ft\n"
                                "top = 212.4 m\nclearance = 10 ft\n");
    REQUIRE(l.objects.size() == 1);
    CHECK(l.objects[0].name == "Grain Bin 3");
    CHECK_THAT(l.objects[0].offset, WithinAbs(7.62, 1e-12));
    CHECK_THAT(l.objects[0].clearance, WithinAbs(3.048, 1e-12));
    CHECK(message(base + "[object shed]\nchainage = 120\noffset = 5\ntop = 200\n") ==
          "line 6: object shed needs its clearance");
    CHECK(
        message(base + "[object shed]\nchainage = 120\noffset = 0\ntop = 200\nclearance = 3\n") ==
        "line 6: an object stands to the side of the conductor and needs a clearance greater than "
        "nothing");
}

TEST_CASE("a line file may say the units it is shown in") {
    std::string body = "conductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n";
    CHECK(sw::parse_line("[line]\nunits = US\n" + body).units == sw::units::System::us);
    CHECK(sw::parse_line("[line]\n" + body).units == sw::units::System::si);
    CHECK(message("[line]\nunits = imperial\n" + body) ==
          "line 2: units is si or us, not imperial");
}

TEST_CASE("load factors of the file's own") {
    std::string base = "[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n";
    sw::Line l = sw::parse_line(base + "[loads]\nwind = 1.75\n");
    CHECK(l.load_factors[0] == 1.5);
    CHECK(l.load_factors[1] == 1.75);
    CHECK(message(base + "[loads]\ntension = 0.5\n") ==
          "line 7: tension is a load factor from 1 to 5");
}

TEST_CASE("the years a line's conductor creeps for") {
    std::string head = "[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n";
    CHECK(sw::parse_line(head).stringing.creep_years == 10);
    CHECK(sw::parse_line(head + "creep years = 30\n").stringing.creep_years == 30);
    CHECK(message(head + "creep years = 200\n") ==
          "line 6: creep years is a service life from 1 to 80 years");
}
