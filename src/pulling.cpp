#include "spanwright/pulling.hpp"

#include <algorithm>
#include <cmath>

#include "spanwright/error.hpp"

namespace sw {

double Pull::greatest() const {
    double most = std::max(tensioner, puller);
    for (const BlockTension& b : blocks) {
        most = std::max({most, b.in, b.out});
    }
    return most;
}

Pull pull(const Line& line, double tensioner, double friction, Direction direction) {
    if (line.structures.empty()) {
        throw DesignError("a pull needs the line's structures");
    }
    if (!(tensioner > 0) || !std::isfinite(tensioner)) {
        throw DesignError("the tensioner holds back a tension greater than nothing");
    }
    if (!(friction >= 0 && friction < 0.2)) {
        throw DesignError("a block's friction is from nothing to a fifth of its tension");
    }
    double w = line.conductor.weight();
    std::size_t n = line.structures.size();
    Pull p;
    p.direction = direction;
    p.tensioner = tensioner;
    double t = tensioner;
    for (std::size_t k = 1; k < n; ++k) {
        std::size_t from = direction == Direction::forward ? k - 1 : n - k;
        std::size_t to = direction == Direction::forward ? k : n - k - 1;
        // T = w (y + c) along a catenary, so the whole tension climbs with the conductor
        t += w * (line.structures[to].attachment() - line.structures[from].attachment());
        if (!(t > 0)) {
            throw DesignError("the conductor would go slack running down to structure " +
                              line.structures[to].name + "; hold it back harder");
        }
        if (k + 1 < n) {
            BlockTension b{to, t, t * (1 + friction)};
            p.blocks.push_back(b);
            t = b.out;
        }
    }
    p.puller = t;
    return p;
}

}  // namespace sw
