#include "spanwright/clearance.hpp"

#include <algorithm>
#include <cmath>

#include "spanwright/error.hpp"

namespace sw {
namespace {

void need_profile(const Line& line) {
    if (line.structures.empty() || line.ground.empty()) {
        throw DesignError("a clearance needs the line's structures and its ground profile");
    }
}

/// The lowest the conductor comes in a span between two distances from its near structure, over
/// a surface at a fixed elevation, or over the ground when the elevation is NaN. Between two
/// surveyed points the ground is straight and the conductor is convex, so the gap has one least
/// value in each stretch and a ternary search finds it.
Lowest search(const Line& line, std::size_t i, const Case& c, double h, double from, double to,
              double surface) {
    double start = line.structures[i].chainage;
    auto under = [&](double x) {
        return std::isnan(surface) ? line.ground.at(start + x) : surface;
    };
    auto gap = [&](double x) { return conductor_elevation(line, i, h, c.load, x) - under(x); };
    std::vector<double> breaks{from};
    if (std::isnan(surface)) {
        for (const GroundPoint& p : line.ground.between(start + from, start + to)) {
            breaks.push_back(p.chainage - start);
        }
    }
    breaks.push_back(to);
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
                best.ground = under(x);
            }
        }
    }
    return best;
}

}  // namespace

double conductor_elevation(const Line& line, std::size_t span, double horizontal, const Load& load,
                           double x) {
    const catenary::Span& s = line.spans.at(span);
    catenary::Curve c(s, horizontal, load.resultant);
    double chord = line.structures.at(span).attachment() + s.rise * x / s.length;
    return chord - c.below_chord(x) * std::cos(load.swing());
}

std::vector<Lowest> lowest(const Line& line, const Case& c, Stage stage) {
    need_profile(line);
    std::vector<Lowest> out;
    for (std::size_t i = 0; i < line.spans.size(); ++i) {
        out.push_back(search(line, i, c, c.at(stage).horizontal, 0, line.spans[i].length, NAN));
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

Lowest over_crossing(const Line& line, const Crossing& x, const Case& c, Stage stage) {
    need_profile(line);
    if (x.from < line.structures.front().chainage || x.to > line.structures.back().chainage) {
        throw DesignError("crossing " + x.name + " is not under the line");
    }
    double h = c.at(stage).horizontal;
    Lowest best;
    bool found = false;
    for (std::size_t i = 0; i < line.spans.size(); ++i) {
        double start = line.structures[i].chainage;
        double end = line.structures[i + 1].chainage;
        if (x.to < start || x.from > end) {
            continue;
        }
        Lowest l = search(line, i, c, h, std::max(x.from, start) - start,
                          std::min(x.to, end) - start, x.surface);
        if (!found || l.clearance() < best.clearance()) {
            best = l;
            found = true;
        }
    }
    return best;
}

std::vector<CrossingCheck> crossings(const Line& line, const SagTension& st) {
    std::vector<CrossingCheck> out;
    for (const Crossing& x : line.crossings) {
        CrossingCheck check{x, {}};
        bool first = true;
        for (const Case& c : st.cases) {
            Lowest l = over_crossing(line, x, c, Stage::final);
            if (first || l.clearance() < check.lowest.clearance()) {
                check.lowest = l;
                first = false;
            }
        }
        out.push_back(check);
    }
    return out;
}

}  // namespace sw
