#include "spanwright/drawing.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

#include "spanwright/clearance.hpp"
#include "spanwright/error.hpp"
#include "spanwright/text.hpp"

namespace sw {
namespace {

/// A number for an SVG attribute, to a tenth of a pixel.
std::string px(double v) {
    return text::fixed(v, 1);
}

/// Text made safe to put between tags.
std::string escape(const std::string& s) {
    std::string out;
    for (char c : s) {
        switch (c) {
            case '&':
                out += "&amp;";
                break;
            case '<':
                out += "&lt;";
                break;
            case '>':
                out += "&gt;";
                break;
            case '"':
                out += "&quot;";
                break;
            default:
                out += c;
        }
    }
    return out;
}

constexpr std::array<const char*, 6> colours{"#c0392b", "#2471a3", "#7d3c98",
                                             "#d68910", "#17a589", "#566573"};

/// A tension section of the line drawn, and how it hangs.
struct Part {
    Line line;
    SagTension st;
};

std::string draw(const Line& line, const std::vector<Part>& parts, const DrawingStyle& style) {
    const SagTension& st = parts.front().st;
    if (line.structures.empty() || line.ground.empty()) {
        throw DesignError("a drawing needs the line's structures and its ground profile");
    }
    if (!(style.scale > 0) || !(style.exaggeration >= 1)) {
        throw DesignError(
            "a drawing needs a scale above nothing and an exaggeration of one or more");
    }
    std::vector<const Case*> drawn;
    for (const Case& c : st.cases) {
        bool wanted = style.cases.empty();
        for (const std::string& name : style.cases) {
            wanted = wanted || name == c.weather.name;
        }
        if (wanted) {
            drawn.push_back(&c);
        }
    }
    for (const std::string& name : style.cases) {
        st.find(name);
    }
    double x0 = line.structures.front().chainage;
    double x1 = line.structures.back().chainage;
    double low = INFINITY;
    double high = -INFINITY;
    for (const GroundPoint& p : line.ground.points()) {
        if (p.chainage >= x0 && p.chainage <= x1) {
            low = std::min(low, p.elevation);
        }
    }
    low = std::min({low, line.ground.at(x0), line.ground.at(x1)});
    for (const Structure& s : line.structures) {
        high = std::max(high, s.attachment());
    }
    double margin = 40;
    double width = (x1 - x0) * style.scale + 2 * margin;
    double height = (high - low) * style.scale * style.exaggeration + 2 * margin + 30;
    auto sx = [&](double chainage) { return margin + (chainage - x0) * style.scale; };
    auto sy = [&](double elevation) {
        return margin + (high - elevation) * style.scale * style.exaggeration;
    };
    std::string svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + px(width) +
                      "\" height=\"" + px(height) + "\" viewBox=\"0 0 " + px(width) + " " +
                      px(height) + "\" font-family=\"sans-serif\" font-size=\"11\">\n";
    svg += "<title>" + escape(line.name) + "</title>\n";
    svg += "<rect width=\"100%\" height=\"100%\" fill=\"#ffffff\"/>\n";
    for (const Crossing& c : line.crossings) {
        svg += "<rect class=\"crossing\" x=\"" + px(sx(c.from)) + "\" y=\"" + px(margin) +
               "\" width=\"" + px(std::max(1.0, (c.to - c.from) * style.scale)) + "\" height=\"" +
               px(sy(low) - margin) + "\" fill=\"#f4d03f\" fill-opacity=\"0.25\"/>\n";
        svg += "<text x=\"" + px(sx(c.from)) + "\" y=\"" + px(margin - 6) + "\">" + escape(c.name) +
               "</text>\n";
    }
    auto polyline = [&](const std::vector<std::pair<double, double>>& points, const char* cls,
                        const std::string& stroke, const char* extra) {
        std::string pts;
        for (auto [x, y] : points) {
            pts += (pts.empty() ? "" : " ") + px(sx(x)) + "," + px(sy(y));
        }
        return "<polyline class=\"" + std::string(cls) + "\" points=\"" + pts +
               "\" fill=\"none\" stroke=\"" + stroke + "\" " + extra + "/>\n";
    };
    std::vector<std::pair<double, double>> ground{{x0, line.ground.at(x0)}};
    for (const GroundPoint& p : line.ground.between(x0, x1)) {
        ground.emplace_back(p.chainage, p.elevation);
    }
    ground.emplace_back(x1, line.ground.at(x1));
    svg += polyline(ground, "ground", "#6e4b2a", "stroke-width=\"2\"");
    if (line.ground_clearance > 0) {
        std::vector<std::pair<double, double>> raised = ground;
        for (auto& p : raised) {
            p.second += line.ground_clearance;
        }
        svg += polyline(raised, "clearance", "#6e4b2a", "stroke-dasharray=\"6 4\"");
    }
    for (const Structure& s : line.structures) {
        svg += "<line class=\"structure\" x1=\"" + px(sx(s.chainage)) + "\" y1=\"" +
               px(sy(s.ground)) + "\" x2=\"" + px(sx(s.chainage)) + "\" y2=\"" +
               px(sy(s.attachment())) + "\" stroke=\"#000000\" stroke-width=\"" +
               (s.hold == Hold::dead_end ? "4" : "2") + "\"/>\n";
        svg += "<text x=\"" + px(sx(s.chainage) + 3) + "\" y=\"" + px(sy(s.attachment()) - 4) +
               "\">" + escape(s.name) + "</text>\n";
    }
    for (std::size_t k = 0; k < drawn.size(); ++k) {
        const Case& c = *drawn[k];
        const char* colour = colours[k % colours.size()];
        // each section hangs at its own tension, so each is its own line of conductor
        for (const Part& part : parts) {
            const Line& l = part.line;
            const Case& here = part.st.find(c.weather.name);
            std::vector<std::pair<double, double>> wire;
            for (std::size_t i = 0; i < l.spans.size(); ++i) {
                double start = l.structures[i].chainage;
                int steps = std::max(8, static_cast<int>(l.spans[i].length / 5));
                for (int j = i == 0 ? 0 : 1; j <= steps; ++j) {
                    double x = l.spans[i].length * j / steps;
                    wire.emplace_back(
                        start + x, conductor_elevation(l, i, here.final.horizontal, here.load, x));
                }
            }
            svg += polyline(wire, "conductor", colour, "stroke-width=\"1.5\"");
        }
        svg += "<text x=\"" + px(margin + 120 * static_cast<double>(k)) + "\" y=\"" +
               px(height - 12) + "\" fill=\"" + colour + "\">" + escape(c.weather.name) +
               "</text>\n";
    }
    svg += "<text x=\"" + px(width - margin) + "\" y=\"" + px(height - 12) +
           "\" text-anchor=\"end\">heights " + text::fixed(style.exaggeration, 0) +
           " times lengths</text>\n";
    return svg + "</svg>\n";
}

}  // namespace

std::string profile_svg(const Line& line, const SagTension& st, const DrawingStyle& style) {
    return draw(line, {Part{line, st}}, style);
}

std::string profile_svg(const Line& line, const DrawingStyle& style) {
    if (line.structures.empty() || line.ground.empty()) {
        throw DesignError("a drawing needs the line's structures and its ground profile");
    }
    std::vector<Part> parts;
    for (const Line& section : tension_sections(line)) {
        parts.push_back(Part{section, sag_tension(section)});
    }
    return draw(line, parts, style);
}

std::string template_svg(const Line& line, const SagTension& st, const std::string& weather,
                         const TemplateStyle& style) {
    if (!(style.scale > 0) || !(style.exaggeration >= 1)) {
        throw DesignError(
            "a template needs a scale above nothing and an exaggeration of one or more");
    }
    const Case& c = st.find(weather);
    double h = c.final.horizontal;
    double w = c.load.resultant;
    double reach = st.section.ruling();
    // a level catenary hung from its low point, a ruling span either side
    catenary::Curve curve({2 * reach, 0}, h, w);
    // how far above its low point the conductor is at x, the low point a ruling span along
    auto above = [&](double x) { return curve.height(x) - curve.height(reach); };
    double deepest = above(0);
    double clear = line.ground_clearance;
    // millimetres of sheet, drawn at one pixel to the millimetre
    double margin = 20;
    double width = 2 * reach / style.scale * 1000 + 2 * margin;
    double tall = (deepest + clear) * style.exaggeration / style.scale * 1000;
    double height = tall + 2 * margin + 30;
    auto sx = [&](double x) { return margin + x / style.scale * 1000; };
    auto sy = [&](double y) { return margin + y * style.exaggeration / style.scale * 1000; };
    std::string svg = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + px(width) +
                      "mm\" height=\"" + px(height) + "mm\" viewBox=\"0 0 " + px(width) + " " +
                      px(height) + "\" font-family=\"sans-serif\" font-size=\"3.5\">\n";
    svg += "<title>" + escape(line.name) + " sag template</title>\n";
    svg += "<rect width=\"100%\" height=\"100%\" fill=\"#ffffff\"/>\n";
    std::string conductor;
    std::string ground;
    const int steps = 200;
    for (int i = 0; i <= steps; ++i) {
        double x = 2 * reach * i / steps;
        // the ends at the top of the sheet and the low point a sag below them
        double y = deepest - above(x);
        conductor += (i == 0 ? "" : " ") + px(sx(x)) + "," + px(sy(y));
        ground += (i == 0 ? "" : " ") + px(sx(x)) + "," + px(sy(y + clear));
    }
    svg += "<polyline class=\"conductor\" points=\"" + conductor +
           "\" fill=\"none\" stroke=\"#c0392b\" stroke-width=\"0.5\"/>\n";
    if (clear > 0) {
        svg += "<polyline class=\"clearance\" points=\"" + ground +
               "\" fill=\"none\" stroke=\"#6e4b2a\" stroke-width=\"0.35\" stroke-dasharray=\"3 "
               "2\"/>\n";
    }
    svg += "<line class=\"low point\" x1=\"" + px(sx(reach)) + "\" y1=\"" + px(margin) +
           "\" x2=\"" + px(sx(reach)) + "\" y2=\"" + px(sy(deepest + clear)) +
           "\" stroke=\"#000000\" stroke-width=\"0.25\"/>\n";
    svg += "<text x=\"" + px(margin) + "\" y=\"" + px(height - 18) + "\">" +
           escape(line.conductor.title()) + ", " + escape(c.weather.name) + " final, H " +
           text::fixed(h / 1000, 2) + " kN, ruling span " + text::fixed(reach, 1) + " m</text>\n";
    svg += "<text x=\"" + px(margin) + "\" y=\"" + px(height - 10) +
           "\">1:" + text::fixed(style.scale, 0) +
           " horizontal, 1:" + text::fixed(style.scale / style.exaggeration, 0) +
           " vertical</text>\n";
    return svg + "</svg>\n";
}

}  // namespace sw
