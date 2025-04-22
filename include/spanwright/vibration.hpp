#pragma once

#include <vector>

#include "spanwright/conductor.hpp"

namespace sw::vibration {

/// The ground the line crosses, as CIGRE's safe design tension sorts it: the smoother the ground,
/// the steadier the wind that sets a conductor singing.
enum class Terrain {
    /// Open and flat, no trees or buildings: water, desert, plains under snow.
    open_flat = 1,
    /// Open and flat with a few obstacles: farmland with hedges.
    few_obstacles = 2,
    /// Open with obstacles, or rolling: farmland with trees, suburbs.
    obstacles = 3,
    /// Built up, very hilly or wooded.
    sheltered = 4,
};

/// The most H/w a single undamped conductor may be strung to over a terrain, metres, by CIGRE's
/// technical brochure 273.
double safe_constant(Terrain t);

/// The frequency the wind sheds vortices off the conductor at, hertz: a Strouhal number of 0.185
/// times the wind's speed over the diameter.
double frequency(const Conductor& c, double wind);

/// Half a wavelength of a standing wave at a frequency, metres, in a conductor at a tension.
double loop_length(const Conductor& c, double tension, double hertz);

/// The Stockbridge dampers a span wants, and where the first goes.
struct Dampers {
    int count = 0;
    /// From the clamp, metres, between the shortest and the longest loops it must damp.
    double placement = 0;
};

/// The dampers for a span at a tension, damping winds from `slowest` to `fastest`: one up to
/// 350 m, two up to 700 m and three beyond, each set at the harmonic mean of the shortest and
/// longest loops.
Dampers dampers(const Conductor& c, double tension, double span, double slowest = 1,
                double fastest = 7);

}  // namespace sw::vibration
