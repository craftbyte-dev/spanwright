#pragma once

#include "spanwright/catenary.hpp"
#include "spanwright/conductor.hpp"

namespace sw {

/// A conductor strung across a span. It is remembered by the length it would have with no tension
/// at a reference temperature; any other temperature and load stretch that length elastically and
/// thermally, and the horizontal tension is the one whose catenary is exactly that long.
class Strung {
  public:
    /// Strings the conductor so that under `load` newtons per metre at `temperature` it hangs at
    /// `horizontal` newtons. Throws DesignError when the conductor or the state cannot be.
    Strung(const Conductor& conductor, catenary::Span span, double horizontal, double load,
           double temperature);

    const Conductor& conductor() const { return conductor_; }
    const catenary::Span& span() const { return span_; }

    /// The length the conductor would have with no tension at 0 C.
    double unstressed() const { return unstressed_; }

    /// The horizontal tension under a load at a temperature: the change of state.
    double horizontal(double load, double temperature) const;

    /// The curve the conductor hangs in under a load at a temperature.
    catenary::Curve curve(double load, double temperature) const;

    /// How many times its unstressed length the conductor stretches to under an average tension
    /// at a temperature.
    double stretched(double average_tension, double temperature) const;

  private:
    Conductor conductor_;
    catenary::Span span_;
    double unstressed_;
};

}  // namespace sw
