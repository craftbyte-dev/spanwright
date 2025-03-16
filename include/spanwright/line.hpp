#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "spanwright/catenary.hpp"
#include "spanwright/conductor.hpp"
#include "spanwright/loading.hpp"

namespace sw {

/// How the conductor is strung: the horizontal tension it is pulled to, bare and in still air, at
/// a temperature. A tension of nothing means it is to be found from the line's limits.
struct Stringing {
    double temperature = 15;
    double horizontal = 0;
};

/// The most tension a weather case may put in the conductor anywhere along a span: a share of the
/// rated strength, or a force. A limit holds for the conductor as it is strung, initial, or once
/// it has crept and been stretched by its worst load, final.
struct Limit {
    /// The weather case, or "strung" for the state the conductor is strung in.
    std::string weather;
    bool final = false;
    double share = 0;
    double force = 0;
    /// The limit as the file wrote it, for people.
    std::string written;

    /// The tension allowed, newtons.
    double allowed(const Conductor& c) const { return share > 0 ? share * c.strength : force; }
};

/// A line as its file describes it: one conductor strung across a tension section, and the
/// weather it must be worked out in.
struct Line {
    std::string name;
    Conductor conductor;
    Stringing stringing;
    std::vector<Weather> weather;
    std::vector<catenary::Span> spans;
    std::vector<Limit> limits;

    /// A weather case by name. Throws InputError naming the cases when there is none.
    const Weather& weather_case(std::string_view name) const;
};

/// Reads a line file:
///
///     [line]        name, conductor (a library name), spans (lengths, comma separated)
///     [conductor]   base (a library name), then name, family, stranding, area, diameter, mass,
///                   strength, modulus, initial modulus, creep, expansion, resistance and hot
///                   resistance, each resistance written as "0.0728 ohm/km at 25 C"; taken
///                   instead of the line's conductor
///     [stringing]   temperature and tension, the horizontal tension when strung; without a
///                   tension it is the most the limits allow
///     [limits]      a weather case's name, or strung, = the most tension it may cause, as a
///                   share of the rated strength, 60%, or a force; the name followed by
///                   "final" limits the conductor once it has crept
///     [weather NAME] district (heavy, medium or light, to start from), temperature, ice, wind
///                   (a pressure), wind speed, constant and ice density
///
/// Throws InputError naming the line of anything it cannot read.
Line parse_line(std::string_view text);

/// Reads a line file from disk, an InputError naming the file when it cannot be read.
Line read_line(const std::string& path);

}  // namespace sw
