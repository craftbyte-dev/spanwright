#pragma once

#include <vector>

#include "spanwright/catenary.hpp"

namespace sw {

/// The spans of a tension section, from one dead end to the next. Suspension insulators swing
/// until the horizontal tension is the same in every span, so the section behaves as one span of
/// its ruling length: a change of state is worked on the ruling span, and each span hangs at the
/// horizontal tension that gives.
class Section {
  public:
    /// Throws DesignError when there are no spans or one cannot be.
    explicit Section(std::vector<catenary::Span> spans);

    const std::vector<catenary::Span>& spans() const { return spans_; }

    /// The ruling span, from the spans' lengths and chords.
    double ruling() const { return ruling_; }

    /// The level span of the ruling length, which the section's state is worked on.
    catenary::Span ruling_span() const { return {ruling_, 0}; }

    /// The section's length along the ground.
    double length() const;

    /// Each span's curve at one horizontal tension and load.
    std::vector<catenary::Curve> curves(double horizontal, double load) const;

  private:
    std::vector<catenary::Span> spans_;
    double ruling_;
};

/// The ruling span of a run of spans: the square root of the sum of S^4 / C over the sum of C^2 /
/// S, for spans of horizontal length S and chord C, which is the root of the sum of the cubes over
/// the sum of the lengths when every span is level.
double ruling_span(const std::vector<catenary::Span>& spans);

/// A span's sag scaled from the ruling span's by the square of their lengths, as a sag template
/// does it.
double scaled_sag(double ruling_sag, double ruling, double length);

}  // namespace sw
