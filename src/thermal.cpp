#include "spanwright/thermal.hpp"

#include <algorithm>
#include <cmath>

#include "spanwright/error.hpp"

namespace sw::thermal {
namespace {

void check_air(const Air& air, double surface) {
    if (!std::isfinite(surface) || !(surface > -90 && surface < 1000)) {
        throw DesignError("a conductor temperature from -90 C to 1000 C");
    }
    if (!(air.temperature > -90 && air.temperature < 70)) {
        throw DesignError("an air temperature from -90 C to 70 C");
    }
    if (!(air.wind >= 0 && air.wind < 100)) {
        throw DesignError("a wind from nothing to 100 m/s");
    }
    if (!std::isfinite(air.angle) || !(air.elevation > -500 && air.elevation < 9000)) {
        throw DesignError("a wind angle, and an elevation from -500 m to 9000 m");
    }
}

}  // namespace

Film film(double celsius, double elevation) {
    Film f;
    f.viscosity = 1.458e-6 * std::pow(celsius + 273, 1.5) / (celsius + 383.4);
    f.density =
        (1.293 - 1.525e-4 * elevation + 6.379e-9 * elevation * elevation) / (1 + 0.00367 * celsius);
    f.conductivity = 2.424e-2 + 7.477e-5 * celsius - 4.407e-9 * celsius * celsius;
    return f;
}

double wind_direction_factor(double angle) {
    return 1.194 - std::cos(angle) + 0.194 * std::cos(2 * angle) + 0.368 * std::sin(2 * angle);
}

double natural_convection(const Conductor& c, const Air& air, double surface_temperature) {
    check_air(air, surface_temperature);
    double rise = surface_temperature - air.temperature;
    if (rise <= 0) {
        return 0;
    }
    Film f = film((surface_temperature + air.temperature) / 2, air.elevation);
    return 3.645 * std::sqrt(f.density) * std::pow(c.diameter, 0.75) * std::pow(rise, 1.25);
}

double convection(const Conductor& c, const Air& air, double surface_temperature) {
    check_air(air, surface_temperature);
    double rise = surface_temperature - air.temperature;
    if (rise <= 0) {
        return 0;
    }
    Film f = film((surface_temperature + air.temperature) / 2, air.elevation);
    double reynolds = c.diameter * f.density * air.wind / f.viscosity;
    double k = wind_direction_factor(air.angle);
    // the first formula holds for light winds, the second for strong; the larger is taken
    double low = k * (1.01 + 1.35 * std::pow(reynolds, 0.52)) * f.conductivity * rise;
    double high = k * 0.754 * std::pow(reynolds, 0.6) * f.conductivity * rise;
    return std::max({low, high, natural_convection(c, air, surface_temperature)});
}

double radiation(const Conductor& c, const Surface& s, const Air& air, double surface_temperature) {
    check_air(air, surface_temperature);
    if (!(s.emissivity >= 0.1 && s.emissivity <= 1)) {
        throw DesignError("an emissivity from 0.1 to 1");
    }
    double hot = (surface_temperature + 273) / 100;
    double cold = (air.temperature + 273) / 100;
    return 17.8 * c.diameter * s.emissivity * (std::pow(hot, 4) - std::pow(cold, 4));
}

}  // namespace sw::thermal
