#pragma once

// What the command line tests share: running the program in memory, and writing the files its
// commands read.

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "spanwright/cli.hpp"

namespace cli_test {

struct Result {
    int status;
    std::string out;
    std::string err;
};

/// Runs the program on the words given, with `input` on standard input.
inline Result run(std::vector<std::string> words, const std::string& input = "") {
    std::istringstream in(input);
    std::ostringstream out;
    std::ostringstream err;
    int status = sw::cli::run(words, in, out, err);
    return {status, out.str(), err.str()};
}

/// Writes a file into the temporary directory under a name unique to the test asking.
inline std::string scratch(const std::string& name, const std::string& content) {
    auto path = std::filesystem::temp_directory_path() / ("spanwright-cli-" + name);
    std::ofstream(path, std::ios::binary) << content;
    return path.string();
}

/// A file of the examples directory.
inline std::string example(const std::string& name) {
    return std::string(SPANWRIGHT_EXAMPLES) + "/" + name;
}

/// Whether a text has a piece in it, for output checked a line at a time.
inline bool has(const std::string& text, const std::string& piece) {
    return text.find(piece) != std::string::npos;
}

}  // namespace cli_test
