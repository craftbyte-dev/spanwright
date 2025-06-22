#pragma once

#include <functional>
#include <istream>
#include <ostream>
#include <string_view>
#include <vector>

#include "args.hpp"
#include "spanwright/json.hpp"
#include "spanwright/line.hpp"
#include "spanwright/thermal.hpp"

namespace sw::cli {

/// The streams a command reads from and writes to.
struct Streams {
    std::istream& in;
    std::ostream& out;
};

/// A command of the spanwright program.
struct Command {
    std::string_view name;
    std::string_view summary;
    std::string_view usage;
    /// What it prints and what its options do, shown by --help.
    std::string_view details;
    int (*run)(Args&, Streams&);
};

/// The line a command works on, from the file named on the command line: its one tension
/// section, or the one --section names.
Line load_line(Args& args);

/// The tension sections a command works on: every one of the file's, or the one --section
/// names; with `one`, a line of several sections must name one.
std::vector<Line> load_sections(Args& args, bool one);

/// Runs `work` on each tension section the command line asks for, headed by its ends when there
/// are several, and exits with the most serious status any gave.
int each_section(Args& args, Streams& io, bool one, const std::function<int(const Line&)>& work);

/// A JSON object that says what wrote it, for every document a command prints. Quantities in
/// documents are always SI, and each key names its unit.
json::Value document(const std::string& kind);

/// Writes a file as given, an InputError naming it if it cannot be written.
void save(const std::string& path, const std::string& text);

/// The name of a line's span: its number, or the structures at its ends, as "4-5".
std::string span_name(const Line& line, std::size_t i);

/// The air, surface and sun from --air, --wind, --angle, --elevation, --emissivity,
/// --absorptivity, and --latitude with --day, --hour, --azimuth and --hazy.
thermal::Conditions conditions(Args& args);

/// The conditions in a line or two for people.
std::string describe(const thermal::Conditions& k);

/// A span of the line by its number, from 1, or by the structures at its ends, as "4-5".
std::size_t find_span(const Line& line, const std::string& which);

/// A column's heading, its name and the unit its figures are in, as "sag m".
std::string heading(const char* what, units::Kind kind);

/// A thin length, as ice or a conductor's diameter, in mm or in, without its unit.
std::string thin(double metres);

/// The unit thin() shows in.
std::string thin_unit();

int catenary_command(Args& args, Streams& io);
int chart_command(Args& args, Streams& io);
int check_command(Args& args, Streams& io);
int clearance_command(Args& args, Streams& io);
int clipping_command(Args& args, Streams& io);
int compare_command(Args& args, Streams& io);
int conductors_command(Args& args, Streams& io);
int convert_command(Args& args, Streams& io);
int design_command(Args& args, Streams& io);
int districts_command(Args& args, Streams& io);
int loads_command(Args& args, Streams& io);
int measure_command(Args& args, Streams& io);
int profile_command(Args& args, Streams& io);
int pull_command(Args& args, Streams& io);
int rating_command(Args& args, Streams& io);
int reels_command(Args& args, Streams& io);
int report_command(Args& args, Streams& io);
int sag_command(Args& args, Streams& io);
int sagging_command(Args& args, Streams& io);
int shield_command(Args& args, Streams& io);
int spans_command(Args& args, Streams& io);
int structures_command(Args& args, Streams& io);
int swing_command(Args& args, Streams& io);
int template_command(Args& args, Streams& io);
int unbalanced_command(Args& args, Streams& io);
int vibration_command(Args& args, Streams& io);

}  // namespace sw::cli
