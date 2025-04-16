#include <fstream>

#include "commands.hpp"
#include "spanwright/error.hpp"
#include "spanwright/text.hpp"
#include "spanwright/version.hpp"

namespace sw::cli {

Line load_line(Args& args) {
    std::vector<std::string> words = args.finish(1, 1);
    return read_line(words.front());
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

std::string thin(double metres) {
    bool si = units::shown() == units::System::si;
    double v = units::express(metres, si ? "mm" : "in", units::Kind::length);
    return text::fixed(v, si ? 1 : 2);
}

std::string thin_unit() {
    return units::shown() == units::System::si ? "mm" : "in";
}

}  // namespace sw::cli
