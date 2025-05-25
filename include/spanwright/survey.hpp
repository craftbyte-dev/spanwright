#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "spanwright/line.hpp"

namespace sw {

/// Reads the structures of a line from a CSV survey: a heading, then a row a structure. The
/// heading names a name column, a chainage or station column and a height column, each with its
/// unit if it is not metres, and may name ground, hold and angle columns; a structure with no
/// ground takes the line's profile. Lines starting with # are comments.
std::vector<Structure> parse_structures(std::string_view text);

/// Reads a structure survey from a file, an InputError naming the file when it cannot be read.
std::vector<Structure> read_structures(const std::string& path);

}  // namespace sw
