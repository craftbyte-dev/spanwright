#include "spanwright/sagtension.hpp"

#include <algorithm>

#include "spanwright/design.hpp"

namespace sw {
namespace {

Strung string_up(const Line& line, const Section& section) {
    return Strung(line.conductor, section.ruling_span(), stringing_tension(line),
                  line.conductor.weight(), line.stringing.temperature);
}

}  // namespace

Case work_case(const Section& section, const Strung& strung, const Weather& weather) {
    weather.check();
    Case c;
    c.weather = weather;
    c.load = load(strung.conductor(), weather);
    c.horizontal = strung.horizontal(c.load.resultant, weather.temperature);
    c.ruling_sag = catenary::Curve(section.ruling_span(), c.horizontal, c.load.resultant).sag();
    for (const catenary::Curve& curve : section.curves(c.horizontal, c.load.resultant)) {
        c.sags.push_back(curve.sag());
        c.greatest = std::max({c.greatest, curve.near_tension(), curve.far_tension()});
    }
    return c;
}

SagTension sag_tension(const Line& line) {
    Section section(line.spans);
    Strung strung = string_up(line, section);
    SagTension out{section, strung, {}};
    Weather as_strung;
    as_strung.name = "strung";
    as_strung.temperature = line.stringing.temperature;
    out.cases.push_back(work_case(section, strung, as_strung));
    for (const Weather& w : line.weather) {
        out.cases.push_back(work_case(section, strung, w));
    }
    return out;
}

}  // namespace sw
