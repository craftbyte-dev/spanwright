#include "spanwright/structures.hpp"

#include "spanwright/error.hpp"

namespace sw {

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
        s.transverse = c.load.horizontal * s.wind_span;
        out.push_back(s);
    }
    return out;
}

}  // namespace sw
