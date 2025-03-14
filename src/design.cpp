#include "spanwright/design.hpp"

#include <string>

#include "spanwright/error.hpp"
#include "spanwright/sagtension.hpp"
#include "spanwright/text.hpp"

namespace sw {
namespace {

/// The greatest tension a weather case puts on the section when strung at `horizontal`.
double greatest(const Line& line, const Section& section, const Weather& weather,
                double horizontal) {
    Strung strung(line.conductor, section.ruling_span(), horizontal, line.conductor.weight(),
                  line.stringing.temperature);
    return work_case(section, strung, weather).greatest;
}

Weather weather_of(const Line& line, const Limit& limit) {
    if (limit.weather != "strung") {
        return line.weather_case(limit.weather);
    }
    Weather w;
    w.name = "strung";
    w.temperature = line.stringing.temperature;
    return w;
}

}  // namespace

Design design(const Line& line) {
    if (line.limits.empty()) {
        throw DesignError("the line has no limits to find its stringing tension by");
    }
    Section section(line.spans);
    Design d;
    for (const Limit& limit : line.limits) {
        Weather w = weather_of(line, limit);
        double allowed = limit.allowed(line.conductor);
        // a conductor strung very slack pulls hard on its supports again, its sag is so deep; from
        // a catenary constant of one span upward the greatest tension rises with the stringing
        // tension, so the one that reaches the limit lies above that and below the limit
        double lo = line.conductor.weight() * section.ruling();
        double hi = allowed;
        if (greatest(line, section, w, lo) > allowed) {
            throw DesignError(limit.weather + ": a limit of " + limit.written +
                              " is less than the conductor puts on its supports strung as slack "
                              "as a catenary constant of one span");
        }
        while (greatest(line, section, w, hi) < allowed) {
            hi *= 2;
        }
        for (int i = 0; i < 100 && hi - lo > hi * 1e-12; ++i) {
            double mid = (lo + hi) / 2;
            (greatest(line, section, w, mid) < allowed ? lo : hi) = mid;
        }
        d.allowances.push_back({limit, allowed, (lo + hi) / 2});
        if (d.allowances.back().stringing < d.allowances[d.governing].stringing) {
            d.governing = d.allowances.size() - 1;
        }
    }
    return d;
}

double stringing_tension(const Line& line) {
    return line.stringing.horizontal > 0 ? line.stringing.horizontal : design(line).stringing();
}

}  // namespace sw
