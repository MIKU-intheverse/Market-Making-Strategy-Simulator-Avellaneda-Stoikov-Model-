# Market Making Simulator (Avellaneda-Stoikov)

A C++ Monte Carlo simulator comparing **inventory-aware optimal market
making** (Avellaneda & Stoikov, 2008) against a **naive symmetric quoting
strategy**, under a shared stochastic price process and Poisson fill
model. Built to demonstrate the specific skills a market-making-focused
quant role cares about: probability/stochastic modeling, inventory risk
management, and statistical evaluation (Sharpe, variance) — not just
"can write C++."

## The model

**Mid-price**: simple Brownian motion, `dS = sigma * dW` — no drift, so
any PnL difference between strategies comes from *how they trade*, not
from predicting direction.

**Market maker's problem**: post a bid and an ask around the mid-price.
Too wide → few fills, little profit. Too tight → lots of fills, but you
accumulate inventory that a subsequent adverse price move can hurt badly.
Avellaneda-Stoikov solves this with a closed-form optimal quote:

```
reservation price:  r = s - q * gamma * sigma^2 * (T - t)
optimal spread:      delta = gamma * sigma^2 * (T - t) + (2/gamma) * ln(1 + gamma/k)
quotes:              bid = r - delta/2,  ask = r + delta/2
```

- `q` (inventory) pulls the reservation price away from mid — long
  inventory shifts quotes DOWN (encouraging sells to unwind), short
  inventory shifts them UP.
- `gamma` is risk aversion: gamma=0 collapses to a symmetric strategy that
  never reacts to inventory (that's exactly what `SymmetricMaker` is —
  the gamma-blind special case, used here as the baseline).
- The spread shrinks as `t -> T`: less remaining time means less risk of
  an adverse move hurting an open position, so the strategy can afford to
  quote tighter near the end of the horizon.

**Fill model**: orders arrive as a Poisson process whose intensity decays
exponentially with distance from mid — `lambda(delta) = A * exp(-k * delta)`,
the same simplified order-book-depth model used in the original paper's
numerical experiments. Each discrete time step, the bid and ask each have
an independent probability `1 - exp(-lambda*dt)` of being hit.

## Why this comparison design is fair

Both strategies are run with the **same RNG seed per trial**, and the
simulator always draws the same number of random values per step (two
fill coin-flips, one price increment) regardless of which strategy is
running or whether a fill happened — so two strategies given the same
seed see byte-for-byte the same mid-price path. Any difference in
PnL/inventory is therefore attributable purely to the quoting logic, not
to lucky/unlucky price draws. This determinism is checked directly in
`tests/test_marketmaker.cpp`.

The naive baseline is also given the **same half-spread the AS strategy
quotes at t=0**, so the comparison isolates "inventory-aware skewing" as
the only real difference — not "one strategy just happens to quote
wider."

## Results (5000 Monte Carlo trials, default config)

```
Avellaneda-Stoikov     mean PnL=57.31   std=6.42    Sharpe=8.93   avg max|inv|=4.1   worst-case|inv|=11
Symmetric (naive)      mean PnL=60.76   std=13.00   Sharpe=4.67   avg max|inv|=9.2   worst-case|inv|=34
```

This is the textbook result, reproduced empirically: the naive strategy
has slightly *higher* mean PnL (it takes on more risk and gets paid for
it, on average) but roughly **2x the standard deviation** and **3x the
worst-case inventory** of the inventory-aware strategy. Avellaneda-Stoikov
trades a small amount of expected return for a large reduction in risk —
almost double the Sharpe ratio. This is precisely the tradeoff a
risk-managed market-making desk cares about: consistent, controlled PnL
beats a higher-variance strategy with fatter tail risk, even at a similar
average return.

## Project layout

```
include/
  MarketState.h            Quote & MarketState structs shared everywhere
  MarketMaker.h             Strategy interface (computeQuotes, name)
  AvellanedaStoikovMaker.h  Inventory-aware optimal quoting
  SymmetricMaker.h          Naive fixed-spread baseline
  Simulator.h               SimulationConfig/Result + Simulator class
  RandomEngine.h             Seedable RNG wrapper (determinism)
  Stats.h                    mean/stddev/Sharpe helpers
src/
  Simulator.cpp              Price path + fill model + PnL/inventory tracking
  main.cpp                   Runs the 5000-trial Monte Carlo comparison, writes CSV
tests/
  test_marketmaker.cpp        7 tests, 16 assertions — formula correctness,
                               determinism, PnL accounting, comparative behavior
```

## Running it

```bash
make test   # builds + runs the unit test suite
make run    # builds + runs the 5000-trial Monte Carlo comparison
```

`make run` also writes `sample_trial.csv` (per-step PnL and inventory for
one representative trial from each strategy) if you want to plot it
yourself in a spreadsheet or a quick Python script.
