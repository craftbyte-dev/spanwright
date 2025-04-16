#include "spanwright/sagging.hpp"

#include <cmath>

#include "spanwright/error.hpp"
#include "spanwright/units.hpp"

namespace sw::sagging {

double return_time(const catenary::Curve& c, double mass) {
    if (!(mass > 0)) {
        throw DesignError("a wave needs a conductor of some mass");
    }
    // along the conductor ds = cosh dx and the tension is H cosh, so the time to cross is the
    // integral of sqrt(m cosh / H) dx, taken by Simpson's rule
    const int n = 400;
    double length = c.span().length;
    double h = length / n;
    auto slowness = [&](double x) {
        double t = c.tension(x);
        double stretch = t / c.horizontal();
        return std::sqrt(mass / t) * stretch;
    };
    double sum = slowness(0) + slowness(length);
    for (int i = 1; i < n; ++i) {
        sum += (i % 2 ? 4 : 2) * slowness(i * h);
    }
    return 2 * sum * h / 3;
}

double stopwatch(const catenary::Curve& c, double mass, int returns) {
    if (returns < 1 || returns > 20) {
        throw DesignError("a stopwatch counts from 1 to 20 returns");
    }
    return returns * return_time(c, mass);
}

double sag_from_stopwatch(double seconds, int returns) {
    if (!(seconds > 0) || returns < 1) {
        throw DesignError("a stopwatch reading is a time for a count of returns");
    }
    double t = seconds / returns;
    return units::gravity * t * t / 32;
}

Sight angle_of_sight(const catenary::Curve& c, double below) {
    if (!(below >= 0) || !std::isfinite(below)) {
        throw DesignError("an instrument stands nothing or more below the attachment");
    }
    // the sight line from (0, -below) touches the curve where the curve's height above the
    // instrument equals its slope times the distance, found by bisection along the span
    double length = c.span().length;
    auto miss = [&](double x) { return c.height(x) + below - c.slope(x) * x; };
    // the gap falls along a convex conductor from `below` at the support, so it crosses nothing
    // once, unless it is still open at the far support
    if (below == 0) {
        return Sight{std::atan(c.slope(0)), 0};
    }
    double lo = 0;
    double hi = length;
    if (miss(hi) > 0) {
        throw DesignError("a sight line from so far below the attachment does not touch the span");
    }
    for (int i = 0; i < 100 && hi - lo > 1e-9; ++i) {
        double mid = (lo + hi) / 2;
        (miss(mid) > 0 ? lo : hi) = mid;
    }
    double x = (lo + hi) / 2;
    return Sight{std::atan(c.slope(x)), x};
}

}  // namespace sw::sagging
