#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "spanwright/catenary.hpp"
#include "spanwright/conductor.hpp"
#include "spanwright/loading.hpp"

namespace sw {

/// How the conductor is strung: the horizontal tension it is pulled to, bare and in still air, at
/// a temperature.
struct Stringing {
    double temperature = 15;
    double horizontal = 0;
};

/// A line as its file describes it: one conductor strung across a tension section, and the
/// weather it must be worked out in.
struct Line {
    std::string name;
    Conductor conductor;
    Stringing stringing;
    std::vector<Weather> weather;
    std::vector<catenary::Span> spans;

    /// A weather case by name. Throws InputError naming the cases when there is none.
    const Weather& weather_case(std::string_view name) const;
};

/// Reads a line file:
///
///     [line]        name, conductor (a library name), spans (lengths, comma separated)
///     [conductor]   base (a library name), then name, family, stranding, area, diameter, mass,
///                   strength, modulus, expansion, resistance and hot resistance, each written
///                   as "0.0728 ohm/km at 25 C"; taken instead of the line's conductor
///     [stringing]   temperature and tension, the horizontal tension when strung
///     [weather NAME] district (heavy, medium or light, to start from), temperature, ice, wind
///                   (a pressure), wind speed, constant and ice density
///
/// Throws InputError naming the line of anything it cannot read.
Line parse_line(std::string_view text);

/// Reads a line file from disk, an InputError naming the file when it cannot be read.
Line read_line(const std::string& path);

}  // namespace sw
