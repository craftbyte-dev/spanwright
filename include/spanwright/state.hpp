#pragma once

#include "spanwright/catenary.hpp"
#include "spanwright/conductor.hpp"

namespace sw {

/// Which of its lives a conductor is in: new, stretching along its first loading curve, or final,
/// after its worst load and ten years of creep have lengthened it for good and it springs along
/// its final modulus.
enum class Stage { initial, final };

/// A conductor strung across a span. It is remembered by the length it would have with no tension
/// at a reference temperature; any other temperature and load stretch that length elastically and
/// thermally, and the horizontal tension is the one whose catenary is exactly that long.
class Strung {
  public:
    /// Strings a new conductor so that under `load` newtons per metre at `temperature` it hangs at
    /// `horizontal` newtons. Throws DesignError when the conductor or the state cannot be.
    Strung(const Conductor& conductor, catenary::Span span, double horizontal, double load,
           double temperature);

    const Conductor& conductor() const { return conductor_; }
    const catenary::Span& span() const { return span_; }
    Stage stage() const { return stage_; }

    /// The same conductor final, once a greatest average tension has stretched it and it has crept
    /// for ten years at an everyday one: longer by whichever of the two lengthens it more. The
    /// stretch springs back along the final modulus from where the first loading took the worst
    /// tension; the creep lengthens it beyond where the first loading had it at the everyday one.
    Strung final(double greatest, double everyday) const;

    /// The permanent strain a greatest average tension leaves in a new conductor.
    double set_by(double greatest) const;

    /// The same conductor at the same stage, cut to another unstressed length and hung across
    /// another span: one span of a section, or a span whose supports have moved.
    Strung across(catenary::Span span, double unstressed) const;

    /// The length the conductor would have with no tension at 0 C.
    double unstressed() const { return unstressed_; }

    /// The horizontal tension under a load at a temperature: the change of state.
    double horizontal(double load, double temperature) const;

    /// The curve the conductor hangs in under a load at a temperature.
    catenary::Curve curve(double load, double temperature) const;

    /// How many times its unstressed length the conductor stretches to under an average tension
    /// at a temperature, along the modulus of its stage.
    double stretched(double average_tension, double temperature) const;

  private:
    Conductor conductor_;
    catenary::Span span_;
    double unstressed_;
    Stage stage_ = Stage::initial;
};

}  // namespace sw
