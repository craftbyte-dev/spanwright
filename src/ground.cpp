#include "spanwright/ground.hpp"

#include <cmath>
#include <fstream>
#include <sstream>

#include "spanwright/error.hpp"
#include "spanwright/text.hpp"
#include "spanwright/units.hpp"

namespace sw {
namespace {

/// A column of the heading: what it holds and the unit it is written in.
struct Column {
    std::string name;
    std::string unit = "m";
};

Column column(const std::string& cell) {
    Column c;
    std::string t = text::lower(cell);
    std::size_t open = t.find('(');
    if (open != std::string::npos && t.back() == ')') {
        c.name = std::string(text::trim(t.substr(0, open)));
        c.unit = std::string(text::trim(t.substr(open + 1, t.size() - open - 2)));
    } else if (std::size_t space = t.rfind(' '); space != std::string::npos) {
        c.name = std::string(text::trim(t.substr(0, space)));
        c.unit = std::string(text::trim(t.substr(space + 1)));
    } else {
        c.name = t;
    }
    if (!units::knows(c.unit, units::Kind::length)) {
        throw InputError("the column " + cell + " is not in a unit of length", 1);
    }
    return c;
}

}  // namespace

Ground::Ground(std::vector<GroundPoint> points) : points_(std::move(points)) {
    if (points_.size() < 2) {
        throw InputError("a ground profile needs two points at least");
    }
    for (std::size_t i = 1; i < points_.size(); ++i) {
        if (!(points_[i].chainage > points_[i - 1].chainage)) {
            throw InputError("the ground's chainages run forward, and this one does not",
                             points_[i].line);
        }
    }
}

double Ground::first() const {
    return points_.front().chainage;
}

double Ground::last() const {
    return points_.back().chainage;
}

double Ground::at(double chainage) const {
    if (points_.empty()) {
        throw DesignError("there is no ground profile");
    }
    // a hair of rounding at either end is still on the survey
    double slack = 1e-9 * (1 + std::abs(last()));
    if (!(chainage >= first() - slack && chainage <= last() + slack)) {
        throw DesignError("chainage " + text::fixed(chainage, 2) + " m is off the ground survey, " +
                          text::fixed(first(), 2) + " m to " + text::fixed(last(), 2) + " m");
    }
    std::size_t i = 1;
    while (i + 1 < points_.size() && points_[i].chainage < chainage) {
        ++i;
    }
    const GroundPoint& a = points_[i - 1];
    const GroundPoint& b = points_[i];
    double t = (chainage - a.chainage) / (b.chainage - a.chainage);
    return a.elevation + t * (b.elevation - a.elevation);
}

std::vector<GroundPoint> Ground::between(double from, double to) const {
    std::vector<GroundPoint> out;
    for (const GroundPoint& p : points_) {
        if (p.chainage > from && p.chainage < to) {
            out.push_back(p);
        }
    }
    return out;
}

Ground parse_ground(std::string_view text) {
    if (text.substr(0, 3) == "\xEF\xBB\xBF") {
        text.remove_prefix(3);
    }
    std::vector<GroundPoint> points;
    int at = 0;
    int along = -1;
    int up = -1;
    Column along_unit;
    Column up_unit;
    std::size_t width = 0;
    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t end = text.find('\n', start);
        std::string_view raw = text.substr(start, end == text.npos ? text.npos : end - start);
        start = end == text.npos ? text.size() : end + 1;
        ++at;
        std::string_view row = text::trim(raw);
        if (row.empty() || row[0] == '#') {
            continue;
        }
        std::vector<std::string> cells = text::split(row, ',');
        if (along < 0) {
            width = cells.size();
            for (std::size_t i = 0; i < cells.size(); ++i) {
                Column c = column(cells[i]);
                if (c.name == "chainage" || c.name == "station") {
                    along = static_cast<int>(i);
                    along_unit = c;
                } else if (c.name == "elevation" || c.name == "ground") {
                    up = static_cast<int>(i);
                    up_unit = c;
                }
            }
            if (along < 0 || up < 0) {
                throw InputError("the heading names a chainage column and an elevation column", at);
            }
            continue;
        }
        if (cells.size() != width) {
            throw InputError("a row has as many cells as the heading", at);
        }
        auto x = text::number(cells[static_cast<std::size_t>(along)]);
        auto y = text::number(cells[static_cast<std::size_t>(up)]);
        if (!x || !y) {
            throw InputError("a chainage and an elevation are numbers", at);
        }
        points.push_back(
            {units::parse(cells[static_cast<std::size_t>(along)] + along_unit.unit,
                          units::Kind::length),
             units::parse(cells[static_cast<std::size_t>(up)] + up_unit.unit, units::Kind::length),
             at});
    }
    if (along < 0) {
        throw InputError("a ground profile needs a heading");
    }
    return Ground(points);
}

Ground read_ground(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw InputError("cannot read the file", 0, path);
    }
    std::stringstream text;
    text << file.rdbuf();
    try {
        return parse_ground(text.str());
    } catch (const InputError& e) {
        throw e.from(path);
    }
}

}  // namespace sw
