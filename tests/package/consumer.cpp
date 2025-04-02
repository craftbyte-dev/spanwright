// Strings a Drake across a ruling span through the installed headers alone, to show the package
// holds everything a program needs.
#include <cmath>
#include <cstdio>

#include "spanwright/conductor.hpp"
#include "spanwright/loading.hpp"
#include "spanwright/state.hpp"
#include "spanwright/version.hpp"

int main() {
    const sw::Conductor& drake = sw::find_conductor("Drake");
    sw::Strung strung(drake, {300, 0}, 28000, drake.weight(), 15);
    double heavy = sw::load(drake, sw::district("heavy")).resultant;
    double h = strung.horizontal(heavy, sw::district("heavy").temperature);
    std::printf("spanwright %s: Drake in the heavy district at %.0f N\n", sw::version, h);
    return std::isfinite(h) && h > 28000 ? 0 : 1;
}
