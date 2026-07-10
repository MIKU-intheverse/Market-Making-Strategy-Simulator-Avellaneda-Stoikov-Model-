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

## Known simplifications (and why)

- **No real limit order book** — fills are modeled via a distance-decaying
  Poisson intensity, not by matching against a simulated book of other
  participants' orders. This is the same simplification the original
  Avellaneda-Stoikov paper uses for its own numerical experiments; a full
  LOB simulation is a natural (much larger) extension.
- **No adverse selection / informed order flow** — all incoming orders are
  equally likely regardless of whether the price is about to move against
  the quote. Real market making has to account for informed counterparties;
  modeling that would mean correlating fill probability with subsequent
  price drift, which is a meaningful next step, not a small tweak.
- **Independent bid/ask fill draws** — real fills can be correlated
  (e.g. a large aggressive order can sweep through several levels). Treating
  them independently is standard in this simplified intensity-based model,
  but is a known departure from a fully realistic LOB.
- **Single asset, no latency modeling** — no network/queue-position effects,
  which matter a great deal in real HFT market making but would require
  simulating a full matching engine (see the companion order-matching-engine
  project) underneath this to model properly.

## Possible extensions

- Plug this simulator's quote logic into the order-matching-engine project
  as an actual `MarketMaker` client sending real limit orders into a live
  order book, instead of a standalone Poisson fill model
- Add a rolling-volatility estimator instead of a fixed `sigma`, so the
  strategy adapts `gamma`/spread to realized vol in real time
  (a `MarketMaker::reset()` hook already exists for stateful strategies)
- Multi-asset market making with correlated price processes and portfolio-level
  (not just per-asset) inventory risk
- A proper adverse-selection-aware fill model, correlating fill probability
  with the sign of the next price move

## Credits

The optimal quoting formulas implemented here follow the published,
closed-form result from Avellaneda, M. & Stoikov, S. (2008),
*"High-frequency trading in a limit order book,"* Quantitative Finance,
8(3), 217-224 — a well-known, publicly documented result in the market
microstructure literature. All code in this repository is an original
implementation written for this project.
