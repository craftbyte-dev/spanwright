#include <string>

#include "commands.hpp"
#include "spanwright/cli.hpp"
#include "spanwright/design.hpp"
#include "spanwright/sagtension.hpp"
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
    Line line = load_line(args);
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
                   heading("H", Kind::force), "final", heading("greatest", Kind::force), "RTS %",
                   heading("sag", Kind::length), "final"});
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
              "load\n\n";
    std::vector<std::string> head{"span", heading("length", Kind::length)};
    for (const Case& c : st.cases) {
        head.push_back(c.weather.name);
    }
    text::Table spans(head);
    for (std::size_t i = 0; i < s.spans().size(); ++i) {
        std::vector<std::string> row{std::to_string(i + 1),
                                     figure(s.spans()[i].length, Kind::length)};
        for (const Case& c : st.cases) {
            row.push_back(figure(c.final.sags[i], Kind::length));
        }
        spans.row(row);
    }
    io.out << spans.str() << "final sags in " << unit_of(Kind::length) << "\n";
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
