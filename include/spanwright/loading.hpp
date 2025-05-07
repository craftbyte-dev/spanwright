#pragma once

#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include "spanwright/conductor.hpp"

namespace sw {

/// The weather a conductor is worked out under: its temperature, the radial ice on it, the wind
/// pressing across it, and a constant added to the resultant load, as the NESC adds one for each
/// loading district.
struct Weather {
    std::string name;
    /// Degrees Celsius.
    double temperature = 15;
    /// The radial thickness of the ice all round the conductor, metres.
    double ice = 0;
    /// The wind's pressure on the conductor's projected area, ice included, pascals.
    double wind = 0;
    /// Newtons per metre added to the resultant.
    double constant = 0;
    /// Kilograms per cubic metre; glaze ice, 913, unless given.
    double ice_density = 913;
    /// The current that heats the conductor to its temperature, when the case is a rating's:
    /// nothing when the temperature is given.
    double current = 0;
    /// The air the current runs it in, when it differs from the line's rating air; NaN to take
    /// that.
    double air = std::numeric_limits<double>::quiet_NaN();

    /// Throws DesignError naming the case when any figure cannot be weather's.
    void check() const;
};

/// What a metre of conductor carries in some weather, newtons.
struct Load {
    /// The conductor's own weight and its ice.
    double vertical = 0;
    /// The wind on it.
    double horizontal = 0;
    /// The two together, with the weather's constant added.
    double resultant = 0;

    /// How far the wind swings the conductor out of the vertical, radians.
    double swing() const;
};

/// The weight of the ice on a metre of conductor, newtons.
double ice_weight(const Conductor& c, const Weather& w);

/// The load on a metre of conductor in the weather; a bundle's is all its subconductors'.
Load load(const Conductor& c, const Weather& w);

/// The pressure a wind of a speed puts on a round conductor, pascals: half the air's density by
/// the speed squared, by a drag coefficient of one, at sea level and 15 C unless told otherwise.
double wind_pressure(double speed, double air_density = 1.225, double drag = 1.0);

/// The NESC's three loading districts for the combined ice and wind of rule 250B: heavy, medium
/// and light, their figures converted from the inches, pounds per square foot, degrees
/// Fahrenheit and pounds per foot the code gives.
const std::vector<Weather>& districts();

/// A district by name, in any case. Throws InputError naming the three when there is none.
const Weather& district(std::string_view name);

}  // namespace sw
