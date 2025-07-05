#include <filesystem>
#include <fstream>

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
        "strung   15.0     0.0        0     15.97  28.00  24.84        28.14   20.1   7.01   7.90\n"
        "heavy   -17.8    12.7      192     36.61  56.62  53.74        56.99   40.7   7.95   "
        "8.37\n"));
    CHECK(has(
        r.out,
        "hot     100.0     0.0        0     15.97  19.83  18.31        20.03   14.3   9.90  10.72\n"
        "new and final, once the conductor has crept or been stretched by its worst load\n"));
    CHECK(has(r.out,
              "span  length m  strung  heavy  cold    hot\n"
              "   1    268.00    5.77   6.12  4.52   7.84\n"));
    CHECK(has(r.out, "   5    352.00    9.96  10.56  7.80  13.53\nfinal sags in m\n"));
}

TEST_CASE("the same table in US units") {
    auto r = run({"sag", example("kettle-creek.ini"), "--us"});
    CHECK(r.out.starts_with("Kettle Creek tap: ACSR Drake strung to 6295 lb at 59.0 F\n"));
    CHECK(has(r.out,
              "heavy     0.0    0.50       4.0       2.508  12730  12082        12812   40.7"
              "   26.07  27.47\n"));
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
          "strung final  16%         13.87         16.71  governs\n\n"
          "the limits allow stringing to 16.71 kN at 15.6 C, set by strung final\n");
    auto sag = run({"sag", example("marsh-road.ini")});
    CHECK(sag.out.starts_with(
        "Marsh Road rebuild: ACSR Hawk strung to 16.71 kN at 15.6 C, the most its limits allow\n"));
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
        run({"design", cli_test::scratch("final.ini", kettle + "[limits]\nheavy final = 38%\n")});
    CHECK(final.status == sw::cli::findings);
    CHECK(has(final.out, "heavy final  38%         53.24"));
    CHECK(has(final.out, "over the limit for heavy final: 54.13 kN against 53.24 kN allowed\n"));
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
    CHECK(has(r.out,
              "  \"stringing_horizontal_n\": 28000.0,\n  \"creep_years\": 10.0,\n"
              "  \"ruling_span_m\": 313.4432528,\n"));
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

TEST_CASE("the stringing chart a crew sags the Kettle Creek tap by") {
    auto r =
        run({"chart", example("kettle-creek.ini"), "--from", "0", "--to", "30", "--step", "10"});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out ==
          "Kettle Creek tap: ACSR Drake, new, bare and in still air\n"
          "ruling span 313.44 m; sags in m for each span\n\n"
          "   C   H kN  ruling m     1     2     3     4     5\n"
          " 0.0  30.38      6.46  4.72  6.11  7.20  5.53  8.14\n"
          "10.0  28.75      6.82  4.99  6.46  7.61  5.84  8.61\n"
          "20.0  27.29      7.19  5.25  6.81  8.02  6.15  9.07\n"
          "30.0  25.99      7.55  5.52  7.15  8.42  6.46  9.52\n");
    auto whole = run({"chart", example("kettle-creek.ini")});
    CHECK(has(whole.out, "\n-20.0  "));
    CHECK(has(whole.out, "\n 50.0  23.78"));
}

TEST_CASE("a final chart in Fahrenheit steps, for a spreadsheet") {
    auto r = run({"chart", example("kettle-creek.ini"), "--us", "--from", "0F", "--to", "100F",
                  "--step", "25F", "--final", "--csv"});
    CHECK(r.out ==
          "temperature F,H lb,ruling ft,span 1 ft,span 2 ft,span 3 ft,span 4 ft,span 5 ft\n"
          "0.0,6622,21.85,15.97,20.69,24.37,18.70,27.56\n"
          "25.0,6131,23.60,17.25,22.35,26.33,20.20,29.77\n"
          "50.0,5717,25.31,18.50,23.97,28.23,21.67,31.93\n"
          "75.0,5366,26.97,19.71,25.54,30.08,23.09,34.02\n"
          "100.0,5065,28.58,20.89,27.06,31.87,24.46,36.05\n");
}

TEST_CASE("a chart asked for wrongly") {
    auto k = example("kettle-creek.ini");
    auto back = run({"chart", k, "--from", "40", "--to", "0"});
    CHECK(back.status == sw::cli::failed);
    CHECK(back.err == "spanwright chart: a chart runs from a colder temperature to a warmer one\n");
    CHECK(run({"chart", k, "--step", "warm"})
              .err.starts_with("spanwright chart: --step: \"warm\" is not a temperature\n"));
    CHECK(run({"chart", k, "--step", "0.01"}).status == sw::cli::failed);
    CHECK(run({"chart", k, "--from", "cold"}).status == sw::cli::usage);
}

TEST_CASE("spans between structures are named by them and show their rise") {
    auto r = run({"sag", example("ridge-crossing.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(has(r.out, "ruling span 287.00 m over 4 spans, 1148.00 m\n"));
    CHECK(has(r.out,
              "span   length m  rise m  strung  heavy  gale    hot\n"
              "10-11    276.00   21.80    6.41   7.12  6.60   8.35\n"
              "11-12    313.00   27.80    8.25   9.17  8.50  10.75\n"
              "12-13    272.00  -11.70    6.21   6.90  6.40   8.09\n"
              "13-14    287.00  -26.40    6.94   7.71  7.14   9.04\n"));
    CHECK(has(run({"design", example("ridge-crossing.ini")}).out,
              "the file strings it to 19.00 kN, within every limit\n"));
}

TEST_CASE("a case given a current is noted under the sag table") {
    auto r = run({"sag", example("marsh-road.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(has(r.out,
              "emergency   89.8     0.0        0      9.57  10.48   9.31        10.55   12.2"
              "   5.65   6.36\n"));
    CHECK(has(r.out, "load\nemergency: 700 A in air at 35.0 C runs the conductor at 89.8 C\n\n"));
}

TEST_CASE("sagging one span of the Ridge Crossing on a warm morning") {
    auto r = run({"sagging", example("ridge-crossing.ini"), "--span", "11-12", "--temperature",
                  "22C", "--below", "3m"});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out ==

          "Ridge Crossing, span 11-12: 313.00 m, rising 27.80 m, the new conductor at 22.0 C\n"
          "horizontal 18.27 kN; sag 7.53 m below the chord at 156.72 m from the near end\n"
          "stopwatch: 3 returns in 14.87 s\n"
          "targets: sight between marks 7.53 m below each attachment\n"
          "angle of sight from 3.00 m below the near attachment: 3.1 deg up, touching the "
          "conductor 99.00 m out\n");
    auto by_number =
        run({"sagging", example("ridge-crossing.ini"), "--span", "2", "--temperature", "22C"});
    CHECK(by_number.out.starts_with("Ridge Crossing, span 11-12: "));
}

TEST_CASE("sagging at the stringing temperature by default, in US units") {
    auto r = run({"sagging", example("kettle-creek.ini"), "--span", "5", "--us", "--returns", "1"});
    CHECK(r.out ==
          "Kettle Creek tap, span 5: 1154.86 ft, level, the new conductor at 59.0 F\n"
          "horizontal 6295 lb; sag 29.00 ft below the chord at 577.43 ft from the near end\n"
          "stopwatch: 1 return in 5.37 s\n"
          "targets: sight between marks 29.00 ft below each attachment\n");
    auto none = run({"sagging", example("kettle-creek.ini"), "--span", "9"});
    CHECK(none.status == sw::cli::usage);
    CHECK(none.err.starts_with("spanwright sagging: no span 9; the spans are 1, 2, 3, 4, 5\n"));
    CHECK(run({"sagging", example("kettle-creek.ini")})
              .err.starts_with(
                  "spanwright sagging: give the --span to sag, by its number or its structures\n"));
    CHECK(run({"sagging", example("kettle-creek.ini"), "--span", "1", "--returns", "50"}).status ==
          sw::cli::usage);
    CHECK(run({"sagging", example("kettle-creek.ini"), "--span", "1", "--below", "40m"}).status ==
          sw::cli::failed);
}

TEST_CASE("the Kettle Creek tap is strung tight enough to want dampers") {
    auto r = run({"vibration", example("kettle-creek.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out ==
          "Kettle Creek tap: ACSR Drake final at 15.0 C, 24.84 kN horizontal\n"
          "H/w 1555.98 m against 1225.00 m for ground open with obstacles: it needs dampers\n"
          "winds of 1 to 7 m/s set it singing at 6.6 to 46.0 Hz, in loops of 1.34 m to 9.39 m\n\n"
          "span  length m  dampers   from clamp m\n"
          "   1    268.00  1 a side          1.17\n"
          "   2    305.00  1 a side          1.17\n"
          "   3    331.00  1 a side          1.17\n"
          "   4    290.00  1 a side          1.17\n"
          "   5    352.00  2 a side          1.17\n");
}

TEST_CASE("a slack line over sheltered ground is safe undamped") {
    auto slack = cli_test::scratch(
        "slack.ini",
        "[line]\nname = Slack\nconductor = Drake\nspans = 300\n[stringing]\ntension = 16 kN\n"
        "[vibration]\nterrain = sheltered\ntemperature = -5 C\n");
    auto r = run({"vibration", slack});
    CHECK(r.status == sw::cli::ok);
    CHECK(has(r.out, "Slack: ACSR Drake final at -5.0 C, "));
    CHECK(has(r.out, " against 1425.00 m for ground built up, hilly or wooded: safe undamped\n"));
    CHECK_FALSE(has(r.out, "dampers"));
}

TEST_CASE("the report is printed, or written with its findings counted") {
    auto r = run({"report", example("ridge-crossing.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out.starts_with("# Ridge Crossing\n"));
    auto path = cli_test::scratch("report.md", "");
    auto w = run({"report", example("kettle-creek.ini"), "--out", path});
    CHECK(w.out == "wrote the report on Kettle Creek tap to " + path + ", 0 findings\n");
    std::string over =
        "[line]\nname = Over\nconductor = Drake\nspans = 300\n[stringing]\n"
        "tension = 40 kN\n[limits]\nstrung = 20%\n";
    auto o = run({"report", cli_test::scratch("over-report.ini", over), "--out", path});
    CHECK(o.status == sw::cli::findings);
    CHECK(has(o.out, ", 1 finding\n"));
}

TEST_CASE("a line of two tension sections is worked a section at a time") {
    std::string text = "[line]\nname = Two\nconductor = Drake\n[stringing]\ntension = 28 kN\n";
    const char* rows[][3] = {{"A", "0", "dead end"},
                             {"B", "300", "suspension"},
                             {"C", "610", "dead end"},
                             {"D", "900", "suspension"},
                             {"E", "1200", "dead end"}};
    for (auto& r : rows) {
        text += std::string("[structure ") + r[0] + "]\nchainage = " + r[1] +
                "\nground = 200\nheight = 18\nhold = " + r[2] + "\n";
    }
    auto path = cli_test::scratch("two-sections.ini", text);
    auto both = run({"sag", path});
    CHECK(both.status == sw::cli::ok);
    CHECK(both.out.starts_with("section 1 of 2: A to C\n\nTwo: ACSR Drake strung to 28.00 kN"));
    CHECK(has(both.out, "\nsection 2 of 2: C to E\n\n"));
    CHECK(has(both.out, "ruling span 305.12 m over 2 spans, 610.00 m\n"));
    // a command that draws up one section, or writes one document, must be told which
    auto chart = run({"chart", path});
    CHECK(chart.status == sw::cli::usage);
    CHECK(
        chart.err.starts_with("spanwright chart: the line has 2 tension sections; give the "
                              "--section to work:\n  1: A to C\n  2: C to E\n"));
    CHECK(run({"sag", path, "--json"}).status == sw::cli::usage);
    auto second = run({"sag", path, "--section", "2"});
    CHECK(second.status == sw::cli::ok);
    CHECK(has(second.out, "ruling span 295.13 m over 2 spans, 590.00 m\n"));
    CHECK(has(second.out, "C-D "));
    CHECK(run({"sag", path, "--section", "3"})
              .err.starts_with("spanwright sag: the line has 2 tension sections\n"));
    CHECK(run({"sag", example("kettle-creek.ini"), "--section", "1"}).status == sw::cli::ok);
}

TEST_CASE("a report on a line of several sections is one document") {
    auto r = run({"report", example("river-crossing.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out.starts_with(
        "# Sable River crossing\n\nThe line has 3 tension sections, each strung and worked on its "
        "own ruling span.\n\n"
        "| section | from and to | spans | ruling span (m) | findings |\n"
        "| --- | --- | ---: | ---: | ---: |\n"
        "| 1 | 20 to 22 | 2 | 280.81 | 0 |\n"
        "| 2 | 22 to 23 | 1 | 614.00 | 0 |\n"
        "| 3 | 23 to 25 | 2 | 279.24 | 0 |\n\n"
        "# Sable River crossing, section 1 of 3: 20 to 22\n"));
    CHECK(has(r.out, "\n# Sable River crossing, section 2 of 3: 22 to 23\n"));
    CHECK(has(r.out, "\n### Findings\n"));
    CHECK_FALSE(has(r.out, "\n## Findings\n"));
    auto path = cli_test::scratch("river-report.md", "");
    auto w = run({"report", example("river-crossing.ini"), "--out", path});
    CHECK(w.out == "wrote the report on Sable River crossing to " + path + ", 0 findings\n");
    auto one = run({"report", example("river-crossing.ini"), "--section", "2"});
    CHECK(one.out.starts_with("# Sable River crossing\n"));
}

TEST_CASE("an ACSS line says where its aluminium goes slack") {
    auto hot =
        cli_test::scratch("acss.ini",
                          "[line]\nname = Uprate\nconductor = ACSS Drake\nspans = 300, 320\n"
                          "[stringing]\ntension = 22 kN\n[weather max]\ntemperature = 200 C\n");
    auto r = run({"sag", hot});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out.starts_with("Uprate: ACSS Drake strung to 22.00 kN at 15.0 C\n"));
    CHECK(has(r.out, "the aluminium goes slack above "));
    CHECK(has(r.out, " final, where the core carries the conductor alone\n"));
    CHECK_FALSE(has(run({"sag", example("kettle-creek.ini")}).out, "goes slack"));
}

TEST_CASE("check lists every finding of every section, and exits 3 on any") {
    auto clean = run({"check", example("river-crossing.ini")});
    CHECK(clean.status == sw::cli::ok);
    CHECK(clean.out.starts_with("Sable River crossing: 0 findings\n"));
    CHECK(has(clean.out, "note: section 2: the conductor is strung past its safe design tension"));
    auto dir = std::filesystem::temp_directory_path() / "spanwright-cli-check";
    std::filesystem::create_directories(dir);
    std::filesystem::copy_file(example("ridge-ground.csv"), dir / "ridge-ground.csv",
                               std::filesystem::copy_options::overwrite_existing);
    std::ifstream in(example("ridge-crossing.ini"), std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    text.replace(text.find("tension = 19 kN"), 15, "tension = 22 kN");
    text.replace(text.find("tension = 9 kN"), 14, "tension = 4 kN");
    std::ofstream(dir / "line.ini", std::ios::binary) << text;
    auto r = run({"check", (dir / "line.ini").string()});
    CHECK(r.status == sw::cli::findings);
    CHECK(
        r.out.starts_with("Ridge Crossing: 6 findings\n"
                          "- the strung final tension, 19.16 kN, is over its limit of 17.93 kN\n"
                          "- the conductor pulls structure 14 up under gale\n"
                          "- the shield wire sags "));
    CHECK(has(r.out, "% of the phase in span 13-14\nnote: "));
    auto json = run({"check", (dir / "line.ini").string(), "--json"});
    CHECK(json.status == sw::cli::findings);
    CHECK(has(json.out,
              "  \"kind\": \"check\",\n  \"line\": \"Ridge Crossing\",\n  \"findings\": [\n"
              "    \"the strung final tension, 19.16 kN, is over its limit of 17.93 kN\",\n"));
    CHECK(has(run({"check", example("kettle-creek.ini"), "--json"}).out, "  \"findings\": [],\n"));
}

TEST_CASE("the stringing chart as JSON, every span named") {
    auto r = run({"chart", example("ridge-crossing.ini"), "--from", "0", "--to", "20", "--step",
                  "10", "--json", "--us"});
    CHECK(r.status == sw::cli::ok);
    CHECK(has(r.out,
              "  \"kind\": \"chart\",\n  \"line\": \"Ridge Crossing\",\n"
              "  \"conductor\": \"ACSR Dove\",\n  \"stage\": \"new\",\n"));
    CHECK(has(r.out, "      \"span\": \"11-12\",\n      \"length_m\": 313.0\n"));
    CHECK(has(r.out, "      \"temperature_c\": 0.0,\n      \"horizontal_n\": "));
    CHECK(has(r.out, "      \"temperature_c\": 20.0,\n"));
    CHECK(has(run({"chart", example("ridge-crossing.ini"), "--json", "--final"}).out,
              "  \"stage\": \"final\",\n"));
    CHECK(run({"chart", example("ridge-crossing.ini"), "--json", "--csv"})
              .err.starts_with("spanwright chart: give --csv or --json, not both\n"));
}

TEST_CASE("the vibration check as JSON") {
    auto r = run({"vibration", example("kettle-creek.ini"), "--json"});
    CHECK(r.status == sw::cli::ok);
    CHECK(has(r.out,
              "  \"kind\": \"vibration\",\n  \"line\": \"Kettle Creek tap\",\n"
              "  \"everyday_c\": 15.0,\n"));
    CHECK(has(r.out, "  \"safe_constant_m\": 1225.0,\n"));
    CHECK(has(r.out, "      \"span\": \"5\",\n      \"dampers_a_side\": 2,\n"));
    CHECK(run({"vibration", example("river-crossing.ini"), "--json"}).status == sw::cli::usage);
}

TEST_CASE("every span of the Ridge Crossing in detail") {
    auto r = run({"spans", example("ridge-crossing.ini"), "--case", "hot"});
    CHECK(r.status == sw::cli::ok);
    CHECK(
        r.out.starts_with("Ridge Crossing: every span under hot, final, at 12.81 kN horizontal\n"));
    CHECK(has(r.out,
              "11-12    313.00   27.80       315.20  10.75  156.81        55.18    12.82   "
              "13.14\n"));
    auto strung = run({"spans", example("ridge-crossing.ini"), "--new"});
    CHECK(strung.out.starts_with("Ridge Crossing: every span under strung, new, at 19.00 kN"));
    auto json = run({"spans", example("ridge-crossing.ini"), "--json"});
    CHECK(has(json.out,
              "  \"kind\": \"spans\",\n  \"line\": \"Ridge Crossing\",\n"
              "  \"case\": \"strung\",\n  \"stage\": \"final\",\n"));
    CHECK(has(json.out, "      \"span\": \"13-14\",\n      \"length_m\": 287.0,\n"));
    auto three = run({"spans", example("river-crossing.ini")});
    CHECK(has(three.out, "section 3 of 3: 23 to 25\n"));
    CHECK(run({"spans", example("ridge-crossing.ini"), "--case", "storm"}).status ==
          sw::cli::failed);
}

TEST_CASE("a sag measured in the field against the design") {
    auto r = run({"measure", example("ridge-crossing.ini"), "--span", "11-12", "--temperature",
                  "22C", "--sag", "7.9m"});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out ==
          "Ridge Crossing, span 11-12 at 22.0 C: new\n"
          "measured sag 7.90 m, horizontal 17.41 kN\n"
          "designed sag 7.53 m, horizontal 18.27 kN\n"
          "as found it is strung to 18.06 kN at 15.0 C, against 19.00 kN designed\n"
          "take up 0.05 m of conductor in the span to bring it to the design\n");
    // the stopwatch reading the sagging command gives reads back as the design
    auto watch = run({"measure", example("ridge-crossing.ini"), "--span", "11-12", "--temperature",
                      "22C", "--seconds", "14.87"});
    CHECK(has(watch.out, "3 returns in 14.87 s is a sag of 7.53 m\n"));
    CHECK(has(watch.out, "it hangs as designed\n"));
    auto tight = run({"measure", example("kettle-creek.ini"), "--span", "3", "--temperature", "60F",
                      "--sag", "27ft", "--us", "--final"});
    CHECK(has(tight.out, "Kettle Creek tap, span 3 at 60.0 F: final\n"));
    CHECK(has(tight.out, "let out 0.27 ft of conductor in the span to bring it to the design\n"));
    CHECK(run({"measure", example("ridge-crossing.ini"), "--sag", "7m"})
              .err.starts_with("spanwright measure: give the --span measured\n"));
    CHECK(run({"measure", example("ridge-crossing.ini"), "--span", "2", "--temperature", "20",
               "--sag", "7m", "--seconds", "14"})
              .err.starts_with("spanwright measure: give the --sag measured, or the --seconds a "
                               "stopwatch took, one of them\n"));
}

TEST_CASE("sagging and a measured sag as JSON") {
    auto s =
        run({"sagging", example("ridge-crossing.ini"), "--span", "2", "--below", "3m", "--json"});
    CHECK(s.status == sw::cli::ok);
    CHECK(has(s.out,
              "  \"kind\": \"sagging\",\n  \"line\": \"Ridge Crossing\",\n  \"span\": \"11-12\",\n"
              "  \"temperature_c\": 15.0,\n  \"horizontal_n\": 19000.0,\n"));
    CHECK(has(s.out, "  \"returns\": 3,\n"));
    CHECK(has(s.out, "  \"below_m\": 3.0,\n"));
    auto m = run({"measure", example("ridge-crossing.ini"), "--span", "2", "--temperature", "22C",
                  "--sag", "7.9m", "--json"});
    CHECK(has(m.out, "  \"kind\": \"measure\",\n"));
    CHECK(has(m.out, "  \"measured_sag_m\": 7.9,\n"));
    CHECK(has(m.out, "  \"strung_designed_n\": 19000.0,\n  \"take_up_m\": 0.048"));
}

TEST_CASE("a measured sag with no temperature gives the conductor's temperature") {
    auto r = run({"measure", example("ridge-crossing.ini"), "--span", "11-12", "--sag", "7.53m"});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out ==
          "Ridge Crossing, span 11-12: new\n"
          "a sag of 7.53 m is a horizontal tension of 18.27 kN\n"
          "the designed conductor hangs so at 22.1 C\n");
    auto hot =
        run({"measure", example("kettle-creek.ini"), "--span", "3", "--sag", "11.5m", "--final"});
    CHECK(has(hot.out, "the designed conductor hangs so at 86.5 C\n"));
    auto json = run({"measure", example("kettle-creek.ini"), "--span", "3", "--sag", "11.5m",
                     "--final", "--json"});
    CHECK(has(json.out, "  \"stage\": \"final\",\n  \"measured_sag_m\": 11.5,\n"));
    CHECK(has(json.out, "  \"conductor_temperature_c\": 86."));
    auto deep = run({"measure", example("kettle-creek.ini"), "--span", "3", "--sag", "40m"});
    CHECK(deep.status == sw::cli::failed);
    CHECK(deep.err ==
          "spanwright measure: the designed conductor hangs at that sag at no "
          "temperature from -60 C to 300 C\n");
}

TEST_CASE("lines compared side by side") {
    auto r = run({"compare", example("kettle-creek.ini"), example("marsh-road.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(
        r.out.starts_with("                    Kettle Creek tap  Marsh Road rebuild\n"
                          "conductor           ACSR Drake        ACSR Hawk\n"
                          "ruling span m       313.44            222.43\n"
                          "strung to kN        28.00             16.71\n"
                          "strung, of RTS      20.1%             19.3%\n"));
    CHECK(has(r.out, "findings            0                 0\n"));
    // the first file's units are the table's
    auto us = run({"compare", example("coulee-tap.ini"), example("kettle-creek.ini")});
    CHECK(has(us.out, "ruling span ft      596.02       1028.36\n"));
    CHECK(run({"compare", example("kettle-creek.ini")}).status == sw::cli::usage);
    auto river = run({"compare", example("kettle-creek.ini"), example("river-crossing.ini")});
    CHECK(river.status == sw::cli::usage);
    CHECK(has(river.err, "river-crossing.ini has 3 tension sections; compare lines of one\n"));
}

TEST_CASE("a line crept for longer than ten years says so") {
    auto old = cli_test::scratch("forty.ini",
                                 "[line]\nname = Old\nconductor = Drake\nspans = 300, 320\n"
                                 "[stringing]\ntension = 28 kN\ncreep years = 40\n");
    auto r = run({"sag", old});
    CHECK(has(r.out, "final is after 40 years of creep, 562 millionths against 450 in ten\n"));
    CHECK(has(run({"sag", old, "--json"}).out, "  \"creep_years\": 40.0,\n"));
    CHECK(has(run({"report", old}).out, ". Final is after 40 years of creep.\n"));
    CHECK_FALSE(has(run({"sag", example("kettle-creek.ini")}).out, "years of creep"));
}

TEST_CASE("a stopwatch chart gives each span's return time by temperature") {
    auto r = run({"chart", example("ridge-crossing.ini"), "--from", "0", "--to", "30", "--step",
                  "10", "--stopwatch", "3"});
    CHECK(r.status == sw::cli::ok);
    CHECK(has(r.out,
              "ruling span 287.00 m; seconds for 3 returns of a wave in each span\n\n"
              "   C   H kN  ruling m  10-11  11-12  12-13  13-14\n"
              " 0.0  20.78      5.54  12.29  13.95  12.10  12.79\n"));
    // the 22 C sagging of span 11-12 times 14.87 s, between the 20 C and 30 C rows here
    CHECK(has(r.out, "20.0  18.48      6.23  13.04  14.79  12.83  13.56\n"));
    auto csv = run({"chart", example("ridge-crossing.ini"), "--stopwatch", "1", "--csv"});
    CHECK(csv.out.starts_with(
        "temperature C,H kN,ruling m,span 10-11 s,span 11-12 s,span 12-13 s,span 13-14 s\n"));
    auto json = run({"chart", example("ridge-crossing.ini"), "--stopwatch", "2", "--json"});
    CHECK(has(json.out, "      \"stopwatch_s\": [\n"));
    CHECK(has(run({"help", "chart"}).out, "--stopwatch gives, for each span,"));
    auto one = run({"chart", example("ridge-crossing.ini"), "--span", "11-12", "--from", "20",
                    "--to", "30", "--step", "5", "--stopwatch", "3"});
    CHECK(has(one.out,
              "   C   H kN  ruling m  11-12\n20.0  18.48      6.23  14.79\n"
              "25.0  17.98      6.41  14.99\n"));
    CHECK_FALSE(has(run({"chart", example("ridge-crossing.ini"), "--json"}).out, "stopwatch_s"));
}

TEST_CASE("every span hung bare at a temperature of the caller's") {
    auto r = run({"spans", example("ridge-crossing.ini"), "--temperature", "40C"});
    CHECK(r.status == sw::cli::ok);
    CHECK(
        r.out.starts_with("Ridge Crossing: every span under bare at 40.0 C, final, at 14.86 kN "
                          "horizontal\n"));
    // at the stringing temperature, new, it is the strung state
    auto strung = run({"spans", example("ridge-crossing.ini"), "--temperature", "15C", "--new"});
    CHECK(has(strung.out, "at 19.00 kN horizontal\n"));
    auto csv = run({"spans", example("ridge-crossing.ini"), "--temperature", "40C", "--csv"});
    CHECK(
        csv.out.starts_with("span,length m,rise m,conductor m,sag m,at m,low point m,near kN,far "
                            "kN\n10-11,276.00,21.80,277.35,7.19,138.19,33.30,14.87,15.11\n"));
    CHECK(run({"spans", example("ridge-crossing.ini"), "--csv", "--json"}).status ==
          sw::cli::usage);
    CHECK(run({"spans", example("ridge-crossing.ini"), "--temperature", "40C", "--case", "hot"})
              .err.starts_with("spanwright spans: give the --case or a --temperature, not both\n"));
}
