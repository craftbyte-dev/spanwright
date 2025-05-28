#include <cmath>
#include <string>

#include "commands.hpp"
#include "spanwright/chart.hpp"
#include "spanwright/cli.hpp"
#include "spanwright/design.hpp"
#include "spanwright/error.hpp"
#include "spanwright/report.hpp"
#include "spanwright/sagging.hpp"
#include "spanwright/sagtension.hpp"
#include "spanwright/shield.hpp"
#include "spanwright/text.hpp"
#include "spanwright/units.hpp"

namespace sw::cli {
namespace {

using units::figure;
using units::Kind;
using units::show;
using units::unit_of;

std::string heading(const char* what, Kind kind) {
    return std::string(what) + " " + unit_of(kind);
}

json::Value hang_json(const Hang& h) {
    json::Value sags = json::Value::array();
    for (double s : h.sags) {
        sags.add(s);
    }
    json::Value v = json::Value::object();
    v.put("horizontal_n", h.horizontal)
        .put("greatest_n", h.greatest)
        .put("average_n", h.average)
        .put("ruling_sag_m", h.ruling_sag)
        .put("sags_m", sags);
    return v;
}

int sag_json(const Line& line, const SagTension& st, Streams& io) {
    json::Value spans = json::Value::array();
    for (const catenary::Span& s : st.section.spans()) {
        spans.add(json::Value::object().put("length_m", s.length).put("rise_m", s.rise));
    }
    json::Value cases = json::Value::array();
    for (const Case& c : st.cases) {
        cases.add(json::Value::object()
                      .put("name", c.weather.name)
                      .put("temperature_c", c.weather.temperature)
                      .put("ice_m", c.weather.ice)
                      .put("wind_pa", c.weather.wind)
                      .put("load_n_per_m", c.load.resultant)
                      .put("initial", hang_json(c.initial))
                      .put("final", hang_json(c.final)));
    }
    json::Value doc = document("sag");
    doc.put("line", line.name)
        .put("conductor", line.conductor.title())
        .put("rated_strength_n", line.conductor.strength)
        .put("stringing_temperature_c", line.stringing.temperature)
        .put("stringing_horizontal_n", st.cases.front().initial.horizontal)
        .put("ruling_span_m", st.section.ruling())
        .put("spans", spans)
        .put("cases", cases);
    io.out << doc.str();
    return ok;
}

}  // namespace

int sag_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    return each_section(args, io, as_json, [&](const Line& line) -> int {
        SagTension st = sag_tension(line);
        if (as_json) {
            return sag_json(line, st, io);
        }
        const Section& s = st.section;
        io.out << line.name << ": " << line.conductor.title() << " strung to "
               << show(st.cases.front().initial.horizontal, Kind::force) << " at "
               << show(line.stringing.temperature, Kind::temperature)
               << (line.stringing.horizontal > 0 ? "" : ", the most its limits allow") << "\n"
               << "ruling span " << show(s.ruling(), Kind::length) << " over " << s.spans().size()
               << (s.spans().size() == 1 ? " span, " : " spans, ") << show(s.length(), Kind::length)
               << "\n\n";
        text::Table t({"case", unit_of(Kind::temperature), "ice " + thin_unit(),
                       heading("wind", Kind::pressure), heading("load", Kind::load),
                       heading("H", Kind::force), "final", heading("greatest", Kind::force),
                       "RTS %", heading("sag", Kind::length), "final"});
        for (const Case& c : st.cases) {
            t.row({c.weather.name, figure(c.weather.temperature, Kind::temperature),
                   thin(c.weather.ice), figure(c.weather.wind, Kind::pressure),
                   figure(c.load.resultant, Kind::load), figure(c.initial.horizontal, Kind::force),
                   figure(c.final.horizontal, Kind::force), figure(c.initial.greatest, Kind::force),
                   text::fixed(100 * c.initial.greatest / line.conductor.strength, 1),
                   figure(c.initial.ruling_sag, Kind::length),
                   figure(c.final.ruling_sag, Kind::length)});
        }
        io.out << t.str()
               << "new and final, once the conductor has crept or been stretched by its worst "
                  "load\n";
        if (line.conductor.bimetallic) {
            double average = st.cases.front().final.average;
            io.out << "the aluminium goes slack above "
                   << show(knee(line.conductor, average), Kind::temperature)
                   << " final, where the core carries the conductor alone\n";
        }
        for (const Weather& w : line.weather) {
            if (w.current > 0) {
                double air = std::isnan(w.air) ? line.rating.air.temperature : w.air;
                io.out << w.name << ": " << show(w.current, Kind::current) << " in air at "
                       << show(air, Kind::temperature) << " runs the conductor at "
                       << show(w.temperature, Kind::temperature) << "\n";
            }
        }
        io.out << "\n";
        bool standing = !line.structures.empty();
        std::vector<std::string> head{"span", heading("length", Kind::length)};
        if (standing) {
            head.push_back(heading("rise", Kind::length));
        }
        for (const Case& c : st.cases) {
            head.push_back(c.weather.name);
        }
        text::Table spans(head);
        for (std::size_t i = 0; i < s.spans().size(); ++i) {
            std::vector<std::string> row{span_name(line, i),
                                         figure(s.spans()[i].length, Kind::length)};
            if (standing) {
                row.push_back(figure(s.spans()[i].rise, Kind::length));
            }
            for (const Case& c : st.cases) {
                row.push_back(figure(c.final.sags[i], Kind::length));
            }
            spans.row(row);
        }
        io.out << spans.str() << "final sags in " << unit_of(Kind::length) << "\n";
        return ok;
    });
}

int chart_command(Args& args, Streams& io) {
    ChartRange range;
    range.from = args.quantity("from", Kind::temperature).value_or(range.from);
    range.to = args.quantity("to", Kind::temperature).value_or(range.to);
    if (auto step = args.option("step")) {
        try {
            range.step = units::temperature_difference(*step);
        } catch (const InputError& e) {
            throw UsageError("--step: " + e.detail());
        }
    }
    bool final = args.flag("final");
    bool csv = args.flag("csv");
    bool as_json = args.flag("json");
    if (csv && as_json) {
        throw UsageError("give --csv or --json, not both");
    }
    Line line = load_line(args);
    SagTension st = sag_tension(line);
    auto rows = stringing_chart(st, range, final ? Stage::final : Stage::initial);
    if (as_json) {
        json::Value temperatures = json::Value::array();
        for (const ChartRow& r : rows) {
            json::Value sags = json::Value::array();
            for (double sag : r.hang.sags) {
                sags.add(sag);
            }
            temperatures.add(json::Value::object()
                                 .put("temperature_c", r.temperature)
                                 .put("horizontal_n", r.hang.horizontal)
                                 .put("ruling_sag_m", r.hang.ruling_sag)
                                 .put("sags_m", sags));
        }
        json::Value spans = json::Value::array();
        for (std::size_t i = 0; i < st.section.spans().size(); ++i) {
            spans.add(json::Value::object()
                          .put("span", span_name(line, i))
                          .put("length_m", st.section.spans()[i].length));
        }
        json::Value doc = document("chart");
        doc.put("line", line.name)
            .put("conductor", line.conductor.title())
            .put("stage", final ? "final" : "new")
            .put("ruling_span_m", st.section.ruling())
            .put("spans", spans)
            .put("temperatures", temperatures);
        io.out << doc.str();
        return ok;
    }
    std::vector<std::string> head{unit_of(Kind::temperature), heading("H", Kind::force),
                                  heading("ruling", Kind::length)};
    for (std::size_t i = 0; i < st.section.spans().size(); ++i) {
        head.push_back(std::to_string(i + 1));
    }
    if (csv) {
        head[0] = std::string("temperature ") + unit_of(Kind::temperature);
        for (std::size_t i = 3; i < head.size(); ++i) {
            head[i] = "span " + head[i] + " " + unit_of(Kind::length);
        }
    }
    text::Table t(head);
    std::string out;
    for (const ChartRow& r : rows) {
        std::vector<std::string> row{figure(r.temperature, Kind::temperature),
                                     figure(r.hang.horizontal, Kind::force),
                                     figure(r.hang.ruling_sag, Kind::length)};
        for (double sag : r.hang.sags) {
            row.push_back(figure(sag, Kind::length));
        }
        if (csv) {
            std::string joined;
            for (const std::string& cell : row) {
                joined += (joined.empty() ? "" : ",") + cell;
            }
            out += joined + "\n";
        } else {
            t.row(row);
        }
    }
    if (csv) {
        std::string joined;
        for (const std::string& cell : head) {
            joined += (joined.empty() ? "" : ",") + cell;
        }
        io.out << joined << "\n" << out;
        return ok;
    }
    io.out << line.name << ": " << line.conductor.title() << (final ? ", final" : ", new")
           << ", bare and in still air\n"
           << "ruling span " << show(st.section.ruling(), Kind::length) << "; sags in "
           << unit_of(Kind::length) << " for each span\n\n"
           << t.str();
    return ok;
}

int sagging_command(Args& args, Streams& io) {
    auto which = args.option("span");
    auto at = args.quantity("temperature", Kind::temperature);
    int returns = args.whole("returns", 1, 20).value_or(3);
    auto below = args.quantity("below", Kind::length);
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

int vibration_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    return each_section(args, io, as_json, [&](const Line& line) -> int {
        SagTension st = sag_tension(line);
        double t = std::isnan(line.everyday) ? line.stringing.temperature : line.everyday;
        double w = line.conductor.weight();
        double h = st.final.horizontal(w, t);
        double constant = h / w;
        double safe = vibration::safe_constant(line.terrain);
        if (as_json) {
            json::Value spans = json::Value::array();
            for (std::size_t i = 0; i < line.spans.size(); ++i) {
                vibration::Dampers x = vibration::dampers(line.conductor, h, line.spans[i].length);
                spans.add(json::Value::object()
                              .put("span", span_name(line, i))
                              .put("dampers_a_side", constant > safe ? x.count : 0)
                              .put("placement_m", x.placement));
            }
            json::Value doc = document("vibration");
            doc.put("line", line.name)
                .put("everyday_c", t)
                .put("horizontal_n", h)
                .put("constant_m", constant)
                .put("safe_constant_m", safe)
                .put("lowest_hz", vibration::frequency(line.conductor, 1))
                .put("highest_hz", vibration::frequency(line.conductor, 7))
                .put("spans", spans);
            io.out << doc.str();
            return ok;
        }
        const char* terrains[] = {"", "open flat", "open with few obstacles", "open with obstacles",
                                  "built up, hilly or wooded"};
        io.out << line.name << ": " << line.conductor.title() << " final at "
               << show(t, Kind::temperature) << ", " << show(h, Kind::force) << " horizontal\n"
               << "H/w " << show(constant, Kind::length) << " against " << show(safe, Kind::length)
               << " for ground " << terrains[static_cast<int>(line.terrain)] << ": "
               << (constant > safe ? "it needs dampers" : "safe undamped") << "\n"
               << "winds of 1 to 7 m/s set it singing at "
               << text::fixed(vibration::frequency(line.conductor, 1), 1) << " to "
               << text::fixed(vibration::frequency(line.conductor, 7), 1) << " Hz, in loops of "
               << show(vibration::loop_length(line.conductor, h,
                                              vibration::frequency(line.conductor, 7)),
                       Kind::length)
               << " to "
               << show(vibration::loop_length(line.conductor, h,
                                              vibration::frequency(line.conductor, 1)),
                       Kind::length)
               << "\n";
        if (constant <= safe) {
            return ok;
        }
        text::Table d({"span", heading("length", Kind::length), "dampers",
                       heading("from clamp", Kind::length)});
        for (std::size_t i = 0; i < line.spans.size(); ++i) {
            vibration::Dampers x = vibration::dampers(line.conductor, h, line.spans[i].length);
            d.row({span_name(line, i), figure(line.spans[i].length, Kind::length),
                   std::to_string(x.count) + " a side", figure(x.placement, Kind::length)});
        }
        io.out << "\n" << d.str();
        return ok;
    });
}

int report_command(Args& args, Streams& io) {
    auto out = args.option("out");
    std::vector<Line> parts = load_sections(args, false);
    // one document for the whole line, a part of it for each section
    std::string markdown;
    std::string overview;
    std::size_t found = 0;
    for (std::size_t k = 0; k < parts.size(); ++k) {
        Report r = report(parts[k]);
        found += r.findings.size();
        if (parts.size() > 1) {
            const Line& p = parts[k];
            overview += "| " + std::to_string(k + 1) + " | " + p.structures.front().name + " to " +
                        p.structures.back().name + " | " + std::to_string(p.spans.size()) + " | " +
                        figure(Section(p.spans).ruling(), Kind::length) + " | " +
                        std::to_string(r.findings.size()) + " |\n";
        }
        std::string text = r.markdown;
        if (parts.size() > 1) {
            const Line& p = parts[k];
            // each section's title says which it is, and its headings sit one level down
            std::string title = "# " + p.name + ", section " + std::to_string(k + 1) + " of " +
                                std::to_string(parts.size()) + ": " + p.structures.front().name +
                                " to " + p.structures.back().name + "\n";
            text = title + text.substr(text.find('\n') + 1);
            for (std::size_t at = text.find("\n## "); at != std::string::npos;
                 at = text.find("\n## ", at + 4)) {
                text.insert(at + 1, "#");
            }
        }
        markdown += "\n" + text;
    }
    if (parts.size() > 1) {
        markdown = "# " + parts.front().name + "\n\nThe line has " + std::to_string(parts.size()) +
                   " tension sections, each strung and worked on its own ruling span.\n\n" +
                   "| section | from and to | spans | ruling span (" + unit_of(Kind::length) +
                   ") | findings |\n| --- | --- | ---: | ---: | ---: |\n" + overview + markdown;
    } else {
        markdown.erase(0, 1);
    }
    if (!out) {
        io.out << markdown;
    } else {
        save(*out, markdown);
        io.out << "wrote the report on " << parts.front().name << " to " << *out << ", " << found
               << (found == 1 ? " finding" : " findings") << "\n";
    }
    return found == 0 ? ok : findings;
}

int check_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    std::vector<Line> parts = load_sections(args, false);
    std::vector<std::string> found;
    std::vector<std::string> notes;
    for (std::size_t k = 0; k < parts.size(); ++k) {
        const Line& line = parts[k];
        std::string where = parts.size() == 1 ? "" : "section " + std::to_string(k + 1) + ": ";
        Report r = report(line);
        for (const Finding& f : r.findings) {
            found.push_back(where + f.what);
        }
        for (const std::string& n : r.notes) {
            notes.push_back(where + n);
        }
        if (line.shield && !line.structures.empty()) {
            std::vector<ShieldSpan> spans = coordinate(line);
            for (std::size_t i = 0; i < spans.size(); ++i) {
                if (spans[i].ratio() > line.shield->ratio || spans[i].separation <= 0) {
                    found.push_back(where + "the shield wire sags " +
                                    text::fixed(100 * spans[i].ratio(), 0) +
                                    "% of the phase in span " + span_name(line, i));
                }
            }
        }
    }
    if (as_json) {
        json::Value list = json::Value::array();
        for (const std::string& f : found) {
            list.add(f);
        }
        json::Value said = json::Value::array();
        for (const std::string& n : notes) {
            said.add(n);
        }
        json::Value doc = document("check");
        doc.put("line", parts.front().name).put("findings", list).put("notes", said);
        io.out << doc.str();
        return found.empty() ? ok : findings;
    }
    io.out << parts.front().name << ": " << found.size()
           << (found.size() == 1 ? " finding" : " findings") << "\n";
    for (const std::string& f : found) {
        io.out << "- " << f << "\n";
    }
    for (const std::string& n : notes) {
        io.out << "note: " << n << "\n";
    }
    return found.empty() ? ok : findings;
}

int spans_command(Args& args, Streams& io) {
    auto name = args.option("case");
    bool fresh = args.flag("new");
    bool as_json = args.flag("json");
    return each_section(args, io, as_json, [&](const Line& line) -> int {
        SagTension st = sag_tension(line);
        const Case& c = st.find(name ? text::lower(*name) : "strung");
        const Hang& h = c.at(fresh ? Stage::initial : Stage::final);
        std::vector<catenary::Curve> curves = st.section.curves(h.horizontal, c.load.resultant);
        if (as_json) {
            json::Value list = json::Value::array();
            for (std::size_t i = 0; i < curves.size(); ++i) {
                const catenary::Curve& k = curves[i];
                list.add(json::Value::object()
                             .put("span", span_name(line, i))
                             .put("length_m", k.span().length)
                             .put("rise_m", k.span().rise)
                             .put("conductor_m", k.arc_length())
                             .put("sag_m", k.sag())
                             .put("sag_at_m", k.sag_point())
                             .put("low_point_m", k.low_point())
                             .put("near_tension_n", k.near_tension())
                             .put("far_tension_n", k.far_tension())
                             .put("near_lift_n", k.near_lift())
                             .put("far_lift_n", k.far_lift()));
            }
            json::Value doc = document("spans");
            doc.put("line", line.name)
                .put("case", c.weather.name)
                .put("stage", fresh ? "new" : "final")
                .put("horizontal_n", h.horizontal)
                .put("spans", list);
            io.out << doc.str();
            return ok;
        }
        io.out << line.name << ": every span under " << c.weather.name << ", "
               << (fresh ? "new" : "final") << ", at " << show(h.horizontal, Kind::force)
               << " horizontal\n\n";
        text::Table t({"span", heading("length", Kind::length), heading("rise", Kind::length),
                       heading("conductor", Kind::length), heading("sag", Kind::length),
                       heading("at", Kind::length), heading("low point", Kind::length),
                       heading("near", Kind::force), heading("far", Kind::force)});
        for (std::size_t i = 0; i < curves.size(); ++i) {
            const catenary::Curve& k = curves[i];
            t.row({span_name(line, i), figure(k.span().length, Kind::length),
                   figure(k.span().rise, Kind::length), figure(k.arc_length(), Kind::length),
                   figure(k.sag(), Kind::length), figure(k.sag_point(), Kind::length),
                   figure(k.low_point(), Kind::length), figure(k.near_tension(), Kind::force),
                   figure(k.far_tension(), Kind::force)});
        }
        io.out << t.str()
               << "the low point is from the near end, past it or before it where it lies off the "
                  "span; the tensions are at each end\n";
        return ok;
    });
}

int measure_command(Args& args, Streams& io) {
    auto which = args.option("span");
    auto sag = args.quantity("sag", Kind::length);
    auto seconds = args.quantity("seconds", Kind::time);
    int returns = args.whole("returns", 1, 20).value_or(3);
    auto at = args.quantity("temperature", Kind::temperature);
    bool final = args.flag("final");
    Line line = load_line(args);
    if (!which || !at) {
        throw UsageError("give the --span measured and the --temperature it was measured at");
    }
    if (sag.has_value() == seconds.has_value()) {
        throw UsageError("give the --sag measured, or the --seconds a stopwatch took, one of them");
    }
    std::size_t i = find_span(line, *which);
    const catenary::Span& span = line.spans[i];
    double w = line.conductor.weight();
    double measured = sag ? *sag : sagging::sag_from_stopwatch(*seconds, returns);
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

int design_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    Line line = load_line(args);
    Design d = design(line);
    double given = line.stringing.horizontal;
    bool over = given > d.stringing() * (1 + 1e-9);
    if (as_json) {
        json::Value limits = json::Value::array();
        for (std::size_t i = 0; i < d.allowances.size(); ++i) {
            const Allowance& a = d.allowances[i];
            limits.add(json::Value::object()
                           .put("case", a.limit.weather)
                           .put("final", a.limit.final)
                           .put("limit", a.limit.written)
                           .put("allowed_n", a.allowed)
                           .put("stringing_n", a.stringing)
                           .put("governs", i == d.governing));
        }
        json::Value doc = document("design");
        doc.put("line", line.name)
            .put("conductor", line.conductor.title())
            .put("limits", limits)
            .put("allowed_stringing_n", d.stringing());
        if (given > 0) {
            doc.put("given_stringing_n", given).put("within_limits", !over);
        }
        io.out << doc.str();
        return over ? findings : ok;
    }
    io.out << line.name << ": " << line.conductor.title() << ", rated "
           << show(line.conductor.strength, Kind::force) << ", ruling span "
           << show(Section(line.spans).ruling(), Kind::length) << "\n\n";
    text::Table t(
        {"case", "limit", heading("allowed", Kind::force), heading("strung to", Kind::force), ""});
    for (std::size_t i = 0; i < d.allowances.size(); ++i) {
        const Allowance& a = d.allowances[i];
        t.row({a.limit.weather + (a.limit.final ? " final" : ""), a.limit.written,
               figure(a.allowed, Kind::force), figure(a.stringing, Kind::force),
               i == d.governing ? "governs" : ""});
    }
    const Allowance& g = d.allowances[d.governing];
    io.out << t.str() << "\nthe limits allow stringing to " << show(g.stringing, Kind::force)
           << " at " << show(line.stringing.temperature, Kind::temperature) << ", set by "
           << g.limit.weather << (g.limit.final ? " final" : "") << "\n";
    if (line.stringing.horizontal == 0) {
        return ok;
    }
    io.out << "the file strings it to " << show(given, Kind::force);
    if (!over) {
        io.out << ", within every limit\n";
        return ok;
    }
    io.out << ", over the limit for";
    SagTension st = sag_tension(line);
    std::string which;
    for (const Allowance& a : d.allowances) {
        if (given > a.stringing) {
            const Case& c = st.find(a.limit.weather);
            double got = c.at(a.limit.final ? Stage::final : Stage::initial).greatest;
            which += std::string(which.empty() ? " " : "; ") + a.limit.weather +
                     (a.limit.final ? " final" : "") + ": " + show(got, Kind::force) + " against " +
                     show(a.allowed, Kind::force) + " allowed";
        }
    }
    io.out << which << "\n";
    return findings;
}

}  // namespace sw::cli
