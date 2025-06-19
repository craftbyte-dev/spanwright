#include <catch2/catch_test_macros.hpp>

#include "cli_support.hpp"

using cli_test::example;
using cli_test::has;
using cli_test::run;

TEST_CASE("the Ridge Crossing keeps its clearance over the ridge, narrowly") {
    auto r = run({"clearance", example("ridge-crossing.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out ==

          "Ridge Crossing: the lowest the conductor comes to the ground in each span, final\n"
          "it must keep 6.10 m clear\n"
          "\n"
          "span   case     at m  conductor m  ground m  clearance m\n"
          "10-11  hot    150.00       233.36    224.90         8.46\n"
          "11-12  hot    479.72       259.91    253.46         6.45\n"
          "12-13  hot    730.24       265.25    255.04        10.21\n"
          "13-14  hot   1029.34       243.46    235.35         8.11\n"
          "\n"
          "the least is 6.45 m in span 11-12 under hot, 0.35 m more than needed\n"
          "\n"
          "object             case   blown out m  conductor m  distance m  needed m\n"
          "Hollow Brook barn  heavy         2.34       243.19        6.40      3.00\n"
          "\n"
          "crossing        case     at m  conductor m  surface m  clearance m  needed m\n"
          "county road 14  hot    102.00       230.08     220.45         9.64      7.00\n"
          "Hollow Brook    hot   1016.00       244.47     237.60         6.87      6.50\n");
    auto us = run({"clearance", example("ridge-crossing.ini"), "--us"});
    CHECK(has(us.out, "the least is 21.16 ft in span 11-12 under hot, 1.15 ft more than needed\n"));
}

TEST_CASE("a clearance short of what is needed is marked and exits 3") {
    auto dir = std::filesystem::temp_directory_path() / "spanwright-cli-clearance";
    std::filesystem::create_directories(dir);
    std::filesystem::copy_file(example("ridge-ground.csv"), dir / "ridge-ground.csv",
                               std::filesystem::copy_options::overwrite_existing);
    std::ifstream in(example("ridge-crossing.ini"), std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    text.replace(text.find("ground = 6.1 m"), 14, "ground = 7.5 m");
    std::ofstream(dir / "line.ini", std::ios::binary) << text;
    auto r = run({"clearance", (dir / "line.ini").string()});
    CHECK(r.status == sw::cli::findings);
    CHECK(has(r.out, "11-12  hot    479.72       259.91    253.46         6.45  short\n"));
    CHECK(has(r.out, "the least is 6.45 m in span 11-12 under hot, 1.05 m less than needed\n"));
    auto json = run({"clearance", (dir / "line.ini").string(), "--json"});
    CHECK(json.status == sw::cli::findings);
    CHECK(has(json.out,
              "  \"kind\": \"clearance\",\n  \"line\": \"Ridge Crossing\",\n"
              "  \"needed_m\": 7.5,\n"));
    CHECK(has(json.out,
              "      \"span\": \"11-12\",\n      \"case\": \"hot\",\n"
              // the search settles to a millionth of a metre, so the last digits are the
              // compiler's
              "      \"chainage_m\": 479.718"));
    CHECK(has(json.out, "      \"enough\": false\n"));
    CHECK(has(json.out, "      \"crossing\": \"Hollow Brook\",\n"));
    CHECK(has(json.out, "      \"surface_m\": 237.6,\n"));
}

TEST_CASE("a crossing short of its clearance exits 3 even when the ground is clear") {
    auto dir = std::filesystem::temp_directory_path() / "spanwright-cli-crossing";
    std::filesystem::create_directories(dir);
    std::filesystem::copy_file(example("ridge-ground.csv"), dir / "ridge-ground.csv",
                               std::filesystem::copy_options::overwrite_existing);
    std::ifstream in(example("ridge-crossing.ini"), std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    text.replace(text.find("clearance = 6.5 m"), 17, "clearance = 7.5 m");
    std::ofstream(dir / "line.ini", std::ios::binary) << text;
    auto r = run({"clearance", (dir / "line.ini").string()});
    CHECK(r.status == sw::cli::findings);
    CHECK(has(r.out, "0.35 m more than needed\n"));
    CHECK(has(
        r.out,
        "Hollow Brook    hot   1016.00       244.47     237.60         6.87      7.50  short\n"));
}

TEST_CASE("a line with no requirement only reports, and one with no ground cannot") {
    auto none = run({"clearance", example("kettle-creek.ini")});
    CHECK(none.status == sw::cli::failed);
    CHECK(none.err ==
          "spanwright clearance: a clearance needs the line's structures and its ground profile\n");
}

TEST_CASE("the profile is drawn to a file, or printed") {
    auto path = (std::filesystem::temp_directory_path() / "spanwright-cli-profile.svg").string();
    auto r = run({"profile", example("ridge-crossing.ini"), "--cases", "Hot,heavy", "--out", path});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out == "drew Ridge Crossing to " + path + "\n");
    std::ifstream in(path, std::ios::binary);
    std::string svg((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(svg.starts_with("<svg "));
    CHECK(has(svg, ">heavy</text>"));
    auto printed = run({"profile", example("ridge-crossing.ini"), "--exaggeration", "8"});
    CHECK(printed.out.starts_with("<svg "));
    CHECK(has(printed.out, ">heights 8 times lengths</text>"));
    auto nowhere = run({"profile", example("ridge-crossing.ini"), "--out", "/no/such/dir/x.svg"});
    CHECK(nowhere.status == sw::cli::failed);
    CHECK(nowhere.err == "spanwright profile: /no/such/dir/x.svg: cannot write the file\n");
}

TEST_CASE("the wind and weight spans of the Ridge Crossing") {
    auto r = run({"structures", example("ridge-crossing.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out ==

          "Ridge Crossing: the wind span and each case's weight span at every structure, final\n"
          "\n"
          "structure  hold           at m  wind span m  strung   heavy    gale     hot\n"
          "       10  dead end       0.00       138.00   20.50   32.26   23.88   47.82\n"
          "       11  suspension   276.00       294.50  281.22  282.78  281.66  284.90\n"
          "       12  suspension   589.00       292.50  490.98  471.54  485.39  445.97\n"
          "       13  suspension   861.00       279.50  353.91  346.75  351.85  337.36\n"
          "       14  dead end    1148.00       143.50    6.73   20.42   10.66   38.53\n"
          "\n"
          "the conductor hangs from every structure in every case\n");
}

TEST_CASE("a structure the cold conductor pulls up is named and exits 3") {
    std::string text =
        "[line]\nname = Hollow\nconductor = Drake\n[stringing]\ntension = 28 kN\n"
        "[weather cold]\ntemperature = -30 C\n"
        "[structure A]\nchainage = 0\nground = 200\nheight = 20\nhold = dead end\n"
        "[structure B]\nchainage = 300\nground = 200\nheight = 20\n"
        "[structure C]\nchainage = 600\nground = 160\nheight = 20\n"
        "[structure D]\nchainage = 900\nground = 200\nheight = 20\nhold = dead end\n";
    auto r = run({"structures", cli_test::scratch("hollow.ini", text)});
    CHECK(r.status == sw::cli::findings);
    CHECK(has(r.out, "uplift: the conductor pulls up C under strung, C under cold\n"));
    auto spans = run({"structures", example("kettle-creek.ini")});
    CHECK(spans.status == sw::cli::failed);
    CHECK(spans.err == "spanwright structures: the line gives its spans but no structures\n");
}

TEST_CASE("how far the Ridge Crossing's insulators swing, the turn on the ridge the most") {
    auto r = run({"swing", example("ridge-crossing.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out ==

          "Ridge Crossing: how far each suspension insulator swings, in degrees, final\n"
          "it may swing 50.0 deg\n"
          "\n"
          "structure  turn deg  strung  heavy  gale   hot\n"
          "       11       0.0     0.0   21.5  30.8   0.0\n"
          "       12       6.0    17.1   31.1  35.1  14.5\n"
          "       13       0.0     0.0   17.0  24.6   0.0\n"
          "\n"
          "the most is 35.1 deg, at 12 under gale\n");
}

TEST_CASE("an insulator past its swing limit is named and exits 3") {
    auto dir = std::filesystem::temp_directory_path() / "spanwright-cli-swing";
    std::filesystem::create_directories(dir);
    std::filesystem::copy_file(example("ridge-ground.csv"), dir / "ridge-ground.csv",
                               std::filesystem::copy_options::overwrite_existing);
    std::ifstream in(example("ridge-crossing.ini"), std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    text.replace(text.find("swing = 50 deg"), 14, "swing = 30 deg");
    std::ofstream(dir / "line.ini", std::ios::binary) << text;
    auto r = run({"swing", (dir / "line.ini").string()});
    CHECK(r.status == sw::cli::findings);
    CHECK(has(r.out, "past the limit: 11 under gale, 12 under heavy, 12 under gale\n"));
    CHECK(run({"swing", example("kettle-creek.ini")}).status == sw::cli::failed);
    auto ends = cli_test::scratch(
        "ends.ini",
        "[line]\nconductor = Drake\n[stringing]\ntension = 28 kN\n"
        "[structure A]\nchainage = 0\nground = 200\nheight = 20\nhold = dead end\n"
        "[structure B]\nchainage = 300\nground = 200\nheight = 20\nhold = dead end\n");
    auto none = run({"swing", ends});
    CHECK(none.status == sw::cli::ok);
    CHECK(none.out == "line: no suspension structures to swing between A and B\n");
}

TEST_CASE("the Ridge Crossing's clipping offsets") {
    auto r = run({"clipping", example("ridge-crossing.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out ==

          "Ridge Crossing: sagged in blocks at 15.0 C, then clipped in at 19.00 kN\n"
          "\n"
          "span   in blocks kN\n"
          "10-11         18.80\n"
          "11-12         19.05\n"
          "12-13         19.22\n"
          "13-14         18.93\n"
          "\n"
          "structure  offset mm  toward\n"
          "       11        9.0      10\n"
          "       12        6.0      11\n"
          "       13        3.4      14\n"
          "\n"
          "move the clamp along the conductor from its mark toward the structure named, by the "
          "offset\n");
    auto us = run({"clipping", example("ridge-crossing.ini"), "--us", "--temperature", "80F"});
    CHECK(has(us.out, "then clipped in at 4007 lb\n"));
    CHECK(has(us.out, "       11       0.41      10\n"));
    CHECK(run({"clipping", example("kettle-creek.ini")}).status == sw::cli::failed);
}

TEST_CASE("pulling the Ridge Crossing's conductor over the ridge") {
    auto r = run({"pull", example("ridge-crossing.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out ==

          "Ridge Crossing: ACSR Dove pulled from 10 to 14, each block taking 1.5%\n"
          "\n"
          "the tensioner at 10 holds 19.00 kN\n"
          "\n"
          "block  in kN  out kN\n"
          "   11  19.24   19.53\n"
          "   12  19.84   20.14\n"
          "   13  20.01   20.31\n"
          "\n"
          "the puller at 14 pulls 20.02 kN; the most anywhere is 20.31 kN, 20.4% of the rated "
          "strength\n");
    auto back = run({"pull", example("ridge-crossing.ini"), "--back", "--tension", "12kN",
                     "--friction", "2%", "--us"});
    CHECK(has(back.out, "pulled from 14 to 10, each block taking 2.0%\n"));
    CHECK(has(back.out, "the puller at 10 pulls 2838 lb; the most anywhere is 2906 lb, 13.0% of"));
    CHECK(run({"pull", example("ridge-crossing.ini"), "--friction", "0.02"}).out.find("2.0%") !=
          std::string::npos);
    CHECK(run({"pull", example("ridge-crossing.ini"), "--friction", "lots"})
              .err.starts_with("spanwright pull: --friction is a share of the tension, as 1.5%\n"));
    CHECK(run({"pull", example("ridge-crossing.ini"), "--back", "--tension", "50N"}).status ==
          sw::cli::failed);
    CHECK(run({"pull", example("kettle-creek.ini")}).status == sw::cli::failed);
}

TEST_CASE("the reels a Ridge Crossing phase takes") {
    auto r = run({"reels", example("ridge-crossing.ini"), "--reel", "500m"});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out ==

          "Ridge Crossing: 1212.93 m of ACSR Dove for each phase, 30.00 m tails included, on reels "
          "of 500.00 m\n"
          "\n"
          "reel  used m  left m  spliced in  along it m\n"
          "   1  500.00    0.00  11-12           192.46\n"
          "   2  379.37  120.63  12-13           257.00\n"
          "   3  333.56  166.44\n"
          "\n"
          "3 reels and 2 splices a phase; 287.07 m left on the reels\n");
    auto one = run({"reels", example("ridge-crossing.ini"), "--reel", "5000ft", "--us"});
    CHECK(has(one.out, "1 reel and 0 splices a phase; 1020.58 ft left on the reels\n"));
    CHECK(run({"reels", example("ridge-crossing.ini")})
              .err.starts_with("spanwright reels: give the length of conductor on a --reel\n"));
    auto short_reel = run({"reels", example("ridge-crossing.ini"), "--reel", "300m"});
    CHECK(short_reel.status == sw::cli::failed);
    CHECK(short_reel.err ==
          "spanwright reels: a reel of 300 m cannot reach the next place a splice may go\n");
}

TEST_CASE("ice shed from alternate spans of the Ridge Crossing") {
    auto r =
        run({"unbalanced", example("ridge-crossing.ini"), "--case", "Heavy", "--shed", "10-11,3"});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out ==

          "Ridge Crossing: the heavy ice, still on some spans and shed from others, final at -17.8 "
          "C\n"
          "\n"
          "span   ice    H kN  all iced  sag m  all iced  greatest kN\n"
          "10-11  shed  28.87     34.67   3.71      6.65        29.12\n"
          "11-12  on    29.97     34.74   9.89      8.55        30.66\n"
          "12-13  shed  29.71     34.66   3.49      6.45        29.84\n"
          "13-14  on    30.52     34.66   8.17      7.20        31.17\n"
          "\n"
          "structure  swings mm  toward\n"
          "       11      224.4      12\n"
          "       12       45.0      11\n"
          "       13      187.4      14\n"
          "\n"
          "the insulators swing along the line from where the evenly iced line holds them\n");
    CHECK(run({"unbalanced", example("ridge-crossing.ini"), "--case", "heavy"})
              .err.starts_with("spanwright unbalanced: give the --case whose ice is on the line "
                               "and the spans it has --shed from\n"));
    CHECK(run({"unbalanced", example("ridge-crossing.ini"), "--case", "storm", "--shed", "1"})
              .status == sw::cli::failed);
    CHECK(run({"unbalanced", example("ridge-crossing.ini"), "--case", "heavy", "--shed", "9"})
              .status == sw::cli::usage);
}

TEST_CASE("the structures and their swings as JSON") {
    auto r = run({"structures", example("ridge-crossing.ini"), "--json"});
    CHECK(r.status == sw::cli::ok);
    CHECK(has(r.out, "  \"kind\": \"structures\",\n  \"line\": \"Ridge Crossing\",\n"));
    CHECK(has(r.out,
              "      \"name\": \"12\",\n      \"hold\": \"suspension\",\n"
              "      \"chainage_m\": 589.0,\n"));
    CHECK(has(r.out, "          \"uplift\": false,\n          \"swing_rad\": "));
    auto dead = r.out.find("\"hold\": \"dead end\"");
    REQUIRE(dead != std::string::npos);
    auto swing = run({"swing", example("ridge-crossing.ini"), "--json"});
    CHECK(swing.status == sw::cli::ok);
    CHECK(has(swing.out, "  \"kind\": \"swing\",\n"));
    CHECK(has(swing.out, "  \"limit_rad\": 0.872664626,\n"));
}

TEST_CASE("the Sable River crossing clears the river from towers on its banks") {
    auto r = run({"clearance", example("river-crossing.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out.starts_with("section 1 of 3: 20 to 22\n\n"));
    CHECK(has(r.out, "\nsection 2 of 3: 22 to 23\n\n"));
    CHECK(has(r.out, "Sable River  hot   871.59       197.64     184.50        13.14     12.00\n"));
    CHECK(has(r.out, "\nsection 3 of 3: 23 to 25\n\n"));
    auto river = run({"sag", example("river-crossing.ini"), "--section", "2"});
    CHECK(has(river.out, "ruling span 614.00 m over 1 span, 614.00 m\n"));
    auto swing = run({"swing", example("river-crossing.ini")});
    CHECK(swing.status == sw::cli::ok);
    CHECK(has(swing.out,
              "\nsection 2 of 3: 22 to 23\n\nSable River crossing: no suspension "
              "structures to swing between 22 and 23\n"));
    CHECK(has(swing.out, "       24       4.0    25.7   44.1  49.1  17.9\n"));
}

TEST_CASE("the river crossing is drawn whole, or a section of it") {
    auto whole = run({"profile", example("river-crossing.ini")});
    CHECK(whole.status == sw::cli::ok);
    CHECK(whole.out.starts_with("<svg "));
    auto river = run({"profile", example("river-crossing.ini"), "--section", "2"});
    CHECK(river.status == sw::cli::ok);
    CHECK(river.out.size() < whole.out.size());
    CHECK(run({"profile", example("river-crossing.ini"), "--section", "4"})
              .err.starts_with("spanwright profile: the line has 3 tension sections\n"));
}

TEST_CASE("the Ridge Crossing's shield wire against its phase") {
    auto r = run({"shield", example("ridge-crossing.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(
        r.out ==

        "Ridge Crossing: steel 3/8 EHS shield wire 3.00 m above the ACSR Dove, strung to 9.00 kN\n"
        "final sags at 15.0 C, the shield's to be at most 80% of the phase's\n"
        "\n"
        "span   phase sag m  shield sag m  ratio  midspan gap m  in\n"
        "10-11         6.41          4.41  69%             3.33  heavy\n"
        "11-12         8.25          5.68  69%             3.43  heavy\n"
        "12-13         6.21          4.28  69%             3.32  heavy\n"
        "13-14         6.94          4.78  69%             3.36  heavy\n"
        "\n"
        "the shield wire stays above the phase and sags less in every span\n");
    auto none = run({"shield", example("kettle-creek.ini")});
    CHECK(none.status == sw::cli::failed);
    CHECK(none.err == "spanwright shield: the line has no [shield] wire\n");
}

TEST_CASE("the Coulee tap, surveyed in feet, clears its coulee") {
    auto r = run({"clearance", example("coulee-tap.ini"), "--us"});
    CHECK(r.status == sw::cli::ok);
    CHECK(has(r.out, "the least is 19.64 ft in span 1-2 under hot, 1.14 ft more than needed\n"));
    CHECK(has(r.out,
              "township road 212  hot   1345.00       2194.03     2154.00         40.03      "
              "20.50\n"));
    CHECK(run({"check", example("coulee-tap.ini")}).status == sw::cli::ok);
}

TEST_CASE("a line file that prefers US units is shown in them unless told otherwise") {
    auto plain = run({"clearance", example("coulee-tap.ini")});
    CHECK(has(plain.out, "it must keep 18.50 ft clear\n"));
    auto si = run({"clearance", example("coulee-tap.ini"), "--si"});
    CHECK(has(si.out, "it must keep 5.64 m clear\n"));
    CHECK(run({"clearance", example("coulee-tap.ini"), "--si", "--us"})
              .err.starts_with("spanwright clearance: give --us or --si, not both\n"));
    CHECK(has(run({"rating", example("coulee-tap.ini")}).out, " F, wind "));
    CHECK(has(run({"profile", example("coulee-tap.ini")}).out, "<svg "));
}

TEST_CASE("the factored loads on the Ridge Crossing's structures") {
    auto r = run({"loads", example("ridge-crossing.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(r.out.starts_with(
        "Ridge Crossing: factored loads from one conductor under heavy, final\n"
        "factors 1.50 on the weight, 2.50 on the wind and 1.65 on the tension\n"));
    CHECK(has(r.out, "       12  suspension        17.37          13.87             0.00\n"));
    CHECK(has(r.out, "       14  dead end           1.04           3.36            67.04\n"));
    auto json = run({"loads", example("ridge-crossing.ini"), "--case", "gale", "--json"});
    CHECK(has(json.out,
              "  \"kind\": \"loads\",\n  \"line\": \"Ridge Crossing\",\n"
              "  \"case\": \"gale\",\n  \"vertical_factor\": 1.5,\n"));
    std::string light =
        "[line]\nconductor = Drake\n[stringing]\ntension = 20 kN\n"
        "[loads]\nvertical = 1.1\nwind = 1.2\ntension = 1.3\n"
        "[structure A]\nchainage = 0\nground = 0\nheight = 15\nhold = dead end\n"
        "[structure B]\nchainage = 300\nground = 0\nheight = 15\nhold = dead end\n";
    auto own = run({"loads", cli_test::scratch("factors.ini", light)});
    CHECK(has(own.out, "factors 1.10 on the weight, 1.20 on the wind and 1.30 on the tension\n"));
    CHECK(run({"loads", example("kettle-creek.ini")}).status == sw::cli::failed);
}

TEST_CASE("clipping, pulling, reels and unbalanced ice as JSON") {
    auto ridge = example("ridge-crossing.ini");
    auto clip = run({"clipping", ridge, "--json"});
    CHECK(clip.status == sw::cli::ok);
    CHECK(has(clip.out,
              "  \"kind\": \"clipping\",\n  \"line\": \"Ridge Crossing\",\n"
              "  \"temperature_c\": 15.0,\n  \"clipped_n\": 19000.0,\n"));
    CHECK(has(clip.out, "      \"structure\": \"11\",\n      \"offset_m\": 0.00"));
    auto pull = run({"pull", ridge, "--back", "--json"});
    CHECK(has(pull.out,
              "  \"direction\": \"back\",\n  \"friction\": 0.015,\n"
              "  \"tensioner_n\": 19000.0,\n"));
    auto reels = run({"reels", ridge, "--reel", "500m", "--json"});
    CHECK(has(reels.out, "  \"reel_m\": 500.0,\n"));
    CHECK(has(reels.out, "      \"spliced_in\": \"11-12\",\n"));
    auto ice = run({"unbalanced", ridge, "--case", "heavy", "--shed", "1", "--json"});
    CHECK(has(ice.out, "      \"span\": \"10-11\",\n      \"iced\": false,\n"));
    CHECK(has(ice.out, "      \"span\": \"11-12\",\n      \"iced\": true,\n"));
    CHECK(has(ice.out, "  \"insulators\": [\n"));
}

TEST_CASE("the structures as CSV for a spreadsheet") {
    auto r = run({"structures", example("ridge-crossing.ini"), "--csv"});
    CHECK(r.status == sw::cli::ok);
    CHECK(
        r.out.starts_with("structure,hold,chainage m,wind span m,strung weight span m,heavy weight "
                          "span m,gale weight span m,hot weight span m\n"
                          "10,dead end,0.00,138.00,20.50,32.26,23.88,47.82\n"));
    CHECK(run({"structures", example("ridge-crossing.ini"), "--csv", "--json"})
              .err.starts_with("spanwright structures: give --csv or --json, not both\n"));
    CHECK(run({"structures", example("river-crossing.ini"), "--csv"}).status == sw::cli::usage);
}

TEST_CASE("the sag template is drawn for the deepest case unless one is named") {
    auto r = run({"template", example("ridge-crossing.ini")});
    CHECK(r.status == sw::cli::ok);
    CHECK(has(r.out, ">ACSR Dove, hot final, "));
    auto path = cli_test::scratch("template.svg", "");
    auto heavy = run({"template", example("ridge-crossing.ini"), "--case", "heavy", "--scale",
                      "1:2500", "--out", path});
    CHECK(heavy.out == "drew the heavy template for Ridge Crossing to " + path + "\n");
    CHECK(run({"template", example("ridge-crossing.ini"), "--scale", "big"})
              .err.starts_with("spanwright template: --scale is written 1:2000\n"));
}
