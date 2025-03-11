#include <string>

#include "commands.hpp"
#include "spanwright/cli.hpp"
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

}  // namespace

int sag_command(Args& args, Streams& io) {
    Line line = load_line(args);
    SagTension st = sag_tension(line);
    const Section& s = st.section;
    io.out << line.name << ": " << line.conductor.title() << " strung to "
           << show(line.stringing.horizontal, Kind::force) << " at "
           << show(line.stringing.temperature, Kind::temperature) << "\n"
           << "ruling span " << show(s.ruling(), Kind::length) << " over " << s.spans().size()
           << (s.spans().size() == 1 ? " span, " : " spans, ") << show(s.length(), Kind::length)
           << "\n\n";
    text::Table t({"case", unit_of(Kind::temperature), "ice " + thin_unit(),
                   heading("wind", Kind::pressure), heading("load", Kind::load),
                   heading("H", Kind::force), heading("greatest", Kind::force), "RTS %",
                   heading("sag", Kind::length)});
    for (const Case& c : st.cases) {
        t.row({c.weather.name, figure(c.weather.temperature, Kind::temperature),
               thin(c.weather.ice), figure(c.weather.wind, Kind::pressure),
               figure(c.load.resultant, Kind::load), figure(c.horizontal, Kind::force),
               figure(c.greatest, Kind::force), text::fixed(100 * c.share(line.conductor), 1),
               figure(c.ruling_sag, Kind::length)});
    }
    io.out << t.str() << "\n";
    std::vector<std::string> head{"span", heading("length", Kind::length)};
    for (const Case& c : st.cases) {
        head.push_back(c.weather.name);
    }
    text::Table spans(head);
    for (std::size_t i = 0; i < s.spans().size(); ++i) {
        std::vector<std::string> row{std::to_string(i + 1),
                                     figure(s.spans()[i].length, Kind::length)};
        for (const Case& c : st.cases) {
            row.push_back(figure(c.sags[i], Kind::length));
        }
        spans.row(row);
    }
    io.out << spans.str() << "sags in " << unit_of(Kind::length) << "\n";
    return ok;
}

}  // namespace sw::cli
