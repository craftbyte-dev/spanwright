#include "spanwright/thermal.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "spanwright/error.hpp"
#include "spanwright/units.hpp"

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

SunPosition position(const Sun& sun) {
    if (!(std::abs(sun.latitude) <= units::pi / 2) || sun.day < 1 || sun.day > 366 ||
        !(sun.hour >= 0 && sun.hour <= 24) || !std::isfinite(sun.azimuth)) {
        throw DesignError("a sun needs a latitude, a day of the year, an hour and a line azimuth");
    }
    constexpr double degree = units::pi / 180;
    double declination = 23.46 * degree * std::sin((284.0 + sun.day) / 365 * 360 * degree);
    double hour_angle = (sun.hour - 12) * 15 * degree;
    double lat = sun.latitude;
    SunPosition p;
    p.altitude = std::asin(std::cos(lat) * std::cos(declination) * std::cos(hour_angle) +
                           std::sin(lat) * std::sin(declination));
    double chi = std::sin(hour_angle) /
                 (std::sin(lat) * std::cos(hour_angle) - std::cos(lat) * std::tan(declination));
    // the quadrant the arctangent cannot tell, from the hour and the sign of chi
    double base =
        hour_angle < 0 ? (chi >= 0 ? 0 : units::pi) : (chi >= 0 ? units::pi : 2 * units::pi);
    p.azimuth = base + std::atan(chi);
    p.incidence = std::acos(std::cos(p.altitude) * std::cos(p.azimuth - sun.azimuth));
    return p;
}

double solar_flux(const Sun& sun, double elevation) {
    double h = position(sun).altitude * 180 / units::pi;
    if (h <= 0) {
        return 0;
    }
    // IEEE 738's polynomials in the altitude in degrees, for a clear and an industrial sky
    static constexpr double clear[] = {-42.2391,    63.8044,    -1.9220,    3.46921e-2,
                                       -3.61118e-4, 1.94318e-6, -4.07608e-9};
    static constexpr double hazy[] = {53.1821,   14.2110,    6.6138e-1, -3.1658e-2,
                                      5.4654e-4, -4.3446e-6, 1.3236e-8};
    const double* k = sun.clear ? clear : hazy;
    double q = 0;
    for (int i = 6; i >= 0; --i) {
        q = q * h + k[i];
    }
    double thin = 1 + 1.148e-4 * elevation - 1.108e-8 * elevation * elevation;
    return std::max(0.0, q * thin);
}

double solar(const Conductor& c, const Surface& s, const Sun& sun, double elevation) {
    if (!(s.absorptivity >= 0.1 && s.absorptivity <= 1)) {
        throw DesignError("an absorptivity from 0.1 to 1");
    }
    return s.absorptivity * solar_flux(sun, elevation) * std::sin(position(sun).incidence) *
           c.diameter;
}

HeatBalance balance(const Conductor& bundled, const Conditions& k, double temperature) {
    Conductor c = bundled.single();
    HeatBalance b;
    b.convection = convection(c, k.air, temperature);
    b.radiation = radiation(c, k.surface, k.air, temperature);
    b.solar = k.sun ? solar(c, k.surface, *k.sun, k.air.elevation) : 0;
    return b;
}

double rating(const Conductor& bundled, const Conditions& k, double temperature) {
    // a bundle carries its subconductors' currents together, each cooled on its own
    Conductor c = bundled.single();
    double net = balance(c, k, temperature).net();
    if (!(net > 0)) {
        throw DesignError("the sun alone holds the conductor above " +
                          std::to_string(static_cast<int>(std::lround(temperature))) +
                          " C: it can carry no current there");
    }
    return bundled.subconductors * std::sqrt(net / c.resistance(temperature));
}

double temperature(const Conductor& bundled, const Conditions& k, double whole) {
    if (!(whole >= 0) || !std::isfinite(whole)) {
        throw DesignError("a current of nothing or more");
    }
    Conductor c = bundled.single();
    double current = whole / bundled.subconductors;
    // the heat lost rises faster than the heat made as the conductor warms, so they cross once
    auto surplus = [&](double t) {
        return current * current * c.resistance(t) - balance(c, k, t).net();
    };
    double lo = k.air.temperature - 30;
    double hi = 999;
    if (surplus(hi) > 0) {
        throw DesignError("the current would run the conductor past 1000 C");
    }
    for (int i = 0; i < 100 && hi - lo > 1e-9; ++i) {
        double mid = (lo + hi) / 2;
        (surplus(mid) > 0 ? lo : hi) = mid;
    }
    return (lo + hi) / 2;
}

std::vector<Moment> transient(const Conductor& bundled, const Conditions& k, double from,
                              double whole, double duration, double step) {
    Conductor c = bundled.single();
    double to = whole / bundled.subconductors;
    from /= bundled.subconductors;
    if (!(duration > 0) || !(step > 0) || duration / step > 1e6) {
        throw DesignError("a transient runs for a time and steps through it in a part of it");
    }
    if (!(to >= 0) || !std::isfinite(to)) {
        throw DesignError("a current of nothing or more");
    }
    auto rate = [&](double t) {
        double heat = to * to * c.resistance(t) - balance(c, k, t).net();
        return heat / c.heat_capacity(t);
    };
    double t = temperature(c, k, from);
    std::vector<Moment> out{{0, t}};
    for (double time = 0; time < duration - 1e-9;) {
        double dt = std::min(step, duration - time);
        // fourth order Runge Kutta, steady enough for steps of a minute
        double k1 = rate(t);
        double k2 = rate(t + dt / 2 * k1);
        double k3 = rate(t + dt / 2 * k2);
        double k4 = rate(t + dt * k3);
        t += dt / 6 * (k1 + 2 * k2 + 2 * k3 + k4);
        if (!(t < 1000)) {
            throw DesignError("the current would run the conductor past 1000 C");
        }
        time += dt;
        out.push_back({time, t});
    }
    return out;
}

double after(const Conductor& c, const Conditions& k, double from, double to, double duration) {
    return transient(c, k, from, to, duration, std::min(10.0, duration / 10)).back().temperature;
}

double emergency(const Conductor& c, const Conditions& k, double from, double limit,
                 double duration) {
    double start = temperature(c, k, from);
    if (!(start < limit)) {
        throw DesignError("the conductor already runs at the limit before the step");
    }
    // at least the steady rating, and short of what melts it within the time
    double lo = rating(c, k, limit);
    double hi = lo * 2;
    auto hotter = [&](double amps) {
        try {
            return after(c, k, from, amps, duration) > limit;
        } catch (const DesignError&) {
            return true;
        }
    };
    while (!hotter(hi)) {
        lo = hi;
        hi *= 2;
    }
    for (int i = 0; i < 60 && hi - lo > 1e-6 * hi; ++i) {
        double mid = (lo + hi) / 2;
        (hotter(mid) ? hi : lo) = mid;
    }
    return lo;
}

}  // namespace sw::thermal
