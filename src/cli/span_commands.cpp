#include <cmath>
#include <string>

#include "commands.hpp"
#include "spanwright/catenary.hpp"
#include "spanwright/cli.hpp"
#include "spanwright/conductor.hpp"
#include "spanwright/text.hpp"
#include "spanwright/units.hpp"

namespace sw::cli {
namespace {

using units::Kind;
using units::show;

std::string fall(double rise) {
    if (rise == 0) {
        return "level";
    }
    return (rise > 0 ? "rising " : "falling ") + show(std::abs(rise), Kind::length);
}

}  // namespace

int catenary_command(Args& args, Streams& io) {
    auto length = args.quantity("span", Kind::length);
    double rise = args.quantity("rise", Kind::length).value_or(0);
    auto tension = args.quantity("tension", Kind::force);
    auto sag = args.quantity("sag", Kind::length);
    auto name = args.option("conductor");
    auto weight = args.quantity("weight", Kind::load);
    bool as_json = args.flag("json");
    args.finish(0, 0);
    if (!length) {
        throw UsageError("give the --span");
    }
    if (tension.has_value() == sag.has_value()) {
        throw UsageError("give the --tension or the --sag, one of them");
    }
    if (name.has_value() == weight.has_value()) {
        throw UsageError("give the --conductor or its --weight, one of them");
    }
    std::string what;
    double w = 0;
    if (name) {
        const Conductor& c = find_conductor(*name);
        what = c.title() + " at " + show(c.weight(), Kind::load);
        w = c.weight();
    } else {
        what = "a conductor of " + show(*weight, Kind::load);
        w = *weight;
    }
    catenary::Span span{*length, rise};
    double h = tension ? *tension : catenary::horizontal_for_sag(span, w, *sag);
    catenary::Curve c(span, h, w);
    if (as_json) {
        json::Value doc = document("catenary");
        doc.put("span_m", span.length)
            .put("rise_m", rise)
            .put("weight_n_per_m", w)
            .put("horizontal_n", h)
            .put("constant_m", c.constant())
            .put("sag_m", c.sag())
            .put("sag_at_m", c.sag_point())
            .put("midspan_sag_m", c.midspan_sag())
            .put("low_point_m", c.low_point())
            .put("conductor_m", c.arc_length())
            .put("near_tension_n", c.near_tension())
            .put("far_tension_n", c.far_tension())
            .put("near_lift_n", c.near_lift())
            .put("far_lift_n", c.far_lift());
        io.out << doc.str();
        return ok;
    }
    io.out << show(span.length, Kind::length) << " span, " << fall(rise) << ", " << what << "\n"
           << "horizontal tension " << show(h, Kind::force) << ", catenary constant "
           << show(c.constant(), Kind::length) << "\n"
           << "sag " << show(c.sag(), Kind::length) << " at " << show(c.sag_point(), Kind::length)
           << ", midspan sag " << show(c.midspan_sag(), Kind::length) << "\n";
    double low = c.low_point();
    if (low < 0 || low > span.length) {
        io.out << "low point " << show(low < 0 ? -low : low - span.length, Kind::length)
               << " beyond the " << (low < 0 ? "near" : "far") << " support, outside the span\n";
    } else {
        io.out << "low point " << show(low, Kind::length) << " from the near support\n";
    }
    io.out << "conductor length " << show(c.arc_length(), Kind::length) << ", "
           << show(c.arc_length() - span.chord(), Kind::length) << " more than the chord\n"
           << "tension " << show(c.near_tension(), Kind::force) << " at the near support, "
           << show(c.far_tension(), Kind::force) << " at the far\n";
    for (auto [lift, end] : {std::pair{c.near_lift(), "near"}, std::pair{c.far_lift(), "far"}}) {
        if (lift < 0) {
            io.out << "uplift: the " << end << " support holds the conductor down by "
                   << show(-lift, Kind::force) << "\n";
        }
    }
    return ok;
}

}  // namespace sw::cli
