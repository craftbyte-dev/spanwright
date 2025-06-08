#include "spanwright/units.hpp"

#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <string>

#include "spanwright/error.hpp"
#include "spanwright/text.hpp"

namespace sw::units {
namespace {

std::string squeeze(std::string_view s) {
    std::string out;
    for (char c : s) {
        if (c != ' ') {
            out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }
    return out;
}

/// A unit's spelling, its kind, and what takes a value in it to the SI unit: value times factor,
/// plus offset.
struct Unit {
    const char* spelling;
    Kind kind;
    double factor;
    double offset = 0;
};

constexpr double foot = 0.3048;
constexpr double pound = 0.45359237;
constexpr double pound_force = pound * gravity;

constexpr std::array<Unit, 69> table{{
    {"m", Kind::length, 1},
    {"km", Kind::length, 1000},
    {"cm", Kind::length, 0.01},
    {"mm", Kind::length, 0.001},
    {"ft", Kind::length, foot},
    {"feet", Kind::length, foot},
    {"foot", Kind::length, foot},
    {"in", Kind::length, foot / 12},
    {"inch", Kind::length, foot / 12},
    {"inches", Kind::length, foot / 12},
    {"mi", Kind::length, 1609.344},
    {"m2", Kind::area, 1},
    {"mm2", Kind::area, 1e-6},
    {"cm2", Kind::area, 1e-4},
    {"in2", Kind::area, foot* foot / 144},
    // a circular mil is the area of a circle a thousandth of an inch across
    {"cmil", Kind::area, pi / 4 * 2.54e-5 * 2.54e-5},
    {"kcmil", Kind::area, pi / 4 * 2.54e-5 * 2.54e-5 * 1000},
    {"mcm", Kind::area, pi / 4 * 2.54e-5 * 2.54e-5 * 1000},
    {"n", Kind::force, 1},
    {"kn", Kind::force, 1000},
    {"dan", Kind::force, 10},
    {"kgf", Kind::force, gravity},
    {"lbf", Kind::force, pound_force},
    {"lb", Kind::force, pound_force},
    {"lbs", Kind::force, pound_force},
    {"kip", Kind::force, 1000 * pound_force},
    {"kips", Kind::force, 1000 * pound_force},
    {"n/m", Kind::load, 1},
    {"kn/m", Kind::load, 1000},
    {"dan/m", Kind::load, 10},
    {"lb/ft", Kind::load, pound_force / foot},
    {"lbf/ft", Kind::load, pound_force / foot},
    {"plf", Kind::load, pound_force / foot},
    {"pa", Kind::pressure, 1},
    {"kpa", Kind::pressure, 1000},
    {"mpa", Kind::pressure, 1e6},
    {"gpa", Kind::pressure, 1e9},
    {"n/m2", Kind::pressure, 1},
    {"psf", Kind::pressure, pound_force / (foot * foot)},
    {"psi", Kind::pressure, pound_force / (foot * foot / 144)},
    {"ksi", Kind::pressure, 1000 * pound_force / (foot * foot / 144)},
    {"c", Kind::temperature, 1},
    {"f", Kind::temperature, 5.0 / 9.0, -32 * 5.0 / 9.0},
    {"k", Kind::temperature, 1, -273.15},
    {"m/s", Kind::speed, 1},
    {"km/h", Kind::speed, 1 / 3.6},
    {"kph", Kind::speed, 1 / 3.6},
    {"mph", Kind::speed, 0.44704},
    {"kn", Kind::speed, 1852.0 / 3600},
    {"kt", Kind::speed, 1852.0 / 3600},
    {"ft/s", Kind::speed, foot},
    {"deg", Kind::angle, pi / 180},
    {"degrees", Kind::angle, pi / 180},
    {"rad", Kind::angle, 1},
    {"kg/m", Kind::linear_mass, 1},
    {"kg/km", Kind::linear_mass, 0.001},
    {"lb/ft", Kind::linear_mass, pound / foot},
    {"lb/kft", Kind::linear_mass, pound / foot / 1000},
    {"a", Kind::current, 1},
    {"ka", Kind::current, 1000},
    {"ohm/m", Kind::resistance, 1},
    {"ohm/km", Kind::resistance, 0.001},
    {"ohm/mi", Kind::resistance, 1 / 1609.344},
    {"ohm/kft", Kind::resistance, 1 / (1000 * foot)},
    {"s", Kind::time, 1},
    {"sec", Kind::time, 1},
    {"min", Kind::time, 60},
    {"h", Kind::time, 3600},
    {"hr", Kind::time, 3600},
}};

std::optional<Unit> find(std::string_view unit, Kind kind) {
    std::string u = squeeze(unit);
    if (u.empty()) {
        switch (kind) {
            case Kind::angle:
                return Unit{"", kind, pi / 180};
            case Kind::area:
                return Unit{"", kind, 1e-6};
            default:
                return Unit{"", kind, 1};
        }
    }
    for (const Unit& t : table) {
        if (t.kind == kind && u == t.spelling) {
            return t;
        }
    }
    return std::nullopt;
}

}  // namespace

const char* name(Kind kind) {
    switch (kind) {
        case Kind::length:
            return "length";
        case Kind::area:
            return "area";
        case Kind::force:
            return "force";
        case Kind::load:
            return "load";
        case Kind::pressure:
            return "pressure";
        case Kind::temperature:
            return "temperature";
        case Kind::speed:
            return "speed";
        case Kind::angle:
            return "angle";
        case Kind::linear_mass:
            return "mass per length";
        case Kind::current:
            return "current";
        case Kind::resistance:
            return "resistance per length";
        case Kind::time:
            return "time";
    }
    return "quantity";
}

double parse(std::string_view text, Kind kind) {
    std::size_t start = 0;
    while (start < text.size() && text[start] == ' ') {
        ++start;
    }
    std::size_t end = start;
    while (end < text.size() &&
           (std::isdigit(static_cast<unsigned char>(text[end])) || text[end] == '.' ||
            text[end] == '-' || text[end] == '+' || text[end] == 'e' || text[end] == 'E')) {
        // an e is an exponent only before a digit or a sign
        if ((text[end] == 'e' || text[end] == 'E') &&
            (end + 1 >= text.size() || !(std::isdigit(static_cast<unsigned char>(text[end + 1])) ||
                                         text[end + 1] == '-' || text[end + 1] == '+'))) {
            break;
        }
        ++end;
    }
    // strtod rather than from_chars, which some standard libraries have only for integers
    std::string digits(text.substr(start, end - start));
    char* stop = nullptr;
    double value = digits.empty() ? 0 : std::strtod(digits.c_str(), &stop);
    bool whole = !digits.empty() && stop == digits.c_str() + digits.size();
    auto unit = find(text.substr(end), kind);
    if (!whole || !unit || !std::isfinite(value)) {
        throw InputError("\"" + std::string(text) + "\" is not a " + name(kind));
    }
    return value * unit->factor + unit->offset;
}

double temperature_difference(std::string_view text) {
    double t = parse(text, Kind::temperature);
    // a scale's offset belongs to the temperature, not to the size of its degree, so the zero of
    // the same unit is taken away
    std::size_t last = text.find_last_of("0123456789.");
    std::string unit(last == std::string_view::npos ? "" : text.substr(last + 1));
    return t - parse("0" + unit, Kind::temperature);
}

bool knows(std::string_view unit, Kind kind) {
    return !squeeze(unit).empty() && find(unit, kind).has_value();
}

double express(double si, std::string_view unit, Kind kind) {
    auto u = squeeze(unit).empty() ? std::nullopt : find(unit, kind);
    if (!u) {
        throw InputError("\"" + std::string(unit) + "\" is not a unit of " + name(kind));
    }
    return (si - u->offset) / u->factor;
}

namespace {

thread_local System system_shown = System::si;
thread_local bool system_chosen = false;

/// How a kind is shown in each system: the unit and the places it is read to.
struct Shown {
    const char* si;
    int si_places;
    const char* us;
    int us_places;
};

Shown shown_as(Kind kind) {
    switch (kind) {
        case Kind::length:
            return {"m", 2, "ft", 2};
        case Kind::area:
            return {"mm2", 1, "kcmil", 1};
        case Kind::force:
            return {"kN", 2, "lb", 0};
        case Kind::load:
            return {"N/m", 2, "lb/ft", 3};
        case Kind::pressure:
            return {"Pa", 0, "psf", 1};
        case Kind::temperature:
            return {"C", 1, "F", 1};
        case Kind::speed:
            return {"m/s", 2, "mph", 1};
        case Kind::angle:
            return {"deg", 1, "deg", 1};
        case Kind::linear_mass:
            return {"kg/m", 3, "lb/ft", 3};
        case Kind::current:
            return {"A", 0, "A", 0};
        case Kind::resistance:
            return {"ohm/km", 4, "ohm/mi", 4};
        case Kind::time:
            return {"s", 1, "s", 1};
    }
    return {"", 2, "", 2};
}

}  // namespace

ShowIn::ShowIn(System system) : was_(system_shown), was_chosen_(system_chosen) {
    system_shown = system;
    system_chosen = false;
}

ShowIn::~ShowIn() {
    system_shown = was_;
    system_chosen = was_chosen_;
}

bool prefer(System system) {
    if (system_chosen) {
        return false;
    }
    system_shown = system;
    return true;
}

void choose() {
    system_chosen = true;
}

System shown() {
    return system_shown;
}

const char* unit_of(Kind kind) {
    Shown s = shown_as(kind);
    return system_shown == System::si ? s.si : s.us;
}

std::string figure(double si, Kind kind) {
    Shown s = shown_as(kind);
    bool metric = system_shown == System::si;
    return text::fixed(express(si, metric ? s.si : s.us, kind), metric ? s.si_places : s.us_places);
}

std::string show(double si, Kind kind) {
    return figure(si, kind) + " " + unit_of(kind);
}

}  // namespace sw::units
