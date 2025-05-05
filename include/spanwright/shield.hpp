#pragma once

#include <vector>

#include "spanwright/line.hpp"

namespace sw {

/// One span's shield wire against its phase conductor.
struct ShieldSpan {
    /// Both final sags at the coordinating temperature, bare and still.
    double phase_sag = 0;
    double shield_sag = 0;
    /// The least the shield wire is above the phase conductor at midspan in any weather case,
    /// each hanging as that case hangs it, metres.
    double separation = 0;
    /// The case that brings them closest.
    std::string closest;

    double ratio() const { return shield_sag / phase_sag; }
};

/// The shield wire as a line of its own: the line's structures with the shield's attachments,
/// its conductor and its stringing tension, in the same weather. Throws DesignError when the line
/// has no shield wire or no structures.
Line shield_line(const Line& line);

/// Each span's shield wire against its phase conductor: whether the shield sags less, so it stays
/// above the phase at midspan where lightning would strike, and how near they come.
std::vector<ShieldSpan> coordinate(const Line& line);

}  // namespace sw
