#include "spanwright/sagtension.hpp"

#include <algorithm>

#include "spanwright/design.hpp"
#include "spanwright/error.hpp"

namespace sw {

Hang hang(const Section& section, const Strung& strung, double load, double temperature) {
    Hang h;
    h.horizontal = strung.horizontal(load, temperature);
    catenary::Curve ruling(section.ruling_span(), h.horizontal, load);
    h.ruling_sag = ruling.sag();
    h.average = ruling.average_tension();
    for (const catenary::Curve& curve : section.curves(h.horizontal, load)) {
        h.sags.push_back(curve.sag());
        h.greatest = std::max({h.greatest, curve.near_tension(), curve.far_tension()});
    }
    return h;
}

const Case& SagTension::find(std::string_view name) const {
    for (const Case& c : cases) {
        if (c.weather.name == name) {
            return c;
        }
    }
    throw InputError("no weather case " + std::string(name));
}

SagTension sag_tension(const Line& line, double stringing) {
    Section section(line.spans);
    // the conductor creeps for the line's service life, its creep quoted for ten years
    Conductor crept = line.conductor;
    crept.creep = creep_after(line.conductor.creep, line.stringing.creep_years);
    Strung initial(crept, section.ruling_span(), stringing, crept.weight(),
                   line.stringing.temperature);
    std::vector<Case> cases;
    Weather as_strung;
    as_strung.name = "strung";
    as_strung.temperature = line.stringing.temperature;
    std::vector<Weather> all{as_strung};
    all.insert(all.end(), line.weather.begin(), line.weather.end());
    double worst = 0;
    for (const Weather& w : all) {
        w.check();
        Case c;
        c.weather = w;
        c.load = load(line.conductor, w);
        c.initial = hang(section, initial, c.load.resultant, w.temperature);
        worst = std::max(worst, c.initial.average);
        cases.push_back(c);
    }
    // the conductor creeps at the tension it is strung to, bare and still
    Strung final = initial.final(worst, cases.front().initial.average);
    for (Case& c : cases) {
        c.final = hang(section, final, c.load.resultant, c.weather.temperature);
    }
    return SagTension{section, initial, final, cases};
}

SagTension sag_tension(const Line& line) {
    return sag_tension(line, stringing_tension(line));
}

}  // namespace sw
