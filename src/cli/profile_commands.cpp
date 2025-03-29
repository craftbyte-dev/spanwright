#include <string>

#include "commands.hpp"
#include "spanwright/clearance.hpp"
#include "spanwright/cli.hpp"
#include "spanwright/drawing.hpp"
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

}  // namespace

int clearance_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    Line line = load_line(args);
    SagTension st = sag_tension(line);
    std::vector<Lowest> low = clearances(line, st);
    double needed = line.ground_clearance;
    std::size_t least = 0;
    bool short_of = false;
    for (std::size_t i = 0; i < low.size(); ++i) {
        if (low[i].clearance() < low[least].clearance()) {
            least = i;
        }
        short_of = short_of || (needed > 0 && low[i].clearance() < needed);
    }
    std::vector<CrossingCheck> over = crossings(line, st);
    for (const CrossingCheck& c : over) {
        short_of = short_of || !c.enough();
    }
    if (as_json) {
        json::Value crossed = json::Value::array();
        for (const CrossingCheck& c : over) {
            crossed.add(json::Value::object()
                            .put("crossing", c.crossing.name)
                            .put("case", c.lowest.weather)
                            .put("chainage_m", c.lowest.chainage)
                            .put("conductor_m", c.lowest.conductor)
                            .put("surface_m", c.lowest.ground)
                            .put("clearance_m", c.lowest.clearance())
                            .put("needed_m", c.crossing.clearance)
                            .put("enough", c.enough()));
        }
        json::Value spans = json::Value::array();
        for (const Lowest& l : low) {
            spans.add(json::Value::object()
                          .put("span", span_name(line, l.span))
                          .put("case", l.weather)
                          .put("chainage_m", l.chainage)
                          .put("conductor_m", l.conductor)
                          .put("ground_m", l.ground)
                          .put("clearance_m", l.clearance())
                          .put("enough", needed <= 0 || l.clearance() >= needed));
        }
        json::Value doc = document("clearance");
        doc.put("line", line.name)
            .put("needed_m", needed)
            .put("spans", spans)
            .put("crossings", crossed);
        io.out << doc.str();
        return short_of ? findings : ok;
    }
    io.out << line.name << ": the lowest the conductor comes to the ground in each span, final\n";
    if (needed > 0) {
        io.out << "it must keep " << show(needed, Kind::length) << " clear\n";
    }
    text::Table t({"span", "case", heading("at", Kind::length), heading("conductor", Kind::length),
                   heading("ground", Kind::length), heading("clearance", Kind::length), ""});
    for (const Lowest& l : low) {
        t.row({span_name(line, l.span), l.weather, figure(l.chainage, Kind::length),
               figure(l.conductor, Kind::length), figure(l.ground, Kind::length),
               figure(l.clearance(), Kind::length),
               needed > 0 && l.clearance() < needed ? "short" : ""});
    }
    const Lowest& w = low[least];
    io.out << "\n"
           << t.str() << "\nthe least is " << show(w.clearance(), Kind::length) << " in span "
           << span_name(line, w.span) << " under " << w.weather;
    if (needed > 0) {
        double margin = w.clearance() - needed;
        io.out << ", " << show(std::abs(margin), Kind::length)
               << (margin >= 0 ? " more than needed" : " less than needed");
    }
    io.out << "\n";
    if (over.empty()) {
        return short_of ? findings : ok;
    }
    text::Table x({"crossing", "case", heading("at", Kind::length),
                   heading("conductor", Kind::length), heading("surface", Kind::length),
                   heading("clearance", Kind::length), heading("needed", Kind::length), ""});
    for (const CrossingCheck& c : over) {
        x.row({c.crossing.name, c.lowest.weather, figure(c.lowest.chainage, Kind::length),
               figure(c.lowest.conductor, Kind::length), figure(c.lowest.ground, Kind::length),
               figure(c.lowest.clearance(), Kind::length),
               figure(c.crossing.clearance, Kind::length), c.enough() ? "" : "short"});
    }
    io.out << "\n" << x.str();
    return short_of ? findings : ok;
}

int profile_command(Args& args, Streams& io) {
    DrawingStyle style;
    if (auto cases = args.option("cases")) {
        style.cases = text::split(text::lower(*cases), ',');
    }
    style.exaggeration = args.number("exaggeration").value_or(style.exaggeration);
    style.scale = args.number("scale").value_or(style.scale);
    auto out = args.option("out");
    Line line = load_line(args);
    SagTension st = sag_tension(line);
    std::string svg = profile_svg(line, st, style);
    if (!out) {
        io.out << svg;
        return ok;
    }
    save(*out, svg);
    io.out << "drew " << line.name << " to " << *out << "\n";
    return ok;
}

}  // namespace sw::cli
