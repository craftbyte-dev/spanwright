#include "spanwright/line.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>

#include "spanwright/error.hpp"
#include "spanwright/ini.hpp"
#include "spanwright/survey.hpp"
#include "spanwright/text.hpp"
#include "spanwright/units.hpp"

namespace sw {
namespace {

using units::Kind;

/// A key's value read as a quantity, an InputError on the key's line when it is not one.
std::optional<double> quantity(const ini::Section& s, const std::string& key, Kind kind) {
    if (!s.has(key)) {
        return std::nullopt;
    }
    try {
        return units::parse(s.get(key), kind);
    } catch (const InputError& e) {
        throw InputError(key + ": " + e.detail(), s.line(key));
    }
}

/// Sets `target` from a key when the key is given.
void set(double& target, const ini::Section& s, const std::string& key, Kind kind) {
    if (auto v = quantity(s, key, kind)) {
        target = *v;
    }
}

/// A resistance written "0.0728 ohm/km at 25 C".
void resistance(double& ohms, double& celsius, const ini::Section& s, const std::string& key) {
    if (!s.has(key)) {
        return;
    }
    std::string v = s.get(key);
    std::size_t at = text::lower(v).find(" at ");
    if (at == std::string::npos) {
        throw InputError(key +
                             " is written as a resistance at a temperature, as 0.0728 ohm/km at "
                             "25 C",
                         s.line(key));
    }
    try {
        ohms = units::parse(v.substr(0, at), Kind::resistance);
        celsius = units::parse(v.substr(at + 4), Kind::temperature);
    } catch (const InputError& e) {
        throw InputError(key + ": " + e.detail(), s.line(key));
    }
}

Family family(const ini::Section& s) {
    std::string f = text::lower(s.get("family"));
    if (f == "acsr") {
        return Family::acsr;
    }
    if (f == "aac") {
        return Family::aac;
    }
    if (f == "aaac") {
        return Family::aaac;
    }
    if (f == "steel") {
        return Family::steel;
    }
    if (f == "acss") {
        return Family::acss;
    }
    throw InputError("family is acsr, acss, aac, aaac or steel, not " + s.get("family"),
                     s.line("family"));
}

/// The conductors a line's own library file gives, searched before spanwright's.
using Own = std::vector<Conductor>;

const Conductor& library_conductor(const ini::Section& s, const std::string& key, const Own& own) {
    std::string wanted = text::lower(text::trim(s.get(key)));
    for (const Conductor& c : own) {
        if (wanted == text::lower(c.name) || wanted == text::lower(c.title())) {
            return c;
        }
    }
    try {
        return find_conductor(s.get(key));
    } catch (const InputError& e) {
        throw InputError(e.detail(), s.line(key));
    }
}

Conductor conductor(const ini::Section& s, const Own& own) {
    s.only({"base", "name", "family", "stranding", "area", "core", "diameter", "mass", "strength",
            "model", "modulus", "initial modulus", "creep", "expansion", "resistance",
            "hot resistance"});
    Conductor c;
    if (s.has("base")) {
        c = library_conductor(s, "base", own);
    }
    c.name = s.get("name", c.name.empty() ? "custom" : c.name);
    if (s.has("family")) {
        c.family = family(s);
    }
    c.stranding = s.get("stranding", c.stranding);
    set(c.area, s, "area", Kind::area);
    set(c.core, s, "core", Kind::area);
    set(c.diameter, s, "diameter", Kind::length);
    set(c.mass, s, "mass", Kind::linear_mass);
    set(c.strength, s, "strength", Kind::force);
    // an initial modulus not given keeps to the final one in its family's proportion, and a
    // conductor of nothing but its own figures creeps as its family does
    set(c.modulus, s, "modulus", Kind::pressure);
    c.initial_modulus = initial_ratio(c.family) * c.modulus;
    set(c.initial_modulus, s, "initial modulus", Kind::pressure);
    if (!s.has("base")) {
        c.creep = ten_year_creep(c.family);
    }
    if (s.has("creep")) {
        auto e = text::number(s.get("creep"));
        if (!e) {
            throw InputError("creep is a strain, as 0.0005", s.line("creep"));
        }
        c.creep = *e;
    }
    if (s.has("expansion")) {
        auto e = text::number(s.get("expansion"));
        if (!e) {
            throw InputError("expansion is a number per degree, as 18.9e-6", s.line("expansion"));
        }
        c.expansion = *e;
    }
    resistance(c.cool_resistance, c.cool_temperature, s, "resistance");
    resistance(c.hot_resistance, c.hot_temperature, s, "hot resistance");
    if (s.has("model")) {
        std::string m = text::lower(s.get("model"));
        if (m != "bimetallic" && m != "linear") {
            throw InputError("model is linear or bimetallic, not " + s.get("model"),
                             s.line("model"));
        }
        c.bimetallic = m == "bimetallic";
    }
    try {
        c.check();
        if (c.bimetallic) {
            materials(c);
        }
    } catch (const DesignError& e) {
        throw InputError(e.what(), s.line());
    }
    return c;
}

Weather weather(const ini::Section& s, const std::string& name) {
    s.only({"district", "temperature", "ice", "wind", "wind speed", "constant", "ice density",
            "current", "air"});
    Weather w;
    if (s.has("district")) {
        try {
            w = district(s.get("district"));
        } catch (const InputError& e) {
            throw InputError(e.detail(), s.line("district"));
        }
    }
    w.name = name;
    set(w.temperature, s, "temperature", Kind::temperature);
    set(w.ice, s, "ice", Kind::length);
    if (s.has("wind") && s.has("wind speed")) {
        throw InputError("give wind or wind speed, not both", s.line("wind speed"));
    }
    set(w.wind, s, "wind", Kind::pressure);
    if (auto v = quantity(s, "wind speed", Kind::speed)) {
        w.wind = wind_pressure(*v);
    }
    set(w.constant, s, "constant", Kind::load);
    if (s.has("current") && s.has("temperature")) {
        throw InputError("give the temperature or the current that heats it, not both",
                         s.line("current"));
    }
    if (s.has("air") && !s.has("current")) {
        throw InputError("air is the air a current runs in; give the current too", s.line("air"));
    }
    set(w.current, s, "current", Kind::current);
    if (s.has("current") && !(w.current > 0)) {
        throw InputError("current: a current is more than nothing", s.line("current"));
    }
    set(w.air, s, "air", Kind::temperature);
    if (s.has("ice density")) {
        auto d = text::number(s.get("ice density"));
        if (!d) {
            throw InputError("ice density is a number of kg/m3", s.line("ice density"));
        }
        w.ice_density = *d;
    }
    try {
        w.check();
    } catch (const DesignError& e) {
        throw InputError(e.what(), s.line());
    }
    return w;
}

std::vector<catenary::Span> spans(const ini::Section& s) {
    std::vector<catenary::Span> out;
    for (const std::string& piece : text::split(s.get("spans"), ',')) {
        double length = 0;
        try {
            length = units::parse(piece, Kind::length);
        } catch (const InputError& e) {
            throw InputError("spans: " + e.detail(), s.line("spans"));
        }
        if (!(length > 0)) {
            throw InputError("spans: a span is longer than nothing, not " + piece, s.line("spans"));
        }
        out.push_back({length, 0});
    }
    return out;
}

std::vector<Limit> read_limits(const ini::Section& s, const Line& line) {
    std::vector<Limit> out;
    for (const std::string& key : s.keys()) {
        Limit l;
        l.weather = key;
        if (key.size() > 6 && key.ends_with(" final")) {
            l.weather = std::string(text::trim(key.substr(0, key.size() - 6)));
            l.final = true;
        }
        l.written = s.get(key);
        if (l.weather != "strung") {
            try {
                line.weather_case(l.weather);
            } catch (const InputError& e) {
                throw InputError("limits: " + e.detail(), s.line(key));
            }
        }
        std::string v(text::trim(l.written));
        if (!v.empty() && v.back() == '%') {
            auto pct = text::number(v.substr(0, v.size() - 1));
            if (!pct || !(*pct > 0 && *pct < 100)) {
                throw InputError(key + ": a share of the rated strength above 0% and under 100%",
                                 s.line(key));
            }
            l.share = *pct / 100;
        } else {
            l.force = *quantity(s, key, Kind::force);
            if (!(l.force > 0)) {
                throw InputError(key + ": a limit is a tension greater than nothing", s.line(key));
            }
        }
        out.push_back(l);
    }
    if (out.empty()) {
        throw InputError("[limits] names no limit", s.line());
    }
    return out;
}

thermal::Conditions rating(const ini::Section& s) {
    s.only({"air", "wind", "angle", "elevation", "emissivity", "absorptivity", "latitude", "day",
            "hour", "azimuth", "sky"});
    thermal::Conditions k;
    set(k.air.temperature, s, "air", Kind::temperature);
    set(k.air.wind, s, "wind", Kind::speed);
    set(k.air.angle, s, "angle", Kind::angle);
    set(k.air.elevation, s, "elevation", Kind::length);
    for (auto [key, target] : {std::pair{"emissivity", &k.surface.emissivity},
                               std::pair{"absorptivity", &k.surface.absorptivity}}) {
        if (s.has(key)) {
            auto v = text::number(s.get(key));
            if (!v || !(*v >= 0.1 && *v <= 1)) {
                throw InputError(std::string(key) + " is from 0.1 to 1", s.line(key));
            }
            *target = *v;
        }
    }
    if (s.has("latitude")) {
        thermal::Sun sun;
        set(sun.latitude, s, "latitude", Kind::angle);
        if (s.has("day")) {
            auto d = text::number(s.get("day"));
            if (!d || *d != std::floor(*d) || *d < 1 || *d > 366) {
                throw InputError("day is the day of the year, from 1 to 366", s.line("day"));
            }
            sun.day = static_cast<int>(*d);
        }
        if (s.has("hour")) {
            auto h = text::number(s.get("hour"));
            if (!h || !(*h >= 0 && *h <= 24)) {
                throw InputError("hour is the hour by the sun, from 0 to 24", s.line("hour"));
            }
            sun.hour = *h;
        }
        set(sun.azimuth, s, "azimuth", Kind::angle);
        std::string sky = text::lower(s.get("sky", "clear"));
        if (sky != "clear" && sky != "hazy") {
            throw InputError("sky is clear or hazy, not " + s.get("sky"), s.line("sky"));
        }
        sun.clear = sky == "clear";
        k.sun = sun;
    } else {
        for (const char* key : {"day", "hour", "azimuth", "sky"}) {
            if (s.has(key)) {
                throw InputError(std::string(key) + " places the sun, which needs the latitude",
                                 s.line(key));
            }
        }
    }
    return k;
}

ShieldWire shield_wire(const ini::Section& s, const Own& own) {
    s.only({"conductor", "above", "tension", "ratio", "temperature"});
    ShieldWire w;
    for (const char* key : {"conductor", "above", "tension"}) {
        if (!s.has(key)) {
            throw InputError(std::string("[shield] needs its ") + key, s.line());
        }
    }
    w.conductor = library_conductor(s, "conductor", own);
    set(w.above, s, "above", Kind::length);
    set(w.horizontal, s, "tension", Kind::force);
    if (!(w.above > 0) || !(w.horizontal > 0)) {
        throw InputError(
            "a shield wire is attached above the phase and strung to a "
            "tension greater than nothing",
            s.line());
    }
    if (s.has("ratio")) {
        std::string v(text::trim(s.get("ratio")));
        bool percent = !v.empty() && v.back() == '%';
        auto r = text::number(percent ? v.substr(0, v.size() - 1) : v);
        double share = r ? (percent ? *r / 100 : *r) : 0;
        if (!(share > 0 && share <= 1)) {
            throw InputError("ratio is a share of the phase's sag, as 80%", s.line("ratio"));
        }
        w.ratio = share;
    }
    set(w.temperature, s, "temperature", Kind::temperature);
    return w;
}

/// A library file of conductors: a [conductor NAME] section for each, with the keys of a line's
/// [conductor] section.
Own read_library(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw InputError("cannot read the file", 0, path);
    }
    std::stringstream text;
    text << file.rdbuf();
    Own out;
    try {
        for (const ini::Section& s : ini::parse(text.str())) {
            if (s.name().rfind("conductor ", 0) != 0) {
                throw InputError(
                    "a library holds [conductor NAME] sections, not [" + s.name() + "]", s.line());
            }
            Conductor c = conductor(s, out);
            if (!s.has("name")) {
                c.name = std::string(text::trim(s.written().substr(10)));
            }
            out.push_back(c);
        }
    } catch (const InputError& e) {
        throw e.from(path);
    }
    if (out.empty()) {
        throw InputError("the library holds no conductors", 0, path);
    }
    return out;
}

/// Where a structure was given: its section's line and its chainage's, or the survey's.
struct Where {
    int line = 0;
    int chainage = 0;
};

Structure structure(const ini::Section& s, const std::string& name) {
    s.only({"chainage", "ground", "height", "hold", "angle", "insulator", "insulator weight"});
    Structure st;
    st.name = name;
    // a ground of NaN is taken from the profile
    st.ground = std::nan("");
    for (const char* key : {"chainage", "height"}) {
        if (!s.has(key)) {
            throw InputError("structure " + name + " needs its " + key, s.line());
        }
    }
    set(st.chainage, s, "chainage", Kind::length);
    set(st.ground, s, "ground", Kind::length);
    set(st.height, s, "height", Kind::length);
    if (!(st.height > 0)) {
        throw InputError("height: a conductor is attached above the ground", s.line("height"));
    }
    set(st.angle, s, "angle", Kind::angle);
    if (!(std::abs(st.angle) < units::pi / 2)) {
        throw InputError("angle: a line turns less than a right angle at a structure",
                         s.line("angle"));
    }
    set(st.insulator, s, "insulator", Kind::length);
    set(st.insulator_weight, s, "insulator weight", Kind::force);
    if (!(st.insulator >= 0) || !(st.insulator_weight >= 0)) {
        throw InputError("an insulator's length and weight are nothing or more", s.line());
    }
    std::string hold = text::lower(s.get("hold", "suspension"));
    if (hold == "dead end" || hold == "dead-end" || hold == "deadend") {
        st.hold = Hold::dead_end;
    } else if (hold != "suspension") {
        throw InputError("hold is suspension or dead end, not " + s.get("hold"), s.line("hold"));
    }
    return st;
}

Crossing crossing(const ini::Section& s, const std::string& name) {
    s.only({"from", "to", "clearance", "surface"});
    Crossing c;
    c.name = name;
    for (const char* key : {"from", "to", "clearance"}) {
        if (!s.has(key)) {
            throw InputError("crossing " + name + " needs its " + key, s.line());
        }
    }
    set(c.from, s, "from", Kind::length);
    set(c.to, s, "to", Kind::length);
    set(c.clearance, s, "clearance", Kind::length);
    c.surface = std::nan("");
    set(c.surface, s, "surface", Kind::length);
    if (!(c.to >= c.from)) {
        throw InputError("crossing " + name + " runs forward from where it starts", s.line("to"));
    }
    if (!(c.clearance > 0)) {
        throw InputError("clearance: a clearance is more than nothing", s.line("clearance"));
    }
    return c;
}

/// The spans between structures, in order of chainage, each rising from one attachment to the
/// next.
std::vector<catenary::Span> between(std::vector<Structure>& all,
                                    const std::vector<Where>& sections) {
    std::vector<std::size_t> order(all.size());
    for (std::size_t i = 0; i < order.size(); ++i) {
        order[i] = i;
    }
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        return all[a].chainage < all[b].chainage;
    });
    std::vector<Structure> sorted;
    for (std::size_t i : order) {
        if (!sorted.empty() && !(all[i].chainage > sorted.back().chainage)) {
            throw InputError("structures " + sorted.back().name + " and " + all[i].name +
                                 " stand at the same chainage",
                             sections[i].chainage);
        }
        sorted.push_back(all[i]);
    }
    if (sorted.size() < 2) {
        throw InputError("a line of structures needs two of them at least", sections.front().line);
    }
    // a dead end between the ends splits the line into tension sections of their own
    for (std::size_t i : {std::size_t{0}, sorted.size() - 1}) {
        if (sorted[i].hold != Hold::dead_end) {
            throw InputError("structure " + sorted[i].name + " ends the line, so it is a dead end",
                             sections[order[i]].line);
        }
    }
    all = sorted;
    std::vector<catenary::Span> out;
    for (std::size_t i = 1; i < all.size(); ++i) {
        out.push_back(
            {all[i].chainage - all[i - 1].chainage, all[i].attachment() - all[i - 1].attachment()});
    }
    return out;
}

}  // namespace

std::vector<Line> tension_sections(const Line& line) {
    if (line.structures.empty()) {
        return {line};
    }
    std::vector<Line> out;
    std::size_t start = 0;
    for (std::size_t j = 1; j < line.structures.size(); ++j) {
        if (line.structures[j].hold != Hold::dead_end) {
            continue;
        }
        Line part = line;
        part.structures.assign(line.structures.begin() + static_cast<std::ptrdiff_t>(start),
                               line.structures.begin() + static_cast<std::ptrdiff_t>(j) + 1);
        part.spans.assign(line.spans.begin() + static_cast<std::ptrdiff_t>(start),
                          line.spans.begin() + static_cast<std::ptrdiff_t>(j));
        double from = part.structures.front().chainage;
        double to = part.structures.back().chainage;
        part.crossings.clear();
        for (const Crossing& x : line.crossings) {
            // a crossing over a dead end is cleared by the stretch of it in each section
            if (x.to >= from && x.from <= to) {
                Crossing piece = x;
                piece.from = std::max(x.from, from);
                piece.to = std::min(x.to, to);
                part.crossings.push_back(piece);
            }
        }
        part.objects.clear();
        for (const Object& o : line.objects) {
            if (o.chainage >= from && o.chainage <= to) {
                part.objects.push_back(o);
            }
        }
        out.push_back(part);
        start = j;
    }
    return out;
}

double creep_after(double ten_year, double years) {
    if (!(years > 0)) {
        throw DesignError("a conductor creeps over some years");
    }
    return ten_year * std::pow(years / 10, 0.16);
}

const Weather& Line::weather_case(std::string_view wanted) const {
    std::string names;
    for (const Weather& w : weather) {
        if (w.name == text::lower(wanted)) {
            return w;
        }
        names += (names.empty() ? "" : ", ") + w.name;
    }
    throw InputError("no weather case " + std::string(wanted) +
                     (names.empty() ? "; the line has none" : "; there are " + names));
}

Line parse_line(std::string_view text, const std::string& directory) {
    std::vector<ini::Section> sections = ini::parse(text);
    Line line;
    const ini::Section* head = nullptr;
    const ini::Section* custom = nullptr;
    bool strung = false;
    const ini::Section* limits = nullptr;
    const ini::Section* shield = nullptr;
    std::vector<Where> standing;
    std::vector<int> weather_lines;
    for (const ini::Section& s : sections) {
        const std::string& n = s.name();
        if (n == "line" || n == "conductor" || n == "stringing" || n == "limits" ||
            n == "clearance" || n == "rating" || n == "vibration" || n == "shield" ||
            n == "loads") {
            for (const ini::Section& other : sections) {
                if (&other != &s && other.name() == n) {
                    throw InputError("[" + n + "] is given twice", other.line());
                }
            }
        }
        if (n == "line") {
            s.only({"name", "conductor", "library", "spans", "ground", "structures", "bundle",
                    "spacing", "units"});
            head = &s;
        } else if (n == "conductor") {
            custom = &s;
        } else if (n == "stringing") {
            s.only({"temperature", "tension", "creep years"});
            if (s.has("creep years")) {
                auto y = text::number(s.get("creep years"));
                if (!y || !(*y >= 1 && *y <= 80)) {
                    throw InputError("creep years is a service life from 1 to 80 years",
                                     s.line("creep years"));
                }
                line.stringing.creep_years = *y;
            }
            set(line.stringing.temperature, s, "temperature", Kind::temperature);
            set(line.stringing.horizontal, s, "tension", Kind::force);
            if (s.has("tension") && !(line.stringing.horizontal > 0)) {
                throw InputError("tension: a conductor is strung to more than nothing",
                                 s.line("tension"));
            }
            strung = true;
        } else if (n == "limits") {
            limits = &s;
        } else if (n == "loads") {
            s.only({"vertical", "wind", "tension"});
            const char* keys[] = {"vertical", "wind", "tension"};
            for (int k = 0; k < 3; ++k) {
                if (!s.has(keys[k])) {
                    continue;
                }
                auto v = text::number(s.get(keys[k]));
                if (!v || !(*v >= 1 && *v <= 5)) {
                    throw InputError(std::string(keys[k]) + " is a load factor from 1 to 5",
                                     s.line(keys[k]));
                }
                line.load_factors[k] = *v;
            }
        } else if (n == "shield") {
            shield = &s;
        } else if (n == "vibration") {
            s.only({"terrain", "temperature"});
            std::string t = text::lower(s.get("terrain", "obstacles"));
            const std::pair<const char*, vibration::Terrain> kinds[] = {
                {"open flat", vibration::Terrain::open_flat},
                {"few obstacles", vibration::Terrain::few_obstacles},
                {"obstacles", vibration::Terrain::obstacles},
                {"sheltered", vibration::Terrain::sheltered}};
            bool known = false;
            for (const auto& [word, kind] : kinds) {
                if (t == word || t == std::to_string(static_cast<int>(kind))) {
                    line.terrain = kind;
                    known = true;
                }
            }
            if (!known) {
                throw InputError(
                    "terrain is open flat, few obstacles, obstacles or sheltered, "
                    "not " +
                        s.get("terrain"),
                    s.line("terrain"));
            }
            set(line.everyday, s, "temperature", Kind::temperature);
        } else if (n == "rating") {
            line.rating = rating(s);
        } else if (n == "clearance") {
            s.only({"ground", "swing"});
            set(line.ground_clearance, s, "ground", Kind::length);
            if (s.has("ground") && !(line.ground_clearance > 0)) {
                throw InputError("ground: a clearance is more than nothing", s.line("ground"));
            }
            set(line.swing_limit, s, "swing", Kind::angle);
            if (s.has("swing") && !(line.swing_limit > 0 && line.swing_limit < units::pi / 2)) {
                throw InputError("swing: a limit between nothing and a right angle",
                                 s.line("swing"));
            }
        } else if (n.rfind("structure ", 0) == 0) {
            std::string name(text::trim(s.written().substr(10)));
            for (const Structure& st : line.structures) {
                if (st.name == name) {
                    throw InputError("structure " + name + " is given twice", s.line());
                }
            }
            line.structures.push_back(structure(s, name));
            standing.push_back({s.line(), s.line("chainage")});
        } else if (n.rfind("object ", 0) == 0) {
            s.only({"chainage", "offset", "top", "clearance"});
            Object o;
            o.name = std::string(text::trim(s.written().substr(7)));
            for (const char* key : {"chainage", "offset", "top", "clearance"}) {
                if (!s.has(key)) {
                    throw InputError("object " + o.name + " needs its " + key, s.line());
                }
            }
            set(o.chainage, s, "chainage", Kind::length);
            set(o.offset, s, "offset", Kind::length);
            set(o.top, s, "top", Kind::length);
            set(o.clearance, s, "clearance", Kind::length);
            if (!(o.offset > 0) || !(o.clearance > 0)) {
                throw InputError(
                    "an object stands to the side of the conductor and needs a "
                    "clearance greater than nothing",
                    s.line());
            }
            line.objects.push_back(o);
        } else if (n.rfind("crossing ", 0) == 0) {
            line.crossings.push_back(crossing(s, std::string(text::trim(s.written().substr(9)))));
        } else if (n.rfind("weather ", 0) == 0) {
            std::string name(text::trim(n.substr(8)));
            for (const Weather& w : line.weather) {
                if (w.name == name) {
                    throw InputError("weather " + name + " is given twice", s.line());
                }
            }
            line.weather.push_back(weather(s, name));
            weather_lines.push_back(s.line());
        } else {
            auto near = text::nearest(n, {"line", "conductor", "stringing", "limits", "clearance",
                                          "rating", "vibration", "shield", "loads"});
            if (near) {
                throw InputError("no section [" + n + "]; did you mean [" + *near + "]?", s.line());
            }
            throw InputError("no section [" + n +
                                 "]; a line file has [line], [conductor], [stringing], "
                                 "[limits], [clearance], [structure NAME], [crossing NAME] and "
                                 "[weather NAME]",
                             s.line());
        }
    }
    if (!head) {
        throw InputError("a line file needs a [line] section");
    }
    line.name = head->get("name", "line");
    std::string shown = text::lower(head->get("units", "si"));
    if (shown != "si" && shown != "us") {
        throw InputError("units is si or us, not " + head->get("units"), head->line("units"));
    }
    line.units = shown == "us" ? units::System::us : units::System::si;
    if (custom && head->has("conductor")) {
        throw InputError("give the conductor in [line] or in [conductor], not both",
                         head->line("conductor"));
    }
    Own own;
    if (head->has("library")) {
        std::filesystem::path file = head->get("library");
        if (file.is_relative() && !directory.empty()) {
            file = std::filesystem::path(directory) / file;
        }
        own = read_library(file.string());
    }
    if (custom) {
        line.conductor = conductor(*custom, own);
    } else if (head->has("conductor")) {
        line.conductor = library_conductor(*head, "conductor", own);
    } else {
        throw InputError("[line] needs a conductor", head->line());
    }
    if (head->has("bundle")) {
        auto n = text::number(head->get("bundle"));
        if (!n || *n != std::floor(*n) || *n < 1 || *n > 8) {
            throw InputError("bundle is the subconductors in a phase, one to eight",
                             head->line("bundle"));
        }
        double spacing = 0;
        set(spacing, *head, "spacing", Kind::length);
        try {
            line.conductor = bundle(line.conductor, static_cast<int>(*n), spacing);
        } catch (const DesignError& e) {
            throw InputError(e.what(), head->line("bundle"));
        }
    } else if (head->has("spacing")) {
        throw InputError("spacing is a bundle's; give the bundle too", head->line("spacing"));
    }
    if (!strung) {
        throw InputError("a line file needs a [stringing] section");
    }
    if (shield) {
        line.shield = shield_wire(*shield, own);
    }
    // a case given a current runs the conductor at the temperature that current heats it to
    for (std::size_t i = 0; i < line.weather.size(); ++i) {
        Weather& w = line.weather[i];
        if (w.current == 0) {
            continue;
        }
        thermal::Conditions k = line.rating;
        if (!std::isnan(w.air)) {
            k.air.temperature = w.air;
        }
        try {
            w.temperature = thermal::temperature(line.conductor, k, w.current);
        } catch (const DesignError& e) {
            throw InputError("weather " + w.name + ": " + e.what(), weather_lines[i]);
        }
    }
    if (limits) {
        line.limits = read_limits(*limits, line);
    }
    if (line.stringing.horizontal == 0 && line.limits.empty()) {
        throw InputError("[stringing] needs the tension it is strung to, or [limits] to find it by",
                         head->line());
    }
    auto beside = [&](const std::string& key) {
        std::filesystem::path file = head->get(key);
        if (file.is_relative() && !directory.empty()) {
            file = std::filesystem::path(directory) / file;
        }
        return file.string();
    };
    if (head->has("ground")) {
        line.ground = read_ground(beside("ground"));
    }
    if (head->has("structures")) {
        if (!line.structures.empty()) {
            throw InputError("give the structures in a survey or in [structure] sections, not both",
                             head->line("structures"));
        }
        line.structures = read_structures(beside("structures"));
        // a survey's structures are named by the file's line that lists them
        standing.assign(line.structures.size(),
                        {head->line("structures"), head->line("structures")});
    }
    for (std::size_t i = 0; i < line.structures.size(); ++i) {
        Structure& st = line.structures[i];
        if (!std::isnan(st.ground)) {
            continue;
        }
        if (line.ground.empty()) {
            throw InputError("structure " + st.name + " needs its ground, or the line a profile",
                             standing[i].line);
        }
        try {
            st.ground = line.ground.at(st.chainage);
        } catch (const DesignError& e) {
            throw InputError("structure " + st.name + ": " + e.what(), standing[i].chainage);
        }
    }
    if (!line.structures.empty()) {
        if (head->has("spans")) {
            throw InputError("give the spans or the structures, not both", head->line("spans"));
        }
        line.spans = between(line.structures, standing);
    } else {
        line.spans = spans(*head);
    }
    if (line.spans.empty()) {
        throw InputError("[line] needs its spans, or the file its structures", head->line());
    }
    return line;
}

Line read_line(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw InputError("cannot read the file", 0, path);
    }
    std::stringstream text;
    text << file.rdbuf();
    try {
        return parse_line(text.str(), std::filesystem::path(path).parent_path().string());
    } catch (const InputError& e) {
        throw e.from(path);
    }
}

}  // namespace sw
