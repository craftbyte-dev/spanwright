#include "spanwright/loading.hpp"

#include <cmath>

#include "spanwright/error.hpp"
#include "spanwright/text.hpp"
#include "spanwright/units.hpp"

namespace sw {
namespace {

using units::Kind;

Weather nesc(const char* name, const char* temperature, const char* ice, const char* wind,
             const char* constant) {
    Weather w;
    w.name = name;
    w.temperature = units::parse(temperature, Kind::temperature);
    w.ice = units::parse(ice, Kind::length);
    w.wind = units::parse(wind, Kind::pressure);
    w.constant = units::parse(constant, Kind::load);
    return w;
}

}  // namespace

void Weather::check() const {
    auto refuse = [&](const std::string& what) {
        throw DesignError((name.empty() ? std::string("weather") : name) + ": " + what);
    };
    // the coldest air recorded on the ground, and hotter than any conductor is run
    if (!(temperature > -90 && temperature < 300)) {
        refuse("a temperature from -90 C to 300 C");
    }
    if (!(ice >= 0 && ice < 0.2)) {
        refuse("ice from nothing to under 200 mm thick");
    }
    if (!(wind >= 0 && wind < 20000)) {
        refuse("a wind pressure from nothing to under 20 kPa");
    }
    if (!(constant >= 0 && constant < 1000)) {
        refuse("a load constant from nothing to under 1000 N/m");
    }
    if (!(ice_density > 100 && ice_density <= 1000)) {
        refuse("an ice density above 100 and up to 1000 kg/m3");
    }
}

double Load::swing() const {
    return std::atan2(horizontal, vertical);
}

double ice_weight(const Conductor& c, const Weather& w) {
    // a ring of ice of thickness t round a diameter D has the area pi t (D + t)
    return c.subconductors * w.ice_density * units::gravity * units::pi * w.ice *
           (c.diameter + w.ice);
}

Load load(const Conductor& c, const Weather& w) {
    Load l;
    l.vertical = c.weight() + ice_weight(c, w);
    // the wind and the constant are on each subconductor of a bundle, which do not shield
    // each other at the spacings bundles are held at
    l.horizontal = c.subconductors * w.wind * (c.diameter + 2 * w.ice);
    l.resultant = std::hypot(l.vertical, l.horizontal) + c.subconductors * w.constant;
    return l;
}

double wind_pressure(double speed, double air_density, double drag) {
    if (!(speed >= 0) || !std::isfinite(speed)) {
        throw DesignError("a wind speed must be nothing or more");
    }
    if (!(air_density > 0 && air_density < 2) || !(drag > 0 && drag < 3)) {
        throw DesignError("an air density from nothing to 2 kg/m3 and a drag from nothing to 3");
    }
    return 0.5 * air_density * speed * speed * drag;
}

const std::vector<Weather>& districts() {
    static const std::vector<Weather> all = {
        nesc("heavy", "0 F", "0.5 in", "4 psf", "0.30 lb/ft"),
        nesc("medium", "15 F", "0.25 in", "4 psf", "0.20 lb/ft"),
        nesc("light", "30 F", "0 in", "9 psf", "0.05 lb/ft"),
    };
    return all;
}

const Weather& district(std::string_view name) {
    std::string wanted = text::lower(text::trim(name));
    for (const Weather& w : districts()) {
        if (w.name == wanted) {
            return w;
        }
    }
    throw InputError("no loading district " + std::string(text::trim(name)) +
                     "; there are heavy, medium and light");
}

}  // namespace sw
