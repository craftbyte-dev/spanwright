#include "spanwright/state.hpp"

#include <algorithm>
#include <cmath>

#include "spanwright/error.hpp"

namespace sw {
namespace {

constexpr double reference_temperature = 0;

}  // namespace

Strung::Strung(const Conductor& conductor, catenary::Span span, double horizontal, double load,
               double temperature)
    : conductor_(conductor), span_(span), unstressed_(0) {
    conductor_.check();
    catenary::Curve c(span, horizontal, load);
    // the hung length is the unstressed one stretched by the average tension and the heat
    unstressed_ = c.arc_length() / stretched(c.average_tension(), temperature);
}

double Strung::set_by(double greatest) const {
    if (!(greatest >= 0) || !std::isfinite(greatest)) {
        throw DesignError("a conductor is stretched by a tension of nothing or more");
    }
    double a = conductor_.area;
    return greatest / (conductor_.initial_modulus * a) - greatest / (conductor_.modulus * a);
}

Strung Strung::final(double greatest, double everyday) const {
    if (stage_ == Stage::final) {
        throw DesignError("a final conductor cannot be made final again");
    }
    if (!(everyday >= 0) || !std::isfinite(everyday)) {
        throw DesignError("a conductor creeps at an everyday tension of nothing or more");
    }
    set_by(greatest);
    double soft = conductor_.initial_modulus * conductor_.area;
    double stiff = conductor_.modulus * conductor_.area;
    // the final modulus springs back from where the first loading took the worst tension; and
    // ten years at the everyday tension creep it longer than the first loading had it there. The
    // final conductor is the longer of the two, so it is never shorter than the new one below
    // the worst tension.
    double stretched = unstressed_ * (1 + greatest / soft) / (1 + greatest / stiff);
    double crept =
        unstressed_ * (1 + everyday / soft) * (1 + conductor_.creep) / (1 + everyday / stiff);
    Strung f = *this;
    f.stage_ = Stage::final;
    f.unstressed_ = std::max(stretched, crept);
    return f;
}

Strung Strung::across(catenary::Span span, double unstressed) const {
    if (!(unstressed > 0) || !std::isfinite(unstressed)) {
        throw DesignError("a conductor is cut to a length greater than nothing");
    }
    if (!(span.length > 0) || !std::isfinite(span.length) || !std::isfinite(span.rise)) {
        throw DesignError("a span needs a length greater than nothing");
    }
    Strung s = *this;
    s.span_ = span;
    s.unstressed_ = unstressed;
    return s;
}

double Strung::stretched(double average_tension, double temperature) const {
    if (conductor_.bimetallic) {
        // a new conductor's strands bed down as it is first pulled: a stretch beyond the final
        // moduli's, in proportion to the tension, that changes nothing of how it expands
        double settling = 0;
        if (stage_ == Stage::initial) {
            settling = average_tension / (conductor_.initial_modulus * conductor_.area) -
                       average_tension / (conductor_.modulus * conductor_.area);
        }
        // a bundle's areas and its tension are all its subconductors', so they go in whole
        return 1 +
               bimetallic_strain(conductor_, average_tension, temperature - reference_temperature) +
               settling;
    }
    double modulus = stage_ == Stage::initial ? conductor_.initial_modulus : conductor_.modulus;
    double ea = modulus * conductor_.area;
    double thermal = conductor_.expansion * (temperature - reference_temperature);
    return (1 + thermal) * (1 + average_tension / ea);
}

double Strung::horizontal(double load, double temperature) const {
    if (!(load > 0) || !std::isfinite(load) || !std::isfinite(temperature)) {
        throw DesignError("a change of state needs a load greater than nothing and a temperature");
    }
    // too slack, the catenary is longer than the conductor; too tight, it is shorter
    auto excess = [&](double h) {
        catenary::Curve c(span_, h, load);
        return c.arc_length() - unstressed_ * stretched(c.average_tension(), temperature);
    };
    // a slacker catenary is exponentially longer, so halving soon finds one longer than the
    // conductor, and one too slack to work out is refused by the curve itself
    double lo = load * span_.length / 40;
    while (excess(lo) < 0) {
        lo /= 2;
    }
    double hi = lo * 2;
    while (excess(hi) > 0) {
        hi *= 2;
        if (hi > conductor_.strength * 1000) {
            throw DesignError("the conductor is shorter than the span: no tension can hang it");
        }
    }
    for (int i = 0; i < 200 && hi - lo > hi * 1e-14; ++i) {
        double mid = (lo + hi) / 2;
        (excess(mid) > 0 ? lo : hi) = mid;
    }
    return (lo + hi) / 2;
}

catenary::Curve Strung::curve(double load, double temperature) const {
    return catenary::Curve(span_, horizontal(load, temperature), load);
}

}  // namespace sw
