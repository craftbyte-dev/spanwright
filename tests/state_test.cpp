#include "spanwright/state.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"
#include "spanwright/loading.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using sw::catenary::Span;

// A Drake strung at 28 kN horizontal at 15 C across a level 300 m span. The other states were
// worked separately by bisecting the same length balance with one modulus, so the Drake here
// springs along its final modulus from the start.
namespace {
const sw::Conductor& drake() {
    static const sw::Conductor linear = [] {
        sw::Conductor c = sw::find_conductor("Drake");
        c.initial_modulus = c.modulus;
        return c;
    }();
    return linear;
}
sw::Strung strung() {
    return sw::Strung(drake(), {300, 0}, 28000, drake().weight(), 15);
}
}  // namespace

TEST_CASE("the unstressed length is the hung length less its stretch") {
    sw::Strung s = strung();
    CHECK_THAT(s.unstressed(), WithinAbs(300.0400879, 1e-6));
    CHECK_THAT(sw::catenary::Curve({300, 0}, 28000, drake().weight()).average_tension(),
               WithinAbs(28034.1826, 1e-3));
}

TEST_CASE("the state it was strung in gives its own tension back") {
    sw::Strung s = strung();
    CHECK_THAT(s.horizontal(drake().weight(), 15), WithinRel(28000, 1e-10));
}

TEST_CASE("cold tightens it, heat slackens it, and ice and wind tighten it most") {
    sw::Strung s = strung();
    double w = drake().weight();
    CHECK_THAT(s.horizontal(w, -20), WithinRel(35315.627, 1e-7));
    CHECK_THAT(s.horizontal(w, 75), WithinRel(21061.510, 1e-7));
    double heavy = sw::load(drake(), sw::district("heavy")).resultant;
    CHECK_THAT(s.horizontal(heavy, sw::district("heavy").temperature), WithinRel(58443.763, 1e-7));
    CHECK(s.curve(w, 75).sag() > s.curve(w, 15).sag());
}

TEST_CASE("the change of state agrees with the parabolic cubic to a few hundredths of a percent") {
    // H2^2 (H2 - H1 + w1^2 S^2 EA / 24 H1^2 + alpha EA (t2 - t1)) = w2^2 S^2 EA / 24
    sw::Strung s = strung();
    double w = drake().weight();
    double heavy = sw::load(drake(), sw::district("heavy")).resultant;
    CHECK_THAT(s.horizontal(w, -20), WithinRel(35307.25, 4e-4));
    CHECK_THAT(s.horizontal(w, 75), WithinRel(21062.07, 4e-4));
    CHECK_THAT(s.horizontal(heavy, -17.7778), WithinRel(58450.43, 4e-4));
}

TEST_CASE("a state strung from any other state of the same conductor is the same conductor") {
    sw::Strung s = strung();
    double w = drake().weight();
    double hot = s.horizontal(w, 75);
    sw::Strung again(drake(), {300, 0}, hot, w, 75);
    CHECK_THAT(again.unstressed(), WithinRel(s.unstressed(), 1e-12));
    CHECK_THAT(again.horizontal(w, -20), WithinRel(s.horizontal(w, -20), 1e-9));
}

TEST_CASE("an inclined span changes state with its arc, not its horizontal length") {
    double w = drake().weight();
    sw::Strung level(drake(), {300, 0}, 28000, w, 15);
    sw::Strung steep(drake(), {300, 60}, 28000, w, 15);
    CHECK(steep.unstressed() > level.unstressed() + 5);
    double drop = level.horizontal(w, 75) / 28000;
    double steep_drop = steep.horizontal(w, 75) / 28000;
    CHECK(drop < 1);
    CHECK(steep_drop < 1);
    CHECK(std::abs(drop - steep_drop) < 0.05);
}

TEST_CASE("the stretch is thermal and elastic together") {
    sw::Strung s = strung();
    double ea = drake().modulus * drake().area;
    CHECK_THAT(s.stretched(0, 0), WithinAbs(1, 1e-15));
    CHECK_THAT(s.stretched(ea / 1000, 0), WithinAbs(1.001, 1e-12));
    CHECK_THAT(s.stretched(0, 100), WithinAbs(1 + 18.9e-4, 1e-12));
}

TEST_CASE("a new conductor stretches along its softer first loading curve") {
    const sw::Conductor& stock = sw::find_conductor("Drake");
    sw::Strung fresh(stock, {300, 0}, 28000, stock.weight(), 15);
    sw::Strung springy = strung();
    CHECK(fresh.stage() == sw::Stage::initial);
    CHECK(fresh.unstressed() < springy.unstressed());
    // so the same cold pulls it up less, and the same heat lets it down less
    CHECK(fresh.horizontal(stock.weight(), -20) < springy.horizontal(stock.weight(), -20));
    CHECK(fresh.horizontal(stock.weight(), 75) > springy.horizontal(stock.weight(), 75));
    double ea = stock.initial_modulus * stock.area;
    CHECK_THAT(fresh.stretched(ea / 1000, 0), WithinAbs(1.001, 1e-12));
}

TEST_CASE("a state that cannot be is refused") {
    sw::Strung s = strung();
    CHECK_THROWS_AS(s.horizontal(0, 15), sw::DesignError);
    CHECK_THROWS_AS(s.horizontal(drake().weight(), NAN), sw::DesignError);
    // no weather is this hot, but a conductor twenty times its length still hangs, deep
    CHECK(s.curve(drake().weight(), 1e6).sag() > 2000);
    // so cold it is shorter than the span
    CHECK_THROWS_AS(s.horizontal(drake().weight(), -1e5), sw::DesignError);
    sw::Conductor bad = drake();
    bad.modulus = 0;
    CHECK_THROWS_AS(sw::Strung(bad, {300, 0}, 28000, 16, 15), sw::DesignError);
    CHECK_THROWS_AS(sw::Strung(drake(), {300, 0}, 0, 16, 15), sw::DesignError);
}

TEST_CASE("a bimetallic Drake hangs as the linear one does when cool, and sags less when hot") {
    sw::Conductor linear = sw::find_conductor("Drake");
    sw::Conductor two = linear;
    two.bimetallic = true;
    double w = linear.weight();
    sw::Strung a = sw::Strung(linear, {300, 0}, 28000, w, 15).final(60000, 28000);
    sw::Strung b = sw::Strung(two, {300, 0}, 28000, w, 15).final(60000, 28000);
    // final, both materials spring along the moduli the whole one is made of; the linear model
    // multiplies its thermal and elastic stretch and the two materials add theirs, a strain of a
    // few tenths of a millionth apart, which moves the tension this much
    CHECK_THAT(b.horizontal(w, -20), WithinRel(a.horizontal(w, -20), 5e-4));
    CHECK_THAT(b.horizontal(w, 50), WithinRel(a.horizontal(w, 50), 5e-4));
    // hot, the aluminium is slack and only the steel's smaller expansion lengthens the span
    CHECK(b.curve(w, 180).sag() < a.curve(w, 180).sag());
    // new, the bedding strands stretch it alike in both models
    sw::Strung fresh(two, {300, 0}, 28000, w, 15);
    sw::Strung fresh_linear(linear, {300, 0}, 28000, w, 15);
    CHECK_THAT(fresh.horizontal(w, -20), WithinRel(fresh_linear.horizontal(w, -20), 5e-4));
}
