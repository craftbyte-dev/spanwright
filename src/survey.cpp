#include "spanwright/survey.hpp"

#include <cmath>
#include <fstream>
#include <map>
#include <sstream>

#include "spanwright/error.hpp"
#include "spanwright/text.hpp"
#include "spanwright/units.hpp"

namespace sw {
namespace {

using units::Kind;

/// A heading's column: its name, the unit its figures are in, and where it is.
struct Column {
    std::string unit;
    std::size_t index = 0;
};

/// Splits a heading cell into its name and the unit after it, as "station (ft)".
std::pair<std::string, std::string> named(const std::string& cell) {
    std::string t = text::lower(cell);
    std::size_t open = t.find('(');
    if (open != std::string::npos && t.back() == ')') {
        return {std::string(text::trim(t.substr(0, open))),
                std::string(text::trim(t.substr(open + 1, t.size() - open - 2)))};
    }
    std::size_t space = t.rfind(' ');
    if (space != std::string::npos) {
        std::string unit(text::trim(t.substr(space + 1)));
        if (units::knows(unit, Kind::length) || units::knows(unit, Kind::angle)) {
            return {std::string(text::trim(t.substr(0, space))), unit};
        }
    }
    return {t, ""};
}

}  // namespace

std::vector<Structure> parse_structures(std::string_view text) {
    if (text.substr(0, 3) == "\xEF\xBB\xBF") {
        text.remove_prefix(3);
    }
    std::map<std::string, Column> columns;
    std::size_t width = 0;
    std::vector<Structure> out;
    int at = 0;
    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t end = text.find('\n', start);
        std::string_view row =
            text::trim(text.substr(start, end == text.npos ? text.npos : end - start));
        start = end == text.npos ? text.size() : end + 1;
        ++at;
        if (row.empty() || row[0] == '#') {
            continue;
        }
        std::vector<std::string> cells = text::split(row, ',');
        if (columns.empty()) {
            width = cells.size();
            for (std::size_t i = 0; i < cells.size(); ++i) {
                auto [name, unit] = named(cells[i]);
                if (name == "station") {
                    name = "chainage";
                }
                columns[name] = {unit, i};
            }
            for (const char* need : {"name", "chainage", "height"}) {
                if (!columns.count(need)) {
                    throw InputError("the heading names a name, a chainage and a height column",
                                     at);
                }
            }
            continue;
        }
        if (cells.size() != width) {
            throw InputError("a row has as many cells as the heading", at);
        }
        auto cell = [&](const char* key) -> const std::string& {
            return cells[columns.at(key).index];
        };
        auto length = [&](const char* key) {
            try {
                return units::parse(cell(key) + " " + columns.at(key).unit, Kind::length);
            } catch (const InputError&) {
                throw InputError(std::string(key) + " is a length, not " + cell(key), at);
            }
        };
        Structure s;
        s.name = cell("name");
        if (s.name.empty()) {
            throw InputError("a structure needs its name", at);
        }
        s.chainage = length("chainage");
        s.height = length("height");
        if (!(s.height > 0)) {
            throw InputError("a conductor is attached above the ground", at);
        }
        s.ground =
            columns.count("ground") && !cell("ground").empty() ? length("ground") : std::nan("");
        if (columns.count("hold")) {
            std::string hold = text::lower(cell("hold"));
            if (hold == "dead end" || hold == "dead-end" || hold == "deadend") {
                s.hold = Hold::dead_end;
            } else if (!hold.empty() && hold != "suspension") {
                throw InputError("hold is suspension or dead end, not " + cell("hold"), at);
            }
        }
        if (columns.count("angle") && !cell("angle").empty()) {
            try {
                s.angle = units::parse(cell("angle") + " " + columns.at("angle").unit, Kind::angle);
            } catch (const InputError&) {
                throw InputError("angle is an angle, not " + cell("angle"), at);
            }
        }
        out.push_back(s);
    }
    if (out.empty()) {
        throw InputError("a structure survey needs a heading and a structure");
    }
    return out;
}

std::vector<Structure> read_structures(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw InputError("cannot read the file", 0, path);
    }
    std::stringstream text;
    text << file.rdbuf();
    try {
        return parse_structures(text.str());
    } catch (const InputError& e) {
        throw e.from(path);
    }
}

}  // namespace sw
