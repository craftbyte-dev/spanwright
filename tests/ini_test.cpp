#include "spanwright/ini.hpp"

#include <catch2/catch_test_macros.hpp>

#include "spanwright/error.hpp"

namespace {

std::string message(std::string_view text) {
    try {
        sw::ini::parse(text);
    } catch (const sw::InputError& e) {
        return e.what();
    }
    return "";
}

}  // namespace

TEST_CASE("sections and keys") {
    auto s = sw::ini::parse(
        "# Kettle Creek\n[Line]\nConductor = Drake\nspans = 250, 300\n\n[stringing]\ntension = 28 "
        "kN\n");
    REQUIRE(s.size() == 2);
    CHECK(s[0].name() == "line");
    CHECK(s[0].written() == "Line");
    CHECK(s[1].written() == "stringing");
    CHECK(s[0].get("conductor") == "Drake");
    CHECK(s[0].line("spans") == 4);
    CHECK(s[0].keys() == std::vector<std::string>{"conductor", "spans"});
    CHECK(s[1].get("tension") == "28 kN");
    CHECK(s[1].get("temperature", "15 C") == "15 C");
}

TEST_CASE("comments after a value, and a hash that belongs to it") {
    auto s = sw::ini::parse(
        "[line]   # the feeder\nconductor = Hawk ; restrung 2019\nname = Circuit #2\n");
    CHECK(s[0].get("conductor") == "Hawk");
    CHECK(s[0].get("name") == "Circuit #2");
    CHECK(sw::ini::uncomment("a #") == "a ");
}

TEST_CASE("a byte order mark and Windows line ends") {
    auto s = sw::ini::parse("\xEF\xBB\xBF[line]\r\nconductor = Dove\r\n");
    REQUIRE(s.size() == 1);
    CHECK(s[0].get("conductor") == "Dove");
}

TEST_CASE("only the keys a section takes") {
    auto s = sw::ini::parse("[line]\nconductor = Drake\ncolour = blue\n");
    try {
        s[0].only({"conductor", "spans"});
        FAIL("no throw");
    } catch (const sw::InputError& e) {
        CHECK(std::string(e.what()) ==
              "line 3: [line] has no key colour; it takes conductor, spans");
    }
}

TEST_CASE("mistakes say where they are") {
    CHECK(message("conductor = Drake\n") == "line 1: a key before any [section]");
    CHECK(message("[line\n") == "line 1: a section is written [name], not [line");
    CHECK(message("[line]\nconductor Drake\n") ==
          "line 2: a line is written key = value, not conductor Drake");
    CHECK(message("[line]\nspans = 1\n\nspans = 2\n") == "line 4: spans is given twice in [line]");
    CHECK(message("[line]\n= 2\n") == "line 2: a line is written key = value, not = 2");
}
