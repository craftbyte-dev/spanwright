#include <string>

#include "commands.hpp"
#include "spanwright/cli.hpp"
#include "spanwright/conductor.hpp"
#include "spanwright/loading.hpp"
#include "spanwright/text.hpp"
#include "spanwright/units.hpp"

namespace sw::cli {
namespace {

using units::Kind;

std::string in(double si, const char* unit, Kind kind, int places) {
    return text::fixed(units::express(si, unit, kind), places);
}

}  // namespace

int conductors_command(Args& args, Streams& io) {
    auto family = args.option("family");
    args.finish(0, 0);
    text::Table t({"conductor", "strands", "mm2", "mm", "kg/m", "kN", "GPa", "1e-6/C", "ohm/km"});
    int shown = 0;
    for (const Conductor& c : library()) {
        if (family && text::lower(*family) != text::lower(family_name(c.family))) {
            continue;
        }
        t.row({c.title(), c.stranding, in(c.area, "mm2", Kind::area, 1),
               in(c.diameter, "mm", Kind::length, 2), text::fixed(c.mass, 4),
               in(c.strength, "kN", Kind::force, 1), in(c.modulus, "GPa", Kind::pressure, 1),
               text::fixed(c.expansion * 1e6, 1),
               in(c.cool_resistance, "ohm/km", Kind::resistance, 4)});
        ++shown;
    }
    if (shown == 0) {
        throw UsageError("--family is acsr, acss, aac, aaac or steel, not " + *family);
    }
    io.out << t.str()
           << "area, diameter, mass, rated strength, final modulus, thermal expansion and AC "
              "resistance at 25 C\n";
    return ok;
}

int districts_command(Args& args, Streams& io) {
    args.finish(0, 0);
    text::Table t({"district", "C", "ice mm", "wind Pa", "constant N/m"});
    for (const Weather& w : districts()) {
        t.row({w.name, text::fixed(w.temperature, 1), in(w.ice, "mm", Kind::length, 1),
               text::fixed(w.wind, 1), text::fixed(w.constant, 2)});
    }
    io.out << t.str() << "the NESC's combined ice and wind loading districts of rule 250B\n";
    return ok;
}

int convert_command(Args& args, Streams& io) {
    auto words = args.finish(3, 3);
    // the kind both units belong to; a spelling two kinds share, as kn, goes with the other's
    const Kind kinds[] = {Kind::length,      Kind::area,        Kind::force,      Kind::load,
                          Kind::pressure,    Kind::temperature, Kind::speed,      Kind::angle,
                          Kind::linear_mass, Kind::current,     Kind::resistance, Kind::time};
    const Kind* found = nullptr;
    for (const Kind& k : kinds) {
        if (units::knows(words[1], k) && units::knows(words[2], k)) {
            found = &k;
            break;
        }
    }
    if (!found) {
        throw UsageError(words[1] + " and " + words[2] + " are not units of the same thing");
    }
    auto amount = text::number(words[0]);
    if (!amount) {
        throw UsageError("\"" + words[0] + "\" is not an amount");
    }
    double si = units::parse(words[0] + " " + words[1], *found);
    std::string shown = text::fixed(units::express(si, words[2], *found), 6);
    while (shown.find('.') != std::string::npos && (shown.back() == '0' || shown.back() == '.')) {
        shown.pop_back();
    }
    io.out << words[0] << " " << words[1] << " is " << shown << " " << words[2] << "\n";
    return ok;
}

}  // namespace sw::cli
