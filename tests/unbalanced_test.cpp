#include "spanwright/unbalanced.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

/// Four level spans of a Drake on flat ground.
sw::Line level() {
    std::string text =
        "[line]\nconductor = Drake\n[stringing]\ntension = 28 kN\n"
        "[weather heavy]\ndistrict = heavy\n";
    for (int i = 0; i < 5; ++i) {
        text += "[structure " + std::to_string(i + 1) + "]\nchainage = " + std::to_string(300 * i) +
                "\nground = 200\nheight = 20\ninsulator = 1.5\n" +
                (i == 0 || i == 4 ? "hold = dead end\n" : "");
    }
    return sw::parse_line(text);
}

}  // namespace

TEST_CASE("equal spans equally loaded hang still, as the ruling span says") {
    sw::Line l = level();
    sw::SagTension st = sw::sag_tension(l);
    double w = l.conductor.weight();
    sw::Settled s = sw::settle(l, st, {w, w, w, w}, 15);
    REQUIRE(s.shift.size() == 5);
    for (double d : s.shift) {
        CHECK_THAT(d, WithinAbs(0, 1e-9));
    }
    for (double h : s.horizontal) {
        CHECK_THAT(h, WithinRel(st.cases.front().final.horizontal, 1e-9));
    }
}

TEST_CASE("ice left on one span pulls the insulators toward it and sags it deeper") {
    sw::Line l = level();
    sw::SagTension st = sw::sag_tension(l);
    double w = l.conductor.weight();
    double iced = sw::load(l.conductor, l.weather_case("heavy")).vertical;
    double t = l.weather_case("heavy").temperature;
    sw::Settled even = sw::settle(l, st, {iced, iced, iced, iced}, t);
    sw::Settled one = sw::settle(l, st, {w, iced, w, w}, t);
    // the insulators either side of the iced span swing in toward it
    CHECK(one.shift[1] > 0);
    CHECK(one.shift[2] < 0);
    CHECK(one.shift[3] < 0);
    CHECK(std::abs(one.shift[2]) > std::abs(one.shift[3]));
    // the iced span is longer by its insulators' swing, so it sags deeper than when all are iced,
    // and pulls less
    CHECK(one.sag[1] > even.sag[1]);
    CHECK(one.horizontal[1] < even.horizontal[1]);
    // and the bare spans next to it are pulled tighter than bare spans hang
    sw::Settled bare = sw::settle(l, st, {w, w, w, w}, t);
    CHECK(one.horizontal[0] > bare.horizontal[0]);
    // every insulator holds the difference of its spans' tensions as a pendulum
    for (std::size_t j = 1; j < 4; ++j) {
        double behind = j - 1 == 1 ? iced : w;
        double ahead = j == 1 ? iced : w;
        double down = (behind * 300 + ahead * 300) / 2 + 200;
        double pull = down * one.shift[j] / std::sqrt(1.5 * 1.5 - one.shift[j] * one.shift[j]);
        CHECK_THAT(one.horizontal[j] - one.horizontal[j - 1], WithinAbs(pull, 2));
    }
}

TEST_CASE("loads that cannot be balanced are refused") {
    sw::Line l = level();
    sw::SagTension st = sw::sag_tension(l);
    double w = l.conductor.weight();
    CHECK_THROWS_AS(sw::settle(l, st, {w, w}, 15), sw::DesignError);
    sw::Line bare =
        sw::parse_line("[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n");
    CHECK_THROWS_AS(sw::settle(bare, sw::sag_tension(bare), {w}, 15), sw::DesignError);
    // a short insulator cannot swing far enough to take ten times the weight in one span
    sw::Line stub = l;
    for (sw::Structure& s : stub.structures) {
        s.insulator = 0.05;
    }
    CHECK_THROWS_AS(sw::settle(stub, st, {w, 10 * w, w, w}, 15), sw::DesignError);
}
