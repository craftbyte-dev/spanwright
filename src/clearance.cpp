#include "spanwright/clearance.hpp"

#include <cmath>

#include "spanwright/error.hpp"

namespace sw {

double conductor_elevation(const Line& line, std::size_t span, double horizontal, const Load& load,
                           double x) {
    const catenary::Span& s = line.spans.at(span);
    catenary::Curve c(s, horizontal, load.resultant);
    double chord = line.structures.at(span).attachment() + s.rise * x / s.length;
    return chord - c.below_chord(x) * std::cos(load.swing());
}

std::vector<Lowest> lowest(const Line& line, const Case& c, Stage stage) {
    if (line.structures.empty() || line.ground.empty()) {
        throw DesignError("a clearance needs the line's structures and its ground profile");
    }
    double h = c.at(stage).horizontal;
    std::vector<Lowest> out;
    for (std::size_t i = 0; i < line.spans.size(); ++i) {
        double start = line.structures[i].chainage;
        double end = line.structures[i + 1].chainage;
        auto gap = [&](double x) {
            return conductor_elevation(line, i, h, c.load, x) - line.ground.at(start + x);
        };
        // the stretches between surveyed points, in each of which the gap is convex
        std::vector<double> breaks{0};
        for (const GroundPoint& p : line.ground.between(start, end)) {
            breaks.push_back(p.chainage - start);
        }
        breaks.push_back(end - start);
        Lowest best;
        best.span = i;
        best.weather = c.weather.name;
        double least = INFINITY;
        for (std::size_t k = 1; k < breaks.size(); ++k) {
            double lo = breaks[k - 1];
            double hi = breaks[k];
            for (int step = 0; step < 100 && hi - lo > 1e-6; ++step) {
                double a = lo + (hi - lo) / 3;
                double b = hi - (hi - lo) / 3;
                if (gap(a) < gap(b)) {
                    hi = b;
                } else {
                    lo = a;
                }
            }
            for (double x : {breaks[k - 1], (lo + hi) / 2, breaks[k]}) {
                if (gap(x) < least) {
                    least = gap(x);
                    best.chainage = start + x;
                    best.conductor = conductor_elevation(line, i, h, c.load, x);
                    best.ground = line.ground.at(start + x);
                }
            }
        }
        out.push_back(best);
    }
    return out;
}

std::vector<Lowest> clearances(const Line& line, const SagTension& st) {
    std::vector<Lowest> worst;
    for (const Case& c : st.cases) {
        std::vector<Lowest> each = lowest(line, c, Stage::final);
        if (worst.empty()) {
            worst = each;
            continue;
        }
        for (std::size_t i = 0; i < each.size(); ++i) {
            if (each[i].clearance() < worst[i].clearance()) {
                worst[i] = each[i];
            }
        }
    }
    return worst;
}

}  // namespace sw
