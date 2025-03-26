#include <string>

#include "commands.hpp"
#include "spanwright/clearance.hpp"
#include "spanwright/cli.hpp"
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
    if (as_json) {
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
        doc.put("line", line.name).put("needed_m", needed).put("spans", spans);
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
    return short_of ? findings : ok;
}

}  // namespace sw::cli
