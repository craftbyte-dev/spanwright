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
