#include "spanwright/reels.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "spanwright/error.hpp"

namespace sw {
namespace {

/// A stretch of the conductor, measured along it from the first dead end, where a splice may go.
struct Allowed {
    std::size_t span;
    double from;
    double to;
};

bool crossed(const Line& line, std::size_t i) {
    double start = line.structures[i].chainage;
    double end = line.structures[i + 1].chainage;
    return std::any_of(line.crossings.begin(), line.crossings.end(),
                       [&](const Crossing& x) { return x.to >= start && x.from <= end; });
}

}  // namespace

ReelPlan plan_reels(const Line& line, const SagTension& st, const ReelRules& rules) {
    if (line.structures.empty()) {
        throw DesignError("a reel plan needs the line's structures");
    }
    if (!(rules.reel > 0) || !(rules.tail >= 0) || !(rules.clear >= 0)) {
        throw DesignError(
            "a reel holds some conductor, and the tail and clearance are nothing or more");
    }
    double h = st.cases.front().initial.horizontal;
    double w = line.conductor.weight();
    std::vector<catenary::Curve> curves;
    for (const catenary::Span& s : line.spans) {
        curves.emplace_back(s, h, w);
    }
    // where each span starts along the conductor, after the first tail
    std::vector<double> starts{rules.tail};
    for (const catenary::Curve& c : curves) {
        starts.push_back(starts.back() + c.arc_length());
    }
    ReelPlan plan;
    plan.needed = starts.back() + rules.tail;
    std::vector<Allowed> allowed;
    for (std::size_t i = 0; i < curves.size(); ++i) {
        // the clearance from a structure is along the ground, the stretch along the conductor
        double span = line.spans[i].length;
        if (crossed(line, i) || span <= 2 * rules.clear) {
            continue;
        }
        allowed.push_back({i, starts[i] + curves[i].length_to(rules.clear),
                           starts[i] + curves[i].length_to(span - rules.clear)});
    }
    double at = 0;
    std::vector<bool> spliced(curves.size(), false);
    while (plan.needed - at > rules.reel) {
        double reach = at + rules.reel;
        // the last place within the reel's reach a splice may go
        double best = -1;
        std::size_t span = 0;
        for (const Allowed& a : allowed) {
            if (spliced[a.span] || a.from > reach || a.to <= at) {
                continue;
            }
            double here = std::min(a.to, reach);
            if (here > best) {
                best = here;
                span = a.span;
            }
        }
        if (best <= at) {
            throw DesignError("a reel of " + std::to_string(static_cast<long>(rules.reel)) +
                              " m cannot reach the next place a splice may go");
        }
        spliced[span] = true;
        double along = curves[span].at_length(best - starts[span]);
        plan.splices.push_back({span, along});
        plan.reels.push_back({best - at, at + rules.reel - best});
        at = best;
    }
    plan.reels.push_back({plan.needed - at, at + rules.reel - plan.needed});
    return plan;
}

}  // namespace sw
