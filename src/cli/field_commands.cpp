#include <cmath>
#include <string>

#include "commands.hpp"
#include "spanwright/cli.hpp"
#include "spanwright/error.hpp"
#include "spanwright/sagging.hpp"
#include "spanwright/sagtension.hpp"
#include "spanwright/text.hpp"
#include "spanwright/units.hpp"

namespace sw::cli {

using units::figure;
using units::Kind;
using units::show;
using units::unit_of;

// What a crew does in the field: sag a span, and check one it has sagged.

namespace {

/// The temperature at which a strung conductor hangs at a horizontal tension, bare and still: the
/// tension falls as it warms, so the temperature is found between two that straddle it.
double conductor_temperature(const Strung& model, double weight, double horizontal) {
    double cold = -60;
    double hot = 300;
    if (model.horizontal(weight, cold) < horizontal || model.horizontal(weight, hot) > horizontal) {
        throw DesignError(
            "the designed conductor hangs at that sag at no temperature from -60 C "
            "to 300 C");
    }
    for (int k = 0; k < 80 && hot - cold > 1e-9; ++k) {
        double mid = (cold + hot) / 2;
        (model.horizontal(weight, mid) > horizontal ? cold : hot) = mid;
    }
    return (cold + hot) / 2;
}

}  // namespace

int sagging_command(Args& args, Streams& io) {
    auto which = args.option("span");
    auto at = args.quantity("temperature", Kind::temperature);
    int returns = args.whole("returns", 1, 20).value_or(3);
    auto below = args.quantity("below", Kind::length);
    bool as_json = args.flag("json");
    Line line = load_line(args);
    if (!which) {
        throw UsageError("give the --span to sag, by its number or its structures");
    }
    std::size_t i = find_span(line, *which);
    SagTension st = sag_tension(line);
    double t = at.value_or(line.stringing.temperature);
    double weight = line.conductor.weight();
    double h = st.initial.horizontal(weight, t);
    const catenary::Span& span = line.spans[i];
    catenary::Curve c(span, h, weight);
    if (as_json) {
        json::Value doc = document("sagging");
        doc.put("line", line.name)
            .put("span", span_name(line, i))
            .put("temperature_c", t)
            .put("horizontal_n", h)
            .put("sag_m", c.sag())
            .put("sag_at_m", c.sag_point())
            .put("returns", returns)
            .put("stopwatch_s", sagging::stopwatch(c, line.conductor.mass, returns));
        if (below) {
            sagging::Sight s = sagging::angle_of_sight(c, *below);
            doc.put("below_m", *below).put("sight_rad", s.angle).put("touches_m", s.touches);
        }
        io.out << doc.str();
        return ok;
    }
    io.out << line.name << ", span " << span_name(line, i) << ": "
           << show(span.length, Kind::length)
           << (span.rise == 0 ? ", level"
                              : (span.rise > 0 ? ", rising " : ", falling ") +
                                    show(std::abs(span.rise), Kind::length))
           << ", the new conductor at " << show(t, Kind::temperature) << "\n"
           << "horizontal " << show(h, Kind::force) << "; sag " << show(c.sag(), Kind::length)
           << " below the chord at " << show(c.sag_point(), Kind::length) << " from the near end\n"
           << "stopwatch: " << returns << (returns == 1 ? " return" : " returns") << " in "
           << text::fixed(sagging::stopwatch(c, line.conductor.mass, returns), 2) << " s\n"
           << "targets: sight between marks " << show(c.sag(), Kind::length)
           << " below each attachment\n";
    if (below) {
        sagging::Sight s = sagging::angle_of_sight(c, *below);
        io.out << "angle of sight from " << show(*below, Kind::length)
               << " below the near attachment: " << show(std::abs(s.angle), Kind::angle)
               << (s.angle < 0 ? " down" : " up") << ", touching the conductor "
               << show(s.touches, Kind::length) << " out\n";
    }
    return ok;
}

int measure_command(Args& args, Streams& io) {
    auto which = args.option("span");
    auto sag = args.quantity("sag", Kind::length);
    auto seconds = args.quantity("seconds", Kind::time);
    int returns = args.whole("returns", 1, 20).value_or(3);
    auto at = args.quantity("temperature", Kind::temperature);
    bool final = args.flag("final");
    bool as_json = args.flag("json");
    Line line = load_line(args);
    if (!which) {
        throw UsageError("give the --span measured");
    }
    if (sag.has_value() == seconds.has_value()) {
        throw UsageError("give the --sag measured, or the --seconds a stopwatch took, one of them");
    }
    std::size_t i = find_span(line, *which);
    const catenary::Span& span = line.spans[i];
    double w = line.conductor.weight();
    double measured = sag ? *sag : sagging::sag_from_stopwatch(*seconds, returns);
    if (!at) {
        // with no temperature, the one at which the designed conductor hangs at the sag measured:
        // a sag monitor reading the line's temperature
        SagTension st = sag_tension(line);
        const Strung& model = final ? st.final : st.initial;
        double h = catenary::horizontal_for_sag(span, w, measured);
        double t = conductor_temperature(model, w, h);
        if (as_json) {
            json::Value doc = document("measure");
            doc.put("line", line.name)
                .put("span", span_name(line, i))
                .put("stage", final ? "final" : "new")
                .put("measured_sag_m", measured)
                .put("measured_horizontal_n", h)
                .put("conductor_temperature_c", t);
            io.out << doc.str();
            return ok;
        }
        io.out << line.name << ", span " << span_name(line, i) << ": " << (final ? "final" : "new")
               << "\n"
               << "a sag of " << show(measured, Kind::length) << " is a horizontal tension of "
               << show(h, Kind::force) << "\n"
               << "the designed conductor hangs so at " << show(t, Kind::temperature) << "\n";
        return ok;
    }
    double h = catenary::horizontal_for_sag(span, w, measured);
    SagTension st = sag_tension(line);
    const Strung& model = final ? st.final : st.initial;
    double designed = model.horizontal(w, *at);
    catenary::Curve wanted(span, designed, w);
    catenary::Curve found(span, h, w);
    // the horizontal tension is the section's, so the section is taken back to the stringing
    // temperature on its ruling span: the same conductor at the same stage, cut to hang at the
    // measured tension there
    catenary::Span ruling = st.section.ruling_span();
    catenary::Curve as_ruling(ruling, h, w);
    double length = as_ruling.arc_length() /
                    model.across(ruling, 1).stretched(as_ruling.average_tension(), *at);
    double strung = model.across(ruling, length).horizontal(w, line.stringing.temperature);
    double strung_design = st.cases.front().at(final ? Stage::final : Stage::initial).horizontal;
    double take_up = found.arc_length() - wanted.arc_length();
    if (as_json) {
        json::Value doc = document("measure");
        doc.put("line", line.name)
            .put("span", span_name(line, i))
            .put("stage", final ? "final" : "new")
            .put("temperature_c", *at)
            .put("measured_sag_m", measured)
            .put("measured_horizontal_n", h)
            .put("designed_sag_m", wanted.midspan_sag())
            .put("designed_horizontal_n", designed)
            .put("strung_n", strung)
            .put("strung_designed_n", strung_design)
            .put("take_up_m", take_up);
        io.out << doc.str();
        return ok;
    }
    io.out << line.name << ", span " << span_name(line, i) << " at " << show(*at, Kind::temperature)
           << ": " << (final ? "final" : "new") << "\n";
    if (seconds) {
        io.out << returns << (returns == 1 ? " return" : " returns") << " in "
               << text::fixed(*seconds, 2) << " s is a sag of " << show(measured, Kind::length)
               << "\n";
    }
    io.out << "measured sag " << show(measured, Kind::length) << ", horizontal "
           << show(h, Kind::force) << "\n"
           << "designed sag " << show(wanted.midspan_sag(), Kind::length) << ", horizontal "
           << show(designed, Kind::force) << "\n"
           << "as found it is strung to " << show(strung, Kind::force) << " at "
           << show(line.stringing.temperature, Kind::temperature) << ", against "
           << show(strung_design, Kind::force) << " designed\n";
    if (std::abs(take_up) < 0.005) {
        io.out << "it hangs as designed\n";
    } else {
        io.out << (take_up > 0 ? "take up " : "let out ") << show(std::abs(take_up), Kind::length)
               << " of conductor in the span to bring it to the design\n";
    }
    return ok;
}

}  // namespace sw::cli
