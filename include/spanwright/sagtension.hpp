#pragma once

#include <vector>

#include "spanwright/line.hpp"
#include "spanwright/loading.hpp"
#include "spanwright/section.hpp"
#include "spanwright/state.hpp"

namespace sw {

/// How the line hangs in one weather case.
struct Case {
    Weather weather;
    Load load;
    /// The horizontal tension, the same in every span of the section.
    double horizontal = 0;
    /// The greatest tension anywhere along any span: at the higher support of the steepest or
    /// longest span.
    double greatest = 0;
    /// The sag of the ruling span.
    double ruling_sag = 0;
    /// The sag of each span, in the order the line gives them.
    std::vector<double> sags;

    /// The greatest tension as a share of the conductor's rated strength.
    double share(const Conductor& c) const { return greatest / c.strength; }
};

/// The line worked out in each of its weather cases.
struct SagTension {
    Section section;
    Strung strung;
    /// The state it was strung in, bare and still, first, then the line's weather cases in order.
    std::vector<Case> cases;
};

/// Strings the line's conductor across the ruling span of its section at the stringing tension,
/// or at the most its limits allow when its file gives none, then changes its state into every
/// weather case.
SagTension sag_tension(const Line& line);

/// One weather case of a strung section.
Case work_case(const Section& section, const Strung& strung, const Weather& weather);

}  // namespace sw
