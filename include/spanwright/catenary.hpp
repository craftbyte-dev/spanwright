#pragma once

namespace sw::catenary {

/// A span between two attachment points: its horizontal length, and how far the far attachment is
/// above the near one, negative when it is below. Metres.
struct Span {
    double length = 0;
    double rise = 0;

    /// The straight distance between the attachments.
    double chord() const;
};

/// The curve a conductor hangs in across a span, under a horizontal tension and a weight per
/// metre along it. Distances run from the near attachment, x along the span and y up from it.
class Curve {
  public:
    /// Throws DesignError when the span, tension or weight is not positive and finite.
    Curve(Span span, double horizontal, double weight);

    const Span& span() const { return span_; }
    double horizontal() const { return h_; }
    double weight() const { return w_; }

    /// The catenary constant, the horizontal tension over the weight, metres.
    double constant() const { return c_; }

    /// Where the lowest point of the curve is, from the near attachment. It is before 0 or past
    /// the span's length when one attachment pulls the conductor up rather than holding it.
    double low_point() const { return -x1_; }

    /// The height of the conductor at x, from the near attachment.
    double height(double x) const;

    /// The conductor's slope at x, rise over run.
    double slope(double x) const;

    /// How far the conductor is below the straight line between the attachments at x.
    double below_chord(double x) const;

    /// The sag at the middle of the span, measured down from the chord.
    double midspan_sag() const;

    /// The greatest sag below the chord, where the conductor runs parallel to it.
    double sag() const;

    /// Where that greatest sag is, from the near attachment.
    double sag_point() const;

    /// The conductor's length between the attachments.
    double arc_length() const;

    /// The conductor's length from the near attachment to x.
    double length_to(double x) const;

    /// Where along the span the conductor has run `length` from the near attachment.
    double at_length(double length) const;

    /// The tension averaged along the conductor's length, which is what stretches it.
    double average_tension() const;

    /// The tension along the conductor at x.
    double tension(double x) const;

    /// The tension at the near and far attachments.
    double near_tension() const { return tension(0); }
    double far_tension() const { return tension(span_.length); }

    /// The upward pull the near and far attachments give the conductor, newtons. It is negative at
    /// an attachment that holds the conductor down, which is uplift on the structure.
    double near_lift() const;
    double far_lift() const;

  private:
    Span span_;
    double h_;
    double w_;
    double c_;
    // the attachments' places along the curve, from its lowest point
    double x1_;
    double x2_;
};

/// The sag of a level span by the parabola, w S^2 / 8 H, which the catenary approaches for a taut
/// span.
double parabolic_sag(double length, double horizontal, double weight);

/// The horizontal tension at which a span sags `sag` below its chord at its middle. Throws
/// DesignError when no tension gives it.
double horizontal_for_sag(Span span, double weight, double sag);

}  // namespace sw::catenary
