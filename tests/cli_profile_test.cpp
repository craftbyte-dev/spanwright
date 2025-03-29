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
          "it must keep 6.10 m clear\n\n"
          "span   case     at m  conductor m  ground m  clearance m\n"
          "10-11  hot    150.00       233.61    224.90         8.71\n"
          "11-12  hot    480.00       259.86    253.50         6.36\n"
          "12-13  hot    727.82       265.30    255.13        10.16\n"
          "13-14  hot   1030.12       243.66    235.29         8.37\n\n"
          "the least is 6.36 m in span 11-12 under hot, 0.26 m more than needed\n\n"
          "crossing        case     at m  conductor m  surface m  clearance m  needed m\n"
          "county road 14  hot    102.00       230.32     220.45         9.87      7.00\n"
          "Hollow Brook    hot   1016.00       244.74     237.60         7.14      6.50\n");
    auto us = run({"clearance", example("ridge-crossing.ini"), "--us"});
    CHECK(has(us.out, "the least is 20.85 ft in span 11-12 under hot, 0.84 ft more than needed\n"));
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
    CHECK(has(r.out, "11-12  hot    480.00       259.86    253.50         6.36  short\n"));
    CHECK(has(r.out, "the least is 6.36 m in span 11-12 under hot, 1.14 m less than needed\n"));
    auto json = run({"clearance", (dir / "line.ini").string(), "--json"});
    CHECK(json.status == sw::cli::findings);
    CHECK(has(json.out,
              "  \"kind\": \"clearance\",\n  \"line\": \"Ridge Crossing\",\n"
              "  \"needed_m\": 7.5,\n"));
    CHECK(has(json.out,
              "      \"span\": \"11-12\",\n      \"case\": \"hot\",\n"
              "      \"chainage_m\": 480.0,\n"));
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
    CHECK(has(r.out, "0.26 m more than needed\n"));
    CHECK(has(
        r.out,
        "Hollow Brook    hot   1016.00       244.74     237.60         7.14      7.50  short\n"));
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
