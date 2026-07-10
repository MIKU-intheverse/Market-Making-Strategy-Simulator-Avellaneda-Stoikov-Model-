#pragma once

#include "MarketMaker.h"

/// The naive baseline every "smarter" strategy should be compared against:
/// quote a fixed half-spread around the raw mid-price, and never adjust
/// for inventory. This is what a market maker with no risk model does —
/// it will happily accumulate an arbitrarily large position if the market
/// trends in one direction, because nothing in its quoting logic reacts
/// to inventory at all.
///
/// Comparing this against AvellanedaStoikovMaker in the same simulated
/// market is the whole point of this project: same fill model, same price
/// path, different quoting logic — isolating exactly what inventory-aware
/// quoting buys you (lower variance / smaller max inventory) and what it
/// costs you (usually slightly lower mean PnL, since it quotes a bit wider
/// or skewed away from the naive "optimal" static spread at times).
class SymmetricMaker : public MarketMaker {
public:
    explicit SymmetricMaker(double fixed_half_spread) : fixed_half_spread_(fixed_half_spread) {}

    Quote computeQuotes(const MarketState& state) const override {
        Quote q;
        q.bid = state.mid_price - fixed_half_spread_;
        q.ask = state.mid_price + fixed_half_spread_;
        return q;
    }

    std::string name() const override { return "Symmetric (naive)"; }

private:
    double fixed_half_spread_;
};
