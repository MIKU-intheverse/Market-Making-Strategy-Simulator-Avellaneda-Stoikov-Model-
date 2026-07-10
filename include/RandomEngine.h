#pragma once

#include <random>
#include <cstdint>

/// Thin wrapper around a Mersenne Twister engine. Centralizing this in one
/// place means every random draw in the simulator (price moves, fill
/// coin-flips) comes from a single reproducibly-seeded source, so a whole
/// Monte Carlo run can be replayed exactly given the same seed — important
/// for debugging a "why did trial #482 blow up inventory" kind of question.
class RandomEngine {
public:
    explicit RandomEngine(uint64_t seed) : rng_(seed) {}

    // Standard normal draw, used for the mid-price's Brownian increment.
    double normal(double mean, double stddev) {
        std::normal_distribution<double> dist(mean, stddev);
        return dist(rng_);
    }

    // Uniform(0,1) draw, used for Poisson-thinning fill decisions.
    double uniform01() {
        std::uniform_real_distribution<double> dist(0.0, 1.0);
        return dist(rng_);
    }

private:
    std::mt19937_64 rng_;
};
