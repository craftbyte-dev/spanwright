#pragma once

#include "spanwright/conductor.hpp"

namespace sw::thermal {

/// The air round the conductor.
struct Air {
    /// Degrees Celsius.
    double temperature = 40;
    /// Metres per second.
    double wind = 0.61;
    /// The angle between the wind and the conductor's axis, radians: a wind square across it
    /// cools it most.
    double angle = 1.5707963267948966;
    /// The conductor's height above sea level, metres, which thins the air.
    double elevation = 0;
};

/// How the conductor's surface takes and gives off heat. A new conductor is bright and an old
/// one darkened by weather; 0.5 for both is the usual assumption when they are not known.
struct Surface {
    double emissivity = 0.5;
    double absorptivity = 0.5;
};

/// The air's properties in a film round the conductor at a temperature, as IEEE 738 gives them.
struct Film {
    /// Dynamic viscosity, kg/m s.
    double viscosity = 0;
    /// Density, kg/m3.
    double density = 0;
    /// Thermal conductivity, W/m C.
    double conductivity = 0;
};

/// The film properties at a film temperature and an elevation.
Film film(double celsius, double elevation);

/// The factor IEEE 738 multiplies forced convection by for a wind at an angle to the conductor.
double wind_direction_factor(double angle);

/// The heat a metre of conductor at `surface_temperature` loses to the air by convection, W/m:
/// the greater of the two forced convection formulas and natural convection, as IEEE 738 takes
/// it.
double convection(const Conductor& c, const Air& air, double surface_temperature);

/// The heat lost by natural convection alone, in still air.
double natural_convection(const Conductor& c, const Air& air, double surface_temperature);

/// The heat a metre of conductor loses by radiation, W/m.
double radiation(const Conductor& c, const Surface& s, const Air& air, double surface_temperature);

}  // namespace sw::thermal
