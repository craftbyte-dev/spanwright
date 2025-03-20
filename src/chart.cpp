#include "spanwright/chart.hpp"

#include <cmath>

#include "spanwright/error.hpp"

namespace sw {

std::vector<double> ChartRange::temperatures() const {
    if (!std::isfinite(from) || !std::isfinite(to) || !(to > from)) {
        throw DesignError("a chart runs from a colder temperature to a warmer one");
    }
    if (!(step > 0) || (to - from) / step > 199) {
        throw DesignError("a chart steps up in at least one two hundredth of its range");
    }
    std::vector<double> out;
    for (int i = 0;; ++i) {
        double t = from + i * step;
        // a step that lands on the end within rounding is the end
        if (t >= to - step * 1e-9) {
            out.push_back(to);
            break;
        }
        out.push_back(t);
    }
    return out;
}

std::vector<ChartRow> stringing_chart(const SagTension& st, const ChartRange& range, Stage stage) {
    const Strung& strung = stage == Stage::initial ? st.initial : st.final;
    double weight = strung.conductor().weight();
    std::vector<ChartRow> rows;
    for (double t : range.temperatures()) {
        rows.push_back({t, hang(st.section, strung, weight, t)});
    }
    return rows;
}

}  // namespace sw
