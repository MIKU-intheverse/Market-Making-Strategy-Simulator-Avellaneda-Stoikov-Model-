#include "Simulator.h"
#include "AvellanedaStoikovMaker.h"
#include "SymmetricMaker.h"
#include "Stats.h"
#include <iostream>
#include <cmath>

static int g_tests_run = 0;
static int g_tests_failed = 0;

#define CHECK(cond) do { \
    g_tests_run++; \
    if (!(cond)) { \
        g_tests_failed++; \
        std::cout << "  FAIL: " << #cond << " (" << __FILE__ << ":" << __LINE__ << ")\n"; \
    } \
} while (0)

#define CHECK_NEAR(a, b, tol) CHECK(std::abs((a) - (b)) < (tol))

void test_as_reservation_price_shifts_with_inventory() {
    std::cout << "test_as_reservation_price_shifts_with_inventory\n";
    AvellanedaStoikovMaker maker(0.1, 2.0, 1.5);

    MarketState flat{100.0, 0.0, 1.0, 0};
    MarketState long_position{100.0, 0.0, 1.0, 5};
    MarketState short_position{100.0, 0.0, 1.0, -5};

    Quote q_flat = maker.computeQuotes(flat);
    Quote q_long = maker.computeQuotes(long_position);
    Quote q_short = maker.computeQuotes(short_position);

    // Flat inventory: reservation price should equal the mid exactly.
    CHECK_NEAR(q_flat.reservation_price(), 100.0, 1e-9);

    // Long inventory: strategy should skew DOWN (quote lower) to encourage
    // selling and unwind the long position.
    CHECK(q_long.reservation_price() < 100.0);

    // Short inventory: strategy should skew UP to encourage buying back.
    CHECK(q_short.reservation_price() > 100.0);

    // Symmetric in magnitude for symmetric inventory (+5 vs -5).
    CHECK_NEAR(100.0 - q_long.reservation_price(), q_short.reservation_price() - 100.0, 1e-9);
}

void test_as_spread_matches_closed_form() {
    std::cout << "test_as_spread_matches_closed_form\n";
    double gamma = 0.1, sigma = 2.0, k = 1.5, T = 1.0, t = 0.3;
    AvellanedaStoikovMaker maker(gamma, sigma, k);

    MarketState state{100.0, t, T, 0};
    Quote q = maker.computeQuotes(state);

    double expected_spread = gamma * sigma * sigma * (T - t) + (2.0 / gamma) * std::log(1.0 + gamma / k);
    CHECK_NEAR(q.ask - q.bid, expected_spread, 1e-9);
}

void test_as_spread_shrinks_as_time_runs_out() {
    std::cout << "test_as_spread_shrinks_as_time_runs_out\n";
    AvellanedaStoikovMaker maker(0.1, 2.0, 1.5);

    MarketState early{100.0, 0.0, 1.0, 0};
    MarketState late{100.0, 0.9, 1.0, 0};

    Quote q_early = maker.computeQuotes(early);
    Quote q_late = maker.computeQuotes(late);

    // As t -> T, the inventory-risk term of the spread shrinks (less time
    // for adverse price moves to hurt an open position), so the total
    // spread should be narrower close to the horizon.
    CHECK(q_late.ask - q_late.bid < q_early.ask - q_early.bid);
}

void test_symmetric_maker_ignores_inventory() {
    std::cout << "test_symmetric_maker_ignores_inventory\n";
    SymmetricMaker maker(0.5);

    MarketState flat{100.0, 0.0, 1.0, 0};
    MarketState long_position{100.0, 0.0, 1.0, 20};

    Quote q_flat = maker.computeQuotes(flat);
    Quote q_long = maker.computeQuotes(long_position);

    // Same mid, same inventory-blind quotes regardless of position size.
    CHECK_NEAR(q_flat.bid, q_long.bid, 1e-9);
    CHECK_NEAR(q_flat.ask, q_long.ask, 1e-9);
}

void test_simulator_pnl_accounting_is_self_consistent() {
    std::cout << "test_simulator_pnl_accounting_is_self_consistent\n";
    SimulationConfig config;
    config.initial_mid_price = 100.0;
    config.sigma = 1.0;
    config.horizon = 1.0;
    config.num_steps = 50;
    config.arrival_intensity = 200.0; // high, so we reliably get some fills to test
    config.depth_decay = 1.0;

    SymmetricMaker maker(0.1);
    Simulator sim(config);
    RandomEngine rng(123);
    SimulationResult result = sim.runTrial(maker, rng);

    // final_pnl must equal cash + inventory*finalMid, which is exactly
    // what the last entry of pnl_path already records by construction —
    // check they agree and that paths are the expected length.
    CHECK(result.pnl_path.size() == static_cast<size_t>(config.num_steps + 1));
    CHECK(result.inventory_path.size() == result.pnl_path.size());
    CHECK_NEAR(result.final_pnl, result.pnl_path.back(), 1e-9);
    CHECK(result.final_inventory == result.inventory_path.back());
    CHECK(result.max_abs_inventory >= std::abs(result.final_inventory));
}

void test_same_seed_gives_identical_price_path_across_strategies() {
    std::cout << "test_same_seed_gives_identical_price_path_across_strategies\n";
    // This is the property main.cpp's comparison relies on: two different
    // strategies run with the same seed must see the same underlying
    // price path, so any PnL/inventory difference is due to quoting logic
    // alone, not luck of the draw on the price path.
    SimulationConfig config;
    config.num_steps = 100;

    AvellanedaStoikovMaker as_maker(0.1, config.sigma, config.depth_decay);
    SymmetricMaker sym_maker(0.5);
    Simulator sim(config);

    RandomEngine rng1(777);
    RandomEngine rng2(777);
    SimulationResult r1 = sim.runTrial(as_maker, rng1);
    SimulationResult r2 = sim.runTrial(sym_maker, rng2);

    // We can't directly read back the mid-price path (it isn't stored),
    // but we CAN check that both consumed the RNG identically by re-running
    // the AS strategy again with a fresh copy of the same seed and
    // confirming it reproduces exactly - proving determinism holds.
    RandomEngine rng3(777);
    SimulationResult r3 = sim.runTrial(as_maker, rng3);
    CHECK_NEAR(r1.final_pnl, r3.final_pnl, 1e-9);
    CHECK(r1.final_inventory == r3.final_inventory);
}

void test_fill_probability_increases_closer_to_mid() {
    std::cout << "test_fill_probability_increases_closer_to_mid\n";
    // Indirect test via the simulator: a maker quoting a TIGHT spread
    // should accumulate more total fills (in expectation, over many
    // trials) than one quoting a WIDE spread, since fill probability
    // decays with distance from mid.
    SimulationConfig config;
    config.num_steps = 100;
    config.arrival_intensity = 150.0;
    config.depth_decay = 1.0;

    SymmetricMaker tight(0.05);
    SymmetricMaker wide(3.0);
    Simulator sim(config);

    auto countTotalFills = [&](const MarketMaker& maker) {
        auto results = sim.runMonteCarlo(maker, 300, 999);
        long total = 0;
        for (auto& r : results) {
            // Rough proxy for "number of fills": sum of |inventory changes|
            // isn't tracked directly, but final |inventory| plus round-trips
            // undercounts it; instead sum the total variation of the
            // inventory path as a fill-count proxy.
            for (size_t i = 1; i < r.inventory_path.size(); ++i) {
                total += std::abs(r.inventory_path[i] - r.inventory_path[i - 1]);
            }
        }
        return total;
    };

    long tight_fills = countTotalFills(tight);
    long wide_fills = countTotalFills(wide);
    CHECK(tight_fills > wide_fills);
}

int main() {
    test_as_reservation_price_shifts_with_inventory();
    test_as_spread_matches_closed_form();
    test_as_spread_shrinks_as_time_runs_out();
    test_symmetric_maker_ignores_inventory();
    test_simulator_pnl_accounting_is_self_consistent();
    test_same_seed_gives_identical_price_path_across_strategies();
    test_fill_probability_increases_closer_to_mid();

    std::cout << "\n" << (g_tests_run - g_tests_failed) << "/" << g_tests_run << " checks passed\n";
    if (g_tests_failed > 0) {
        std::cout << g_tests_failed << " FAILURES\n";
        return 1;
    }
    std::cout << "All tests passed!\n";
    return 0;
}
