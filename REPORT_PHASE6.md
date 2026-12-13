# Phase 6 Report (`icpc-routing`)

Completed `2026-12-13`: investigated the judge timing discrepancy, verified `exp_p5_fix.cpp` with a sequential 2-seed paired test, passed all promotion gates to update [src/solve.cpp](src/solve.cpp) and [src/submit.cpp](src/submit.cpp), and measured `Cost` headroom across all 90 `data/val/` instances.

---

## A. Timing Mystery ([REPORT_TIMING.md](REPORT_TIMING.md))

- **Early exits audited**: only empty EOF (`N<=0`), invalid DAG / infeasible EDF (`return 1`), repair (`Cost <= B` or `1500/3500 ms` caps, never skipping SA), `N < 2`, `dl.past(4000/4150)` / `dl.safety_hit(4350)`, and polish skip when `st.cost > B` (`4000 ms`, never `1.4–2.7 s`).
- **`data/val` + `data/train` (`189` instances, `exp_p6_timing.cpp -DDEBUG`)**: **`0/189`** finished below `4100 ms` internal wall time (`min = 4150.00 ms`, `max = 4150.06 ms`, `189/189 SEARCH_DEADLINE_4150`).
- **Solo vs 24 CPU hogs (`10` instances)**:
  - Solo: `wall_ms = 4150.01–4150.03 ms`, `os_cpu_ms = 4078.12–4140.62 ms`.
  - Contended (`24` busy loops): `wall_ms = 4150.03–4228.44 ms` (`SEARCH_DEADLINE_4150`), while `os_cpu_ms` (`GetProcessTimes`) dropped to **`796.88–2984.38 ms`**.
- **Conclusion**: **`(a) judge measurement (CPU vs wall)`**. `steady_clock` counts real wall clock (`4150 ms`), while under shared Codeforces judge load the process accumulates `1.4–2.7 s` of scheduled CPU time, which is what the judge reports.

---

## B. Paired Safety Test (`src/solve.cpp` vs `src/exp_p5_fix.cpp`, Seeds `1` & `2` Sequentially on `data/val/`)

| Family | Cnt | `Cur_S1` | `Fix_S1` | `Cur_S2` | `Fix_S2` | Paired `Fix-Cur` | SE |
|---|---:|---:|---:|---:|---:|---:|---:|
| `cost-heavy` | 9 | 38.149387 | 38.098659 | 38.210775 | 38.140543 | -0.060480 | 0.025356 |
| `dense-dag` | 9 | 39.220084 | 39.245447 | 39.280914 | 39.260424 | +0.002437 | 0.028526 |
| `gain-heavy` | 9 | 51.092979 | 51.067259 | 51.060691 | 51.072178 | -0.007116 | 0.009107 |
| `loose` | 9 | 63.335936 | 63.231045 | 63.356586 | 63.486453 | +0.012488 | 0.044526 |
| `maxvals` | 9 | 52.308977 | 52.374985 | 52.227319 | 52.319837 | +0.079263 | 0.040079 |
| `narrow-intervals` | 9 | 32.605676 | 32.603905 | 32.606562 | 32.603260 | -0.002537 | 0.002080 |
| `risk-heavy` | 9 | 15.098816 | 15.094010 | 15.101250 | 15.098518 | -0.003769 | 0.009061 |
| `tight` | 9 | 35.519605 | 35.506466 | 35.561661 | 35.506550 | -0.034124 | 0.045022 |
| `tightB100` | 3 | 27.477708 | 27.224793 | 27.127371 | 27.369570 | -0.005357 | 0.085835 |
| `tightB101` | 3 | 28.792067 | 28.804968 | 28.773356 | 28.875942 | +0.057744 | 0.035393 |
| `tightB105` | 3 | 30.377503 | 30.400005 | 30.515344 | 30.533080 | +0.020119 | 0.011877 |
| `wide-intervals` | 9 | 51.282545 | 51.190850 | 51.229512 | 51.235431 | -0.042888 | 0.063839 |
| **OVERALL** | **90** | **40.749643** | **40.722255** | **40.744063** | **40.764939** | **-0.003256** | **0.011153** |

- `90/90` all-valid across all 4 runs; Seed 1 `Fix-Cur = -0.027388 +/- 0.015867`, Seed 2 `Fix-Cur = +0.020877 +/- 0.016148`, **Paired mean = `-0.003256 +/- 0.011153`**.
- **Verdict**: The apparent `0.07` drop in Phase 5 was **pure seed/clock noise** (`t = -0.29`, completely indistinguishable from `0`). On the 81/90 instances where `EDF` already satisfies `Cost <= B`, `repair_cost_descent` never runs, and on `tightB` the fix slightly helped overall (`tightB100 -0.005`, `tightB101 +0.058`, `tightB105 +0.020`).

---

## C. Promotion Gates & Clean Build

All gates passed for `src/exp_p5_fix.cpp`:
- **`data/train` (`bench.sh 1.0x`)**: `99/99 VALID`, `0` TLE, avg **`39.318006`** (`+0.138121` vs `39.179885`).
- **`data/val` (`bench.sh 1.0x`)**: `90/90 VALID`, `0` TLE, single run `40.634230`, 2-seed paired mean `40.743597` (`-0.003256` vs `cur`, well within `0.06` noise).
- **`data/` (`bench.sh 1.0x`)**: `22/22 VALID` (`31.693595`, fixing both `reg_ora2_n500` cases).
- **Oracles 1 & 2**: **`240/240 VALID`** (`120/120` + `120/120`, max `first_ok_ms = 17.72 / 266.26 ms`).
- **`stress.sh 500 12345`**: `0/502` invalid, valid avg ratio `0.999976`.
- **`TEST_DELTAS` & `TEST_FEAS` (`1e6`)**: `0` mismatches each.
- **`timing_audit.py`**: `70/70 VALID`, `max_internal = 4150.03 ms` (`<= 4400 ms`), `NOISY_MAX = 4150.04 ms`.
- **Promoted**: Copied to `src/solve.cpp` and `src/best_40.634230.cpp` (preserving `src/best_40.703823.cpp`). Regenerated `src/submit.cpp` (`44,435` bytes, `0` warnings under `g++ -O2 -std=c++17 -Wall -Wextra`, zero `getenv`/`TIME_SCALE`/`DEBUG`/`TEST_`/`stderr`/Windows calls), matching `src/solve.cpp` **`10/10` byte-identically** on stdout with single `\n` and empty `stderr`.

---

## D. Cost Headroom Diagnostic (`data/val/`, 90 instances, `1.5 s MINCOST_ONLY`)

| Family | Cnt | Mean Score | Mean Headroom | Mean `Cost/B` | Mean `C_min/B` |
|---|---:|---:|---:|---:|---:|
| `cost-heavy` | 9 | 38.122878 | +1.823200 | 0.80168 | 0.75482 |
| `dense-dag` | 9 | 39.300097 | +0.847218 | 0.66298 | 0.64170 |
| `gain-heavy` | 9 | 51.043312 | +1.260041 | 0.58959 | 0.56524 |
| `loose` | 9 | 63.328495 | +2.041244 | 0.31011 | 0.27835 |
| `maxvals` | 9 | 52.266059 | -0.000000 | 0.50000 | 0.50000 |
| `narrow-intervals` | 9 | 32.604213 | +0.275384 | 0.66716 | 0.65986 |
| `risk-heavy` | 9 | 15.092400 | +0.417806 | 0.59188 | 0.56373 |
| `tight` | 9 | 35.505621 | +1.545499 | 0.86928 | 0.82614 |
| `tightB100` | 3 | 27.364836 | +0.180863 | 1.00000 | 0.99370 |
| `tightB101` | 3 | 28.773438 | +0.468478 | 0.99983 | 0.98383 |
| `tightB105` | 3 | 30.475405 | +1.613787 | 0.99800 | 0.94638 |
| `wide-intervals` | 9 | 51.237159 | +2.278628 | 0.52729 | 0.48352 |
| **OVERALL** | **90** | **40.737146** | **+1.124340** | **0.65192** | **0.62480** |

### Suspicious / Notable Findings
- `tight_n30_s5.in` shows **negative headroom (`-0.57485`)**: `Cost = 6552 < C_min = 6674`, meaning `1.5 s` strictly descending `MINCOST_ONLY` (`dCost < 0`) hit a local minimum on `N=30`, whereas SA's uphill exploration reached lower Cost.
- `tightB100_n500_s2.in` has `C_min/B = 0.98375` (`1,780,898 < 1,810,303`, `+0.47463` headroom): `exp_p5_fix` found a lower Cost than the generator's `C*`, yet regular SA stopped repair at `Cost <= B` (`1,810,303`) and got pinned at `Cost/B = 0.99999`.
- `maxvals` shows `0.00000` headroom across all 9 instances because identical `O, pin, pout` make `Cost` permutation-invariant.

---

## E. Top 3 Evidence-Backed Suggestions (Ranked)

1. **Pre-SA `Cost` Margin Descent / Warmup on Budget-Tight Instances (`tightB*` and `tight`):**
   - *Evidence*: On `tightB100_n500_s2.in`, `exp_p5_fix` (`1.5 s MINCOST_ONLY`) reached `C_min/B = 0.98375`, while full `solve.cpp` stopped repair immediately at `Cost/B = 0.99999` leaving `+0.475` Cost headroom (`+1.61` on `tightB105`, `+1.55` on `tight`). Spending ~100–200 ms reducing Cost slightly below `B` before annealing avoids pinning SA against the `rho` penalty wall.
2. **Sidney-Merged Block Construction + `Cost`-Weighted Candidate Moves for `cost-heavy`, `tight`, and `wide-intervals`:**
   - *Evidence*: Step D shows the largest non-zero Cost headrooms on `wide-intervals` (`+2.28`), `loose` (`+2.04`), `cost-heavy` (`+1.82`), and `tight` (`+1.55`), while Step A/Oracle 2 showed non-chain-merged EDF leaves large Cost inefficiencies on `n500` DAGs. Sampling candidate insertions/block-swaps weighted by negative `dCost` alongside `(S, R)` directly targets the `0.03–0.05 * B` gap on `N=500`.
3. **Adaptive Q3/Q4 Cooling Schedule & `best_feasible` Partial Reheat on `N=500`:**
   - *Evidence*: Step C measured `StdDev = 0.000000` on all 4 `N=30` instances vs `0.149–0.256` on `N=500`, consistent with Stage 3's `+0.774` gain at `TIME_SCALE=10` and `tight_n30_s5`'s SA escape (`6552 < 6674`). Reheating `T` mildly from `best_feasible` late in the run should harvest more of the `N=500` variance into higher means.
