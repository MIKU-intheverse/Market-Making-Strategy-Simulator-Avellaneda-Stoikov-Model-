#pragma once

/// Snapshot of everything a market-making strategy needs to decide its
/// quotes at one instant in time.
struct MarketState {
    double mid_price;     // current simulated mid-price s_t
    double time;          // current simulation time t, in [0, T]
    double horizon;        // T, the total simulation horizon (e.g. one trading day)
    int    inventory;      // current signed inventory q_t (+long, -short)
};

/// A two-sided quote: where we're willing to buy (bid) and sell (ask).
struct Quote {
    double bid;
    double ask;

    double half_spread() const { return (ask - bid) / 2.0; }
    double reservation_price() const { return (ask + bid) / 2.0; }
};
