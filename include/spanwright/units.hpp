#pragma once

#include <string>
#include <string_view>

namespace sw::units {

/// What a quantity measures, and so which units it may be written in. Every quantity is held in
/// SI: metres, square metres, newtons, newtons per metre, pascals, degrees Celsius, metres per
/// second, radians, kilograms per metre, amperes, ohms per metre and seconds.
enum class Kind {
    length,
    area,
    force,
    load,
    pressure,
    temperature,
    speed,
    angle,
    linear_mass,
    current,
    resistance,
    time
};

/// A quantity read into its SI unit. A bare number is taken in the SI unit, except for an angle,
/// where it is degrees, and an area, where it is square millimetres, as a conductor's is quoted.
/// Throws InputError naming the text when it is neither a number nor a number with a unit of the
/// kind.
double parse(std::string_view text, Kind kind);

/// Whether a unit is one a kind may be written in, as "kcmil" for an area.
bool knows(std::string_view unit, Kind kind);

/// A quantity in its SI unit, expressed in another unit of the same kind.
double express(double si, std::string_view unit, Kind kind);

/// The name of a kind, as "load".
const char* name(Kind kind);

/// The acceleration of gravity, m/s2.
inline constexpr double gravity = 9.80665;

/// Pi, which C++20 has as std::numbers::pi, kept here so every file reads it the same way.
inline constexpr double pi = 3.14159265358979323846;

}  // namespace sw::units
