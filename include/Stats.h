#pragma once

#include <vector>
#include <cmath>
#include <numeric>
#include <algorithm>

namespace Stats {

inline double mean(const std::vector<double>& values) {
    if (values.empty()) return 0.0;
    return std::accumulate(values.begin(), values.end(), 0.0) / values.size();
}

inline double stddev(const std::vector<double>& values) {
    if (values.size() < 2) return 0.0;
    double m = mean(values);
    double sum_sq = 0.0;
    for (double v : values) sum_sq += (v - m) * (v - m);
    return std::sqrt(sum_sq / (values.size() - 1));
}

/// A simple (non-annualized) Sharpe-style ratio: mean PnL over its
/// standard deviation across Monte Carlo trials. Higher = more consistent
/// profitability relative to the risk taken; this is the standard way to
/// compare two strategies that might have similar mean PnL but very
/// different variance.
inline double sharpeRatio(const std::vector<double>& pnls) {
    double sd = stddev(pnls);
    if (sd == 0.0) return 0.0;
    return mean(pnls) / sd;
}

inline int maxAbs(const std::vector<int>& values) {
    int result = 0;
    for (int v : values) result = std::max(result, std::abs(v));
    return result;
}

} // namespace Stats
