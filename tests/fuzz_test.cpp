// Line files mangled at random: each must either be read and worked, or be refused with an
// InputError or a DesignError. Anything else thrown, a crash, or a hang is a bug.

#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "cli_support.hpp"
#include "spanwright/error.hpp"
#include "spanwright/line.hpp"
#include "spanwright/report.hpp"

namespace {

std::string read(const std::string& name) {
    std::ifstream in(cli_test::example(name), std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return s.str();
}

/// One of a few ways a file goes wrong: a byte changed, a line dropped or doubled, a number made
/// huge, negative or nothing.
std::string mangle(std::string text, std::mt19937& rng) {
    std::uniform_int_distribution<int> how(0, 5);
    std::uniform_int_distribution<std::size_t> where(0, text.size() - 1);
    static const char* numbers[] = {"0", "-1", "1e300", "-1e300", "0.0001", "nan", "99999999"};
    std::uniform_int_distribution<std::size_t> number(0, 6);
    switch (how(rng)) {
        case 0:
            text[where(rng)] = static_cast<char>(std::uniform_int_distribution<int>(32, 126)(rng));
            break;
        case 1: {
            std::size_t at = text.rfind('\n', where(rng));
            std::size_t end = text.find('\n', at + 1);
            if (at != std::string::npos && end != std::string::npos) {
                text.erase(at, end - at);
            }
            break;
        }
        case 2: {
            std::size_t at = text.rfind('\n', where(rng));
            std::size_t end = text.find('\n', at + 1);
            if (at != std::string::npos && end != std::string::npos) {
                text.insert(end, text.substr(at, end - at));
            }
            break;
        }
        default: {
            // a number of the file swapped for a troublesome one
            std::size_t at = text.find_first_of("0123456789", where(rng));
            if (at != std::string::npos) {
                std::size_t end = text.find_first_not_of("0123456789.", at);
                text.replace(at, end - at, numbers[number(rng)]);
            }
        }
    }
    return text;
}

}  // namespace

TEST_CASE("a mangled line file is worked or refused, never anything else") {
    std::mt19937 rng(31);
    int worked = 0;
    int refused = 0;
    for (const char* name : {"kettle-creek.ini", "marsh-road.ini", "ridge-crossing.ini"}) {
        std::string original = read(name);
        REQUIRE_FALSE(original.empty());
        for (int i = 0; i < 150; ++i) {
            std::string text = mangle(mangle(original, rng), rng);
            INFO(name << " mangled " << i << ":\n" << text);
            try {
                sw::Line l = sw::parse_line(text, SPANWRIGHT_EXAMPLES);
                for (const sw::Line& section : sw::tension_sections(l)) {
                    sw::report(section);
                }
                ++worked;
            } catch (const sw::InputError&) {
                ++refused;
            } catch (const sw::DesignError&) {
                ++refused;
            }
        }
    }
    // enough of both, or the mangling is not reaching what it should
    CHECK(worked > 50);
    CHECK(refused > 50);
}
