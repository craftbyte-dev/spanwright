#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "cli_support.hpp"
#include "spanwright/line.hpp"
#include "spanwright/version.hpp"

using Catch::Matchers::WithinAbs;

namespace {

std::string source_file(const std::string& name) {
    std::ifstream in(std::string(SPANWRIGHT_EXAMPLES) + "/../" + name, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

/// The first block fenced as `fence`, without its fences.
std::string block(const std::string& text, const std::string& fence) {
    auto at = text.find("```" + fence + "\n");
    REQUIRE(at != std::string::npos);
    at += 4 + fence.size();
    return text.substr(at, text.find("```", at) - at);
}

}  // namespace

TEST_CASE("the README's line file reads, and is the Kettle Creek example") {
    std::string readme = source_file("README.md");
    REQUIRE_FALSE(readme.empty());
    sw::Line l = sw::parse_line(block(readme, "ini"));
    CHECK(l.name == "Kettle Creek tap");
    CHECK(l.spans.size() == 5);
    CHECK(l.weather.size() == 3);
    sw::Line example = sw::read_line(cli_test::example("kettle-creek.ini"));
    REQUIRE(example.spans.size() == l.spans.size());
    for (std::size_t i = 0; i < l.spans.size(); ++i) {
        CHECK_THAT(example.spans[i].length, WithinAbs(l.spans[i].length, 1e-12));
    }
    CHECK_THAT(example.stringing.horizontal, WithinAbs(l.stringing.horizontal, 1e-12));
}

TEST_CASE("the README's ground profile reads") {
    std::string readme = source_file("README.md");
    auto at = readme.find("```\nstation (ft)");
    REQUIRE(at != std::string::npos);
    std::string csv = readme.substr(at + 4, readme.find("```", at + 4) - at - 4);
    sw::Ground g = sw::parse_ground(csv);
    CHECK_THAT(g.last(), WithinAbs(150 * 0.3048, 1e-9));
}

TEST_CASE("the README lists the program's commands, no more and no fewer") {
    std::string readme = source_file("README.md");
    std::set<std::string> listed;
    std::regex row("\\n\\| `([a-z]+)` \\| [a-z]");
    for (auto it = std::sregex_iterator(readme.begin(), readme.end(), row);
         it != std::sregex_iterator(); ++it) {
        listed.insert((*it)[1]);
    }
    std::set<std::string> known;
    std::string help = cli_test::run({"help"}).out;
    std::regex command("\\n  ([a-z]+) +[a-z]");
    for (auto it = std::sregex_iterator(help.begin(), help.end(), command);
         it != std::sregex_iterator(); ++it) {
        known.insert((*it)[1]);
    }
    REQUIRE_FALSE(known.empty());
    CHECK(listed == known);
}

TEST_CASE("the README's commands run on the examples") {
    std::string readme = source_file("README.md");
    std::string sh = block(readme, "sh");
    // the build block comes first; the commands are in the second sh block
    auto second = readme.find("```sh\n", readme.find("```sh\n") + 1);
    REQUIRE(second != std::string::npos);
    std::string commands = readme.substr(second + 6, readme.find("```", second + 6) - second - 6);
    std::istringstream lines(commands);
    std::string line;
    int ran = 0;
    while (std::getline(lines, line)) {
        std::istringstream words(line);
        std::vector<std::string> argv;
        std::string w;
        words >> w;
        REQUIRE(w == "spanwright");
        while (words >> w) {
            if (w.starts_with("examples/")) {
                w = cli_test::example(w.substr(9));
            }
            if (w == "ridge.svg") {
                w = cli_test::scratch("readme-ridge.svg", "");
            }
            argv.push_back(w);
        }
        INFO(line);
        CHECK(cli_test::run(argv).status == sw::cli::ok);
        ++ran;
    }
    CHECK(ran == 6);
    CHECK(sh.find("cmake -S . -B build") != std::string::npos);
}

TEST_CASE("the change log's newest version is the program's") {
    std::string log = source_file("CHANGELOG.md");
    std::smatch m;
    REQUIRE(std::regex_search(log, m, std::regex("\\n## ([0-9]+\\.[0-9]+\\.[0-9]+) - 20")));
    CHECK(m[1] == sw::version);
}
