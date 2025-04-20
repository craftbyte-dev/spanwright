#pragma once

#include <vector>

#include "spanwright/line.hpp"
#include "spanwright/sagtension.hpp"

namespace sw {

/// What a reel plan must respect.
struct ReelRules {
    /// The conductor on one reel, metres.
    double reel = 2000;
    /// The conductor left past each dead end for pulling and making off.
    double tail = 30;
    /// The least distance from a structure a splice may be.
    double clear = 15;
};

/// Where a splice joins one reel's conductor to the next.
struct Splice {
    /// The span it is in, counted from 0, and how far along it, metres.
    std::size_t span = 0;
    double along = 0;
};

/// One reel of a plan: the conductor it gives and what is cut off and left over.
struct Reel {
    double used = 0;
    double left = 0;
};

/// The reels and splices for strung conductor laid along the line.
struct ReelPlan {
    std::vector<Reel> reels;
    std::vector<Splice> splices;
    /// The conductor the line takes, tails included.
    double needed = 0;
};

/// Lays reels along the line from its first structure, the conductor as long as it hangs strung:
/// each reel runs as far as it can to the last place a splice may go, which is in no span with a
/// crossing, no nearer a structure than the rules allow, and never a second in one span. Throws
/// DesignError when the line has no structures, or no reel can reach the next place a splice may
/// go.
ReelPlan plan_reels(const Line& line, const SagTension& st, const ReelRules& rules);

}  // namespace sw
