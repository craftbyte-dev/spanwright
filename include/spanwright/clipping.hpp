#pragma once

#include <vector>

#include "spanwright/line.hpp"
#include "spanwright/sagtension.hpp"

namespace sw {

/// A conductor sagged in free running blocks, before it is clipped in.
struct InBlocks {
    /// The horizontal tension of each span. A block passes the whole tension, not its horizontal
    /// part, so steep spans hang at less horizontal tension than level ones.
    std::vector<double> horizontal;
    /// Each span's length with no tension at 0 C.
    std::vector<double> unstressed;
};

/// How far to move the clamp at a suspension structure from the mark made at its block, so that
/// once clipped in every span hangs at the section's one horizontal tension.
struct Offset {
    /// Which structure, counted from 0.
    std::size_t structure = 0;
    /// Metres of unstressed conductor the spans behind the structure hold in the blocks beyond
    /// what they hold clipped. The clamp goes that far from the mark back toward the line's
    /// start, so the spans behind give it up; less than nothing puts it toward the far end.
    double shift = 0;
};

/// The conductor sagged in blocks at a temperature, new, holding the same length in all as the
/// clipped section. Throws DesignError when the line has no structures.
InBlocks in_blocks(const Line& line, const SagTension& st, double temperature);

/// The clipping offset at every suspension structure for a conductor sagged at a temperature.
std::vector<Offset> clipping_offsets(const Line& line, const SagTension& st, double temperature);

}  // namespace sw
