#include <cctype>
#include <filesystem>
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
    CHECK(ran == 12);
    CHECK(sh.find("cmake -S . -B build") != std::string::npos);
}

TEST_CASE("the change log's newest version is the program's") {
    std::string log = source_file("CHANGELOG.md");
    std::smatch m;
    REQUIRE(std::regex_search(log, m, std::regex("\\n## ([0-9]+\\.[0-9]+\\.[0-9]+) - 20")));
    CHECK(m[1] == sw::version);
}

TEST_CASE("the README lists every example, and every example it lists is there") {
    std::string readme = source_file("README.md");
    std::set<std::string> listed;
    std::regex row("\\n\\| `([a-z/-]+\\.ini)` \\|");
    for (auto it = std::sregex_iterator(readme.begin(), readme.end(), row);
         it != std::sregex_iterator(); ++it) {
        listed.insert((*it)[1]);
    }
    std::set<std::string> there;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(SPANWRIGHT_EXAMPLES)) {
        if (entry.path().extension() == ".ini") {
            there.insert(
                std::filesystem::relative(entry.path(), SPANWRIGHT_EXAMPLES).generic_string());
        }
    }
    REQUIRE_FALSE(there.empty());
    CHECK(listed == there);
}

TEST_CASE("the README groups the commands as the overview does") {
    std::string readme = source_file("README.md");
    std::string help = cli_test::run({"help"}).out;
    for (const char* group :
         {"the line", "the ground and the structures", "building it", "the conductor"}) {
        INFO(group);
        std::string title(group);
        title[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(title[0])));
        CHECK(readme.find("**" + title + "**") != std::string::npos);
        CHECK(help.find("\n" + std::string(group) + ":\n") != std::string::npos);
    }
}

TEST_CASE("every key the README's sections name is a key the line file takes") {
    std::string readme = source_file("README.md");
    // the values the table names beside its keys, which are no keys
    const std::set<std::string> values{"si",     "us",    "suspension", "dead end",  "60%",
                                       "strung", "final", "linear",     "bimetallic"};
    std::string base = "[line]\nconductor = Drake\nspans = 300\n[stringing]\ntension = 28 kN\n";
    std::regex row("\\n\\| `\\[([a-z]+)( NAME)?\\]` \\| ([^\\n]*) \\|");
    std::regex key("`([a-z %]+)`");
    int checked = 0;
    for (auto it = std::sregex_iterator(readme.begin(), readme.end(), row);
         it != std::sregex_iterator(); ++it) {
        std::string section = (*it)[1];
        std::string header = "[" + section + ((*it)[2].matched ? " x" : "") + "]\n";
        std::string keys = (*it)[3];
        for (auto k = std::sregex_iterator(keys.begin(), keys.end(), key);
             k != std::sregex_iterator(); ++k) {
            std::string name = (*k)[1];
            if (values.count(name) || section == "limits") {
                continue;
            }
            // a key the reader takes may still be refused for its value, never as unknown
            std::string text = section == "line" ? "[line]\n" + name + " = ?\n" + base.substr(7)
                                                 : base + header + name + " = ?\n";
            std::string error;
            try {
                sw::parse_line(text, SPANWRIGHT_EXAMPLES);
            } catch (const std::exception& e) {
                error = e.what();
            }
            INFO("[" << section << "] " << name << ": " << error);
            CHECK(error.find("has no key") == std::string::npos);
            ++checked;
        }
    }
    CHECK(checked > 60);
}
