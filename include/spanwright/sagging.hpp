#pragma once

#include "spanwright/catenary.hpp"

namespace sw::sagging {

/// The time a wave struck into the conductor at one support takes to run to the other and back,
/// seconds: twice the conductor's length over the wave's speed, the root of the tension over the
/// mass per metre, which falls from the supports to the low point.
double return_time(const catenary::Curve& c, double mass);

/// The time for `returns` waves to come back, which a lineman counts on a stopwatch.
double stopwatch(const catenary::Curve& c, double mass, int returns);

/// The sag a stopwatch reading gives in a level span by the usual rule, g t^2 / 32 n^2.
double sag_from_stopwatch(double seconds, int returns);

/// A sight line from an instrument below the near attachment that just touches the conductor.
struct Sight {
    /// Below the horizontal when negative, radians.
    double angle = 0;
    /// Where it touches the conductor, from the near support.
    double touches = 0;
};

/// The angle of sight from an instrument `below` metres under the near attachment, set to the
/// conductor's tangent. Throws DesignError when the instrument is so low the sight line misses
/// the span.
Sight angle_of_sight(const catenary::Curve& c, double below);

}  // namespace sw::sagging
