#include "spanwright/shield.hpp"

#include <cmath>

#include "spanwright/clearance.hpp"
#include "spanwright/error.hpp"
#include "spanwright/sagtension.hpp"

namespace sw {

Line shield_line(const Line& line) {
    if (!line.shield) {
        throw DesignError("the line has no shield wire");
    }
    if (line.structures.empty()) {
        throw DesignError("a shield wire is coordinated between the line's structures");
    }
    Line s = line;
    s.conductor = line.shield->conductor;
    s.stringing.horizontal = line.shield->horizontal;
    s.limits.clear();
    s.shield.reset();
    for (Structure& st : s.structures) {
        st.height += line.shield->above;
    }
    // the shield carries no current, so where the phase is heated by one the shield is at the air
    for (Weather& w : s.weather) {
        if (w.current > 0) {
            w.temperature = std::isnan(w.air) ? line.rating.air.temperature : w.air;
            w.current = 0;
        }
    }
    return s;
}

std::vector<ShieldSpan> coordinate(const Line& line) {
    Line shield = shield_line(line);
    SagTension phase = sag_tension(line);
    SagTension ground = sag_tension(shield);
    double t = std::isnan(line.shield->temperature) ? line.stringing.temperature
                                                    : line.shield->temperature;
    double hp = phase.final.horizontal(line.conductor.weight(), t);
    double hs = ground.final.horizontal(shield.conductor.weight(), t);
    std::vector<ShieldSpan> out;
    for (std::size_t i = 0; i < line.spans.size(); ++i) {
        ShieldSpan s;
        s.phase_sag = catenary::Curve(line.spans[i], hp, line.conductor.weight()).sag();
        s.shield_sag = catenary::Curve(shield.spans[i], hs, shield.conductor.weight()).sag();
        s.separation = INFINITY;
        for (std::size_t k = 0; k < phase.cases.size(); ++k) {
            const Case& p = phase.cases[k];
            const Case& g = ground.cases[k];
            // the shield takes the phase's weather, so they swing out alike in a wind; at the
            // attachments they are as far apart as they were hung, so midspan is what matters
            double x = line.spans[i].length / 2;
            double gap = conductor_elevation(shield, i, g.final.horizontal, g.load, x) -
                         conductor_elevation(line, i, p.final.horizontal, p.load, x);
            if (gap < s.separation) {
                s.separation = gap;
                s.closest = p.weather.name;
            }
        }
        out.push_back(s);
    }
    return out;
}

}  // namespace sw
