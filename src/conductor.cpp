#include "spanwright/conductor.hpp"

#include <algorithm>
#include <cmath>

#include "spanwright/error.hpp"
#include "spanwright/text.hpp"
#include "spanwright/units.hpp"

namespace sw {
namespace {

constexpr double mm2 = 1e-6;
constexpr double mm = 1e-3;
constexpr double kn = 1000;
constexpr double gpa = 1e9;
constexpr double per_km = 1e-3;

Conductor make(const char* name, Family f, const char* stranding, double area_mm2, double core_mm2,
               double dia_mm, double kg_per_m, double strength_kn, double modulus_gpa,
               double expansion_e6, double r25_ohm_km, double r75_ohm_km) {
    Conductor c;
    c.name = name;
    c.family = f;
    c.stranding = stranding;
    c.area = area_mm2 * mm2;
    c.core = core_mm2 * mm2;
    c.diameter = dia_mm * mm;
    c.mass = kg_per_m;
    c.strength = strength_kn * kn;
    c.modulus = modulus_gpa * gpa;
    c.initial_modulus = initial_ratio(f) * c.modulus;
    c.creep = ten_year_creep(f);
    // annealed aluminium carries little tension, so an ACSS is always two materials
    c.bimetallic = f == Family::acss;
    c.expansion = expansion_e6 * 1e-6;
    c.cool_resistance = r25_ohm_km * per_km;
    c.hot_resistance = r75_ohm_km * per_km;
    return c;
}

std::vector<Conductor> stock() {
    using F = Family;
    // ASTM B232 ACSR, B231 AAC and B399 AAAC sizes, from the makers' published tables
    return {
        make("Partridge", F::acsr, "26/7", 157.2, 22.01, 16.31, 0.5468, 50.3, 74.6, 18.9, 0.2143,
             0.2562),
        make("Linnet", F::acsr, "26/7", 198.4, 27.95, 18.29, 0.6893, 63.2, 74.6, 18.9, 0.1702,
             0.2033),
        make("Hawk", F::acsr, "26/7", 280.8, 39.10, 21.79, 0.9760, 86.7, 74.6, 18.9, 0.1199,
             0.1434),
        make("Dove", F::acsr, "26/7", 327.9, 45.92, 23.55, 1.1400, 99.6, 74.6, 18.9, 0.1028,
             0.1230),
        make("Drake", F::acsr, "26/7", 468.5, 65.67, 28.14, 1.6280, 140.1, 74.6, 18.9, 0.07283,
             0.08688),
        make("Cardinal", F::acsr, "54/7", 547.3, 63.90, 30.38, 1.8290, 150.5, 67.6, 19.4, 0.06020,
             0.07200),
        make("Bluebird", F::acsr, "84/19", 1181.0, 88.54, 44.75, 3.7410, 268.0, 61.4, 20.7, 0.02750,
             0.03230),
        make("Poppy", F::aac, "7", 53.5, 0, 9.36, 0.1462, 9.4, 59.0, 23.0, 0.5410, 0.6460),
        make("Tulip", F::aac, "19", 170.5, 0, 16.92, 0.4704, 27.7, 56.5, 23.0, 0.1700, 0.2030),
        make("Arbutus", F::aac, "37", 402.8, 0, 26.06, 1.1120, 62.4, 55.2, 23.0, 0.07240, 0.08650),
        make("Azusa", F::aaac, "7", 62.4, 0, 10.11, 0.1707, 20.5, 61.7, 23.0, 0.5420, 0.6460),
        make("Darien", F::aaac, "19", 283.5, 0, 21.79, 0.7818, 81.6, 58.6, 23.0, 0.1196, 0.1428),
        make("Greeley", F::aaac, "37", 469.2, 0, 28.14, 1.2950, 135.1, 57.2, 23.0, 0.07220,
             0.08620),
        // ASTM B856 ACSS on standard steel cores, the sizes of the ACSR they replace
        make("Hawk", F::acss, "26/7", 280.8, 39.10, 21.79, 0.9760, 63.6, 69.0, 19.1, 0.1159,
             0.1386),
        make("Drake", F::acss, "26/7", 468.5, 65.67, 28.14, 1.6280, 102.7, 69.0, 19.1, 0.07040,
             0.08400),
        // ASTM A475 extra high strength steel strand, for shield wires
        make("3/8 EHS", F::steel, "7", 51.1, 0, 9.52, 0.4060, 68.5, 186.0, 11.5, 2.950, 3.540),
        make("7/16 EHS", F::steel, "7", 71.3, 0, 11.11, 0.5940, 92.5, 186.0, 11.5, 2.110, 2.530),
        make("1/2 EHS", F::steel, "7", 96.6, 0, 12.70, 0.7690, 119.7, 186.0, 11.5, 1.560, 1.870),
    };
}

}  // namespace

std::string_view family_name(Family f) {
    switch (f) {
        case Family::acsr:
            return "ACSR";
        case Family::aac:
            return "AAC";
        case Family::aaac:
            return "AAAC";
        case Family::steel:
            return "steel";
        case Family::acss:
            return "ACSS";
    }
    return "conductor";
}

double initial_ratio(Family f) {
    // the first loading's secant modulus at about a third of the rated strength, against the
    // final modulus, as the makers' stress strain tests give it for each family
    switch (f) {
        case Family::acsr:
            return 0.82;
        case Family::aac:
            return 0.78;
        case Family::aaac:
            return 0.80;
        case Family::steel:
            return 0.95;
        case Family::acss:
            return 0.90;
    }
    return 1;
}

double ten_year_creep(Family f) {
    switch (f) {
        case Family::acsr:
            return 0.00045;
        case Family::aac:
            return 0.00080;
        case Family::aaac:
            return 0.00070;
        case Family::steel:
            return 0.00010;
        case Family::acss:
            return 0.00005;
    }
    return 0;
}

double Conductor::weight() const {
    return mass * units::gravity;
}

double Conductor::heat_capacity(double celsius) const {
    // steel at 7780 kg/m3 laid straight in the core, the rest of the mass aluminium; the
    // specific heats at 20 C and their rise per degree, as IEEE 738 takes them
    double steel = family == Family::steel ? mass : core * 7780;
    double aluminium = std::max(0.0, mass - steel);
    double warm = celsius - 20;
    return aluminium * 897 * (1 + 3.8e-4 * warm) + steel * 481 * (1 + 1.0e-4 * warm);
}

double Conductor::resistance(double celsius) const {
    double slope = (hot_resistance - cool_resistance) / (hot_temperature - cool_temperature);
    return cool_resistance + slope * (celsius - cool_temperature);
}

std::string Conductor::title() const {
    std::string one = std::string(family_name(family)) + " " + name;
    return subconductors == 1 ? one : std::to_string(subconductors) + " x " + one;
}

Conductor Conductor::single() const {
    if (subconductors == 1) {
        return *this;
    }
    Conductor c = *this;
    double n = subconductors;
    c.area /= n;
    c.core /= n;
    c.mass /= n;
    c.strength /= n;
    c.cool_resistance *= n;
    c.hot_resistance *= n;
    c.subconductors = 1;
    c.spacing = 0;
    return c;
}

Materials materials(const Conductor& c) {
    if (!(c.core > 0)) {
        throw DesignError(c.title() + ": only a conductor with a steel core is bimetallic");
    }
    Materials m;
    m.steel_area = c.core;
    m.aluminium_area = c.area - c.core;
    double whole = c.modulus * c.area;
    double steel = steel_modulus * c.core;
    m.aluminium_modulus = (whole - steel) / m.aluminium_area;
    if (!(m.aluminium_modulus > 0)) {
        throw DesignError(c.title() +
                          ": its modulus is no more than its core's, leaving the "
                          "aluminium no stiffness");
    }
    // the whole expansion is the two materials' weighted by their stiffness
    m.aluminium_expansion =
        (c.expansion * whole - steel_expansion * steel) / (m.aluminium_modulus * m.aluminium_area);
    return m;
}

double bimetallic_strain(const Conductor& c, double tension, double temperature) {
    Materials m = materials(c);
    double al = m.aluminium_area * m.aluminium_modulus;
    double st = m.steel_area * steel_modulus;
    // with the aluminium taut both carry the tension
    double both =
        (tension + (al * m.aluminium_expansion + st * steel_expansion) * temperature) / (al + st);
    if (both >= m.aluminium_expansion * temperature) {
        return both;
    }
    // otherwise the aluminium has grown longer than the strain and the steel carries it all
    return tension / st + steel_expansion * temperature;
}

double knee(const Conductor& c, double tension) {
    Materials m = materials(c);
    // where the aluminium's thermal strain catches up with the steel's elastic and thermal
    double st = m.steel_area * steel_modulus;
    double gap = m.aluminium_expansion - steel_expansion;
    if (!(gap > 0)) {
        throw DesignError(c.title() + ": its aluminium expands no more than its steel");
    }
    return tension / st / gap;
}

Conductor bundle(const Conductor& c, int n, double spacing) {
    if (n < 1 || n > 8) {
        throw DesignError("a phase is bundled of one to eight subconductors");
    }
    if (n > 1 && !(spacing > c.diameter && spacing < 2)) {
        throw DesignError(
            "a bundle's subconductors are held more than a diameter and less than "
            "2 m apart");
    }
    Conductor one = c.single();
    Conductor b = one;
    b.area *= n;
    b.core *= n;
    b.mass *= n;
    b.strength *= n;
    b.cool_resistance /= n;
    b.hot_resistance /= n;
    b.subconductors = n;
    b.spacing = n > 1 ? spacing : 0;
    return b;
}

void Conductor::check() const {
    auto refuse = [&](const std::string& what) { throw DesignError(title() + ": " + what); };
    auto positive = [](double v) { return v > 0 && std::isfinite(v); };
    if (!positive(area) || !positive(diameter)) {
        refuse("a conductor needs an area and a diameter greater than nothing");
    }
    bool cored = family == Family::acsr || family == Family::acss;
    if (!(core >= 0 && core < area) || (!cored && core != 0) ||
        (family == Family::acss && core == 0)) {
        refuse(
            "an ACSR may have a steel core and an ACSS must, less than the whole area, and no "
            "other conductor has one");
    }
    // a round wire is the most cross section a circle of the diameter can hold
    if (area / subconductors > units::pi / 4 * diameter * diameter) {
        refuse("its area is more than a circle of its diameter holds");
    }
    if (!positive(mass) || !positive(strength) || !positive(modulus)) {
        refuse("a conductor needs a mass, a strength and a modulus greater than nothing");
    }
    if (!(initial_modulus > 0) || initial_modulus > modulus) {
        refuse("its initial modulus must be above nothing and no more than its final modulus");
    }
    if (!(creep >= 0 && creep < 0.005)) {
        refuse("its creep must be a strain from nothing to under 0.005");
    }
    if (!(expansion > 0 && expansion < 1e-4)) {
        refuse("its thermal expansion must be above nothing and below 100e-6 per degree");
    }
    if (!positive(cool_resistance) || !positive(hot_resistance) ||
        !(hot_temperature > cool_temperature) || hot_resistance < cool_resistance) {
        refuse("its resistance must be given at two temperatures and rise between them");
    }
}

const std::vector<Conductor>& library() {
    static const std::vector<Conductor> all = stock();
    return all;
}

const Conductor& find_conductor(std::string_view name) {
    std::string wanted = text::lower(text::trim(name));
    for (const Conductor& c : library()) {
        if (wanted == text::lower(c.name) || wanted == text::lower(c.title())) {
            return c;
        }
    }
    std::string names;
    for (const Conductor& c : library()) {
        names += (names.empty() ? "" : ", ") + c.name;
    }
    throw InputError("no conductor called " + std::string(text::trim(name)) + "; there are " +
                     names);
}

}  // namespace sw
