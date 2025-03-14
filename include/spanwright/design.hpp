#pragma once

#include <vector>

#include "spanwright/line.hpp"
#include "spanwright/section.hpp"

namespace sw {

/// What one limit allows: the stringing tension at which its weather case brings the greatest
/// tension up to the limit exactly.
struct Allowance {
    Limit limit;
    /// The tension the limit allows anywhere along a span, newtons.
    double allowed = 0;
    /// The horizontal stringing tension that reaches it.
    double stringing = 0;
};

/// The stringing tension a line's limits allow together: the least of what each allows.
struct Design {
    std::vector<Allowance> allowances;
    /// Which allowance governs.
    std::size_t governing = 0;

    /// The horizontal stringing tension that meets every limit.
    double stringing() const { return allowances.at(governing).stringing; }
};

/// Works out what each of the line's limits allows. Throws DesignError when the line has none, or
/// when a limit is below what even a slack conductor puts on its supports.
Design design(const Line& line);

/// The stringing tension a line is worked out at: the one its file gives, or else the most its
/// limits allow.
double stringing_tension(const Line& line);

}  // namespace sw
