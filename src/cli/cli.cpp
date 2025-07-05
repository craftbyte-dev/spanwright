#include "spanwright/cli.hpp"

#include <array>
#include <string>

#include "commands.hpp"
#include "spanwright/error.hpp"
#include "spanwright/text.hpp"
#include "spanwright/units.hpp"
#include "spanwright/version.hpp"

namespace sw::cli {
namespace {

constexpr std::array<Command, 26> commands{{
    {"catenary", "how one span hangs at a tension, or the tension for a sag",
     "--span LEN [--rise LEN] (--tension F | --sag LEN) (--conductor NAME | --weight N/M) [--json]",
     "Hangs a conductor of the library, or one of a --weight per length, across a --span whose\n"
     "far support is --rise above the near, below when negative. Given the horizontal --tension,\n"
     "prints the sag and where it is, the low point, the conductor's length and the tension at\n"
     "each support, and says when a support is pulled up; given a --sag at midspan, works out the\n"
     "tension first.",
     catenary_command},
    {"chart", "the stringing chart: sags and tension by temperature",
     "FILE [--from TEMP] [--to TEMP] [--step DIFF] [--final] [--span NAME] [--stopwatch N] [--csv "
     "| --json]",
     "Lists the horizontal tension, the ruling span's sag and each span's sag for the bare "
     "conductor\n"
     "in still air, from --from to --to, -20 C to 50 C unless given, every --step, 5 degrees "
     "unless\n"
     "given. The chart is for the new conductor, as it is strung; --final gives it once it has "
     "crept.\n"
     "--csv writes it for a spreadsheet. --stopwatch gives, for each span, the seconds for that "
     "many\n"
     "waves to return instead of its sag.",
     chart_command},
    {"check", "every check of a line at once: limits, clearances, uplift, swing and the shield",
     "FILE [--section N] [--json]",
     "Works every tension section of the line, or the one --section names, and lists what wants\n"
     "attention: a tension over its limit, a clearance short over the ground or a crossing, a "
     "structure\n"
     "pulled up, an insulator swung past its limit, a shield wire sagging past its share of the "
     "phase.\n"
     "Then the notes, as the dampers a tight conductor wants. Exits 3 when anything is found, so "
     "a\n"
     "script or a build can stop on it.",
     check_command},
    {"clearance", "the lowest the conductor comes to the ground in each span", "FILE [--json]",
     "Needs the file's structures and ground profile. For each span, finds the lowest the final\n"
     "conductor comes to the ground in any weather case, a wind's swing taken off its sag, and "
     "where.\n"
     "With [clearance] ground in the file, marks each span short of it and exits 3 when any is.",
     clearance_command},
    {"clipping", "the clipping offsets for a conductor sagged in blocks",
     "FILE [--temperature TEMP] [--json]",
     "Needs the file's structures. A conductor sagged in free running blocks at --temperature, "
     "the\n"
     "stringing temperature unless given, passes its whole tension through each block, so its\n"
     "horizontal tension differs from span to span on a slope. Lists it in each span, then how far "
     "to\n"
     "move each suspension clamp from the mark made at its block so that, clipped in, every span "
     "hangs\n"
     "at the one horizontal tension.",
     clipping_command},
    {"compare", "two to four lines side by side", "FILE FILE [FILE FILE]",
     "Sets two to four line files of one tension section each side by side: the conductor, the\n"
     "ruling span, the stringing tension and its share of the rated strength, the final everyday\n"
     "tension, the greatest tension of any case, the deepest final sag and the findings each has.",
     compare_command},
    {"conductors", "the conductors spanwright knows by name",
     "[--family acsr|acss|aac|aaac|steel] [--json]",
     "Lists each conductor of the library with its stranding, area, diameter, mass, rated\n"
     "strength, final modulus, thermal expansion and resistance; --family shows one family.",
     conductors_command},
    {"convert", "a quantity from one unit into another",
     "AMOUNT UNIT UNIT, such as 795 kcmil mm2 or 6300 lb kN",
     "Converts between the units line files take: lengths, areas, forces, loads, pressures,\n"
     "temperatures, speeds, angles, masses per length, currents, resistances and times.",
     convert_command},
    {"design", "the stringing tension a line's limits allow", "FILE [--json]",
     "For each limit of the file's [limits], the tension it allows and the horizontal stringing\n"
     "tension at which its weather case reaches it; the least of them governs. When the file "
     "strings\n"
     "the conductor to a tension of its own, says whether that is within every limit, and exits 3\n"
     "when it is not.",
     design_command},
    {"districts", "the NESC loading districts", "[--json]",
     "Lists the heavy, medium and light districts with their temperature, radial ice, wind\n"
     "pressure and the constant added to the resultant load.",
     districts_command},
    {"loads", "the factored loads one conductor puts on every structure",
     "FILE [--case NAME] [--json]",
     "Needs the file's structures. For the weather --case, the one that loads the conductor most\n"
     "unless given, lists each structure's factored loads from one conductor, final: the weight "
     "span's\n"
     "conductor and ice and half the insulator string down, the wind on the wind span and the pull "
     "of\n"
     "a turn across the line, and the tension a dead end holds along it. The factors are NESC "
     "Grade\n"
     "B's for rule 250B, 1.50, 2.50 and 1.65, unless the file's [loads] gives others.",
     loads_command},
    {"measure", "a sag measured in the field against the design, and the conductor to take up",
     "FILE --span NAME [--temperature TEMP] (--sag LEN | --seconds TIME [--returns N]) "
     "[--final] [--json]",
     "Takes the sag measured in the --span named, at the --temperature of the conductor when it "
     "was\n"
     "measured, or the --seconds a stopwatch took for --returns waves, 3 unless given. Gives the\n"
     "horizontal tension it hangs at against the design's at that temperature, the stringing "
     "tension\n"
     "that conductor is strung to, and how much conductor to take up or let out of the span to "
     "bring\n"
     "it to the design. The design is the new conductor's, or with --final the crept one's. With\n"
     "no --temperature, gives the temperature at which the designed conductor hangs at that sag,\n"
     "as a sag monitor reads the conductor's temperature.",
     measure_command},
    {"profile", "the line's profile drawn as SVG",
     "FILE [--cases NAME,NAME] [--exaggeration N] [--scale PX] [--out FILE.svg]",
     "Draws the ground, the clearance line above it, the crossings, each structure and the final\n"
     "conductor in every weather case, or in the --cases named, heights drawn --exaggeration "
     "times\n"
     "the lengths, 5 unless given, at --scale pixels a metre, 0.8 unless given. Writes the drawing "
     "to\n"
     "--out, or prints it.",
     profile_command},
    {"pull", "the tensions through the stringing blocks as the conductor is pulled",
     "FILE [--tension F] [--friction SHARE] [--back] [--json]",
     "Needs the file's structures. The tensioner at the first structure holds back --tension, the\n"
     "stringing tension unless given, and the conductor runs through a block at each structure to "
     "the\n"
     "puller at the last; with --back it runs the other way. Along each span the tension rises by "
     "the\n"
     "conductor's weight times the height it climbs, and each block adds --friction, 1.5% unless\n"
     "given. Lists the tension into and out of each block and what the puller must pull.",
     pull_command},
    {"rating", "the current a conductor carries at a temperature, or the reverse",
     "(--conductor NAME | FILE) [--temperature TEMP | --current A] [--from A --for TIME] [--air "
     "TEMP] [--wind SPEED] "
     "[--angle DEG] [--elevation LEN] [--emissivity E] [--absorptivity A] [--latitude DEG [--day "
     "N] [--hour H] [--azimuth DEG] [--hazy]] [--json]",
     "Works the IEEE 738 steady heat balance of a library conductor, or a line file's. Gives the\n"
     "current that holds it at --temperature, 75 C unless given, or with --current the "
     "temperature\n"
     "that current runs it at. The air is at --air, 40 C unless given, with a --wind of 0.61 m/s\n"
     "unless given, at --angle to the line, square across it unless given. Emissivity and\n"
     "absorptivity are 0.5 unless given. With the line's --latitude the sun shines on the --day "
     "of\n"
     "the year at the --hour by the sun on a line running at --azimuth from north; without it "
     "there\n"
     "is no sun. With the current --from which it steps, and how long the step lasts --for, gives\n"
     "the temperature the --current reaches by then, or the most current that keeps it at or\n"
     "below --temperature: the emergency rating.",
     rating_command},
    {"reels", "the reels a phase takes, and where their splices go",
     "FILE --reel LEN [--tail LEN] [--clear LEN] [--json]",
     "Needs the file's structures. Lays reels of --reel conductor along the line from its first\n"
     "structure, the conductor as long as it hangs strung with a --tail past each dead end, 30 m\n"
     "unless given. Each reel runs to the last place a splice may go: in no span with a crossing, "
     "no\n"
     "nearer a structure than --clear, 15 m unless given, and never two in one span.",
     reels_command},
    {"report", "everything worked out for a line, as Markdown, its findings first",
     "FILE [--out FILE.md]",
     "Writes the conductor and its stringing, every case's sag and tension, the limits, and with "
     "the\n"
     "file's structures and ground the clearances, crossings, structures' spans and swings, and "
     "the\n"
     "vibration, with what wants attention listed first. Prints it, or writes it to --out. Exits "
     "3\n"
     "when there is anything to attend to.",
     report_command},
    {"sag", "the sags and tensions of a line in each weather case", "FILE [--json]",
     "Strings the line's conductor across the ruling span of its section at the stringing tension\n"
     "and works out each weather case of the file: the load per metre, the horizontal tension, "
     "the\n"
     "greatest tension along any span and its share of the rated strength, and the ruling span's "
     "sag.\n"
     "Then lists each span's sag in every case.",
     sag_command},
    {"sagging", "how a crew checks one span's sag: stopwatch, targets and angle of sight",
     "FILE --span NAME [--temperature TEMP] [--returns N] [--below LEN] [--json]",
     "For the --span named by its number or its structures, the new conductor at --temperature,\n"
     "the stringing temperature unless given: its sag and where it is, the time for --returns "
     "waves,\n"
     "3 unless given, to come back to a stopwatch, and the marks for sighting between targets. "
     "With\n"
     "the instrument --below the near attachment, the angle of sight that just touches the "
     "conductor.",
     sagging_command},
    {"shield", "whether the shield wire sags less than the phase and stays above it", "FILE",
     "Strings the file's [shield] wire above the phase conductor at every structure and compares\n"
     "their final sags at its temperature, the stringing temperature unless given: the shield's "
     "should\n"
     "be at most its ratio of the phase's, so it stays above at midspan where lightning strikes. "
     "Gives\n"
     "the least the shield comes above the phase along each span in any weather case, and exits 3 "
     "when\n"
     "a span sags too much or comes down to the phase.",
     shield_command},
    {"spans", "every span in detail under one case: length, sag, low point and end tensions",
     "FILE [--case NAME | --temperature TEMP] [--new] [--csv | --json]",
     "Lists each span of every tension section under the weather --case, the strung state unless\n"
     "given, final or with --new as it is strung: its length and rise, the conductor in it, the "
     "sag\n"
     "and where it is, the low point, which lies off the span when one end holds the conductor "
     "down,\n"
     "and the tension at each end.",
     spans_command},
    {"structures", "each structure's wind and weight spans, and any uplift",
     "FILE [--json] [--csv]",
     "Needs the file's structures. For each one lists the wind span, half of each span either "
     "side,\n"
     "and in every weather case the weight span, from the low point behind it to the low point "
     "ahead,\n"
     "for the final conductor. A weight span below nothing is uplift: the conductor pulls the\n"
     "structure up rather than hanging from it, and the command then exits 3.",
     structures_command},
    {"swing", "how far each suspension insulator swings in the wind and at line angles",
     "FILE [--json]",
     "Needs the file's structures. For each suspension structure lists the angle its insulator\n"
     "string swings to in every weather case, final: the wind on the conductor across the wind "
     "span,\n"
     "and the pull of the tension at a turn in the line, over the conductor's weight and half the\n"
     "string's. With [clearance] swing in the file, names every swing past it and exits 3.",
     swing_command},
    {"template", "the sag template to lay on a profile sheet and spot structures by",
     "FILE [--case NAME] [--scale 1:N] [--exaggeration N] [--out FILE.svg]",
     "Draws the curve of the ruling span's final conductor in the weather --case, the one that "
     "sags\n"
     "it deepest unless given, a ruling span either side of its low point, with the clearance "
     "curve\n"
     "the line's ground clearance below it. It is drawn at the profile sheet's --scale, 1:2000 "
     "unless\n"
     "given, heights --exaggeration times the lengths, 10 unless given, so it can be laid on the\n"
     "sheet to spot structures where the clearance curve just clears the ground.",
     template_command},
    {"unbalanced", "how the line settles when ice has fallen from some spans and not others",
     "FILE --case NAME --shed SPAN,SPAN [--json]",
     "Needs the file's structures. Leaves the ice of the weather --case on every span but those "
     "it\n"
     "has --shed from, which hang bare at the case's temperature, and lets the suspension "
     "insulators\n"
     "swing along the line until each takes up the difference in its spans' tensions. Lists each\n"
     "span's tension and sag beside the evenly iced line's, and how far each insulator swings.",
     unbalanced_command},
    {"vibration", "whether the conductor is strung tight enough to sing, and its dampers",
     "FILE [--json]",
     "Judges the final conductor's horizontal tension at the everyday temperature of the file's\n"
     "[vibration], the stringing temperature unless given, as H/w against CIGRE's safe design\n"
     "tension for its terrain. Gives the frequencies winds of 1 to 7 m/s set it vibrating at and "
     "the\n"
     "loops they make; when H/w is past the safe value, the Stockbridge dampers each span wants a "
     "side\n"
     "and how far from the clamp the first goes.",
     vibration_command},
}};

const Command* find(const std::string& name) {
    for (const Command& c : commands) {
        if (c.name == name) {
            return &c;
        }
    }
    return nullptr;
}

/// The commands in the groups the overview lists them in, by what each is for.
struct Group {
    std::string_view title;
    std::array<std::string_view, 9> names;
};

constexpr std::array<Group, 4> groups{{
    {"the line", {"sag", "design", "chart", "spans", "check", "report", "compare"}},
    {"the ground and the structures",
     {"clearance", "profile", "template", "structures", "swing", "loads", "shield", "unbalanced",
      "vibration"}},
    {"building it", {"sagging", "measure", "clipping", "pull", "reels"}},
    {"the conductor", {"rating", "catenary", "conductors", "districts", "convert"}},
}};

void overview(std::ostream& out) {
    out << "usage: spanwright COMMAND [options]\n";
    for (const Group& g : groups) {
        out << "\n" << g.title << ":\n";
        for (std::string_view name : g.names) {
            if (name.empty()) {
                continue;
            }
            const Command* c = find(std::string(name));
            out << "  " << c->name << std::string(12 - c->name.size(), ' ') << c->summary << "\n";
        }
    }
    out << "\nRun 'spanwright COMMAND --help' for a command's options. Any command given --us "
           "shows\nits quantities in US customary units, and given --si in SI, whatever the line "
           "file\nprefers.\n";
}

}  // namespace

std::vector<std::string> listed_commands() {
    std::vector<std::string> out;
    for (const Group& g : groups) {
        for (std::string_view name : g.names) {
            if (!name.empty()) {
                out.emplace_back(name);
            }
        }
    }
    return out;
}

std::vector<std::string> all_commands() {
    std::vector<std::string> out;
    for (const Command& c : commands) {
        out.emplace_back(c.name);
    }
    return out;
}

namespace {

void help(const Command& c, std::ostream& out) {
    out << "usage: spanwright " << c.name << " " << c.usage << "\n\n"
        << c.summary << ".\n\n"
        << c.details << "\n";
}

}  // namespace

int run(const std::vector<std::string>& words, std::istream& in, std::ostream& out,
        std::ostream& err) {
    if (words.empty()) {
        overview(err);
        return usage;
    }
    const std::string& name = words.front();
    if (name == "help" || name == "--help" || name == "-h") {
        if (words.size() == 1) {
            overview(out);
            return ok;
        }
        const Command* c = find(words[1]);
        if (!c) {
            err << "spanwright: no command " << words[1] << "\n";
            return usage;
        }
        help(*c, out);
        return ok;
    }
    if (name == "--version" || name == "version") {
        out << "spanwright " << version << "\n";
        return ok;
    }
    const Command* c = find(name);
    if (!c) {
        std::vector<std::string> names;
        for (const Command& k : commands) {
            names.emplace_back(k.name);
        }
        err << "spanwright: no command " << name;
        if (auto near = text::nearest(name, names)) {
            err << "; did you mean " << *near << "?";
        }
        err << "\n\n";
        overview(err);
        return usage;
    }
    Args args(std::vector<std::string>(words.begin() + 1, words.end()));
    Streams io{in, out};
    try {
        if (args.flag("help")) {
            help(*c, out);
            return ok;
        }
        bool us = args.flag("us");
        bool si = args.flag("si");
        if (us && si) {
            throw UsageError("give --us or --si, not both");
        }
        units::ShowIn shown(us ? units::System::us : units::System::si);
        if (us || si) {
            units::choose();
        }
        return c->run(args, io);
    } catch (const UsageError& e) {
        err << "spanwright " << c->name << ": " << e.what() << "\nusage: spanwright " << c->name
            << " " << c->usage << "\n";
        return usage;
    } catch (const InputError& e) {
        err << "spanwright " << c->name << ": " << e.what() << "\n";
        return failed;
    } catch (const DesignError& e) {
        err << "spanwright " << c->name << ": " << e.what() << "\n";
        return failed;
    }
}

}  // namespace sw::cli
