#include "spanwright/drawing.hpp"

#include <catch2/catch_test_macros.hpp>

#include "spanwright/error.hpp"

namespace {

sw::Line ridge() {
    return sw::read_line(std::string(SPANWRIGHT_EXAMPLES) + "/ridge-crossing.ini");
}

std::size_t count(const std::string& text, const std::string& piece) {
    std::size_t n = 0;
    for (std::size_t at = text.find(piece); at != std::string::npos;
         at = text.find(piece, at + 1)) {
        ++n;
    }
    return n;
}

}  // namespace

TEST_CASE("a profile draws the ground, its clearance, the structures and each case") {
    sw::Line l = ridge();
    sw::SagTension st = sw::sag_tension(l);
    std::string svg = sw::profile_svg(l, st, {});
    CHECK(svg.starts_with("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"998.4\""));
    CHECK(svg.ends_with("</svg>\n"));
    CHECK(count(svg, "class=\"ground\"") == 1);
    CHECK(count(svg, "class=\"clearance\"") == 1);
    CHECK(count(svg, "class=\"structure\"") == 5);
    CHECK(count(svg, "class=\"crossing\"") == 2);
    CHECK(count(svg, "class=\"conductor\"") == st.cases.size());
    CHECK(count(svg, "stroke-width=\"4\"") == 2);
    CHECK(svg.find("<title>Ridge Crossing</title>") != std::string::npos);
    CHECK(svg.find(">heights 5 times lengths</text>") != std::string::npos);
    // every element opened is closed
    CHECK(count(svg, "<text") == count(svg, "</text>"));
}

TEST_CASE("only the cases asked for are drawn, at the scale asked for") {
    sw::Line l = ridge();
    sw::SagTension st = sw::sag_tension(l);
    sw::DrawingStyle style;
    style.cases = {"hot"};
    style.scale = 0.4;
    style.exaggeration = 10;
    std::string svg = sw::profile_svg(l, st, style);
    CHECK(count(svg, "class=\"conductor\"") == 1);
    CHECK(svg.find("width=\"539.2\"") != std::string::npos);
    CHECK(svg.find(">hot</text>") != std::string::npos);
    CHECK(svg.find(">heavy</text>") == std::string::npos);
    style.cases = {"blizzard"};
    CHECK_THROWS_AS(sw::profile_svg(l, st, style), sw::InputError);
    style.cases = {};
    style.exaggeration = 0.5;
    CHECK_THROWS_AS(sw::profile_svg(l, st, style), sw::DesignError);
}

TEST_CASE("names are escaped, and a line with no profile cannot be drawn") {
    sw::Line l = ridge();
    l.name = "A & B <north>";
    l.ground_clearance = 0;
    l.crossings.clear();
    sw::SagTension st = sw::sag_tension(l);
    std::string svg = sw::profile_svg(l, st, {});
    CHECK(svg.find("<title>A &amp; B &lt;north&gt;</title>") != std::string::npos);
    CHECK(count(svg, "class=\"clearance\"") == 0);
    sw::Line bare =
        sw::parse_line("[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n");
    CHECK_THROWS_AS(sw::profile_svg(bare, sw::sag_tension(bare), {}), sw::DesignError);
}
