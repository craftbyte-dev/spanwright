#pragma once

#include <istream>
#include <ostream>
#include <string>
#include <vector>

namespace sw::cli {

/// What the program exits with: done, failed on its input, called wrongly, or done with something
/// to report, as a clearance too small.
inline constexpr int ok = 0;
inline constexpr int failed = 1;
inline constexpr int usage = 2;
inline constexpr int findings = 3;

/// Runs the program on the words after its name.
int run(const std::vector<std::string>& words, std::istream& in, std::ostream& out,
        std::ostream& err);

}  // namespace sw::cli
