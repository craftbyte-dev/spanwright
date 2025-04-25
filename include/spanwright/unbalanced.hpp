#pragma once

#include <vector>

#include "spanwright/line.hpp"
#include "spanwright/sagtension.hpp"

namespace sw {

/// How a section settles when its spans carry different loads, as when ice has fallen from some
/// and not from others: the suspension insulators swing along the line, away from the light spans
/// toward the heavy, until each one's pendulum takes up the difference in horizontal tension.
struct Settled {
    /// How far each structure's insulator has swung along the line toward its far end, metres;
    /// nothing at the dead ends.
    std::vector<double> shift;
    /// Each span's horizontal tension, sag below its chord and greatest tension.
    std::vector<double> horizontal;
    std::vector<double> sag;
    std::vector<double> greatest;
};

/// The final conductor settled under a load per metre in each span at a temperature. Each span
/// keeps the conductor it was clipped in with; the insulators swing as pendulums of the
/// structure's insulator length, loaded by half each span's weight and half their own. Throws
/// DesignError when the line has no structures, the loads do not match the spans, or the
/// insulators would have to swing out level to balance.
Settled settle(const Line& line, const SagTension& st, const std::vector<double>& loads,
               double temperature);

}  // namespace sw
