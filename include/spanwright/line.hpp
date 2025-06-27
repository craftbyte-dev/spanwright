#pragma once

#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "spanwright/catenary.hpp"
#include "spanwright/conductor.hpp"
#include "spanwright/ground.hpp"
#include "spanwright/loading.hpp"
#include "spanwright/thermal.hpp"
#include "spanwright/units.hpp"
#include "spanwright/vibration.hpp"

namespace sw {

/// How the conductor is strung: the horizontal tension it is pulled to, bare and in still air, at
/// a temperature. A tension of nothing means it is to be found from the line's limits.
struct Stringing {
    double temperature = 15;
    double horizontal = 0;
    /// The years of service the final conductor has crept for; a conductor's creep is quoted for
    /// ten.
    double creep_years = 10;
};

/// The creep strain a conductor reaches after some years, from its ten year figure: aluminium
/// creeps as the time to a small power, about a sixth, so most of it comes early.
double creep_after(double ten_year, double years);

/// The most tension a weather case may put in the conductor anywhere along a span: a share of the
/// rated strength, or a force. A limit holds for the conductor as it is strung, initial, or once
/// it has crept and been stretched by its worst load, final.
struct Limit {
    /// The weather case, or "strung" for the state the conductor is strung in.
    std::string weather;
    bool final = false;
    double share = 0;
    double force = 0;
    /// The limit as the file wrote it, for people.
    std::string written;

    /// The tension allowed, newtons.
    double allowed(const Conductor& c) const { return share > 0 ? share * c.strength : force; }
};

/// What a structure does with the conductor.
enum class Hold {
    /// The conductor hangs from an insulator string that swings along the line, so the horizontal
    /// tension is the same on both sides.
    suspension,
    /// The conductor is pulled to the structure and held there: a tension section ends.
    dead_end,
};

/// A pole or tower the conductor is attached to.
struct Structure {
    std::string name;
    /// Where it stands along the line, metres from the line's start.
    double chainage = 0;
    /// The ground's elevation at its foot, metres.
    double ground = 0;
    /// How far above the ground the conductor is attached, metres.
    double height = 0;
    Hold hold = Hold::suspension;
    /// How far the line turns at the structure, radians: its tension then pulls the structure
    /// toward the inside of the turn.
    double angle = 0;
    /// The suspension insulator string's length and weight, which the wind swings with the
    /// conductor.
    double insulator = 1.2;
    double insulator_weight = 400;

    /// The elevation of the attachment.
    double attachment() const { return ground + height; }
};

/// Something the line passes over that needs more clearance than open ground: a road, a
/// railway, a river or another line.
struct Crossing {
    std::string name;
    /// Where it starts and ends along the line, metres.
    double from = 0;
    double to = 0;
    /// The least the conductor may come to its surface.
    double clearance = 0;
    /// The elevation of its surface, a road's crown or a river's high water; NaN to take the
    /// ground's.
    double surface = 0;
};

/// Something beside the line the conductor must keep clear of when the wind blows it out: a
/// building, a sign or a tree line.
struct Object {
    std::string name;
    /// Where it stands along the line, and how far to the side of the conductor, metres.
    double chainage = 0;
    double offset = 0;
    /// The elevation of its top, the corner the conductor comes nearest.
    double top = 0;
    /// The least the conductor may come to it in any direction.
    double clearance = 0;
};

/// The shield wire strung above the phase conductor to take lightning.
struct ShieldWire {
    Conductor conductor;
    /// How far above the phase conductor's attachment it is attached at every structure.
    double above = 0;
    /// Its horizontal stringing tension at the line's stringing temperature.
    double horizontal = 0;
    /// The most its sag may be as a share of the phase conductor's.
    double ratio = 0.8;
    /// The temperature the two sags are compared at; NaN for the stringing temperature.
    double temperature = std::numeric_limits<double>::quiet_NaN();
};

/// A line as its file describes it: one conductor strung across a tension section, and the
/// weather it must be worked out in.
struct Line {
    std::string name;
    /// The units the file would be shown in, unless the command line chooses.
    units::System units = units::System::si;
    Conductor conductor;
    Stringing stringing;
    std::vector<Weather> weather;
    /// The spans, from the structures when the file gives them.
    std::vector<catenary::Span> spans;
    /// The structures along the line, in order of chainage; none when the file gives only spans.
    std::vector<Structure> structures;
    std::vector<Limit> limits;
    /// The ground under the line, when the file names a profile.
    Ground ground;
    /// The least the conductor may come to the ground, metres; nothing when the file sets none.
    double ground_clearance = 0;
    std::vector<Crossing> crossings;
    std::vector<Object> objects;
    /// The factors structure loads are multiplied by: vertical, wind and tension, Grade B's unless
    /// the file's [loads] gives others.
    double load_factors[3] = {1.50, 2.50, 1.65};
    /// The shield wire, when the line has one.
    std::optional<ShieldWire> shield;
    /// The air, surface and sun a current is rated in, for weather cases given a current.
    thermal::Conditions rating;
    /// The ground the line crosses, for its vibration, and the everyday temperature its tension
    /// is judged at; NaN for the stringing temperature.
    vibration::Terrain terrain = vibration::Terrain::obstacles;
    double everyday = std::numeric_limits<double>::quiet_NaN();
    /// The most a suspension insulator may swing before the conductor comes too near the
    /// structure, radians; nothing when the file sets no limit.
    double swing_limit = 0;

    /// A weather case by name. Throws InputError naming the cases when there is none.
    const Weather& weather_case(std::string_view name) const;
};

/// Reads a line file:
///
///     [line]        name, conductor (a library name), spans (lengths, comma separated, when
///                   the file gives no structures), ground (a CSV profile, beside the file),
///                   structures (a CSV survey of them, beside the file), library (a file of
///                   [conductor NAME] sections, searched before spanwright's own), units (si
///                   or us, to show it in),
///                   bundle (subconductors a phase) and spacing
///     [structure NAME] chainage, ground (its elevation, from the profile when not given),
///                   height (of the attachment above the ground), hold (suspension or dead
///                   end), angle (the line's turn there), insulator and insulator weight; the
///                   first and last are dead ends, and a dead end between them starts a new
///                   tension section
///     [conductor]   base (a library name), then name, family, stranding, area, core (the
///                   steel's area), model (linear, or bimetallic for aluminium and steel apart),
///                   diameter, mass,
///                   strength, modulus, initial modulus, creep, expansion, resistance and hot
///                   resistance, each resistance written as "0.0728 ohm/km at 25 C"; taken
///                   instead of the line's conductor
///     [stringing]   temperature and tension, the horizontal tension when strung; without a
///                   tension it is the most the limits allow; creep years, ten unless given
///     [limits]      a weather case's name, or strung, = the most tension it may cause, as a
///                   share of the rated strength, 60%, or a force; the name followed by
///                   "final" limits the conductor once it has crept
///     [clearance]   ground, the least the conductor may come to the ground, and swing, the
///                   most a suspension insulator may swing
///     [crossing NAME] from and to (chainages), clearance, and surface (its elevation, the
///                   ground's when not given)
///     [weather NAME] district (heavy, medium or light, to start from), temperature, ice, wind
///                   (a pressure), wind speed, constant and ice density; or a current, and the
///                   air it runs in, for the conductor's temperature to be worked out
///     [object NAME] chainage, offset (to the side of the conductor), top (its elevation) and
///                   clearance
///     [loads]       vertical, wind and tension, the factors a structure's loads are multiplied by
///     [shield]      conductor (a library name), above (its attachment over the phase's),
///                   tension, ratio (the most its sag may be of the phase's, 80% unless given)
///                   and temperature (to compare them at)
///     [vibration]   terrain (open flat, few obstacles, obstacles or sheltered) and the everyday
///                   temperature
///     [rating]      air, wind (speed, for cooling), angle, elevation, emissivity,
///                   absorptivity, and latitude, day, hour and azimuth for the sun
///
/// A ground profile is read from `directory`, the line file's own, unless its path is absolute.
/// Throws InputError naming the line of anything it cannot read.
Line parse_line(std::string_view text, const std::string& directory = "");

/// The line's tension sections, from one dead end to the next, each a line of its own with the
/// structures, spans and crossings between its ends; a line of spans alone is one section.
std::vector<Line> tension_sections(const Line& line);

/// Reads a line file from disk, an InputError naming the file when it cannot be read.
Line read_line(const std::string& path);

}  // namespace sw
