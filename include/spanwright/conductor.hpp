#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace sw {

/// What a conductor is made of.
enum class Family {
    /// Aluminium conductor, steel reinforced: aluminium strands over a steel core.
    acsr,
    /// All aluminium conductor, of hard drawn 1350 strands.
    aac,
    /// All aluminium alloy conductor, of 6201 strands.
    aaac,
    /// Galvanized steel strand, extra high strength, as shield wires and guys are strung.
    steel,
    /// Aluminium conductor, steel supported: annealed aluminium that carries little tension over
    /// a core that carries the rest, run hot without losing strength.
    acss,
};

/// The name a family is written with, as "ACSR".
std::string_view family_name(Family f);

/// The initial modulus of a family's conductors as a share of their final modulus.
double initial_ratio(Family f);

/// The strain ten years of creep at an everyday tension add to a family's conductors.
double ten_year_creep(Family f);

/// A bare stranded conductor, every figure in SI.
struct Conductor {
    /// The code word, as Drake.
    std::string name;
    Family family = Family::acsr;
    /// The strands, as "26/7" for aluminium over steel.
    std::string stranding;
    /// The whole cross section, square metres.
    double area = 0;
    /// The steel core's share of it, nothing for an all aluminium conductor.
    double core = 0;
    /// The outside diameter, metres.
    double diameter = 0;
    /// Kilograms per metre.
    double mass = 0;
    /// The rated tensile strength, newtons.
    double strength = 0;
    /// The final modulus of elasticity, pascals, for a conductor that has been loaded and let go.
    double modulus = 0;
    /// The secant modulus of the first loading, pascals: a new conductor's strands settle onto
    /// each other as it is first pulled, so it stretches more than it springs back.
    double initial_modulus = 0;
    /// The strain ten years of creep at an everyday tension add to the conductor's length.
    double creep = 0;
    /// The coefficient of thermal expansion, per degree.
    double expansion = 0;
    /// The AC resistance per metre at two temperatures, from which it is drawn in a line.
    double cool_temperature = 25;
    double cool_resistance = 0;
    double hot_temperature = 75;
    double hot_resistance = 0;
    /// How many subconductors make up a phase, and how far apart they are held. A bundle's mass,
    /// area and strength are all its subconductors'; the diameter is one subconductor's, which
    /// the ice and wind take on each.
    int subconductors = 1;
    double spacing = 0;
    /// Whether an ACSR's aluminium and steel are worked as two materials, so the aluminium can go
    /// slack when it is hot and leave the core to carry the tension alone. Otherwise the whole
    /// conductor stretches along one modulus and one expansion.
    bool bimetallic = false;

    /// One subconductor of a bundle, or the conductor itself.
    Conductor single() const;

    /// The weight per metre, newtons.
    double weight() const;

    /// The heat a metre takes to warm a degree at a temperature, J/m C: the aluminium's and the
    /// steel's together, each warming more readily as it gets hotter.
    double heat_capacity(double celsius) const;

    /// The AC resistance per metre at a temperature, by a straight line through the two given.
    double resistance(double celsius) const;

    /// The family and the code word, as "ACSR Drake".
    std::string title() const;

    /// Throws DesignError naming the conductor when any figure cannot be a conductor's.
    void check() const;
};

/// The steel of an ACSR's core: its modulus in the stranded core and its expansion.
inline constexpr double steel_modulus = 190e9;
inline constexpr double steel_expansion = 11.5e-6;

/// An ACSR's two materials, from its whole modulus and expansion and its core: the aluminium's
/// modulus and expansion are what, with the steel's, give the whole conductor's.
struct Materials {
    double aluminium_area = 0;
    double aluminium_modulus = 0;
    double aluminium_expansion = 0;
    double steel_area = 0;
};

/// The materials of a conductor with a steel core. Throws DesignError when it has none, or when
/// its figures leave the aluminium no stiffness.
Materials materials(const Conductor& c);

/// The strain a bimetallic conductor takes at an average tension and a temperature, from no
/// tension at 0 C, springing along its final moduli. Both materials stretch alike, the aluminium
/// carrying only tension, so above some temperature it is slack and the steel carries everything.
double bimetallic_strain(const Conductor& c, double tension, double temperature);

/// The temperature above which the aluminium goes slack at an average tension: the knee of the
/// sag against temperature. It is the steel's alone, so it is the same new and final.
double knee(const Conductor& c, double tension);

/// A phase of `n` subconductors of a conductor held `spacing` apart. Throws DesignError when there
/// are fewer than one or more than eight, or a bundle has no spacing.
Conductor bundle(const Conductor& c, int n, double spacing);

/// The conductors spanwright knows by name, in order of size within each family.
const std::vector<Conductor>& library();

/// A conductor of the library by its code word, with or without its family, in any case: "drake"
/// and "ACSR Drake" are the same. A code word two families share, as Drake, is the first family's
/// unless the family is named, as "ACSS Drake". Throws InputError listing the names when there is
/// none.
const Conductor& find_conductor(std::string_view name);

}  // namespace sw
