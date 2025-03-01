#include "spanwright/section.hpp"

#include <cmath>
#include <string>

#include "spanwright/error.hpp"

namespace sw {

double ruling_span(const std::vector<catenary::Span>& spans) {
    if (spans.empty()) {
        throw DesignError("a ruling span needs at least one span");
    }
    double top = 0;
    double bottom = 0;
    for (std::size_t i = 0; i < spans.size(); ++i) {
        const catenary::Span& s = spans[i];
        if (!(s.length > 0) || !std::isfinite(s.length) || !std::isfinite(s.rise)) {
            throw DesignError("span " + std::to_string(i + 1) +
                              " needs a length greater than nothing");
        }
        double chord = s.chord();
        top += std::pow(s.length, 4) / chord;
        bottom += chord * chord / s.length;
    }
    return std::sqrt(top / bottom);
}

double scaled_sag(double ruling_sag, double ruling, double length) {
    if (!(ruling > 0) || !(length > 0) || !(ruling_sag >= 0)) {
        throw DesignError("a scaled sag needs lengths greater than nothing");
    }
    double r = length / ruling;
    return ruling_sag * r * r;
}

Section::Section(std::vector<catenary::Span> spans)
    : spans_(std::move(spans)), ruling_(sw::ruling_span(spans_)) {}

double Section::length() const {
    double total = 0;
    for (const catenary::Span& s : spans_) {
        total += s.length;
    }
    return total;
}

std::vector<catenary::Curve> Section::curves(double horizontal, double load) const {
    std::vector<catenary::Curve> out;
    out.reserve(spans_.size());
    for (const catenary::Span& s : spans_) {
        out.emplace_back(s, horizontal, load);
    }
    return out;
}

}  // namespace sw
