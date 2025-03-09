#pragma once

#include <istream>
#include <ostream>
#include <string_view>

#include "args.hpp"

namespace sw::cli {

/// The streams a command reads from and writes to.
struct Streams {
    std::istream& in;
    std::ostream& out;
};

/// A command of the spanwright program.
struct Command {
    std::string_view name;
    std::string_view summary;
    std::string_view usage;
    /// What it prints and what its options do, shown by --help.
    std::string_view details;
    int (*run)(Args&, Streams&);
};

int catenary_command(Args& args, Streams& io);
int conductors_command(Args& args, Streams& io);
int convert_command(Args& args, Streams& io);
int districts_command(Args& args, Streams& io);

}  // namespace sw::cli
