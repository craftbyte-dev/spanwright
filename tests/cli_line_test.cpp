#include <catch2/catch_test_macros.hpp>

#include "cli_support.hpp"

using cli_test::example;
using cli_test::has;
using cli_test::run;

TEST_CASE("the sags and tensions of the Kettle Creek tap") {
    auto r = run({"sag", example("kettle-creek.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out.starts_with(
        "Kettle Creek tap: ACSR Drake strung to 28.00 kN at 15.0 C\n"
        "ruling span 313.44 m over 5 spans, 1546.00 m\n\n"
        "case        C  ice mm  wind Pa  load N/m   H kN  final  greatest kN  RTS %  sag m  final\n"
        "strung   15.0     0.0        0     15.97  28.00  25.97        28.14   20.1   7.01   7.56\n"
        "heavy   -17.8    12.7      192     36.61  56.62  55.58        56.99   40.7   7.95   "
        "8.10\n"));
    CHECK(has(
        r.out,
        "hot     100.0     0.0        0     15.97  19.83  18.81        20.03   14.3   9.90  10.44\n"
        "new and final, once the conductor has crept or been stretched by its worst load\n"));
    CHECK(has(r.out,
              "span  length m  strung  heavy  cold    hot\n"
              "   1    268.00    5.52   5.92  4.25   7.63\n"));
    CHECK(has(r.out, "   5    352.00    9.53  10.21  7.34  13.17\nfinal sags in m\n"));
}

TEST_CASE("the same table in US units") {
    auto r = run({"sag", example("kettle-creek.ini"), "--us"});
    CHECK(r.out.starts_with("Kettle Creek tap: ACSR Drake strung to 6295 lb at 59.0 F\n"));
    CHECK(has(r.out,
              "heavy     0.0    0.50       4.0       2.508  12730  12496        12812   40.7"
              "   26.07  26.56\n"));
    CHECK(has(r.out, "final sags in ft\n"));
}

TEST_CASE("one span is a span, and a line file is needed") {
    auto one = cli_test::scratch("one-span.ini",
                                 "[line]\nconductor = Hawk\nspans = 200\n"
                                 "[stringing]\ntension = 15 kN\n");
    auto r = run({"sag", one});
    CHECK(has(r.out, "ruling span 200.00 m over 1 span, 200.00 m\n"));
    CHECK(has(r.out, "span  length m  strung\n"));
    CHECK(run({"sag"}).err.starts_with("spanwright sag: give the file\n"));
    auto missing = run({"sag", "no-such.ini"});
    CHECK(missing.status == sw::cli::failed);
    CHECK(missing.err == "spanwright sag: no-such.ini: cannot read the file\n");
    auto bad = cli_test::scratch("bad-span.ini",
                                 "[line]\nconductor = Hawk\nspans = 200\n"
                                 "[stringing]\ntension = 15 kN\n[weather x]\nice = 9 in\n");
    CHECK(run({"sag", bad}).err ==
          "spanwright sag: " + bad + ", line 6: x: ice from nothing to under 200 mm thick\n");
}

TEST_CASE("the stringing tension the Marsh Road limits allow") {
    auto r = run({"design", example("marsh-road.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out ==
          "Marsh Road rebuild: ACSR Hawk, rated 86.70 kN, ruling span 222.43 m\n\n"
          "case          limit  allowed kN  strung to kN\n"
          "heavy         50%         43.35         23.38\n"
          "cold          33.3%       28.87         19.25\n"
          "strung        20%         17.34         17.30\n"
          "strung final  16%         13.87         15.53  governs\n\n"
          "the limits allow stringing to 15.53 kN at 15.6 C, set by strung final\n");
    auto sag = run({"sag", example("marsh-road.ini")});
    CHECK(sag.out.starts_with(
        "Marsh Road rebuild: ACSR Hawk strung to 15.53 kN at 15.6 C, the most its limits allow\n"));
}

TEST_CASE("a tension of the file's own is checked against its limits") {
    std::string kettle =
        "[line]\nconductor = Drake\nspans = 268, 305, 331, 290, 352 m\n"
        "[stringing]\ntension = 28 kN\n"
        "[weather heavy]\ndistrict = heavy\n[weather cold]\ntemperature = -30 C\n";
    auto over = run(
        {"design", cli_test::scratch("over.ini", kettle + "[limits]\nheavy = 40%\ncold = 25%\n")});
    CHECK(over.status == sw::cli::findings);
    CHECK(has(over.out,
              "the file strings it to 28.00 kN, over the limit for heavy: 56.99 kN against "
              "56.04 kN allowed; cold: 36.70 kN against 35.02 kN allowed\n"));
    auto final =
        run({"design", cli_test::scratch("final.ini", kettle + "[limits]\nheavy final = 39%\n")});
    CHECK(final.status == sw::cli::findings);
    CHECK(has(final.out, "heavy final  39%         54.64"));
    CHECK(has(final.out, "over the limit for heavy final: 55.96 kN against 54.64 kN allowed\n"));
    auto within =
        run({"design", cli_test::scratch("within.ini", kettle + "[limits]\nheavy = 60%\n")});
    CHECK(within.status == sw::cli::ok);
    CHECK(has(within.out, "the file strings it to 28.00 kN, within every limit\n"));
    auto none = run({"design", example("kettle-creek.ini")});
    CHECK(none.status == sw::cli::failed);
    CHECK(none.err ==
          "spanwright design: the line has no limits to find its stringing tension by\n");
}

TEST_CASE("the sag table as JSON, in SI with the unit in every key") {
    auto r = run({"sag", example("kettle-creek.ini"), "--json", "--us"});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out.starts_with("{\n  \"generator\": \"spanwright "));
    CHECK(has(r.out,
              "  \"kind\": \"sag\",\n  \"line\": \"Kettle Creek tap\",\n"
              "  \"conductor\": \"ACSR Drake\",\n  \"rated_strength_n\": 140100.0,\n"));
    CHECK(
        has(r.out, "  \"stringing_horizontal_n\": 28000.0,\n  \"ruling_span_m\": 313.4432528,\n"));
    CHECK(has(r.out,
              "      \"name\": \"heavy\",\n      \"temperature_c\": -17.77777778,\n"
              "      \"ice_m\": 0.0127,\n"));
    CHECK(has(r.out, "\"sags_m\": [\n"));
}

TEST_CASE("the design as JSON, and whether the file's tension is within it") {
    auto r = run({"design", example("marsh-road.ini"), "--json"});
    CHECK(r.status == sw::cli::ok);
    CHECK(has(r.out,
              "      \"case\": \"strung\",\n      \"final\": true,\n      \"limit\": \"16%\",\n"
              "      \"allowed_n\": 13872.0,\n"));
    CHECK(has(r.out, "      \"governs\": true\n"));
    CHECK_FALSE(has(r.out, "given_stringing_n"));
    std::string kettle =
        "[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n"
        "[weather heavy]\ndistrict = heavy\n[limits]\nheavy = 35%\n";
    auto over = run({"design", cli_test::scratch("over-json.ini", kettle), "--json"});
    CHECK(over.status == sw::cli::findings);
    CHECK(has(over.out, "  \"given_stringing_n\": 28000.0,\n  \"within_limits\": false\n}\n"));
}
