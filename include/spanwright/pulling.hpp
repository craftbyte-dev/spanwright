#pragma once

#include <vector>

#include "spanwright/line.hpp"

namespace sw {

/// Which way the conductor is pulled along the line.
enum class Direction {
    /// From the line's first structure, where the tensioner stands, to its last.
    forward,
    /// From the last structure back to the first.
    back,
};

/// The whole tension in the conductor as it is pulled through one structure's block.
struct BlockTension {
    std::size_t structure = 0;
    /// Coming into the block and going out of it, newtons.
    double in = 0;
    double out = 0;
};

/// The tensions along a pull.
struct Pull {
    Direction direction = Direction::forward;
    /// What the tensioner holds back, newtons.
    double tensioner = 0;
    /// Each block's tension, in the order the conductor reaches them.
    std::vector<BlockTension> blocks;
    /// What the puller must pull.
    double puller = 0;

    /// The most tension anywhere in the pull.
    double greatest() const;
};

/// The tensions through a pull: the tensioner holds `tensioner` newtons at the first structure;
/// along each span the whole tension rises by the conductor's weight times the height it climbs,
/// as it does along any catenary, and each block adds its friction, a share of the tension
/// through it. Throws DesignError when the line has no structures, or when a downhill span would
/// take the conductor's tension below nothing.
Pull pull(const Line& line, double tensioner, double friction, Direction direction);

}  // namespace sw
