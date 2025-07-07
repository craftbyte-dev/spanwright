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
        sw::Line whole = sw::read_line(path);
        // the commands that report on a whole line take every section at once
        for (const char* cmd : {"sag", "report", "vibration"}) {
            INFO(path << " " << cmd);
            CHECK(run({cmd, path}).status == sw::cli::ok);
            CHECK(run({cmd, path, "--us"}).status == sw::cli::ok);
        }
        CHECK(run({"rating", path}).status == sw::cli::ok);
        CHECK(run({"check", path}).status == sw::cli::ok);
        CHECK(run({"spans", path}).status == sw::cli::ok);
        CHECK(run({"spans", path, "--temperature", "40C"}).status == sw::cli::ok);
        auto sections = sw::tension_sections(whole);
        for (std::size_t k = 0; k < sections.size(); ++k) {
            const sw::Line& l = sections[k];
            std::string which = std::to_string(k + 1);
            auto at = [&](std::vector<std::string> words) {
                words.insert(words.begin() + 2, {"--section", which});
                return run(words);
            };
            INFO(path << " section " << which);
            CHECK(at({"sag", path, "--json"}).status == sw::cli::ok);
            CHECK(at({"chart", path}).status == sw::cli::ok);
            CHECK(at({"chart", path, "--csv"}).status == sw::cli::ok);
            CHECK(at({"sagging", path, "--span", "1"}).status == sw::cli::ok);
            CHECK(at({"chart", path, "--span", "1", "--stopwatch", "3"}).status == sw::cli::ok);
            CHECK(at({"measure", path, "--span", "1", "--temperature", "20C", "--sag", "5m"})
                      .status == sw::cli::ok);
            CHECK(at({"template", path}).status == sw::cli::ok);
            if (!l.limits.empty()) {
                CHECK(at({"design", path}).status == sw::cli::ok);
            }
            if (!l.ground.empty()) {
                CHECK(at({"clearance", path}).status == sw::cli::ok);
                CHECK(at({"profile", path}).status == sw::cli::ok);
            }
            if (!l.structures.empty()) {
                for (const char* cmd : {"structures", "clipping", "pull", "loads"}) {
                    INFO(cmd);
                    CHECK(at({cmd, path}).status == sw::cli::ok);
                }
                if (l.spans.size() > 1) {
                    CHECK(at({"swing", path}).status == sw::cli::ok);
                    std::string first = l.weather.empty() ? "strung" : l.weather.front().name;
                    CHECK(at({"unbalanced", path, "--case", first, "--shed", "1"}).status ==
                          sw::cli::ok);
                }
                CHECK(at({"reels", path, "--reel", "3000m"}).status == sw::cli::ok);
            }
        }
    }
    CHECK(lines == 5);
}
