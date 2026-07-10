#pragma once

#include "MarketState.h"
#include <string>

/// Interface implemented by every quoting strategy. The simulator only
/// depends on this interface, so adding a new strategy (e.g. a different
/// inventory model, or a real ML-based fair-value estimator) never
/// requires touching Simulator.cpp.
class MarketMaker {
public:
    virtual ~MarketMaker() = default;
    virtual Quote computeQuotes(const MarketState& state) const = 0;
    virtual std::string name() const = 0;

    // Called once per simulated trial before the time loop starts, so
    // stateful strategies (none of the two here need it, but a real
    // strategy might track rolling volatility estimates) have a hook to
    // reset internal state between independent Monte Carlo trials.
    virtual void reset() {}
};
