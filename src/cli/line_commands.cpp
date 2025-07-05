#include <cmath>
#include <string>

#include "commands.hpp"
#include "spanwright/chart.hpp"
#include "spanwright/cli.hpp"
#include "spanwright/design.hpp"
#include "spanwright/error.hpp"
#include "spanwright/sagging.hpp"
#include "spanwright/sagtension.hpp"
#include "spanwright/text.hpp"
#include "spanwright/units.hpp"

namespace sw::cli {
namespace {

using units::figure;
using units::Kind;
using units::show;
using units::unit_of;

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
        .put("creep_years", line.stringing.creep_years)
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
        if (line.stringing.creep_years != 10) {
            io.out << "final is after " << text::fixed(line.stringing.creep_years, 0)
                   << " years of creep, "
                   << text::fixed(
                          1e6 * creep_after(line.conductor.creep, line.stringing.creep_years), 0)
                   << " millionths against " << text::fixed(1e6 * line.conductor.creep, 0)
                   << " in ten\n";
        }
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
    auto returns = args.whole("stopwatch", 1, 20);
    auto only = args.option("span");
    if (csv && as_json) {
        throw UsageError("give --csv or --json, not both");
    }
    Line line = load_line(args);
    SagTension st = sag_tension(line);
    auto rows = stringing_chart(st, range, final ? Stage::final : Stage::initial);
    // the spans the chart shows: one asked for, or every one
    std::vector<std::size_t> shown;
    if (only) {
        shown.push_back(find_span(line, *only));
    } else {
        for (std::size_t i = 0; i < st.section.spans().size(); ++i) {
            shown.push_back(i);
        }
    }
    // the seconds for the returns asked for, in a span at a horizontal tension
    double weight = line.conductor.weight();
    auto seconds = [&](std::size_t i, double h) {
        catenary::Curve c(st.section.spans()[i], h, weight);
        return sagging::stopwatch(c, line.conductor.mass, *returns);
    };
    if (as_json) {
        json::Value temperatures = json::Value::array();
        for (const ChartRow& r : rows) {
            json::Value sags = json::Value::array();
            for (double sag : r.hang.sags) {
                sags.add(sag);
            }
            json::Value watch = json::Value::array();
            for (std::size_t i = 0; returns && i < r.hang.sags.size(); ++i) {
                watch.add(seconds(i, r.hang.horizontal));
            }
            json::Value row = json::Value::object();
            row.put("temperature_c", r.temperature)
                .put("horizontal_n", r.hang.horizontal)

                .put("ruling_sag_m", r.hang.ruling_sag)
                .put("sags_m", sags);
            if (returns) {
                row.put("stopwatch_s", watch);
            }
            temperatures.add(row);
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
    for (std::size_t i : shown) {
        head.push_back(span_name(line, i));
    }
    if (csv) {
        head[0] = std::string("temperature ") + unit_of(Kind::temperature);
        for (std::size_t i = 3; i < head.size(); ++i) {
            head[i] =
                "span " + head[i] + (returns ? " s" : std::string(" ") + unit_of(Kind::length));
        }
    }
    text::Table t(head);
    std::string out;
    for (const ChartRow& r : rows) {
        std::vector<std::string> row{figure(r.temperature, Kind::temperature),
                                     figure(r.hang.horizontal, Kind::force),
                                     figure(r.hang.ruling_sag, Kind::length)};
        for (std::size_t i : shown) {
            row.push_back(returns ? text::fixed(seconds(i, r.hang.horizontal), 2)
                                  : figure(r.hang.sags[i], Kind::length));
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
           << "ruling span " << show(st.section.ruling(), Kind::length) << "; ";
    if (returns) {
        io.out << "seconds for " << *returns << (*returns == 1 ? " return" : " returns")
               << " of a wave in each span\n\n";
    } else {
        io.out << "sags in " << unit_of(Kind::length) << " for each span\n\n";
    }
    io.out << t.str();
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

int spans_command(Args& args, Streams& io) {
    auto name = args.option("case");
    auto at = args.quantity("temperature", Kind::temperature);
    bool fresh = args.flag("new");
    bool as_json = args.flag("json");
    bool csv = args.flag("csv");
    if (name && at) {
        throw UsageError("give the --case or a --temperature, not both");
    }
    if (csv && as_json) {
        throw UsageError("give --csv or --json, not both");
    }
    return each_section(args, io, as_json || csv, [&](const Line& line) -> int {
        SagTension st = sag_tension(line);
        // a weather case of the file's, or the bare conductor in still air at a temperature
        Case c = st.find(name ? text::lower(*name) : "strung");
        if (at) {
            Weather bare;
            bare.name = "bare at " + show(*at, Kind::temperature);
            bare.temperature = *at;
            c.weather = bare;
            c.load = load(line.conductor, bare);
            c.initial = hang(st.section, st.initial, c.load.resultant, *at);
            c.final = hang(st.section, st.final, c.load.resultant, *at);
        }
        const Hang& h = c.at(fresh ? Stage::initial : Stage::final);
        std::vector<catenary::Curve> curves = st.section.curves(h.horizontal, c.load.resultant);
        if (csv) {
            const char* l = unit_of(Kind::length);
            const char* f = unit_of(Kind::force);
            io.out << "span,length " << l << ",rise " << l << ",conductor " << l << ",sag " << l
                   << ",at " << l << ",low point " << l << ",near " << f << ",far " << f << "\n";
            for (std::size_t i = 0; i < curves.size(); ++i) {
                const catenary::Curve& k = curves[i];
                io.out << span_name(line, i) << "," << figure(k.span().length, Kind::length) << ","
                       << figure(k.span().rise, Kind::length) << ","
                       << figure(k.arc_length(), Kind::length) << ","
                       << figure(k.sag(), Kind::length) << ","
                       << figure(k.sag_point(), Kind::length) << ","
                       << figure(k.low_point(), Kind::length) << ","
                       << figure(k.near_tension(), Kind::force) << ","
                       << figure(k.far_tension(), Kind::force) << "\n";
            }
            return ok;
        }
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
