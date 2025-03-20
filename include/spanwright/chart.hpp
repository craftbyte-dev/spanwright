#pragma once

#include <vector>

#include "spanwright/sagtension.hpp"

namespace sw {

/// One temperature of a stringing chart: how the bare conductor hangs in still air.
struct ChartRow {
    double temperature = 0;
    Hang hang;
};

/// The temperatures a chart runs over, coldest first.
struct ChartRange {
    double from = -20;
    double to = 50;
    double step = 5;

    /// The temperatures, `from` and every step after it up to `to`, which ends the chart even
    /// when the steps do not land on it. Throws DesignError when the range is empty or runs to
    /// more than 200 rows.
    std::vector<double> temperatures() const;
};

/// The sags and tensions a crew strings to, bare and in still air, at each temperature of the
/// range, for the conductor new or final.
std::vector<ChartRow> stringing_chart(const SagTension& st, const ChartRange& range, Stage stage);

}  // namespace sw
