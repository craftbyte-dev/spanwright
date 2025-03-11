#include "commands.hpp"
#include "spanwright/text.hpp"

namespace sw::cli {

Line load_line(Args& args) {
    std::vector<std::string> words = args.finish(1, 1);
    return read_line(words.front());
}

std::string thin(double metres) {
    bool si = units::shown() == units::System::si;
    double v = units::express(metres, si ? "mm" : "in", units::Kind::length);
    return text::fixed(v, si ? 1 : 2);
}

std::string thin_unit() {
    return units::shown() == units::System::si ? "mm" : "in";
}

}  // namespace sw::cli
