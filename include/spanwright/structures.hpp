#pragma once

#include <vector>

#include "spanwright/line.hpp"
#include "spanwright/sagtension.hpp"

namespace sw {

/// What the conductor puts on one structure in one weather case.
struct Support {
    /// Which structure, counted from 0.
    std::size_t structure = 0;
    /// Half of each span either side: the length of conductor whose wind the structure takes.
    double wind_span = 0;
    /// The length of conductor whose weight the structure holds, from the low point of the span
    /// behind to the low point of the span ahead. It is less than nothing when the conductor pulls
    /// the structure up.
    double weight_span = 0;
    /// The downward pull of the conductor, newtons, and the push across the line: the wind's,
    /// and the pull of the tension toward the inside of a turn.
    double vertical = 0;
    double transverse = 0;
    /// How far the insulator string swings out of the vertical, radians, at a suspension
    /// structure; nothing at a dead end.
    double swing = 0;

    /// Whether the conductor lifts the structure rather than hanging from it.
    bool uplift() const { return vertical < 0; }
};

/// The angle a suspension insulator swings to under a transverse and a vertical load: the
/// transverse over the conductor's vertical pull and half the string's own weight, which the wind
/// takes as a pendulum.
double insulator_swing(double transverse, double vertical, double insulator_weight);

/// Each structure's support of the conductor in a case, at a stage. Throws DesignError when the
/// line has no structures.
std::vector<Support> supports(const Line& line, const Case& c, Stage stage);

}  // namespace sw
