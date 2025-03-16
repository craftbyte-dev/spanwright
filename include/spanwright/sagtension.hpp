#pragma once

#include <string_view>
#include <vector>

#include "spanwright/line.hpp"
#include "spanwright/loading.hpp"
#include "spanwright/section.hpp"
#include "spanwright/state.hpp"

namespace sw {

/// How the section hangs at one stage of the conductor's life.
struct Hang {
    /// The horizontal tension, the same in every span of the section.
    double horizontal = 0;
    /// The greatest tension anywhere along any span: at the higher support of the steepest or
    /// longest span.
    double greatest = 0;
    /// The tension averaged along the ruling span, which stretches the conductor.
    double average = 0;
    /// The sag of the ruling span.
    double ruling_sag = 0;
    /// The sag of each span, in the order the line gives them.
    std::vector<double> sags;
};

/// How the line hangs in one weather case, new and final.
struct Case {
    Weather weather;
    Load load;
    Hang initial;
    Hang final;

    /// The hang at a stage.
    const Hang& at(Stage stage) const { return stage == Stage::initial ? initial : final; }
};

/// The line worked out in each of its weather cases.
struct SagTension {
    Section section;
    Strung initial;
    /// The conductor once the worst case's tension and ten years of creep have lengthened it.
    Strung final;
    /// The state it was strung in, bare and still, first, then the line's weather cases in order.
    std::vector<Case> cases;

    /// A case by its weather's name, or strung. Throws InputError when there is none.
    const Case& find(std::string_view name) const;
};

/// Strings the line's conductor across the ruling span of its section at the stringing tension,
/// or at the most its limits allow when its file gives none, changes its state into every weather
/// case, then makes it final by the greatest average tension of them and works every case again.
SagTension sag_tension(const Line& line);

/// Strings the line's conductor at a horizontal tension of the caller's, whatever the file says.
SagTension sag_tension(const Line& line, double stringing);

/// How a strung section hangs under a load at a temperature.
Hang hang(const Section& section, const Strung& strung, double load, double temperature);

}  // namespace sw
