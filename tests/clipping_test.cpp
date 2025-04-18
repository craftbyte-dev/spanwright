#include "spanwright/clipping.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

sw::Line ridge() {
    return sw::read_line(std::string(SPANWRIGHT_EXAMPLES) + "/ridge-crossing.ini");
}

sw::Line level() {
    std::string text = "[line]\nconductor = Drake\n[stringing]\ntension = 28 kN\n";
    const double at[] = {0, 300, 600, 900};
    for (int i = 0; i < 4; ++i) {
        text += "[structure " + std::to_string(i + 1) + "]\nchainage = " + std::to_string(at[i]) +
                "\nground = 200\nheight = 20\n" + (i == 0 || i == 3 ? "hold = dead end\n" : "");
    }
    return sw::parse_line(text);
}

}  // namespace

TEST_CASE("in blocks a level section hangs as it does clipped, and needs no offsets") {
    sw::Line l = level();
    sw::SagTension st = sw::sag_tension(l);
    sw::InBlocks b = sw::in_blocks(l, st, 15);
    for (double h : b.horizontal) {
        CHECK_THAT(h, WithinRel(28000, 1e-9));
    }
    for (const sw::Offset& o : sw::clipping_offsets(l, st, 15)) {
        CHECK_THAT(o.shift, WithinAbs(0, 1e-9));
    }
}

TEST_CASE("each block passes the whole tension from one span to the next") {
    sw::Line l = ridge();
    sw::SagTension st = sw::sag_tension(l);
    sw::InBlocks b = sw::in_blocks(l, st, 15);
    REQUIRE(b.horizontal.size() == l.spans.size());
    double w = l.conductor.weight();
    for (std::size_t i = 1; i < l.spans.size(); ++i) {
        double behind = sw::catenary::Curve(l.spans[i - 1], b.horizontal[i - 1], w).far_tension();
        double ahead = sw::catenary::Curve(l.spans[i], b.horizontal[i], w).near_tension();
        CHECK_THAT(ahead, WithinRel(behind, 1e-10));
    }
    // the whole tension rises with height, and a climbing span's lower end is near its low point,
    // so climbing the ridge the horizontal tension rises, and coming down it falls again
    CHECK(b.horizontal[1] > b.horizontal[0]);
    CHECK(b.horizontal[3] < b.horizontal[2]);
}

TEST_CASE("the blocks hold the same conductor the clipped section does") {
    sw::Line l = ridge();
    sw::SagTension st = sw::sag_tension(l);
    sw::InBlocks b = sw::in_blocks(l, st, 15);
    double clipped_h = st.initial.horizontal(l.conductor.weight(), 15);
    double blocks = 0;
    double clipped = 0;
    for (std::size_t i = 0; i < l.spans.size(); ++i) {
        blocks += b.unstressed[i];
        clipped +=
            sw::Strung(l.conductor, l.spans[i], clipped_h, l.conductor.weight(), 15).unstressed();
    }
    CHECK_THAT(blocks, WithinRel(clipped, 1e-12));
}

TEST_CASE("the Ridge Crossing's offsets are a few centimetres, at each suspension structure") {
    sw::Line l = ridge();
    sw::SagTension st = sw::sag_tension(l);
    auto offsets = sw::clipping_offsets(l, st, 15);
    REQUIRE(offsets.size() == 3);
    CHECK(offsets[0].structure == 1);
    CHECK(offsets[2].structure == 3);
    for (const sw::Offset& o : offsets) {
        CHECK(std::abs(o.shift) > 1e-4);
        CHECK(std::abs(o.shift) < 0.5);
    }
    // the offsets at the two ends of the run add back to nothing across the dead ends
    sw::InBlocks b = sw::in_blocks(l, st, 15);
    double h = st.initial.horizontal(l.conductor.weight(), 15);
    double last = b.unstressed.back() -
                  sw::Strung(l.conductor, l.spans.back(), h, l.conductor.weight(), 15).unstressed();
    CHECK_THAT(offsets.back().shift + last, WithinAbs(0, 1e-9));
}

TEST_CASE("a clamp set back by its offset leaves the spans behind their clipped length") {
    sw::Line l = ridge();
    sw::SagTension st = sw::sag_tension(l);
    sw::InBlocks b = sw::in_blocks(l, st, 15);
    auto offsets = sw::clipping_offsets(l, st, 15);
    double h = st.initial.horizontal(l.conductor.weight(), 15);
    for (const sw::Offset& o : offsets) {
        double behind_blocks = 0;
        double behind_clipped = 0;
        for (std::size_t i = 0; i < o.structure; ++i) {
            behind_blocks += b.unstressed[i];
            behind_clipped +=
                sw::Strung(l.conductor, l.spans[i], h, l.conductor.weight(), 15).unstressed();
        }
        CHECK_THAT(behind_blocks - o.shift, WithinAbs(behind_clipped, 1e-9));
    }
}

TEST_CASE("clipping needs structures") {
    sw::Line bare =
        sw::parse_line("[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n");
    CHECK_THROWS_AS(sw::clipping_offsets(bare, sw::sag_tension(bare), 15), sw::DesignError);
}
