#include "Simulator.h"
#include "AvellanedaStoikovMaker.h"
#include "SymmetricMaker.h"
#include "Stats.h"
#include <iostream>
#include <iomanip>
#include <fstream>
#include <vector>
#include <cmath>

namespace {

/// Extracts just the final PnL from each trial (used for Sharpe/mean/etc).
std::vector<double> finalPnLs(const std::vector<SimulationResult>& results) {
    std::vector<double> pnls;
    pnls.reserve(results.size());
    for (const auto& r : results) pnls.push_back(r.final_pnl);
    return pnls;
}

std::vector<int> maxInventories(const std::vector<SimulationResult>& results) {
    std::vector<int> vals;
    vals.reserve(results.size());
    for (const auto& r : results) vals.push_back(r.max_abs_inventory);
    return vals;
}

void printSummary(const std::string& label, const std::vector<SimulationResult>& results) {
    auto pnls = finalPnLs(results);
    auto max_invs = maxInventories(results);

    double mean_pnl = Stats::mean(pnls);
    double sd_pnl = Stats::stddev(pnls);
    double sharpe = Stats::sharpeRatio(pnls);
    double mean_max_inv = Stats::mean(std::vector<double>(max_invs.begin(), max_invs.end()));
    int worst_case_inv = Stats::maxAbs(max_invs);

    std::cout << std::fixed << std::setprecision(3);
    std::cout << "  " << std::left << std::setw(22) << label
              << " mean PnL=" << std::setw(9) << mean_pnl
              << " std=" << std::setw(9) << sd_pnl
              << " Sharpe=" << std::setw(7) << sharpe
              << " avg max|inv|=" << std::setw(6) << mean_max_inv
              << " worst-case|inv|=" << worst_case_inv << "\n";
}

/// Writes per-step PnL/inventory paths for ONE representative trial from
/// each strategy to a CSV, so it can be plotted (e.g. in a spreadsheet or
/// a quick matplotlib script) without needing a C++ plotting library.
void writeSampleTrialCsv(const std::string& path, const SimulationResult& as_result,
                          const SimulationResult& sym_result, double dt) {
    std::ofstream out(path);
    out << "step,time,as_pnl,as_inventory,sym_pnl,sym_inventory\n";
    size_t n = std::min(as_result.pnl_path.size(), sym_result.pnl_path.size());
    for (size_t i = 0; i < n; ++i) {
        out << i << "," << (i * dt) << ","
            << as_result.pnl_path[i] << "," << as_result.inventory_path[i] << ","
            << sym_result.pnl_path[i] << "," << sym_result.inventory_path[i] << "\n";
    }
}

} // namespace

int main() {
    SimulationConfig config;
    config.initial_mid_price = 100.0;
    config.sigma = 2.0;
    config.horizon = 1.0;
    config.num_steps = 200;
    config.arrival_intensity = 140.0;
    config.depth_decay = 1.5;

    // gamma (risk aversion) and k must be shared between the strategy and
    // the simulator's fill model — k describes the SAME order book depth
    // decay in both places, so the strategy's assumed liquidity matches
    // what it's actually trading against.
    AvellanedaStoikovMaker as_maker(/*gamma=*/0.1, config.sigma, config.depth_decay);

    // Give the naive baseline the SAME average half-spread the AS strategy
    // quotes at t=0, so the comparison isolates "inventory awareness",
    // not "one strategy just quotes wider than the other".
    double as_half_spread_at_start =
        (config.depth_decay > 0)
            ? (0.1 * config.sigma * config.sigma * config.horizon +
               (2.0 / 0.1) * std::log(1.0 + 0.1 / config.depth_decay)) / 2.0
            : 1.0;
    SymmetricMaker symmetric_maker(as_half_spread_at_start);

    Simulator simulator(config);
    const int NUM_TRIALS = 5000;
    const uint64_t BASE_SEED = 42;

    std::cout << "=== Market Making Monte Carlo Comparison ===\n";
    std::cout << "Config: sigma=" << config.sigma << " horizon=" << config.horizon
              << " steps=" << config.num_steps << " trials=" << NUM_TRIALS << "\n";
    std::cout << "AS strategy: gamma=0.1, k=" << config.depth_decay
              << " | Symmetric baseline half-spread=" << as_half_spread_at_start << "\n\n";

    auto as_results = simulator.runMonteCarlo(as_maker, NUM_TRIALS, BASE_SEED);
    auto sym_results = simulator.runMonteCarlo(symmetric_maker, NUM_TRIALS, BASE_SEED);

    std::cout << "Results across " << NUM_TRIALS << " independent price paths:\n";
    printSummary(as_maker.name(), as_results);
    printSummary(symmetric_maker.name(), sym_results);

    std::cout << "\nInterpretation:\n";
    std::cout << "  - Both strategies see the SAME price paths (identical RNG seeds per trial),\n";
    std::cout << "    so any difference in inventory/PnL variance comes purely from the quoting logic.\n";
    std::cout << "  - Avellaneda-Stoikov should show a smaller worst-case |inventory| than the naive\n";
    std::cout << "    symmetric baseline, since it actively skews quotes to unwind inventory.\n\n";

    double dt = config.horizon / config.num_steps;
    writeSampleTrialCsv("sample_trial.csv", as_results[0], sym_results[0], dt);
    std::cout << "Wrote a sample single-trial PnL/inventory path to sample_trial.csv\n";

    return 0;
}
