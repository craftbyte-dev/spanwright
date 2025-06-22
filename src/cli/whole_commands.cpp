#include <algorithm>
#include <cmath>
#include <string>

#include "commands.hpp"
#include "spanwright/cli.hpp"
#include "spanwright/error.hpp"
#include "spanwright/report.hpp"
#include "spanwright/sagtension.hpp"
#include "spanwright/section.hpp"
#include "spanwright/shield.hpp"
#include "spanwright/text.hpp"
#include "spanwright/units.hpp"

namespace sw::cli {

using units::figure;
using units::Kind;
using units::show;
using units::unit_of;

// What is said about a whole line at once: the report, and the check of every finding.

int report_command(Args& args, Streams& io) {
    auto out = args.option("out");
    std::vector<Line> parts = load_sections(args, false);
    // one document for the whole line, a part of it for each section
    std::string markdown;
    std::string overview;
    std::size_t found = 0;
    for (std::size_t k = 0; k < parts.size(); ++k) {
        Report r = report(parts[k]);
        found += r.findings.size();
        if (parts.size() > 1) {
            const Line& p = parts[k];
            overview += "| " + std::to_string(k + 1) + " | " + p.structures.front().name + " to " +
                        p.structures.back().name + " | " + std::to_string(p.spans.size()) + " | " +
                        figure(Section(p.spans).ruling(), Kind::length) + " | " +
                        std::to_string(r.findings.size()) + " |\n";
        }
        std::string text = r.markdown;
        if (parts.size() > 1) {
            const Line& p = parts[k];
            // each section's title says which it is, and its headings sit one level down
            std::string title = "# " + p.name + ", section " + std::to_string(k + 1) + " of " +
                                std::to_string(parts.size()) + ": " + p.structures.front().name +
                                " to " + p.structures.back().name + "\n";
            text = title + text.substr(text.find('\n') + 1);
            for (std::size_t at = text.find("\n## "); at != std::string::npos;
                 at = text.find("\n## ", at + 4)) {
                text.insert(at + 1, "#");
            }
        }
        markdown += "\n" + text;
    }
    if (parts.size() > 1) {
        markdown = "# " + parts.front().name + "\n\nThe line has " + std::to_string(parts.size()) +
                   " tension sections, each strung and worked on its own ruling span.\n\n" +
                   "| section | from and to | spans | ruling span (" + unit_of(Kind::length) +
                   ") | findings |\n| --- | --- | ---: | ---: | ---: |\n" + overview + markdown;
    } else {
        markdown.erase(0, 1);
    }
    if (!out) {
        io.out << markdown;
    } else {
        save(*out, markdown);
        io.out << "wrote the report on " << parts.front().name << " to " << *out << ", " << found
               << (found == 1 ? " finding" : " findings") << "\n";
    }
    return found == 0 ? ok : findings;
}

int check_command(Args& args, Streams& io) {
    bool as_json = args.flag("json");
    std::vector<Line> parts = load_sections(args, false);
    std::vector<std::string> found;
    std::vector<std::string> notes;
    for (std::size_t k = 0; k < parts.size(); ++k) {
        const Line& line = parts[k];
        std::string where = parts.size() == 1 ? "" : "section " + std::to_string(k + 1) + ": ";
        Report r = report(line);
        for (const Finding& f : r.findings) {
            found.push_back(where + f.what);
        }
        for (const std::string& n : r.notes) {
            notes.push_back(where + n);
        }
        if (line.shield && !line.structures.empty()) {
            std::vector<ShieldSpan> spans = coordinate(line);
            for (std::size_t i = 0; i < spans.size(); ++i) {
                if (spans[i].ratio() > line.shield->ratio || spans[i].separation <= 0) {
                    found.push_back(where + "the shield wire sags " +
                                    text::fixed(100 * spans[i].ratio(), 0) +
                                    "% of the phase in span " + span_name(line, i));
                }
            }
        }
    }
    if (as_json) {
        json::Value list = json::Value::array();
        for (const std::string& f : found) {
            list.add(f);
        }
        json::Value said = json::Value::array();
        for (const std::string& n : notes) {
            said.add(n);
        }
        json::Value doc = document("check");
        doc.put("line", parts.front().name).put("findings", list).put("notes", said);
        io.out << doc.str();
        return found.empty() ? ok : findings;
    }
    io.out << parts.front().name << ": " << found.size()
           << (found.size() == 1 ? " finding" : " findings") << "\n";
    for (const std::string& f : found) {
        io.out << "- " << f << "\n";
    }
    for (const std::string& n : notes) {
        io.out << "note: " << n << "\n";
    }
    return found.empty() ? ok : findings;
}

int compare_command(Args& args, Streams& io) {
    std::vector<std::string> files = args.finish(2, 4);
    std::vector<Line> lines;
    std::vector<SagTension> worked;
    for (const std::string& f : files) {
        Line l = read_line(f);
        // the first file says the units the table is shown in, unless the command line does
        if (lines.empty()) {
            units::prefer(l.units);
        }
        std::vector<Line> parts = tension_sections(l);
        if (parts.size() > 1) {
            throw UsageError(f + " has " + std::to_string(parts.size()) +
                             " tension sections; compare lines of one");
        }
        lines.push_back(parts.front());
        worked.push_back(sag_tension(parts.front()));
    }
    std::vector<std::string> head{""};
    for (const Line& l : lines) {
        head.push_back(l.name);
    }
    text::Table t(head);
    auto row = [&](const std::string& what, auto value) {
        std::vector<std::string> cells{what};
        for (std::size_t k = 0; k < lines.size(); ++k) {
            cells.push_back(value(lines[k], worked[k]));
        }
        t.row(cells);
    };
    row("conductor", [](const Line& l, const SagTension&) { return l.conductor.title(); });
    row(heading("ruling span", Kind::length), [](const Line&, const SagTension& st) {
        return figure(st.section.ruling(), Kind::length);
    });
    row(heading("strung to", Kind::force), [](const Line&, const SagTension& st) {
        return figure(st.cases.front().initial.horizontal, Kind::force);
    });
    row("strung, of RTS", [](const Line& l, const SagTension& st) {
        return text::fixed(100 * st.cases.front().initial.greatest / l.conductor.strength, 1) + "%";
    });
    row(heading("final, everyday", Kind::force), [](const Line&, const SagTension& st) {
        return figure(st.cases.front().final.horizontal, Kind::force);
    });
    row(heading("greatest", Kind::force), [](const Line&, const SagTension& st) {
        double most = 0;
        for (const Case& c : st.cases) {
            most = std::max(most, c.initial.greatest);
        }
        return figure(most, Kind::force);
    });
    row(heading("deepest sag", Kind::length), [](const Line&, const SagTension& st) {
        double most = 0;
        for (const Case& c : st.cases) {
            most = std::max(most, c.final.ruling_sag);
        }
        return figure(most, Kind::length);
    });
    row("findings",
        [](const Line& l, const SagTension&) { return std::to_string(report(l).findings.size()); });
    io.out << t.str()
           << "\nthe deepest sag is the ruling span's, final, in whichever case sags it most\n";
    return ok;
}

}  // namespace sw::cli
