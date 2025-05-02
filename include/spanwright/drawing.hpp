#pragma once

#include <string>
#include <vector>

#include "spanwright/line.hpp"
#include "spanwright/sagtension.hpp"

namespace sw {

/// How a profile is drawn.
struct DrawingStyle {
    /// Pixels a metre along the line.
    double scale = 0.8;
    /// How many times the heights are drawn taller than the lengths, so a sag can be seen.
    double exaggeration = 5;
    /// The weather cases whose final conductor is drawn; empty draws every case.
    std::vector<std::string> cases;
};

/// The line's profile as an SVG drawing: the ground, the clearance line above it, the crossings,
/// each structure, and the final conductor in the cases asked for, each in its own colour.
/// Throws DesignError when the line has no structures or ground profile, and InputError when a
/// case asked for is not the line's.
std::string profile_svg(const Line& line, const SagTension& st, const DrawingStyle& style);

/// The whole line's profile, every tension section hung at its own tension.
std::string profile_svg(const Line& line, const DrawingStyle& style);

}  // namespace sw
