#include "spanwright/unbalanced.hpp"

#include <algorithm>
#include <cmath>

#include "spanwright/error.hpp"

namespace sw {
namespace {

/// Solves a x = b in place by Gaussian elimination with partial pivoting.
std::vector<double> solve(std::vector<std::vector<double>> a, std::vector<double> b) {
    std::size_t n = b.size();
    for (std::size_t k = 0; k < n; ++k) {
        std::size_t pivot = k;
        for (std::size_t i = k + 1; i < n; ++i) {
            if (std::abs(a[i][k]) > std::abs(a[pivot][k])) {
                pivot = i;
            }
        }
        std::swap(a[k], a[pivot]);
        std::swap(b[k], b[pivot]);
        if (a[k][k] == 0) {
            throw DesignError("the insulators' balance has no single solution");
        }
        for (std::size_t i = k + 1; i < n; ++i) {
            double f = a[i][k] / a[k][k];
            for (std::size_t j = k; j < n; ++j) {
                a[i][j] -= f * a[k][j];
            }
            b[i] -= f * b[k];
        }
    }
    std::vector<double> x(n);
    for (std::size_t k = n; k-- > 0;) {
        double sum = b[k];
        for (std::size_t j = k + 1; j < n; ++j) {
            sum -= a[k][j] * x[j];
        }
        x[k] = sum / a[k][k];
    }
    return x;
}

}  // namespace

Settled settle(const Line& line, const SagTension& st, const std::vector<double>& loads,
               double temperature) {
    if (line.structures.empty()) {
        throw DesignError("a section settles only between structures");
    }
    std::size_t n = line.spans.size();
    if (loads.size() != n) {
        throw DesignError("give a load for every span");
    }
    // each span's own conductor: clipped in at the stringing tension, then made final as the
    // ruling span was
    double w = line.conductor.weight();
    double clipped = st.cases.front().initial.horizontal;
    double crept = st.final.unstressed() / st.initial.unstressed();
    std::vector<Strung> spans;
    for (std::size_t i = 0; i < n; ++i) {
        Strung fresh(line.conductor, line.spans[i], clipped, w, line.stringing.temperature);
        spans.push_back(st.final.across(line.spans[i], fresh.unstressed() * crept));
    }
    auto geometry = [&](const std::vector<double>& shift, std::size_t i) {
        auto lift = [&](std::size_t j) {
            double length = line.structures[j].insulator;
            return length - std::sqrt(length * length - shift[j] * shift[j]);
        };
        return catenary::Span{line.spans[i].length + shift[i + 1] - shift[i],
                              line.spans[i].rise + lift(i + 1) - lift(i)};
    };
    auto tensions = [&](const std::vector<double>& shift) {
        std::vector<double> h;
        for (std::size_t i = 0; i < n; ++i) {
            h.push_back(spans[i]
                            .across(geometry(shift, i), spans[i].unstressed())
                            .horizontal(loads[i], temperature));
        }
        return h;
    };
    // the out of balance force on each suspension insulator's lower end
    auto residual = [&](const std::vector<double>& shift) {
        std::vector<double> h = tensions(shift);
        std::vector<double> r;
        for (std::size_t j = 1; j < n; ++j) {
            const Structure& s = line.structures[j];
            double down =
                (loads[j - 1] * line.spans[j - 1].length + loads[j] * line.spans[j].length) / 2 +
                s.insulator_weight / 2;
            double reach = s.insulator * s.insulator - shift[j] * shift[j];
            if (!(reach > 0)) {
                throw DesignError("the insulator at structure " + s.name +
                                  " would swing out level to balance its spans");
            }
            r.push_back(h[j] - h[j - 1] - down * shift[j] / std::sqrt(reach));
        }
        return r;
    };
    std::vector<double> shift(n + 1, 0.0);
    auto worst = [&](const std::vector<double>& r) {
        double most = 0;
        for (double v : r) {
            most = std::max(most, std::abs(v));
        }
        return most;
    };
    for (int iteration = 0; iteration < 50; ++iteration) {
        std::vector<double> r = residual(shift);
        if (worst(r) < 1e-6) {
            break;
        }
        std::vector<std::vector<double>> jacobian(n - 1, std::vector<double>(n - 1));
        for (std::size_t k = 1; k < n; ++k) {
            std::vector<double> nudged = shift;
            double step = 1e-6 * std::max(1.0, line.structures[k].insulator);
            nudged[k] += step;
            std::vector<double> rk = residual(nudged);
            for (std::size_t j = 0; j + 1 < n; ++j) {
                jacobian[j][k - 1] = (rk[j] - r[j]) / step;
            }
        }
        for (double& v : r) {
            v = -v;
        }
        std::vector<double> step = solve(jacobian, r);
        for (std::size_t k = 1; k < n; ++k) {
            // never past nine tenths of the string, where its pendulum stiffens without end
            double limit = 0.9 * line.structures[k].insulator;
            shift[k] = std::clamp(shift[k] + step[k - 1], -limit, limit);
        }
    }
    Settled out;
    out.shift = shift;
    out.horizontal = tensions(shift);
    for (std::size_t i = 0; i < n; ++i) {
        catenary::Curve c(geometry(shift, i), out.horizontal[i], loads[i]);
        out.sag.push_back(c.sag());
        out.greatest.push_back(std::max(c.near_tension(), c.far_tension()));
    }
    if (n > 1 && !(worst(residual(shift)) < 1e-3)) {
        throw DesignError("the insulators cannot swing far enough to balance the spans");
    }
    return out;
}

}  // namespace sw
