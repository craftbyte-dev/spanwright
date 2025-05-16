// Properties of the work along a line's profile that hold for any line on any ground, checked over
// lines drawn at random from a fixed seed: rolling ground, three to six spans, the structures
// standing on it.

#include <cmath>
#include <random>
#include <string>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/clearance.hpp"
#include "spanwright/clipping.hpp"
#include "spanwright/error.hpp"
#include "spanwright/pulling.hpp"
#include "spanwright/reels.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

/// A line of Hawk on rolling ground, its structures standing on the profile.
sw::Line drawn(std::mt19937& rng) {
    std::uniform_real_distribution<double> span(150, 380);
    std::uniform_real_distribution<double> rise(-12, 12);
    std::uniform_real_distribution<double> height(14, 24);
    std::uniform_int_distribution<int> count(3, 6);
    int n = count(rng);
    std::vector<double> at{0};
    for (int i = 0; i < n; ++i) {
        at.push_back(at.back() + span(rng));
    }
    sw::Line l = sw::parse_line(
        "[line]\nconductor = Hawk\nspans = 1\n[stringing]\ntension = 17 kN\n"
        "[weather heavy]\ndistrict = heavy\n[weather hot]\ntemperature = 90 C\n");
    std::vector<sw::GroundPoint> ground;
    double elevation = 200;
    for (double x = 0; x < at.back(); x += 37) {
        ground.push_back({x, elevation, 0});
        elevation += rise(rng) * 0.3;
    }
    ground.push_back({at.back(), elevation, 0});
    l.ground = sw::Ground(ground);
    l.spans.clear();
    for (std::size_t j = 0; j < at.size(); ++j) {
        sw::Structure s;
        s.name = std::to_string(j + 1);
        s.chainage = at[j];
        s.ground = l.ground.at(at[j]);
        s.height = height(rng);
        s.hold = j == 0 || j + 1 == at.size() ? sw::Hold::dead_end : sw::Hold::suspension;
        l.structures.push_back(s);
        if (j > 0) {
            const sw::Structure& p = l.structures[j - 1];
            l.spans.push_back({s.chainage - p.chainage, s.attachment() - p.attachment()});
        }
    }
    return l;
}

}  // namespace

TEST_CASE("the lowest point found in a span is the lowest a fine scan finds") {
    std::mt19937 rng(21);
    for (int k = 0; k < 15; ++k) {
        sw::Line l = drawn(rng);
        sw::SagTension st = sw::sag_tension(l);
        for (const sw::Case& c : st.cases) {
            auto low = sw::lowest(l, c, sw::Stage::final);
            for (std::size_t i = 0; i < l.spans.size(); ++i) {
                double least = INFINITY;
                // the scan takes every surveyed point too, where the ground bends
                std::vector<double> xs;
                for (double x = 0; x <= l.spans[i].length; x += 0.05) {
                    xs.push_back(x);
                }
                for (const sw::GroundPoint& g :
                     l.ground.between(l.structures[i].chainage, l.structures[i + 1].chainage)) {
                    xs.push_back(g.chainage - l.structures[i].chainage);
                }
                for (double x : xs) {
                    least = std::min(least,
                                     sw::conductor_elevation(l, i, c.final.horizontal, c.load, x) -
                                         l.ground.at(l.structures[i].chainage + x));
                }
                INFO("line " << k << " span " << i << " " << c.weather.name);
                CHECK(low[i].clearance() <= least + 1e-9);
                CHECK_THAT(low[i].clearance(), WithinAbs(least, 2e-3));
            }
        }
    }
}

TEST_CASE("the blocks hold the clipped conductor, and each passes its whole tension on") {
    std::mt19937 rng(22);
    for (int k = 0; k < 15; ++k) {
        sw::Line l = drawn(rng);
        sw::SagTension st = sw::sag_tension(l);
        sw::InBlocks b = sw::in_blocks(l, st, 15);
        double w = l.conductor.weight();
        double clipped = st.initial.horizontal(w, 15);
        double held = 0;
        double needed = 0;
        for (std::size_t i = 0; i < l.spans.size(); ++i) {
            held += b.unstressed[i];
            needed += sw::Strung(l.conductor, l.spans[i], clipped, w, 15).unstressed();
            if (i > 0) {
                CHECK_THAT(
                    sw::catenary::Curve(l.spans[i], b.horizontal[i], w).near_tension(),
                    WithinRel(
                        sw::catenary::Curve(l.spans[i - 1], b.horizontal[i - 1], w).far_tension(),
                        1e-9));
            }
        }
        CHECK_THAT(held, WithinRel(needed, 1e-12));
    }
}

TEST_CASE("without friction a pull gains only the weight of the height it climbs") {
    std::mt19937 rng(23);
    for (int k = 0; k < 20; ++k) {
        sw::Line l = drawn(rng);
        double climb = l.structures.back().attachment() - l.structures.front().attachment();
        sw::Pull p = sw::pull(l, 20000, 0, sw::Direction::forward);
        CHECK_THAT(p.puller, WithinRel(20000 + l.conductor.weight() * climb, 1e-12));
        sw::Pull back = sw::pull(l, 20000, 0, sw::Direction::back);
        CHECK_THAT(back.puller, WithinRel(20000 - l.conductor.weight() * climb, 1e-12));
        // friction only ever adds
        CHECK(sw::pull(l, 20000, 0.02, sw::Direction::forward).puller > p.puller);
    }
}

TEST_CASE("the reels give exactly the conductor the line takes, splices only where allowed") {
    std::mt19937 rng(24);
    for (int k = 0; k < 20; ++k) {
        sw::Line l = drawn(rng);
        sw::SagTension st = sw::sag_tension(l);
        sw::ReelPlan p;
        try {
            p = sw::plan_reels(l, st, {700, 30, 15});
        } catch (const sw::DesignError&) {
            continue;
        }
        double used = 0;
        for (const sw::Reel& r : p.reels) {
            used += r.used;
            CHECK(r.used <= 700 + 1e-9);
            CHECK(r.left >= -1e-9);
        }
        CHECK_THAT(used, WithinRel(p.needed, 1e-12));
        std::vector<int> per(l.spans.size(), 0);
        for (const sw::Splice& s : p.splices) {
            CHECK(++per[s.span] == 1);
            CHECK(s.along >= 15 - 1e-6);
            CHECK(s.along <= l.spans[s.span].length - 15 + 1e-6);
        }
    }
}
