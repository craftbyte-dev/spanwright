#include "spanwright/state.hpp"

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

double Strung::stretched(double average_tension, double temperature) const {
    double ea = conductor_.modulus * conductor_.area;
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
