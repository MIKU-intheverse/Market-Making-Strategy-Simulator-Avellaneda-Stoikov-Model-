#pragma once

#include "MarketMaker.h"
#include <cmath>

/// Implements the closed-form optimal quotes from Avellaneda & Stoikov
/// (2008), "High-frequency trading in a limit order book". This is the
/// canonical inventory-risk-aware market making model: instead of quoting
/// symmetrically around the mid-price, it shifts its "reservation price"
/// away from the mid based on current inventory, so that as you accumulate
/// a long position you quote more aggressively to sell (and vice versa),
/// pulling inventory back toward zero over time.
///
/// Reservation price:  r = s - q * gamma * sigma^2 * (T - t)
/// Optimal spread:      delta = gamma * sigma^2 * (T - t) + (2/gamma) * ln(1 + gamma/k)
/// Quotes:              bid = r - delta/2,  ask = r + delta/2
///
/// where:
///   s      = current mid-price
///   q      = current inventory (signed)
///   gamma  = risk aversion (higher = more aggressive inventory management)
///   sigma  = mid-price volatility
///   k      = order book liquidity/depth decay parameter (see Simulator's
///            fill-intensity model, which uses the same k)
///   T - t  = remaining time in the trading horizon
class AvellanedaStoikovMaker : public MarketMaker {
public:
    AvellanedaStoikovMaker(double gamma, double sigma, double k)
        : gamma_(gamma), sigma_(sigma), k_(k) {}

    Quote computeQuotes(const MarketState& state) const override {
        double time_remaining = state.horizon - state.time;
        double reservation_price =
            state.mid_price - state.inventory * gamma_ * sigma_ * sigma_ * time_remaining;
        double spread =
            gamma_ * sigma_ * sigma_ * time_remaining + (2.0 / gamma_) * std::log(1.0 + gamma_ / k_);

        Quote q;
        q.bid = reservation_price - spread / 2.0;
        q.ask = reservation_price + spread / 2.0;
        return q;
    }

    std::string name() const override { return "Avellaneda-Stoikov"; }

    // Exposed for tests: lets us check the formula directly without
    // running a full simulation.
    double gamma() const { return gamma_; }
    double sigma() const { return sigma_; }
    double k() const { return k_; }

private:
    double gamma_;  // risk aversion
    double sigma_;  // mid-price volatility (must match Simulator's sigma)
    double k_;      // order book depth decay (must match Simulator's k)
};
