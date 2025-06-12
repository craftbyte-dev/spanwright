#include <cmath>
#include <string>

#include "commands.hpp"
#include "spanwright/cli.hpp"
#include "spanwright/text.hpp"
#include "spanwright/thermal.hpp"
#include "spanwright/units.hpp"

namespace sw::cli {
namespace {

using units::Kind;
using units::show;

std::string watts(double w) {
    return text::fixed(w, 2) + " W/m";
}

double share(Args& args, std::string_view name, double fallback) {
    auto v = args.number(name);
    if (v && !(*v >= 0.1 && *v <= 1)) {
        throw UsageError("--" + std::string(name) + " is from 0.1 to 1");
    }
    return v.value_or(fallback);
}

}  // namespace

thermal::Conditions conditions(Args& args) {
    thermal::Conditions k;
    k.air.temperature = args.quantity("air", Kind::temperature).value_or(k.air.temperature);
    k.air.wind = args.quantity("wind", Kind::speed).value_or(k.air.wind);
    k.air.angle = args.quantity("angle", Kind::angle).value_or(k.air.angle);
    k.air.elevation = args.quantity("elevation", Kind::length).value_or(k.air.elevation);
    k.surface.emissivity = share(args, "emissivity", k.surface.emissivity);
    k.surface.absorptivity = share(args, "absorptivity", k.surface.absorptivity);
    auto latitude = args.quantity("latitude", Kind::angle);
    auto day = args.whole("day", 1, 366);
    auto hour = args.number("hour");
    auto azimuth = args.quantity("azimuth", Kind::angle);
    bool hazy = args.flag("hazy");
    if (latitude) {
        thermal::Sun sun;
        sun.latitude = *latitude;
        sun.day = day.value_or(sun.day);
        sun.hour = hour.value_or(sun.hour);
        sun.azimuth = azimuth.value_or(sun.azimuth);
        sun.clear = !hazy;
        k.sun = sun;
    } else if (day || hour || azimuth || hazy) {
        throw UsageError("the sun needs the line's --latitude");
    }
    return k;
}

std::string describe(const thermal::Conditions& k) {
    std::string out = "air " + show(k.air.temperature, Kind::temperature) + ", wind " +
                      show(k.air.wind, Kind::speed) + " at " + show(k.air.angle, Kind::angle) +
                      " to the line";
    if (k.air.elevation != 0) {
        out += ", " + show(k.air.elevation, Kind::length) + " up";
    }
    out += ", emissivity " + text::fixed(k.surface.emissivity, 2) + ", absorptivity " +
           text::fixed(k.surface.absorptivity, 2) + "\n";
    if (!k.sun) {
        return out + "no sun\n";
    }
    thermal::SunPosition p = thermal::position(*k.sun);
    return out + "sun at " + show(p.altitude, Kind::angle) + " altitude and " +
           show(p.azimuth, Kind::angle) + " azimuth, " +
           text::fixed(thermal::solar_flux(*k.sun, k.air.elevation), 0) + " W/m2 under a " +
           (k.sun->clear ? "clear" : "hazy") + " sky\n";
}

int rating_command(Args& args, Streams& io) {
    auto name = args.option("conductor");
    auto hot = args.quantity("temperature", Kind::temperature);
    auto current = args.quantity("current", Kind::current);
    auto from = args.quantity("from", Kind::current);
    auto lasting = args.quantity("for", Kind::time);
    bool as_json = args.flag("json");
    thermal::Conditions k = conditions(args);
    std::vector<std::string> words = args.finish(0, 1);
    if (name.has_value() == !words.empty()) {
        throw UsageError("give the --conductor or a line file, one of them");
    }
    if (hot && current) {
        throw UsageError("give the --temperature or the --current, not both");
    }
    if (from.has_value() != lasting.has_value()) {
        throw UsageError("a step in current needs the current --from and how long it is --for");
    }
    Conductor c;
    if (name) {
        c = find_conductor(*name);
    } else {
        Line line = read_line(words.front());
        units::prefer(line.units);
        c = line.conductor;
    }
    if (as_json) {
        json::Value doc = document("rating");
        doc.put("conductor", c.title())
            .put("air_c", k.air.temperature)
            .put("wind_m_per_s", k.air.wind)
            .put("sun", k.sun.has_value());
        if (from) {
            double limit = hot.value_or(75);
            doc.put("from_a", *from).put("for_s", *lasting);
            if (current) {
                doc.put("current_a", *current)
                    .put("reaches_c", thermal::after(c, k, *from, *current, *lasting));
            } else {
                doc.put("temperature_c", limit)
                    .put("emergency_a", thermal::emergency(c, k, *from, limit, *lasting));
            }
        } else if (current) {
            doc.put("current_a", *current)
                .put("temperature_c", thermal::temperature(c, k, *current));
        } else {
            double t = hot.value_or(75);
            thermal::HeatBalance b = thermal::balance(c, k, t);
            doc.put("temperature_c", t)
                .put("convection_w_per_m", b.convection)
                .put("radiation_w_per_m", b.radiation)
                .put("solar_w_per_m", b.solar)
                .put("rating_a", thermal::rating(c, k, t));
        }
        io.out << doc.str();
        return ok;
    }
    io.out << c.title() << ", " << describe(k);
    if (from) {
        double start = thermal::temperature(c, k, *from);
        io.out << "steady at " << show(*from, Kind::current) << " it runs at "
               << show(start, Kind::temperature) << "\n";
        std::string minutes = text::fixed(*lasting / 60, 0) + " minutes";
        if (current) {
            io.out << "stepped to " << show(*current, Kind::current) << ", it reaches "
                   << show(thermal::after(c, k, *from, *current, *lasting), Kind::temperature)
                   << " after " << minutes << " and would settle at "
                   << show(thermal::temperature(c, k, *current), Kind::temperature) << "\n";
            return ok;
        }
        double limit = hot.value_or(75);
        double amps = thermal::emergency(c, k, *from, limit, *lasting);
        io.out << "for " << minutes << " it can carry " << show(amps, Kind::current)
               << " before it reaches " << show(limit, Kind::temperature) << ", against "
               << show(thermal::rating(c, k, limit), Kind::current) << " steadily\n";
        return ok;
    }
    if (current) {
        double t = thermal::temperature(c, k, *current);
        io.out << show(*current, Kind::current) << " runs it at " << show(t, Kind::temperature)
               << "\n";
        return ok;
    }
    double t = hot.value_or(75);
    thermal::HeatBalance b = thermal::balance(c, k, t);
    double amps = thermal::rating(c, k, t);
    io.out << "at " << show(t, Kind::temperature) << " it loses " << watts(b.convection)
           << " by convection and " << watts(b.radiation) << " by radiation, takes "
           << watts(b.solar) << " from the sun\n"
           << "resistance " << show(c.resistance(t), Kind::resistance) << ": it carries "
           << show(amps, Kind::current) << "\n";
    return ok;
}

}  // namespace sw::cli
