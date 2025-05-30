#include "spanwright/text.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "spanwright/error.hpp"

using Catch::Matchers::WithinAbs;
namespace tx = sw::text;

TEST_CASE("trimming and splitting") {
    CHECK(tx::trim("  a b \t\r") == "a b");
    CHECK(tx::split("1, 2 ,3", ',') == std::vector<std::string>{"1", "2", "3"});
    CHECK(tx::split("a,,b", ',') == std::vector<std::string>{"a", "", "b"});
    CHECK(tx::split("  ", ',').empty());
    CHECK(tx::lower("ACSR Drake") == "acsr drake");
}

TEST_CASE("plain numbers and what is not one") {
    CHECK_THAT(*tx::number(" 12.5 "), WithinAbs(12.5, 1e-15));
    CHECK_THAT(*tx::number("-0.25"), WithinAbs(-0.25, 1e-15));
    CHECK_THAT(*tx::number("1.5e-3"), WithinAbs(0.0015, 1e-15));
    CHECK_THAT(*tx::number("+3."), WithinAbs(3, 1e-15));
    CHECK_THAT(*tx::number(".5"), WithinAbs(0.5, 1e-15));
    for (const char* bad : {"", "nan", "inf", "Infinity", "0x1p3", "1e", "1e999", "1.2.3", "12f",
                            "--1", "1 2", "."}) {
        INFO(bad);
        CHECK_FALSE(tx::number(bad).has_value());
    }
}

TEST_CASE("fixed places without a negative zero") {
    CHECK(tx::fixed(1.2345, 2) == "1.23");
    CHECK(tx::fixed(-0.0001, 2) == "0.00");
    CHECK(tx::fixed(-1.5, 1) == "-1.5");
}

TEST_CASE("a table lines up its columns") {
    tx::Table t({"span", "length", "rise"});
    t.row({"1", "312.0", "0.00"});
    t.row({"12", "84.5", "-11.25"});
    t.row({"dead end", "402.7", ""});
    CHECK(t.str() ==
          "span      length    rise\n"
          "1          312.0    0.00\n"
          "12          84.5  -11.25\n"
          "dead end   402.7\n");
    CHECK_THROWS_AS(t.row({"too", "few"}), sw::InputError);
}

TEST_CASE("the distance between words, and the one nearest a word mistyped") {
    CHECK(tx::distance("kitten", "sitting") == 3);
    CHECK(tx::distance("", "sag") == 3);
    CHECK(tx::distance("sag", "sag") == 0);
    std::vector<std::string> commands{"sag", "spans", "swing", "shield", "clearance", "chart"};
    CHECK(tx::nearest("sga", commands) == "sag");
    CHECK(tx::nearest("clearence", commands) == "clearance");
    CHECK(tx::nearest("Shield", commands) == std::nullopt);
    CHECK(tx::nearest("levitate", commands) == std::nullopt);
    // two equally near say nothing rather than guess
    CHECK(tx::nearest("sa", {"sag", "sap"}) == std::nullopt);
}
