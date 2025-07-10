#include "spanwright/report.hpp"

#include <catch2/catch_test_macros.hpp>

#include "spanwright/units.hpp"

namespace {

sw::Line ridge() {
    return sw::read_line(std::string(SPANWRIGHT_EXAMPLES) + "/ridge-crossing.ini");
}

bool has(const std::string& text, const std::string& piece) {
    return text.find(piece) != std::string::npos;
}

}  // namespace

TEST_CASE("a report on a sound line finds nothing and notes the dampers") {
    sw::Report r = sw::report(ridge());
    CHECK(r.findings.empty());
    REQUIRE(r.notes.size() == 1);
    CHECK(r.markdown.starts_with("# Ridge Crossing\n\nWorked by spanwright "));
    CHECK(
        has(r.markdown, "## Findings\n\nNothing wants attention.\n\n## Notes\n\n- the conductor"));
    for (const char* section : {"## Conductor and stringing", "## Sags and tensions", "## Limits",
                                "## Clearance", "## Structures", "## Vibration"}) {
        INFO(section);
        CHECK(has(r.markdown, section));
    }
    CHECK(has(r.markdown, "| strung final, governs | 18% |"));
    CHECK(has(r.markdown, "| Hollow Brook | hot | 6.87 | 6.50 |\n"));
    CHECK(has(r.markdown, "| 12 | 292.50 | 445.97 | 35.1 deg |\n"));
}

TEST_CASE("a report lists what wants attention first") {
    sw::Line l = ridge();
    l.ground_clearance = 7.5;
    l.crossings[1].clearance = 7.5;
    l.swing_limit = 0.6;
    l.structures[2].ground -= 30;
    l.spans[1].rise -= 30;
    l.spans[2].rise += 30;
    sw::Report r = sw::report(l);
    REQUIRE_FALSE(r.findings.empty());
    std::string all;
    for (const sw::Finding& f : r.findings) {
        all += f.what + "\n";
    }
    CHECK(has(all, "of the ground under hot, short of 7.50 m"));
    CHECK(has(all, "of Hollow Brook, short of 7.50 m"));
    CHECK(has(all, "swings "));
    CHECK(has(all, ", past its limit of 34.4 deg"));
    CHECK(r.markdown.find("## Findings\n\n- ") < r.markdown.find("## Conductor"));
}

TEST_CASE("a report on a line of spans alone has no clearance or structures") {
    sw::Line l = sw::read_line(std::string(SPANWRIGHT_EXAMPLES) + "/kettle-creek.ini");
    sw::Report r = sw::report(l);
    CHECK_FALSE(has(r.markdown, "## Clearance"));
    CHECK_FALSE(has(r.markdown, "## Structures"));
    CHECK_FALSE(has(r.markdown, "## Limits"));
    CHECK(has(r.markdown, "ACSR Drake, 26/7, 468.5 mm2, 28.14 mm across, rated 140.10 kN."));
    sw::units::ShowIn us(sw::units::System::us);
    CHECK(
        has(sw::report(l).markdown, "ACSR Drake, 26/7, 795.0 kcmil of aluminium, 1.108 in across"));
}

TEST_CASE("a limit the file's own tension breaks is a finding") {
    sw::Line l = ridge();
    l.stringing.horizontal = 22000;
    sw::Report r = sw::report(l);
    REQUIRE(r.findings.size() == 2);
    CHECK(r.findings[0].what.starts_with("the strung final tension, "));
    CHECK(has(r.findings[0].what, ", is over its limit of 17.93 kN"));
    // pulled tighter, the conductor lifts the dead end below its neighbour in the gale
    CHECK(r.findings[1].what == "the conductor pulls structure 14 up under gale");
}

TEST_CASE("an object the conductor blows too near is a finding") {
    sw::Line l = ridge();
    l.objects[0].clearance = 7;
    sw::Report r = sw::report(l);
    REQUIRE(r.findings.size() == 1);
    CHECK(r.findings[0].what ==
          "the conductor blows within 6.40 m of Hollow Brook barn under heavy, "
          "short of 7.00 m");
}

TEST_CASE(
    "a report carries the stringing chart, and the clipping offsets of a line on structures") {
    sw::Report r = sw::report(ridge());
    CHECK(has(r.markdown,
              "## Stringing chart\n\nThe new conductor bare and in still air, each "
              "span's sag in m.\n\n| temperature (C) | H (kN) | 10-11 | 11-12 | 12-13 | "
              "13-14 |\n"));
    CHECK(has(r.markdown, "| 0.0 | 20.78 | 5.14 | 6.62 | 4.98 | 5.57 |\n"));
    CHECK(has(r.markdown,
              "## Clipping offsets\n\nSagged in blocks at 15.0 C, each clamp moves from "
              "its mark toward the structure named.\n\n"));
    CHECK(has(r.markdown, "| 11 | 9.0 | 10 |\n| 12 | 6.0 | 11 |\n| 13 | 3.4 | 14 |\n"));
    // a line of spans alone has its chart and no clamps to move
    sw::Report spans =
        sw::report(sw::read_line(std::string(SPANWRIGHT_EXAMPLES) + "/kettle-creek.ini"));
    CHECK(has(spans.markdown, "## Stringing chart\n"));
    CHECK(has(spans.markdown, "| temperature (C) | H (kN) | 1 | 2 | 3 | 4 | 5 |\n"));
    CHECK_FALSE(has(spans.markdown, "## Clipping offsets"));
    sw::units::ShowIn us(sw::units::System::us);
    CHECK(has(sw::report(ridge()).markdown, "| structure | offset (in) | toward |\n"));
}

TEST_CASE("a report on a line that wants dampers says how many a span and where") {
    sw::Report r = sw::report(ridge());
    CHECK(has(r.markdown,
              "; it wants dampers.\n\n| span | length (m) | a side | from the clamp (m) |\n"));
    CHECK(has(r.markdown, "| 11-12 | 313.00 | 1 | "));
}
