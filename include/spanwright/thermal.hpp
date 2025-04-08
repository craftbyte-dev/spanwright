#pragma once

#include <optional>
#include <vector>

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

/// Where and when the sun shines on the line.
struct Sun {
    /// Degrees north, negative south, in radians.
    double latitude = 0.5235987755982988;
    /// The day of the year, 1 for the first of January.
    int day = 161;
    /// The hour by the sun, 12 at noon.
    double hour = 11;
    /// The direction the line runs, radians clockwise from north.
    double azimuth = 1.5707963267948966;
    /// A clear sky, or the haze of an industrial one.
    bool clear = true;
};

/// Where the sun is in the sky.
struct SunPosition {
    /// Its altitude above the horizon and its azimuth from north, radians.
    double altitude = 0;
    double azimuth = 0;
    /// The angle its rays make with the conductor's axis.
    double incidence = 0;
};

/// The sun's place in the sky for a line, by the declination and hour angle IEEE 738 uses.
SunPosition position(const Sun& sun);

/// The sun's heat falling on a surface square to it, W/m2, at the sun's altitude, corrected for
/// the line's elevation; nothing when the sun is down.
double solar_flux(const Sun& sun, double elevation);

/// The heat a metre of conductor takes from the sun, W/m.
double solar(const Conductor& c, const Surface& s, const Sun& sun, double elevation);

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

/// Everything round a conductor that sets how hot a current runs it.
struct Conditions {
    Air air;
    Surface surface;
    /// The sun, or none at night or under cloud.
    std::optional<Sun> sun;
};

/// The heat a metre of conductor gains and loses at a temperature, W/m.
struct HeatBalance {
    double convection = 0;
    double radiation = 0;
    double solar = 0;

    /// What the current must make up: the losses less the sun's heat.
    double net() const { return convection + radiation - solar; }
};

/// The balance at a conductor temperature.
HeatBalance balance(const Conductor& c, const Conditions& k, double temperature);

/// The current a conductor carries steadily at a temperature: the square root of the net loss
/// over the resistance at that temperature. Throws DesignError when the sun alone heats it past
/// that temperature.
double rating(const Conductor& c, const Conditions& k, double temperature);

/// The temperature a steady current runs a conductor at, where its heat balances.
double temperature(const Conductor& c, const Conditions& k, double current);

/// A moment of a conductor warming or cooling toward a new current.
struct Moment {
    /// Seconds since the current changed.
    double time = 0;
    double temperature = 0;
};

/// How a conductor's temperature moves after its current steps from `from` to `to` amperes,
/// starting steady at the first: the heat the current and the sun put in less what the air
/// takes, over the conductor's heat capacity, stepped every `step` seconds for `duration`.
std::vector<Moment> transient(const Conductor& c, const Conditions& k, double from, double to,
                              double duration, double step = 10);

/// The temperature `duration` seconds after the current steps from `from` to `to`.
double after(const Conductor& c, const Conditions& k, double from, double to, double duration);

/// The most current the conductor can step up to from `from` and stay at or below `limit` C for
/// `duration` seconds: the emergency rating, which a cooler start makes higher than the steady
/// one.
double emergency(const Conductor& c, const Conditions& k, double from, double limit,
                 double duration);

}  // namespace sw::thermal
