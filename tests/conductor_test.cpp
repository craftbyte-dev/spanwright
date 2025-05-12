#include "spanwright/conductor.hpp"

#include <set>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"
#include "spanwright/units.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

TEST_CASE("a Drake by its code word, in the figures its tables give") {
    const sw::Conductor& d = sw::find_conductor("Drake");
    CHECK(d.title() == "ACSR Drake");
    CHECK(d.stranding == "26/7");
    CHECK_THAT(d.area, WithinRel(468.5e-6, 1e-12));
    CHECK_THAT(d.diameter, WithinRel(0.02814, 1e-12));
    CHECK_THAT(d.weight(), WithinRel(15.965, 1e-4));
    CHECK_THAT(d.strength, WithinAbs(140100, 1e-9));
    // 795 kcmil is the aluminium alone; the steel core adds the rest of the area
    CHECK(d.area > sw::units::parse("795 kcmil", sw::units::Kind::area));
}

TEST_CASE("a conductor is found with or without its family, in any case") {
    CHECK(&sw::find_conductor("drake") == &sw::find_conductor("ACSR Drake"));
    CHECK(&sw::find_conductor("  aac arbutus ") == &sw::find_conductor("Arbutus"));
    CHECK(sw::find_conductor("greeley").family == sw::Family::aaac);
    try {
        sw::find_conductor("Ostrich");
        FAIL("there is no Ostrich in the library");
    } catch (const sw::InputError& e) {
        std::string m = e.what();
        CHECK(m.rfind("no conductor called Ostrich; there are Partridge, Linnet", 0) == 0);
        CHECK(m.find("Greeley") != std::string::npos);
    }
    CHECK_THROWS_AS(sw::find_conductor("AAAC Drake"), sw::InputError);
}

TEST_CASE("the resistance runs on a straight line through its two figures") {
    const sw::Conductor& d = sw::find_conductor("Drake");
    CHECK_THAT(d.resistance(25), WithinRel(7.283e-5, 1e-12));
    CHECK_THAT(d.resistance(75), WithinRel(8.688e-5, 1e-12));
    CHECK_THAT(d.resistance(50), WithinRel((7.283e-5 + 8.688e-5) / 2, 1e-12));
    CHECK_THAT(d.resistance(100), WithinRel(8.688e-5 + (8.688e-5 - 7.283e-5) / 2, 1e-12));
}

TEST_CASE("every conductor of the library is one, and each title is its own") {
    std::set<std::string> names;
    for (const sw::Conductor& c : sw::library()) {
        INFO(c.title());
        CHECK_NOTHROW(c.check());
        CHECK(names.insert(c.title()).second);
        // a stranded conductor fills between three quarters and nine tenths of its circle
        double fill = c.area / (sw::units::pi / 4 * c.diameter * c.diameter);
        CHECK(fill > 0.7);
        CHECK(fill < 0.9);
        // and breaks well above its own weight over a few kilometres
        CHECK(c.strength / c.weight() > 5000);
    }
    CHECK(names.size() == 18);
}

TEST_CASE("a conductor whose figures cannot be is refused by name") {
    sw::Conductor c = sw::find_conductor("Hawk");
    auto refused = [](sw::Conductor x, const std::string& part) {
        try {
            x.check();
        } catch (const sw::DesignError& e) {
            std::string m = e.what();
            return m.rfind("ACSR Hawk: ", 0) == 0 && m.find(part) != std::string::npos;
        }
        return false;
    };
    sw::Conductor x = c;
    x.area = 0;
    CHECK(refused(x, "an area and a diameter"));
    x = c;
    x.area = 1e-3;
    CHECK(refused(x, "more than a circle"));
    x = c;
    x.modulus = -1;
    CHECK(refused(x, "a modulus"));
    x = c;
    x.expansion = 2e-4;
    CHECK(refused(x, "thermal expansion"));
    x = c;
    x.hot_resistance = c.cool_resistance / 2;
    CHECK(refused(x, "rise between them"));
    x = c;
    x.hot_temperature = 20;
    CHECK(refused(x, "two temperatures"));
    CHECK(std::string(sw::family_name(sw::Family::aac)) == "AAC");
    CHECK(sw::find_conductor("3/8 ehs").title() == "steel 3/8 EHS");
    CHECK(sw::find_conductor("Steel 1/2 EHS").family == sw::Family::steel);
}

TEST_CASE("a bundle is its subconductors together, each the same diameter") {
    const sw::Conductor& d = sw::find_conductor("Drake");
    sw::Conductor twin = sw::bundle(d, 2, 0.457);
    CHECK(twin.title() == "2 x ACSR Drake");
    CHECK_THAT(twin.mass, WithinRel(2 * d.mass, 1e-12));
    CHECK_THAT(twin.strength, WithinRel(2 * d.strength, 1e-12));
    CHECK_THAT(twin.area, WithinRel(2 * d.area, 1e-12));
    CHECK_THAT(twin.resistance(75), WithinRel(d.resistance(75) / 2, 1e-12));
    CHECK_THAT(twin.diameter, WithinRel(d.diameter, 1e-12));
    CHECK_NOTHROW(twin.check());
    sw::Conductor one = twin.single();
    CHECK(one.title() == "ACSR Drake");
    CHECK_THAT(one.mass, WithinRel(d.mass, 1e-12));
    // a bundle of a bundle starts again from one subconductor
    CHECK(sw::bundle(twin, 4, 0.457).subconductors == 4);
    CHECK_THAT(sw::bundle(twin, 4, 0.457).mass, WithinRel(4 * d.mass, 1e-12));
    CHECK(sw::bundle(d, 1, 0).title() == "ACSR Drake");
    CHECK_THROWS_AS(sw::bundle(d, 9, 0.457), sw::DesignError);
    CHECK_THROWS_AS(sw::bundle(d, 2, 0.01), sw::DesignError);
}

TEST_CASE("a Drake's aluminium and steel give back its whole modulus and expansion") {
    const sw::Conductor& d = sw::find_conductor("Drake");
    sw::Materials m = sw::materials(d);
    CHECK_THAT(m.aluminium_area + m.steel_area, WithinRel(d.area, 1e-12));
    double al = m.aluminium_area * m.aluminium_modulus;
    double st = m.steel_area * sw::steel_modulus;
    CHECK_THAT(al + st, WithinRel(d.modulus * d.area, 1e-12));
    CHECK_THAT((al * m.aluminium_expansion + st * sw::steel_expansion) / (al + st),
               WithinRel(d.expansion, 1e-12));
    // aluminium stranded over steel is softer than solid aluminium and expands about as much
    CHECK(m.aluminium_modulus > 50e9);
    CHECK(m.aluminium_modulus < 62e9);
    CHECK(m.aluminium_expansion > 21e-6);
    CHECK(m.aluminium_expansion < 24e-6);
    CHECK_THROWS_AS(sw::materials(sw::find_conductor("Arbutus")), sw::DesignError);
}

TEST_CASE("below its knee a bimetallic conductor strains as the whole does, above it as steel") {
    const sw::Conductor& d = sw::find_conductor("Drake");
    double t = 20000;
    double knee = sw::knee(d, t);
    CHECK(knee > 60);
    CHECK(knee < 150);
    double cool = sw::bimetallic_strain(d, t, 20);
    CHECK_THAT(cool, WithinRel(t / (d.modulus * d.area) + d.expansion * 20, 1e-12));
    // past the knee each degree stretches it only as the steel stretches
    double a = sw::bimetallic_strain(d, t, knee + 10);
    double b = sw::bimetallic_strain(d, t, knee + 20);
    CHECK_THAT((b - a) / 10, WithinRel(sw::steel_expansion, 1e-9));
    // and the two regimes meet at the knee
    CHECK_THAT(sw::bimetallic_strain(d, t, knee - 1e-6),
               WithinAbs(sw::bimetallic_strain(d, t, knee + 1e-6), 1e-10));
    // a higher tension holds the aluminium taut to a higher temperature
    CHECK(sw::knee(d, 30000) > knee);
}

TEST_CASE("an ACSS is always worked as two materials, and named by its family") {
    const sw::Conductor& acss = sw::find_conductor("ACSS Drake");
    CHECK(acss.family == sw::Family::acss);
    CHECK(acss.bimetallic);
    CHECK(acss.strength < sw::find_conductor("Drake").strength);
    // the code word alone is the ACSR, the first family that has it
    CHECK(sw::find_conductor("drake").family == sw::Family::acsr);
    CHECK_FALSE(sw::find_conductor("drake").bimetallic);
    sw::Conductor coreless = acss;
    coreless.core = 0;
    CHECK_THROWS_AS(coreless.check(), sw::DesignError);
}
