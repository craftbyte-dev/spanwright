#include "spanwright/clipping.hpp"

#include <cmath>

#include "spanwright/error.hpp"

namespace sw {
namespace {

/// The unstressed length of a span's conductor hung at a horizontal tension.
double unstressed(const Line& line, std::size_t i, double h, double temperature) {
    const Conductor& c = line.conductor;
    return Strung(c, line.spans[i], h, c.weight(), temperature).unstressed();
}

/// The horizontal tension of a span whose near end pulls with a whole tension of `t`.
double from_near_tension(const catenary::Span& span, double weight, double t) {
    // the near tension rises with the horizontal once the span is taut; slack spans are not sagged
    double lo = weight * span.length / 2;
    double hi = t;
    for (int i = 0; i < 200 && hi - lo > hi * 1e-14; ++i) {
        double mid = (lo + hi) / 2;
        (catenary::Curve(span, mid, weight).near_tension() < t ? lo : hi) = mid;
    }
    return (lo + hi) / 2;
}

}  // namespace

InBlocks in_blocks(const Line& line, const SagTension& st, double temperature) {
    if (line.structures.empty()) {
        throw DesignError("clipping offsets need the line's structures");
    }
    double w = line.conductor.weight();
    double clipped = st.initial.horizontal(w, temperature);
    double total = 0;
    for (std::size_t i = 0; i < line.spans.size(); ++i) {
        total += unstressed(line, i, clipped, temperature);
    }
    // the first span's horizontal tension sets the whole tension it passes through the first
    // block, which sets the next span's, and so on; the one that holds the clipped length is found
    auto hang = [&](double first) {
        InBlocks b;
        double h = first;
        for (std::size_t i = 0; i < line.spans.size(); ++i) {
            if (i > 0) {
                double t = catenary::Curve(line.spans[i - 1], b.horizontal.back(), w).far_tension();
                h = from_near_tension(line.spans[i], w, t);
            }
            b.horizontal.push_back(h);
            b.unstressed.push_back(unstressed(line, i, h, temperature));
        }
        return b;
    };
    auto length = [&](const InBlocks& b) {
        double sum = 0;
        for (double l : b.unstressed) {
            sum += l;
        }
        return sum;
    };
    double lo = clipped * 0.5;
    double hi = clipped * 1.5;
    for (int i = 0; i < 100 && hi - lo > hi * 1e-14; ++i) {
        double mid = (lo + hi) / 2;
        // tighter blocks hold less conductor
        (length(hang(mid)) > total ? lo : hi) = mid;
    }
    return hang((lo + hi) / 2);
}

std::vector<Offset> clipping_offsets(const Line& line, const SagTension& st, double temperature) {
    InBlocks blocks = in_blocks(line, st, temperature);
    double clipped = st.initial.horizontal(line.conductor.weight(), temperature);
    std::vector<Offset> out;
    double carried = 0;
    for (std::size_t j = 1; j + 1 < line.structures.size(); ++j) {
        // what the spans behind hold in the blocks beyond what they hold clipped must cross
        carried += blocks.unstressed[j - 1] - unstressed(line, j - 1, clipped, temperature);
        out.push_back({j, carried});
    }
    return out;
}

}  // namespace sw
