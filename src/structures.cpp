#include "spanwright/structures.hpp"

#include <cmath>

#include "spanwright/error.hpp"
#include "spanwright/units.hpp"

namespace sw {

double insulator_swing(double transverse, double vertical, double insulator_weight) {
    double down = vertical + insulator_weight / 2;
    if (!(down > 0)) {
        // a string pulled up has no pendulum to swing; it stands out sideways
        return units::pi / 2;
    }
    return std::atan(std::abs(transverse) / down);
}

std::vector<Support> supports(const Line& line, const Case& c, Stage stage) {
    if (line.structures.empty()) {
        throw DesignError("supports need the line's structures");
    }
    double h = c.at(stage).horizontal;
    double w = c.load.resultant;
    std::vector<catenary::Curve> curves;
    for (const catenary::Span& s : line.spans) {
        curves.emplace_back(s, h, w);
    }
    std::vector<Support> out;
    for (std::size_t j = 0; j < line.structures.size(); ++j) {
        Support s;
        s.structure = j;
        double lift = 0;
        if (j > 0) {
            s.wind_span += line.spans[j - 1].length / 2;
            lift += curves[j - 1].far_lift();
        }
        if (j < curves.size()) {
            s.wind_span += line.spans[j].length / 2;
            lift += curves[j].near_lift();
        }
        // the lifts hold up the whole load in the plane the wind swings the conductor into; the
        // length that load hangs over is the weight span, and the weight is the conductor's and
        // its ice's along it
        s.weight_span = lift / w;
        s.vertical = s.weight_span * c.load.vertical;
        const Structure& here = line.structures[j];
        s.transverse = c.load.horizontal * s.wind_span + 2 * h * std::sin(std::abs(here.angle) / 2);
        if (here.hold == Hold::suspension) {
            s.swing = insulator_swing(s.transverse, s.vertical, here.insulator_weight);
        }
        out.push_back(s);
    }
    return out;
}

std::vector<StructureLoad> structure_loads(const Line& line, const Case& c, const LoadFactors& f) {
    if (!(f.vertical > 0) || !(f.wind > 0) || !(f.tension > 0)) {
        throw DesignError("load factors are greater than nothing");
    }
    std::vector<Support> held = supports(line, c, Stage::final);
    double h = c.final.horizontal;
    std::vector<StructureLoad> out;
    for (const Support& s : held) {
        const Structure& here = line.structures[s.structure];
        StructureLoad l;
        l.structure = s.structure;
        l.vertical = f.vertical * (s.vertical + here.insulator_weight / 2);
        double turn = 2 * h * std::sin(std::abs(here.angle) / 2);
        l.transverse = f.wind * c.load.horizontal * s.wind_span + f.tension * turn;
        l.longitudinal = here.hold == Hold::dead_end ? f.tension * h : 0;
        out.push_back(l);
    }
    return out;
}

}  // namespace sw
