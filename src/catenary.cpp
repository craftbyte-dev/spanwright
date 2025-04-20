#include "spanwright/catenary.hpp"

#include <cmath>
#include <string>

#include "spanwright/error.hpp"

namespace sw::catenary {
namespace {

bool positive(double v) {
    return v > 0 && std::isfinite(v);
}

}  // namespace

double Span::chord() const {
    return std::hypot(length, rise);
}

Curve::Curve(Span span, double horizontal, double weight)
    : span_(span), h_(horizontal), w_(weight), c_(0), x1_(0), x2_(0) {
    if (!positive(span.length) || !std::isfinite(span.rise)) {
        throw DesignError("a span needs a length greater than nothing");
    }
    if (!positive(horizontal)) {
        throw DesignError("a conductor needs a horizontal tension greater than nothing");
    }
    if (!positive(weight)) {
        throw DesignError("a conductor needs a weight greater than nothing");
    }
    c_ = h_ / w_;
    double half = span.length / (2 * c_);
    // the middle of the span sits this far from the lowest point, toward the higher attachment
    double middle = c_ * std::asinh(span.rise / (2 * c_ * std::sinh(half)));
    x1_ = middle - span.length / 2;
    x2_ = middle + span.length / 2;
    if (!std::isfinite(x1_) || !std::isfinite(x2_) || !std::isfinite(std::cosh(x2_ / c_)) ||
        !std::isfinite(std::cosh(x1_ / c_))) {
        throw DesignError("a conductor this slack cannot hang across the span");
    }
}

double Curve::height(double x) const {
    return c_ * (std::cosh((x + x1_) / c_) - std::cosh(x1_ / c_));
}

double Curve::slope(double x) const {
    return std::sinh((x + x1_) / c_);
}

double Curve::below_chord(double x) const {
    return span_.rise * x / span_.length - height(x);
}

double Curve::midspan_sag() const {
    return below_chord(span_.length / 2);
}

double Curve::sag_point() const {
    // the conductor is parallel to the chord where its slope, sinh(x / c), is the chord's
    return c_ * std::asinh(span_.rise / span_.length) - x1_;
}

double Curve::sag() const {
    return below_chord(sag_point());
}

double Curve::arc_length() const {
    return c_ * (std::sinh(x2_ / c_) - std::sinh(x1_ / c_));
}

double Curve::length_to(double x) const {
    return c_ * (std::sinh((x + x1_) / c_) - std::sinh(x1_ / c_));
}

double Curve::at_length(double length) const {
    // the inverse of length_to: sinh((x + x1) / c) = length / c + sinh(x1 / c)
    return c_ * std::asinh(length / c_ + std::sinh(x1_ / c_)) - x1_;
}

double Curve::average_tension() const {
    // T ds is H cosh^2(u / c) du along the curve, integrated between the attachments
    auto integral = [&](double u) { return u / 2 + c_ * std::sinh(2 * u / c_) / 4; };
    return h_ * (integral(x2_) - integral(x1_)) / arc_length();
}

double Curve::tension(double x) const {
    return h_ * std::cosh((x + x1_) / c_);
}

double Curve::near_lift() const {
    return -h_ * std::sinh(x1_ / c_);
}

double Curve::far_lift() const {
    return h_ * std::sinh(x2_ / c_);
}

double parabolic_sag(double length, double horizontal, double weight) {
    if (!positive(length) || !positive(horizontal) || !positive(weight)) {
        throw DesignError(
            "a parabolic sag needs a length, tension and weight greater than nothing");
    }
    return weight * length * length / (8 * horizontal);
}

double horizontal_for_sag(Span span, double weight, double sag) {
    if (!positive(sag)) {
        throw DesignError("a sag must be greater than nothing");
    }
    if (!positive(weight) || !positive(span.length)) {
        throw DesignError("a span and a weight greater than nothing are needed");
    }
    // the sag falls as the tension rises, so the tension is found between two that straddle it
    double lo = weight * span.length / 1000;
    double hi = weight * span.length * span.length / (8 * sag) * 2;
    if (Curve(span, lo, weight).midspan_sag() < sag) {
        throw DesignError("no tension gives a sag of " + std::to_string(sag) +
                          " m: the span would need slack beyond a catenary's");
    }
    for (int i = 0; i < 200 && hi - lo > hi * 1e-15; ++i) {
        double mid = (lo + hi) / 2;
        if (Curve(span, mid, weight).midspan_sag() > sag) {
            lo = mid;
        } else {
            hi = mid;
        }
    }
    return (lo + hi) / 2;
}

}  // namespace sw::catenary
