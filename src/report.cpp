#include "spanwright/report.hpp"

#include <cmath>

#include "spanwright/chart.hpp"
#include "spanwright/clearance.hpp"
#include "spanwright/clipping.hpp"
#include "spanwright/design.hpp"
#include "spanwright/sagtension.hpp"
#include "spanwright/structures.hpp"
#include "spanwright/text.hpp"
#include "spanwright/units.hpp"
#include "spanwright/version.hpp"
#include "spanwright/vibration.hpp"

namespace sw {
namespace {

using units::figure;
using units::Kind;
using units::show;
using units::unit_of;

/// A Markdown table, the first row its heading.
class Markdown {
  public:
    explicit Markdown(std::vector<std::string> heading) : rows_{std::move(heading)} {}
    void row(std::vector<std::string> cells) { rows_.push_back(std::move(cells)); }
    std::string str() const {
        std::string out;
        for (std::size_t r = 0; r < rows_.size(); ++r) {
            out += "|";
            for (const std::string& c : rows_[r]) {
                out += " " + c + " |";
            }
            out += "\n";
            if (r == 0) {
                out += "|";
                for (std::size_t c = 0; c < rows_[0].size(); ++c) {
                    out += c == 0 ? " --- |" : " ---: |";
                }
                out += "\n";
            }
        }
        return out;
    }

  private:
    std::vector<std::vector<std::string>> rows_;
};

std::string unit(const char* what, Kind kind) {
    return std::string(what) + " (" + unit_of(kind) + ")";
}

/// The conductor's area: its whole section in SI, or its aluminium in kcmil, as a US size is
/// named.
std::string area_of(const Conductor& c) {
    if (units::shown() == units::System::si) {
        return show(c.area, Kind::area);
    }
    return show(c.area - c.core, Kind::area) + " of aluminium";
}

/// A diameter in millimetres, or inches in US units.
std::string across(double metres) {
    bool si = units::shown() == units::System::si;
    return text::fixed(units::express(metres, si ? "mm" : "in", Kind::length), si ? 2 : 3) +
           (si ? " mm" : " in");
}

std::string name_of(const Line& line, std::size_t i) {
    if (line.structures.empty()) {
        return std::to_string(i + 1);
    }
    return line.structures[i].name + "-" + line.structures[i + 1].name;
}

}  // namespace

Report report(const Line& line) {
    Report r;
    SagTension st = sag_tension(line);
    std::string body;
    const Conductor& c = line.conductor;
    body += "## Conductor and stringing\n\n" + c.title() + ", " + c.stranding + ", " + area_of(c) +
            ", " + across(c.diameter) + " across, rated " + show(c.strength, Kind::force) +
            ". Strung to " + show(st.cases.front().initial.horizontal, Kind::force) + " at " +
            show(line.stringing.temperature, Kind::temperature) + " across a ruling span of " +
            show(st.section.ruling(), Kind::length) + ". Final is after " +
            text::fixed(line.stringing.creep_years, 0) + " years of creep.\n\n";

    Markdown cases({"case", unit("temperature", Kind::temperature), unit("load", Kind::load),
                    unit("H new", Kind::force), unit("H final", Kind::force),
                    unit("greatest", Kind::force), "of RTS", unit("sag final", Kind::length)});
    for (const Case& k : st.cases) {
        cases.row({k.weather.name, figure(k.weather.temperature, Kind::temperature),
                   figure(k.load.resultant, Kind::load), figure(k.initial.horizontal, Kind::force),
                   figure(k.final.horizontal, Kind::force), figure(k.initial.greatest, Kind::force),
                   text::fixed(100 * k.initial.greatest / c.strength, 1) + "%",
                   figure(k.final.ruling_sag, Kind::length)});
    }
    body += "## Sags and tensions\n\n" + cases.str() + "\n";

    if (!line.limits.empty()) {
        Design d = design(line);
        Markdown limits({"limit", "as written", unit("allowed", Kind::force),
                         unit("stringing it allows", Kind::force)});
        for (std::size_t i = 0; i < d.allowances.size(); ++i) {
            const Allowance& a = d.allowances[i];
            limits.row({a.limit.weather + (a.limit.final ? " final" : "") +
                            (i == d.governing ? ", governs" : ""),
                        a.limit.written, figure(a.allowed, Kind::force),
                        figure(a.stringing, Kind::force)});
            double got =
                st.find(a.limit.weather).at(a.limit.final ? Stage::final : Stage::initial).greatest;
            if (got > a.allowed * (1 + 1e-9)) {
                r.findings.push_back({"the " + a.limit.weather + (a.limit.final ? " final" : "") +
                                      " tension, " + show(got, Kind::force) +
                                      ", is over its limit of " + show(a.allowed, Kind::force)});
            }
        }
        body += "## Limits\n\n" + limits.str() + "\n";
    }

    if (!line.structures.empty() && !line.ground.empty()) {
        Markdown ground(
            {"span", "case", unit("at", Kind::length), unit("clearance", Kind::length)});
        for (const Lowest& l : clearances(line, st)) {
            ground.row({name_of(line, l.span), l.weather, figure(l.chainage, Kind::length),
                        figure(l.clearance(), Kind::length)});
            if (line.ground_clearance > 0 && l.clearance() < line.ground_clearance) {
                r.findings.push_back({"span " + name_of(line, l.span) + " comes within " +
                                      show(l.clearance(), Kind::length) + " of the ground under " +
                                      l.weather + ", short of " +
                                      show(line.ground_clearance, Kind::length)});
            }
        }
        body += "## Clearance\n\n" + ground.str() + "\n";
        auto crossed = crossings(line, st);
        if (!crossed.empty()) {
            Markdown x({"crossing", "case", unit("clearance", Kind::length),
                        unit("needed", Kind::length)});
            for (const CrossingCheck& k : crossed) {
                x.row({k.crossing.name, k.lowest.weather,
                       figure(k.lowest.clearance(), Kind::length),
                       figure(k.crossing.clearance, Kind::length)});
                if (!k.enough()) {
                    r.findings.push_back({"the conductor comes within " +
                                          show(k.lowest.clearance(), Kind::length) + " of " +
                                          k.crossing.name + ", short of " +
                                          show(k.crossing.clearance, Kind::length)});
                }
            }
            body += x.str() + "\n";
        }
        for (const ObjectCheck& o : objects(line, st)) {
            if (!o.enough()) {
                r.findings.push_back({"the conductor blows within " +
                                      show(o.nearest.distance, Kind::length) + " of " +
                                      o.object.name + " under " + o.nearest.weather +
                                      ", short of " + show(o.object.clearance, Kind::length)});
            }
        }
    }

    if (!line.structures.empty()) {
        Markdown spans({"structure", unit("wind span", Kind::length),
                        unit("least weight span", Kind::length), "most swing"});
        std::vector<std::vector<Support>> each;
        for (const Case& k : st.cases) {
            each.push_back(supports(line, k, Stage::final));
        }
        for (std::size_t j = 0; j < line.structures.size(); ++j) {
            double least = INFINITY;
            double swing = 0;
            std::string where;
            for (std::size_t k = 0; k < st.cases.size(); ++k) {
                least = std::min(least, each[k][j].weight_span);
                if (each[k][j].uplift()) {
                    where = st.cases[k].weather.name;
                }
                swing = std::max(swing, each[k][j].swing);
            }
            const Structure& s = line.structures[j];
            spans.row({s.name, figure(each.front()[j].wind_span, Kind::length),
                       figure(least, Kind::length),
                       s.hold == Hold::suspension ? show(swing, Kind::angle) : "dead end"});
            if (!where.empty()) {
                r.findings.push_back(
                    {"the conductor pulls structure " + s.name + " up under " + where});
            }
            if (s.hold == Hold::suspension && line.swing_limit > 0 && swing > line.swing_limit) {
                r.findings.push_back({"the insulator at structure " + s.name + " swings " +
                                      show(swing, Kind::angle) + ", past its limit of " +
                                      show(line.swing_limit, Kind::angle)});
            }
        }
        body += "## Structures\n\n" + spans.str() + "\n";
    }

    // the chart a crew sags it by, new, every ten degrees from -20 C to 40 C
    {
        std::vector<std::string> head{unit("temperature", Kind::temperature),
                                      unit("H", Kind::force)};
        for (std::size_t i = 0; i < line.spans.size(); ++i) {
            head.push_back(name_of(line, i));
        }
        Markdown chart(head);
        for (const ChartRow& row : stringing_chart(st, {-20, 40, 10}, Stage::initial)) {
            std::vector<std::string> cells{figure(row.temperature, Kind::temperature),
                                           figure(row.hang.horizontal, Kind::force)};
            for (double sag : row.hang.sags) {
                cells.push_back(figure(sag, Kind::length));
            }
            chart.row(cells);
        }
        body +=
            "## Stringing chart\n\nThe new conductor bare and in still air, each span's sag in " +
            std::string(unit_of(Kind::length)) + ".\n\n" + chart.str() + "\n";
    }
    if (line.structures.size() > 2) {
        Markdown clamps(
            {"structure",
             "offset (" + std::string(units::shown() == units::System::si ? "mm" : "in") + ")",
             "toward"});
        for (const Offset& o : clipping_offsets(line, st, line.stringing.temperature)) {
            bool si = units::shown() == units::System::si;
            double v = units::express(std::abs(o.shift), si ? "mm" : "in", Kind::length);
            const std::string& toward =
                line.structures[o.shift > 0 ? o.structure - 1 : o.structure + 1].name;
            clamps.row({line.structures[o.structure].name, text::fixed(v, si ? 1 : 2),
                        std::abs(o.shift) < 5e-4 ? "" : toward});
        }
        body += "## Clipping offsets\n\nSagged in blocks at " +
                show(line.stringing.temperature, Kind::temperature) +
                ", each clamp moves from its mark toward the structure named.\n\n" + clamps.str() +
                "\n";
    }

    double everyday = std::isnan(line.everyday) ? line.stringing.temperature : line.everyday;
    double h = st.final.horizontal(c.weight(), everyday);
    double safe = vibration::safe_constant(line.terrain);
    body += "## Vibration\n\nFinal at " + show(everyday, Kind::temperature) +
            " the conductor is strung to an H/w of " + show(h / c.weight(), Kind::length) +
            " against a safe " + show(safe, Kind::length) +
            (h / c.weight() > safe ? "; it wants dampers.\n" : "; it is safe undamped.\n");
    if (h / c.weight() > safe) {
        // how many Stockbridge dampers each span wants a side, and how far out the first goes
        Markdown dampers(
            {"span", unit("length", Kind::length), "a side", unit("from the clamp", Kind::length)});
        for (std::size_t i = 0; i < line.spans.size(); ++i) {
            vibration::Dampers d = vibration::dampers(c, h, line.spans[i].length);
            dampers.row({name_of(line, i), figure(line.spans[i].length, Kind::length),
                         std::to_string(d.count), figure(d.placement, Kind::length)});
        }
        body += "\n" + dampers.str();
    }
    if (h / c.weight() > safe) {
        r.notes.push_back(
            "the conductor is strung past its safe design tension, so every span "
            "wants Stockbridge dampers");
    }

    std::string head = "# " + line.name + "\n\nWorked by spanwright " + std::string(version) +
                       ".\n\n## Findings\n\n";
    if (r.findings.empty()) {
        head += "Nothing wants attention.\n\n";
    }
    for (const Finding& f : r.findings) {
        head += "- " + f.what + "\n";
    }
    if (!r.findings.empty()) {
        head += "\n";
    }
    if (!r.notes.empty()) {
        head += "## Notes\n\n";
        for (const std::string& n : r.notes) {
            head += "- " + n + "\n";
        }
        head += "\n";
    }
    r.markdown = head + body;
    return r;
}

}  // namespace sw
