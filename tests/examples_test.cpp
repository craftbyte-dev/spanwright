#include <filesystem>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "cli_support.hpp"
#include "spanwright/line.hpp"

using cli_test::run;

TEST_CASE("every example line goes through every command that reads a line") {
    int lines = 0;
    for (const auto& entry : std::filesystem::directory_iterator(SPANWRIGHT_EXAMPLES)) {
        if (entry.path().extension() != ".ini") {
            continue;
        }
        ++lines;
        std::string path = entry.path().string();
        sw::Line l = sw::read_line(path);
        for (const char* cmd : {"sag", "chart"}) {
            INFO(path << " " << cmd);
            auto r = run({cmd, path});
            CHECK(r.status == sw::cli::ok);
            CHECK(r.err.empty());
            CHECK(run({cmd, path, "--us"}).status == sw::cli::ok);
        }
        INFO(path);
        CHECK(run({"sag", path, "--json"}).status == sw::cli::ok);
        CHECK(run({"chart", path, "--csv"}).status == sw::cli::ok);
        if (!l.limits.empty()) {
            CHECK(run({"design", path}).status == sw::cli::ok);
        }
        if (!l.ground.empty()) {
            CHECK(run({"clearance", path}).status == sw::cli::ok);
            CHECK(run({"profile", path}).status == sw::cli::ok);
        }
        CHECK(run({"report", path}).status == sw::cli::ok);
        CHECK(run({"report", path, "--us"}).status == sw::cli::ok);
        CHECK(run({"vibration", path}).status == sw::cli::ok);
        CHECK(run({"rating", path}).status == sw::cli::ok);
        CHECK(run({"sagging", path, "--span", "1"}).status == sw::cli::ok);
        if (!l.structures.empty()) {
            for (const char* cmd : {"structures", "swing", "clipping", "pull"}) {
                INFO(cmd);
                CHECK(run({cmd, path}).status == sw::cli::ok);
            }
            CHECK(run({"reels", path, "--reel", "3000m"}).status == sw::cli::ok);
            std::string first = l.weather.empty() ? "strung" : l.weather.front().name;
            CHECK(run({"unbalanced", path, "--case", first, "--shed", "1"}).status == sw::cli::ok);
        }
    }
    CHECK(lines == 3);
}
