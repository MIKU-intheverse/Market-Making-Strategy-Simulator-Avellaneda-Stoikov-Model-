#pragma once

#include <vector>
#include <cstdint>
#include "MarketMaker.h"
#include "RandomEngine.h"

/// All the parameters that define one simulated "trading day". Kept
/// separate from the strategies themselves so the exact same market
/// conditions can be replayed against multiple strategies for a fair
/// side-by-side comparison.
struct SimulationConfig {
    double initial_mid_price = 100.0;
    double sigma = 2.0;          // mid-price volatility (per unit time)
    double horizon = 1.0;        // T: total simulated time (e.g. one trading session)
    int    num_steps = 200;      // number of discrete time steps over [0, T]
    double arrival_intensity = 140.0; // A: base order-arrival rate at zero distance from mid
    double depth_decay = 1.5;    // k: how fast fill probability decays as quotes move from mid
                                  //    (same k the Avellaneda-Stoikov formula expects)
};

/// Outcome of simulating one strategy over one price path.
struct SimulationResult {
    double final_pnl = 0.0;
    int    final_inventory = 0;
    int    max_abs_inventory = 0;
    std::vector<double> pnl_path;   // mark-to-market PnL at every step (for plotting/inspection)
    std::vector<int>    inventory_path;
};

/// Runs a single strategy through one (or many) simulated price paths
/// under a Poisson-arrival fill model:
///
///   fill probability in dt at distance delta from mid =
///       1 - exp(-A * exp(-k * delta) * dt)
///
/// i.e. orders arrive more often the tighter (closer to mid) you quote,
/// decaying exponentially with distance — a standard simplified model of
/// limit order book liquidity (this is the same A, k used in the original
/// Avellaneda-Stoikov paper's numerical experiments).
class Simulator {
public:
    explicit Simulator(SimulationConfig config) : config_(config) {}

    /// Runs one full trial (one price path, one strategy) using the given
    /// RNG for both the price path and the fill decisions.
    SimulationResult runTrial(const MarketMaker& maker, RandomEngine& rng) const;

    /// Runs `num_trials` independent trials (fresh price path each time)
    /// and returns one SimulationResult per trial, for Monte Carlo
    /// aggregation (mean PnL, Sharpe, worst-case inventory, etc).
    std::vector<SimulationResult> runMonteCarlo(const MarketMaker& maker, int num_trials,
                                                 uint64_t base_seed) const;

private:
    SimulationConfig config_;

    double fillProbability(double distance_from_mid, double dt) const;
};
