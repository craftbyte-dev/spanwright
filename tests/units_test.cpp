#include "spanwright/units.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace u = sw::units;
using u::Kind;

TEST_CASE("lengths read into metres") {
    CHECK_THAT(u::parse("300", Kind::length), WithinAbs(300, 1e-12));
    CHECK_THAT(u::parse("28.14 mm", Kind::length), WithinAbs(0.02814, 1e-12));
    CHECK_THAT(u::parse("1000ft", Kind::length), WithinAbs(304.8, 1e-9));
    CHECK_THAT(u::parse("1.108 in", Kind::length), WithinAbs(0.0281432, 1e-9));
    CHECK_THAT(u::parse("2.5km", Kind::length), WithinAbs(2500, 1e-9));
    CHECK_THAT(u::parse("-3.2 m", Kind::length), WithinAbs(-3.2, 1e-12));
    CHECK_THAT(u::parse("1e3 m", Kind::length), WithinAbs(1000, 1e-9));
}

TEST_CASE("an area is square millimetres when bare, and kcmil as conductors are sized") {
    CHECK_THAT(u::parse("468.5", Kind::area), WithinAbs(468.5e-6, 1e-15));
    // 795 kcmil is the aluminium of a Drake, 402.8 mm2
    CHECK_THAT(u::parse("795 kcmil", Kind::area), WithinRel(402.83e-6, 1e-4));
    CHECK_THAT(u::parse("1 in2", Kind::area), WithinAbs(645.16e-6, 1e-12));
    CHECK_THAT(u::parse("1000 MCM", Kind::area), WithinRel(506.71e-6, 1e-4));
}

TEST_CASE("forces and loads in newtons, from the units a line crew uses") {
    CHECK_THAT(u::parse("140.1 kN", Kind::force), WithinAbs(140100, 1e-9));
    CHECK_THAT(u::parse("31200 lb", Kind::force), WithinRel(138784.51, 1e-7));
    CHECK_THAT(u::parse("31.2 kips", Kind::force), WithinRel(138784.51, 1e-7));
    CHECK_THAT(u::parse("1000 kgf", Kind::force), WithinAbs(9806.65, 1e-9));
    CHECK_THAT(u::parse("1.094 lb/ft", Kind::load), WithinRel(15.965, 1e-4));
    CHECK_THAT(u::parse("0.30 plf", Kind::load), WithinRel(4.378, 1e-3));
    CHECK_THAT(u::parse("15.97 N/m", Kind::load), WithinAbs(15.97, 1e-12));
}

TEST_CASE("pressures, stresses and moduli in pascals") {
    CHECK_THAT(u::parse("4 psf", Kind::pressure), WithinRel(191.52, 1e-4));
    CHECK_THAT(u::parse("74 GPa", Kind::pressure), WithinAbs(74e9, 1));
    CHECK_THAT(u::parse("10.7e3 ksi", Kind::pressure), WithinRel(73.77e9, 1e-3));
    CHECK_THAT(u::parse("190 Pa", Kind::pressure), WithinAbs(190, 1e-12));
}

TEST_CASE("temperatures in Celsius from Fahrenheit and kelvin") {
    CHECK_THAT(u::parse("32F", Kind::temperature), WithinAbs(0, 1e-12));
    CHECK_THAT(u::parse("212 F", Kind::temperature), WithinAbs(100, 1e-12));
    CHECK_THAT(u::parse("0 F", Kind::temperature), WithinAbs(-17.7778, 1e-4));
    CHECK_THAT(u::parse("348.15 K", Kind::temperature), WithinAbs(75, 1e-9));
    CHECK_THAT(u::parse("-20", Kind::temperature), WithinAbs(-20, 1e-12));
}

TEST_CASE("speeds, angles, masses, currents, resistances and times") {
    CHECK_THAT(u::parse("2 ft/s", Kind::speed), WithinAbs(0.6096, 1e-12));
    CHECK_THAT(u::parse("40 mph", Kind::speed), WithinAbs(17.8816, 1e-9));
    CHECK_THAT(u::parse("90 km/h", Kind::speed), WithinAbs(25, 1e-12));
    CHECK_THAT(u::parse("30", Kind::angle), WithinAbs(u::pi / 6, 1e-15));
    CHECK_THAT(u::parse("1 rad", Kind::angle), WithinAbs(1, 1e-15));
    CHECK_THAT(u::parse("1.094 lb/ft", Kind::linear_mass), WithinRel(1.628, 1e-3));
    CHECK_THAT(u::parse("1628 kg/km", Kind::linear_mass), WithinAbs(1.628, 1e-12));
    CHECK_THAT(u::parse("1.2 kA", Kind::current), WithinAbs(1200, 1e-9));
    CHECK_THAT(u::parse("0.0718 ohm/km", Kind::resistance), WithinAbs(7.18e-5, 1e-15));
    CHECK_THAT(u::parse("0.1170 ohm/mi", Kind::resistance), WithinRel(7.27e-5, 1e-3));
    CHECK_THAT(u::parse("15 min", Kind::time), WithinAbs(900, 1e-12));
}

TEST_CASE("a unit of the wrong kind, or no number, is refused with the text") {
    for (auto [text, kind] : {std::pair{"300 kN", Kind::length},
                              {"12 m", Kind::force},
                              {"mm", Kind::length},
                              {"", Kind::length},
                              {"1.2.3 m", Kind::length},
                              {"nan", Kind::length},
                              {"1e999 m", Kind::length},
                              {"40 kph east", Kind::speed},
                              {"5 lb/ft", Kind::pressure}}) {
        INFO(text);
        CHECK_THROWS_AS(u::parse(text, kind), sw::InputError);
    }
    try {
        u::parse("20 furlongs", Kind::length);
        FAIL("a furlong is no unit here");
    } catch (const sw::InputError& e) {
        CHECK(std::string(e.what()) == "\"20 furlongs\" is not a length");
    }
}

TEST_CASE("knot is a speed and kilonewton a force, though both are kn") {
    CHECK_THAT(u::parse("10 kn", Kind::force), WithinAbs(10000, 1e-9));
    CHECK_THAT(u::parse("10 kn", Kind::speed), WithinAbs(5.14444, 1e-5));
}

TEST_CASE("expressing a quantity in another unit undoes reading it") {
    CHECK_THAT(u::express(304.8, "ft", Kind::length), WithinAbs(1000, 1e-9));
    CHECK_THAT(u::express(0, "F", Kind::temperature), WithinAbs(32, 1e-12));
    CHECK_THAT(u::express(140100, "kN", Kind::force), WithinAbs(140.1, 1e-12));
    CHECK(u::knows("kcmil", Kind::area));
    CHECK_FALSE(u::knows("kcmil", Kind::length));
    CHECK_FALSE(u::knows("", Kind::length));
    CHECK_THROWS_AS(u::express(1, "parsec", Kind::length), sw::InputError);
    CHECK_THROWS_AS(u::express(1, "", Kind::length), sw::InputError);
    CHECK(std::string(u::name(Kind::linear_mass)) == "mass per length");
}

TEST_CASE("quantities are shown in SI unless US units are asked for") {
    CHECK(u::shown() == u::System::si);
    CHECK(u::show(6.4204, Kind::length) == "6.42 m");
    CHECK(u::show(28023.8, Kind::force) == "28.02 kN");
    CHECK(u::show(15.9652, Kind::load) == "15.97 N/m");
    CHECK(u::show(-17.7778, Kind::temperature) == "-17.8 C");
    CHECK(u::figure(468.5e-6, Kind::area) == "468.5");
    {
        u::ShowIn us(u::System::us);
        CHECK(u::shown() == u::System::us);
        CHECK(u::show(6.4204, Kind::length) == "21.06 ft");
        CHECK(u::show(28023.8, Kind::force) == "6300 lb");
        CHECK(u::show(15.965, Kind::load) == "1.094 lb/ft");
        CHECK(u::show(-17.7778, Kind::temperature) == "0.0 F");
        CHECK(u::show(402.8324e-6, Kind::area) == "795.0 kcmil");
        CHECK(u::show(191.52, Kind::pressure) == "4.0 psf");
        CHECK(u::show(7.283e-5, Kind::resistance) == "0.1172 ohm/mi");
        CHECK(std::string(u::unit_of(Kind::speed)) == "mph");
        {
            u::ShowIn si(u::System::si);
            CHECK(u::show(17.8816, Kind::speed) == "17.88 m/s");
        }
        CHECK(u::show(17.8816, Kind::speed) == "40.0 mph");
    }
    CHECK(u::shown() == u::System::si);
    CHECK(u::show(u::pi / 6, Kind::angle) == "30.0 deg");
    CHECK(u::show(1.628, Kind::linear_mass) == "1.628 kg/m");
    CHECK(u::show(1052.4, Kind::current) == "1052 A");
    CHECK(u::show(900, Kind::time) == "900.0 s");
}

TEST_CASE("a difference of temperature has no offset") {
    CHECK_THAT(u::temperature_difference("10 F"), WithinAbs(50.0 / 9, 1e-12));
    CHECK_THAT(u::temperature_difference("5C"), WithinAbs(5, 1e-12));
    CHECK_THAT(u::temperature_difference("5 K"), WithinAbs(5, 1e-12));
    CHECK_THAT(u::temperature_difference("2.5"), WithinAbs(2.5, 1e-12));
    CHECK_THAT(u::temperature_difference("-18F"), WithinAbs(-10, 1e-12));
    CHECK_THROWS_AS(u::temperature_difference("warm"), sw::InputError);
}

TEST_CASE("a file's preferred units hold unless the command line has chosen") {
    {
        u::ShowIn si(u::System::si);
        CHECK(u::prefer(u::System::us));
        CHECK(u::shown() == u::System::us);
    }
    CHECK(u::shown() == u::System::si);
    {
        u::ShowIn si(u::System::si);
        u::choose();
        CHECK_FALSE(u::prefer(u::System::us));
        CHECK(u::shown() == u::System::si);
        {
            // a new scope starts unchosen again
            u::ShowIn inner(u::System::si);
            CHECK(u::prefer(u::System::us));
        }
        CHECK_FALSE(u::prefer(u::System::us));
    }
}
