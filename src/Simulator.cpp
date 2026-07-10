#include "Simulator.h"
#include <cmath>
#include <algorithm>

double Simulator::fillProbability(double distance_from_mid, double dt) const {
    // Orders that would cross a negative distance (shouldn't happen if the
    // strategy quotes sanely) are treated as certain-fill; otherwise use
    // the exponential-decay intensity model.
    double distance = std::max(distance_from_mid, 0.0);
    double intensity = config_.arrival_intensity * std::exp(-config_.depth_decay * distance);
    return 1.0 - std::exp(-intensity * dt);
}

SimulationResult Simulator::runTrial(const MarketMaker& maker, RandomEngine& rng) const {
    SimulationResult result;
    result.pnl_path.reserve(config_.num_steps + 1);
    result.inventory_path.reserve(config_.num_steps + 1);

    double dt = config_.horizon / config_.num_steps;
    double mid = config_.initial_mid_price;
    double cash = 0.0;
    int inventory = 0;
    int max_abs_inventory = 0;

    for (int step = 0; step <= config_.num_steps; ++step) {
        double t = step * dt;

        // Mark-to-market PnL and inventory at the START of this step
        // (before any new fills), so step 0 reflects the initial flat state.
        result.pnl_path.push_back(cash + inventory * mid);
        result.inventory_path.push_back(inventory);

        if (step == config_.num_steps) break; // no more quoting after the horizon ends

        MarketState state{mid, t, config_.horizon, inventory};
        Quote quote = maker.computeQuotes(state);

        double distance_bid = mid - quote.bid; // how far below mid our bid sits
        double distance_ask = quote.ask - mid; // how far above mid our ask sits

        double p_bid_fill = fillProbability(distance_bid, dt);
        double p_ask_fill = fillProbability(distance_ask, dt);

        // Independent coin-flips for "did a sell order arrive and hit our
        // bid" / "did a buy order arrive and lift our ask" this step.
        if (rng.uniform01() < p_bid_fill) {
            inventory += 1;
            cash -= quote.bid;
        }
        if (rng.uniform01() < p_ask_fill) {
            inventory -= 1;
            cash += quote.ask;
        }
        max_abs_inventory = std::max(max_abs_inventory, std::abs(inventory));

        // Advance the mid-price by one Brownian increment: dS = sigma * dW
        double dW = rng.normal(0.0, std::sqrt(dt));
        mid += config_.sigma * dW;
    }

    result.final_pnl = result.pnl_path.back();
    result.final_inventory = result.inventory_path.back();
    result.max_abs_inventory = max_abs_inventory;
    return result;
}

std::vector<SimulationResult> Simulator::runMonteCarlo(const MarketMaker& maker, int num_trials,
                                                        uint64_t base_seed) const {
    std::vector<SimulationResult> results;
    results.reserve(num_trials);
    for (int i = 0; i < num_trials; ++i) {
        RandomEngine rng(base_seed + static_cast<uint64_t>(i));
        results.push_back(runTrial(maker, rng));
    }
    return results;
}
