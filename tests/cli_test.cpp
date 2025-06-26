#include <algorithm>

#include <catch2/catch_test_macros.hpp>

#include "cli_support.hpp"
#include "spanwright/version.hpp"

using cli_test::has;
using cli_test::run;

TEST_CASE("help, version and words that are not commands") {
    auto help = run({"help"});
    CHECK(help.status == sw::cli::ok);
    CHECK(has(help.out, "  conductors  the conductors spanwright knows by name\n"));
    CHECK(run({"--version"}).out == std::string("spanwright ") + sw::version + "\n");
    CHECK(run({"version"}).out == run({"--version"}).out);
    auto one = run({"help", "convert"});
    CHECK(one.out.starts_with("usage: spanwright convert AMOUNT UNIT UNIT"));
    CHECK(run({"convert", "--help"}).out == one.out);
    CHECK(run({"-h"}).out == help.out);
    auto bare = run({});
    CHECK(bare.status == sw::cli::usage);
    CHECK(bare.err == help.out);
    auto none = run({"levitate"});
    CHECK(none.status == sw::cli::usage);
    CHECK(none.err.starts_with("spanwright: no command levitate\n\nusage: spanwright"));
    auto no_help = run({"help", "levitate"});
    CHECK(no_help.status == sw::cli::usage);
    CHECK(no_help.err == "spanwright: no command levitate\n");
}

TEST_CASE("the conductors of the library, or of one family") {
    auto all = run({"conductors"});
    CHECK(all.status == sw::cli::ok);
    CHECK(has(all.out,
              "ACSR Drake      26/7      468.5  28.14  1.6280  140.1   74.6    18.9  0.0728\n"));
    CHECK(has(all.out, "AAC Arbutus"));
    auto aaac = run({"conductors", "--family", "AAAC"});
    CHECK(has(aaac.out, "AAAC Greeley"));
    CHECK_FALSE(has(aaac.out, "Drake"));
    CHECK(has(aaac.out, "rated strength, final modulus"));
    auto wrong = run({"conductors", "--family", "copper"});
    CHECK(wrong.status == sw::cli::usage);
    CHECK(
        wrong.err.starts_with("spanwright conductors: --family is acsr, acss, aac, aaac or "
                              "steel, not copper\nusage: spanwright conductors [--family "
                              "acsr|acss|aac|aaac|steel] [--json]\n"));
    CHECK(run({"conductors", "extra"}).status == sw::cli::usage);
    CHECK(run({"conductors", "--colour"})
              .err.starts_with("spanwright conductors: no option --colour"));
}

TEST_CASE("the loading districts") {
    auto r = run({"districts"});
    CHECK(r.status == sw::cli::ok);
    CHECK(
        r.out.starts_with("district      C  ice mm  wind Pa  constant N/m\n"
                          "heavy     -17.8    12.7    191.5          4.38\n"));
    CHECK(has(r.out, "light      -1.1     0.0    430.9          0.73\n"));
}

TEST_CASE("converting between units of one kind") {
    CHECK(run({"convert", "795", "kcmil", "mm2"}).out == "795 kcmil is 402.832446 mm2\n");
    CHECK(run({"convert", "6300", "lb", "kN"}).out == "6300 lb is 28.023796 kN\n");
    CHECK(run({"convert", "0", "F", "C"}).out == "0 F is -17.777778 C\n");
    CHECK(run({"convert", "1.094", "lb/ft", "kg/m"}).out == "1.094 lb/ft is 1.628051 kg/m\n");
    CHECK(run({"convert", "40", "mph", "m/s"}).out == "40 mph is 17.8816 m/s\n");
    CHECK(run({"convert", "10", "kn", "kN"}).out == "10 kn is 10 kN\n");
    CHECK(run({"convert", "1000", "ft", "m"}).out == "1000 ft is 304.8 m\n");
    auto mixed = run({"convert", "3", "m", "kN"});
    CHECK(mixed.status == sw::cli::usage);
    CHECK(mixed.err.starts_with("spanwright convert: m and kN are not units of the same thing"));
    CHECK(run({"convert", "lots", "m", "ft"})
              .err.starts_with("spanwright convert: \"lots\" is not an amount"));
    CHECK(run({"convert", "3", "m"}).status == sw::cli::usage);
}

TEST_CASE("a mistyped command is answered with the one meant") {
    auto r = run({"clearence", "x.ini"});
    CHECK(r.status == sw::cli::usage);
    CHECK(r.err.starts_with("spanwright: no command clearence; did you mean clearance?\n\n"));
    CHECK(run({"levitate"}).err.starts_with("spanwright: no command levitate\n\n"));
}

TEST_CASE("the library and the districts as JSON") {
    auto lib = run({"conductors", "--json", "--family", "acss"});
    CHECK(lib.status == sw::cli::ok);
    CHECK(has(lib.out, "  \"kind\": \"conductors\",\n  \"conductors\": [\n"));
    CHECK(has(lib.out, "      \"name\": \"ACSS Hawk\",\n"));
    CHECK(has(lib.out, "      \"bimetallic\": true\n"));
    CHECK_FALSE(has(lib.out, "ACSR"));
    auto d = run({"districts", "--json"});
    CHECK(has(d.out,
              "      \"name\": \"heavy\",\n      \"temperature_c\": -17.77777778,\n"
              "      \"ice_m\": 0.0127,\n"));
}

TEST_CASE("the overview lists every command once, in its group") {
    auto listed = sw::cli::listed_commands();
    auto all = sw::cli::all_commands();
    REQUIRE(all.size() >= 26);
    std::sort(listed.begin(), listed.end());
    std::sort(all.begin(), all.end());
    CHECK(std::adjacent_find(listed.begin(), listed.end()) == listed.end());
    CHECK(listed == all);
    auto help = run({"help"}).out;
    CHECK(help.starts_with("usage: spanwright COMMAND [options]\n\nthe line:\n  sag "));
    CHECK(has(help, "\n\nthe ground and the structures:\n  clearance "));
    CHECK(has(help, "\n\nbuilding it:\n  sagging "));
    CHECK(has(help, "\n\nthe conductor:\n  rating "));
}
