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

/// A sag template: the curve of the ruling span's conductor in one case, final, drawn at a
/// profile sheet's scales so it can be laid on the profile to spot structures. The curve runs a
/// ruling span either side of its low point, with the clearance curve the line's ground clearance
/// below it, and is labelled with the conductor, the case and the tension.
struct TemplateStyle {
    /// Metres of the line a millimetre of the sheet holds, 2000 for 1:2000.
    double scale = 2000;
    /// How many times heights are drawn taller than lengths.
    double exaggeration = 10;
};

std::string template_svg(const Line& line, const SagTension& st, const std::string& weather,
                         const TemplateStyle& style);

}  // namespace sw
