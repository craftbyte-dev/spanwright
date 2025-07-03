// Works a whole line through the installed headers and library alone, checking the answers, so a
// package that installs but cannot be used fails CI: a line read from text, its stringing found
// from its limits, its sags and tensions, its clearance over a profile, and a rating.
#include <cmath>
#include <cstdio>
#include <string>

#include "spanwright/chart.hpp"
#include "spanwright/clearance.hpp"
#include "spanwright/conductor.hpp"
#include "spanwright/design.hpp"
#include "spanwright/line.hpp"
#include "spanwright/loading.hpp"
#include "spanwright/report.hpp"
#include "spanwright/sagtension.hpp"
#include "spanwright/state.hpp"
#include "spanwright/thermal.hpp"
#include "spanwright/version.hpp"

namespace {

int failures = 0;

void expect(bool ok, const char* what) {
    if (!ok) {
        std::printf("failed: %s\n", what);
        ++failures;
    }
}

}  // namespace

int main() {
    // a Drake across one ruling span, in the heavy district
    const sw::Conductor& drake = sw::find_conductor("Drake");
    sw::Strung strung(drake, {300, 0}, 28000, drake.weight(), 15);
    double heavy = sw::load(drake, sw::district("heavy")).resultant;
    double h = strung.horizontal(heavy, sw::district("heavy").temperature);
    expect(std::isfinite(h) && h > 28000, "the heavy district tightens the conductor");

    // a line whose stringing tension its limits set, standing on level ground
    std::string text =
        "[line]\nname = Package\nconductor = Hawk\n[stringing]\ntemperature = 15 C\n"
        "[limits]\nheavy = 50%\nstrung final = 18%\n[clearance]\nground = 6 m\n"
        "[weather heavy]\ndistrict = heavy\n[weather hot]\ntemperature = 90 C\n"
        "[structure 1]\nchainage = 0\nground = 100\nheight = 16\nhold = dead end\n"
        "[structure 2]\nchainage = 250\nground = 100\nheight = 16\n"
        "[structure 3]\nchainage = 500\nground = 100\nheight = 16\nhold = dead end\n";
    sw::Line line = sw::parse_line(text);
    line.ground = sw::Ground({{0, 100, 0}, {500, 100, 0}});
    expect(sw::tension_sections(line).size() == 1, "two dead ends make one tension section");
    sw::catenary::Curve span({300, 0}, 28000, drake.weight());
    expect(std::abs(span.sag() - 6.4186) < 1e-3, "a Drake at 28 kN sags 6.42 m across 300 m");
    expect(span.near_lift() > 0 && span.far_lift() > 0, "a level span hangs from both ends");
    sw::Design design = sw::design(line);
    expect(design.allowances.size() == 2, "both limits are read");
    sw::SagTension st = sw::sag_tension(line);
    expect(std::abs(st.cases.front().initial.horizontal - design.stringing()) <
               1e-6 * design.stringing(),
           "the line is strung at the tension its limits allow");
    expect(st.find("hot").final.ruling_sag > st.find("heavy").initial.ruling_sag,
           "the hot final conductor sags deepest");
    auto low = sw::clearances(line, st);
    expect(low.size() == 2 && low.front().clearance() > 6, "the conductor clears the ground");

    // the stringing chart crews sag it by, and the report that says nothing wants attention
    auto chart = sw::stringing_chart(st, {-20, 40, 10}, sw::Stage::initial);
    expect(chart.size() == 7, "the chart runs from -20 C to 40 C in steps of ten");
    for (std::size_t i = 1; i < chart.size(); ++i) {
        expect(chart[i].hang.horizontal < chart[i - 1].hang.horizontal,
               "the tension falls as it warms");
    }
    sw::Report report = sw::report(line);
    expect(report.findings.empty(), "the report finds nothing wrong");
    expect(report.markdown.rfind("# Package\n", 0) == 0, "the report is titled by the line");

    // the rating the IEEE 738 example gives its Drake
    sw::thermal::Conditions k;
    k.air = {40, 0.61, 1.5707963267948966, 0};
    k.surface = {0.8, 0.8};
    k.sun = sw::thermal::Sun{};
    double amps = sw::thermal::rating(drake, k, 100);
    expect(std::abs(amps - 1025) < 1, "the Drake of the standard carries 1025 A at 100 C");

    std::printf(
        "spanwright %s: Drake in the heavy district at %.0f N, Hawk strung to %.0f N, "
        "%.1f m clear, %.0f A at 100 C\n",
        sw::version, h, design.stringing(), low.front().clearance(), amps);
    return failures == 0 ? 0 : 1;
}
