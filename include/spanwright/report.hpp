#pragma once

#include <string>
#include <vector>

#include "spanwright/line.hpp"

namespace sw {

/// What a report found that wants attention: a tension over its limit, a clearance short, an
/// insulator past its swing, or uplift.
struct Finding {
    std::string what;
};

/// Everything spanwright works out for a line, as a Markdown document for people: the conductor
/// and its stringing, the sag and tension of every case, the limits, and, where the file gives
/// structures and a ground profile, the clearances, the structures' spans and swings, and the
/// vibration. The findings come first. Quantities are shown in the system being shown.
struct Report {
    std::string markdown;
    std::vector<Finding> findings;
    /// What is worth knowing but wants no change, as the dampers a tight conductor needs.
    std::vector<std::string> notes;
};

Report report(const Line& line);

}  // namespace sw
