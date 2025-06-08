#include <algorithm>
#include <fstream>

#include "commands.hpp"
#include "spanwright/cli.hpp"
#include "spanwright/error.hpp"
#include "spanwright/text.hpp"
#include "spanwright/version.hpp"

namespace sw::cli {

Line load_line(Args& args) {
    return load_sections(args, true).front();
}

std::vector<Line> load_sections(Args& args, bool one) {
    auto which = args.whole("section", 1, 1000);
    std::vector<std::string> words = args.finish(1, 1);
    Line line = read_line(words.front());
    units::prefer(line.units);
    std::vector<Line> parts = tension_sections(line);
    if (!one && !which) {
        return parts;
    }
    if (which) {
        if (static_cast<std::size_t>(*which) > parts.size()) {
            throw UsageError("the line has " + std::to_string(parts.size()) +
                             (parts.size() == 1 ? " tension section" : " tension sections"));
        }
        return {parts[static_cast<std::size_t>(*which) - 1]};
    }
    if (parts.size() > 1) {
        std::string list;
        for (std::size_t i = 0; i < parts.size(); ++i) {
            list += "\n  " + std::to_string(i + 1) + ": " + parts[i].structures.front().name +
                    " to " + parts[i].structures.back().name;
        }
        throw UsageError("the line has " + std::to_string(parts.size()) +
                         " tension sections; give the --section to work:" + list);
    }
    return {line};
}

int each_section(Args& args, Streams& io, bool one, const std::function<int(const Line&)>& work) {
    std::vector<Line> parts = load_sections(args, one);
    int status = ok;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (parts.size() > 1) {
            io.out << (i == 0 ? "" : "\n") << "section " << i + 1 << " of " << parts.size() << ": "
                   << parts[i].structures.front().name << " to " << parts[i].structures.back().name
                   << "\n\n";
        }
        status = std::max(status, work(parts[i]));
    }
    return status;
}

json::Value document(const std::string& kind) {
    json::Value v = json::Value::object();
    v.put("generator", std::string("spanwright ") + version).put("kind", kind);
    return v;
}

std::string span_name(const Line& line, std::size_t i) {
    if (line.structures.empty()) {
        return std::to_string(i + 1);
    }
    return line.structures.at(i).name + "-" + line.structures.at(i + 1).name;
}

void save(const std::string& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary);
    file << text;
    if (!file) {
        throw InputError("cannot write the file", 0, path);
    }
}

std::size_t find_span(const Line& line, const std::string& which) {
    std::string names;
    for (std::size_t i = 0; i < line.spans.size(); ++i) {
        std::string name = span_name(line, i);
        if (which == name || which == std::to_string(i + 1)) {
            return i;
        }
        names += (names.empty() ? "" : ", ") + name;
    }
    throw UsageError("no span " + which + "; the spans are " + names);
}

std::string heading(const char* what, units::Kind kind) {
    return std::string(what) + " " + units::unit_of(kind);
}

std::string thin(double metres) {
    bool si = units::shown() == units::System::si;
    double v = units::express(metres, si ? "mm" : "in", units::Kind::length);
    return text::fixed(v, si ? 1 : 2);
}

std::string thin_unit() {
    return units::shown() == units::System::si ? "mm" : "in";
}

}  // namespace sw::cli
