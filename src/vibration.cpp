#include "spanwright/vibration.hpp"

#include <cmath>

#include "spanwright/error.hpp"

namespace sw::vibration {

double safe_constant(Terrain t) {
    switch (t) {
        case Terrain::open_flat:
            return 1000;
        case Terrain::few_obstacles:
            return 1125;
        case Terrain::obstacles:
            return 1225;
        case Terrain::sheltered:
            return 1425;
    }
    return 1000;
}

double frequency(const Conductor& c, double wind) {
    if (!(wind > 0) || !std::isfinite(wind)) {
        throw DesignError("a wind that sheds vortices blows at more than nothing");
    }
    return 0.185 * wind / c.diameter;
}

double loop_length(const Conductor& c, double tension, double hertz) {
    if (!(tension > 0) || !(hertz > 0)) {
        throw DesignError("a loop needs a tension and a frequency greater than nothing");
    }
    // a wave runs at the root of the tension over the mass per metre
    return std::sqrt(tension / c.mass) / (2 * hertz);
}

Dampers dampers(const Conductor& c, double tension, double span, double slowest, double fastest) {
    if (!(span > 0) || !(slowest > 0) || !(fastest > slowest)) {
        throw DesignError("dampers need a span, and a range of winds from slower to faster");
    }
    Dampers d;
    d.count = span <= 350 ? 1 : (span <= 700 ? 2 : 3);
    double shortest = loop_length(c, tension, frequency(c, fastest));
    double longest = loop_length(c, tension, frequency(c, slowest));
    d.placement = shortest * longest / (shortest + longest);
    return d;
}

}  // namespace sw::vibration
