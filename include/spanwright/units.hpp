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

/// A difference of temperature, in degrees Celsius: 10 F is 5.6 degrees, not -12.2 C. A bare
/// number is in degrees Celsius, and C and K are the same size of degree.
double temperature_difference(std::string_view text);

/// Whether a unit is one a kind may be written in, as "kcmil" for an area.
bool knows(std::string_view unit, Kind kind);

/// A quantity in its SI unit, expressed in another unit of the same kind.
double express(double si, std::string_view unit, Kind kind);

/// The name of a kind, as "load".
const char* name(Kind kind);

/// The units quantities are shown to people in: SI, or the US customary units American line work
/// is done in.
enum class System { si, us };

/// Shows quantities in one system for as long as it lives, on this thread, then puts back the
/// system they were shown in before. The command line makes one for a command given --us.
class ShowIn {
  public:
    explicit ShowIn(System system);
    ~ShowIn();
    ShowIn(const ShowIn&) = delete;
    ShowIn& operator=(const ShowIn&) = delete;

  private:
    System was_;
    bool was_chosen_;
};

/// The system quantities are being shown in.
System shown();

/// Shows quantities in a system a file prefers, unless the command line has chosen one, until the
/// ShowIn in force ends. Returns whether it took.
bool prefer(System system);

/// Marks the system being shown as the command line's choice, which a file's preference does not
/// change.
void choose();

/// The unit a kind is shown in, in the system being shown: m or ft, kN or lb, N/m or lb/ft.
const char* unit_of(Kind kind);

/// A quantity for people, in the unit of its kind and to the places that unit is read to, as
/// "6.42 m" or "21.06 ft".
std::string show(double si, Kind kind);

/// The number alone, in the unit of its kind, for a column headed with the unit.
std::string figure(double si, Kind kind);

/// The acceleration of gravity, m/s2.
inline constexpr double gravity = 9.80665;

/// Pi, which C++20 has as std::numbers::pi, kept here so every file reads it the same way.
inline constexpr double pi = 3.14159265358979323846;

}  // namespace sw::units
