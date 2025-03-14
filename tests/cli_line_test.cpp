#include <catch2/catch_test_macros.hpp>

#include "cli_support.hpp"

using cli_test::example;
using cli_test::has;
using cli_test::run;

TEST_CASE("the sags and tensions of the Kettle Creek tap") {
    auto r = run({"sag", example("kettle-creek.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(
        r.out.starts_with("Kettle Creek tap: ACSR Drake strung to 28.00 kN at 15.0 C\n"
                          "ruling span 313.44 m over 5 spans, 1546.00 m\n\n"
                          "case        C  ice mm  wind Pa  load N/m   H kN  greatest kN  RTS %"
                          "  sag m\n"
                          "strung   15.0     0.0        0     15.97  28.00        28.14   20.1"
                          "   7.01\n"
                          "heavy   -17.8    12.7      192     36.61  58.72        59.07   42.2"
                          "   7.66\n"));
    CHECK(
        has(r.out, "hot     100.0     0.0        0     15.97  19.66        19.86   14.2   9.98\n"));
    CHECK(has(r.out,
              "span  length m  strung  heavy  cold    hot\n"
              "   1    268.00    5.12   5.60  3.84   7.30\n"));
    CHECK(has(r.out, "   5    352.00    8.84   9.67  6.62  12.60\nsags in m\n"));
}

TEST_CASE("the same table in US units") {
    auto r = run({"sag", example("kettle-creek.ini"), "--us"});
    CHECK(r.out.starts_with("Kettle Creek tap: ACSR Drake strung to 6295 lb at 59.0 F\n"));
    CHECK(has(r.out,
              "heavy     0.0    0.50       4.0       2.508  13201        13280   42.2   25.14\n"));
    CHECK(has(r.out, "sags in ft\n"));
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
          "case    limit  allowed kN  strung to kN\n"
          "heavy   50%         43.35         20.87\n"
          "cold    33.3%       28.87         18.30\n"
          "strung  20%         17.34         17.30  governs\n\n"
          "the limits allow stringing to 17.30 kN at 15.6 C, set by strung\n");
    auto sag = run({"sag", example("marsh-road.ini")});
    CHECK(sag.out.starts_with(
        "Marsh Road rebuild: ACSR Hawk strung to 17.30 kN at 15.6 C, the most its limits allow\n"));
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
              "the file strings it to 28.00 kN, over the limit for heavy: 59.07 kN against "
              "56.04 kN allowed; cold: 37.47 kN against 35.02 kN allowed\n"));
    auto within =
        run({"design", cli_test::scratch("within.ini", kettle + "[limits]\nheavy = 60%\n")});
    CHECK(within.status == sw::cli::ok);
    CHECK(has(within.out, "the file strings it to 28.00 kN, within every limit\n"));
    auto none = run({"design", example("kettle-creek.ini")});
    CHECK(none.status == sw::cli::failed);
    CHECK(none.err ==
          "spanwright design: the line has no limits to find its stringing tension by\n");
}
