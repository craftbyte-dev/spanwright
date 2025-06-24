// Every document a command writes with --json is JSON a strict reader accepts: no NaN, no
// trailing commas, every string closed. The reader here is small and strict on purpose.

#include <cctype>
#include <filesystem>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "cli_support.hpp"
#include "spanwright/line.hpp"

using cli_test::example;
using cli_test::run;

namespace {

/// A strict JSON reader that only says whether a text is one JSON value and nothing else.
class Reader {
  public:
    explicit Reader(const std::string& text) : s_(text) {}

    bool whole() {
        space();
        if (!value()) {
            return false;
        }
        space();
        return at_ == s_.size();
    }

  private:
    void space() {
        while (at_ < s_.size() && std::isspace(static_cast<unsigned char>(s_[at_]))) {
            ++at_;
        }
    }
    bool eat(char c) {
        space();
        if (at_ < s_.size() && s_[at_] == c) {
            ++at_;
            return true;
        }
        return false;
    }
    bool word(const char* w) {
        std::string k(w);
        if (s_.compare(at_, k.size(), k) == 0) {
            at_ += k.size();
            return true;
        }
        return false;
    }
    bool string() {
        if (!eat('"')) {
            return false;
        }
        while (at_ < s_.size() && s_[at_] != '"') {
            if (static_cast<unsigned char>(s_[at_]) < 0x20) {
                return false;
            }
            at_ += s_[at_] == '\\' ? 2 : 1;
        }
        return at_++ < s_.size();
    }
    bool number() {
        std::size_t start = at_;
        if (at_ < s_.size() && s_[at_] == '-') {
            ++at_;
        }
        std::size_t digits = 0;
        while (at_ < s_.size() &&
               (std::isdigit(static_cast<unsigned char>(s_[at_])) || s_[at_] == '.' ||
                s_[at_] == 'e' || s_[at_] == 'E' || s_[at_] == '+' || s_[at_] == '-')) {
            digits += std::isdigit(static_cast<unsigned char>(s_[at_])) ? 1 : 0;
            ++at_;
        }
        return at_ > start && digits > 0;
    }
    bool value() {
        space();
        if (at_ >= s_.size()) {
            return false;
        }
        char c = s_[at_];
        if (c == '{') {
            ++at_;
            if (eat('}')) {
                return true;
            }
            do {
                if (!string() || !eat(':') || !value()) {
                    return false;
                }
            } while (eat(','));
            return eat('}');
        }
        if (c == '[') {
            ++at_;
            if (eat(']')) {
                return true;
            }
            do {
                if (!value()) {
                    return false;
                }
            } while (eat(','));
            return eat(']');
        }
        if (c == '"') {
            return string();
        }
        if (word("true") || word("false") || word("null")) {
            return true;
        }
        return number();
    }

    const std::string& s_;
    std::size_t at_ = 0;
};

bool json(const std::string& text) {
    return Reader(text).whole();
}

}  // namespace

TEST_CASE("the reader accepts JSON and nothing else") {
    CHECK(json("{\"a\": [1, -2.5e3, true, null, \"x\\\"y\"], \"b\": {}}"));
    CHECK_FALSE(json("{\"a\": nan}"));
    CHECK_FALSE(json("[1, 2,]"));
    CHECK_FALSE(json("{\"a\": 1} {"));
    CHECK_FALSE(json("{\"a\" 1}"));
    CHECK_FALSE(json("\"open"));
}

TEST_CASE("every document every command writes over every example is JSON") {
    int documents = 0;
    auto check = [&](std::vector<std::string> words) {
        auto r = run(words);
        INFO(words[0] << " " << words[1]);
        CHECK((r.status == sw::cli::ok || r.status == sw::cli::findings));
        CHECK(json(r.out));
        ++documents;
    };
    check({"conductors", "--json"});
    check({"districts", "--json"});
    check({"rating", "--conductor", "Drake", "--json"});
    check({"rating", "--conductor", "Hawk", "--from", "300A", "--temperature", "90C", "--for",
           "10min", "--json"});
    for (const auto& entry : std::filesystem::directory_iterator(SPANWRIGHT_EXAMPLES)) {
        if (entry.path().extension() != ".ini") {
            continue;
        }
        std::string path = entry.path().string();
        sw::Line whole = sw::read_line(path);
        check({"check", path, "--json"});
        auto sections = sw::tension_sections(whole);
        for (std::size_t k = 0; k < sections.size(); ++k) {
            const sw::Line& l = sections[k];
            std::string which = std::to_string(k + 1);
            for (const char* cmd : {"sag", "chart", "vibration", "spans"}) {
                check({cmd, path, "--section", which, "--json"});
            }
            check({"sagging", path, "--section", which, "--span", "1", "--json"});
            check({"measure", path, "--section", which, "--span", "1", "--temperature", "20C",
                   "--sag", "5m", "--json"});
            if (!l.limits.empty()) {
                check({"design", path, "--section", which, "--json"});
            }
            if (!l.ground.empty()) {
                check({"clearance", path, "--section", which, "--json"});
            }
            if (!l.structures.empty()) {
                for (const char* cmd : {"structures", "swing", "loads", "clipping", "pull"}) {
                    check({cmd, path, "--section", which, "--json"});
                }
                check({"reels", path, "--section", which, "--reel", "3000m", "--json"});
                if (l.spans.size() > 1) {
                    std::string first = l.weather.empty() ? "strung" : l.weather.front().name;
                    check({"unbalanced", path, "--section", which, "--case", first, "--shed", "1",
                           "--json"});
                }
            }
        }
    }
    CHECK(documents > 90);
}
