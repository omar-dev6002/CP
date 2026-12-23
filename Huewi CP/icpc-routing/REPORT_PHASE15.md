# Phase 15 Promotion Report (`exp_p15_final` -> `src/solve.cpp` / `src/submit.cpp`)

## 1. Summary of Changes Promoted
Rebased onto `src/exp_p14_cc_nab5_ep.cpp` (`Metropolis-before-feasibility`, Padé `[3/3]` `fast_log1p_small`, `neg_log_table`, flat `slackL`/`slackR`, 4-endpoint slack prefilter, and `nab5`), Phase 15 introduced four verified improvements in `src/exp_p15_final.cpp`:

1. **Compact Edge Matrix & Deterministic Multi-Tier `SOP-3-exchange` Polish (`exp_p15_sop3`)**:
   - Replaced `struct SR { int32_t s, r; }` (`2.0 MB`) with packed `uint32_t sr` (`(s << 12) | r`, `1.0 MB`), halving hot edge-table cache footprint.
   - Replaced the dead `15 ms` random HC (`hc_acc = 0`) with a deterministic multi-tier `SOP-3-exchange` sweep (exact prefix/suffix bitset `L_succ`/`R_pred` + slack-pruned scan: short `<= 6` forward/backward passes, candidate-cut macro pass, and `dont_look` unfiltered pass).
2. **Three-Piece Crystallization Plateau Cooling (`exp_p15_plateau`)**:
   - Replaced open-loop `0.01^t` (which froze Q3/Q4 at `N=500`) with `[0, 0.35]: T0 -> 0.18*T0`, `[0.35, 0.90]: 0.18*T0 -> 0.045*T0`, and `[0.90, 1.0]: 0.045*T0 -> 0.005*T0`, unfreezing Q3/Q4 without overheating.
3. **Zero-Overhead Conditional Augmented Lagrangian & Exact-`dCost` Candidates (`exp_p15_tightal`)**:
   - `if constexpr (TIGHT_AL)` switches dynamically only when `repair_needed || Cost >= 0.97*B` (or mid-run at `Cost >= 0.98*B`), enabling smooth dual shadow price `lambda` + `12 old + 6 (S,R) + 6 exact-dCost` candidates while leaving loose/normal runs at maximum IPS with zero ABI stack spill.
4. **Antichain `K=24` `LAPJV` Disjoint-Cycle Compound Neighborhood (`exp_p15_final`)**:
   - Non-adjacent slot matching (`K <= 24`, precedence antichain + linear fixed-backbone Cost + `O(K^2)` exact cross-term & `(G, E)` verification + disjoint cycle decomposition).
   - Used both as strictly-improving stagnation restarts (`tmp_st` from `best_feas_p`, `10` draws with `noise=0, tau=0` — only committed when strictly beating `best_feas_obj`) and as a `40`-draw post-SA polish (`polish_ms = 10.0 ms` / `0.006 * search_ms`) interleaved with `SOP-3` sweeps.

## 2. Head-to-Head Ablation & Rejected Probes (`probe12`, `TIME_SCALE=1.0`)
Compared against `exp_p14_cc_nab5_ep` (`24/24` valid):
- `exp_p14_reheat2`: `-0.115379` (`tightB100 -0.814973`) — **rejected**
- `exp_p14_wcand`: `-0.053488` (`-8.7%` IPS, `tightB100 -0.858479`) — **rejected**
- `exp_p14_tpow`: `+0.013608` (`REAL_LIKE +0.054744`, `-3.6%` IPS) — superseded by plateau
- `exp_p15_sop3`: `+0.085736 ± 0.045989` (`+7.1%` IPS)
- `exp_p15_plateau`: **`+0.214341 ± 0.038395`** (`+8.0%` IPS, 12/12 families positive)
- `exp_p15_thermo` (`0.20->0.003` thermostat): `-0.666915 ± 0.186270` (`-6.4%` IPS, overheated) — **rejected**

Head-to-head against `exp_p15_plateau` (`24/24` valid):
- `exp_p15_tightal`: `+0.084302 ± 0.077133` (`+2.7%` IPS; earlier run `+0.098068 ± 0.058804`)
- **`exp_p15_final`**: **`+0.097739 ± 0.059755`** (`REAL_LIKE +0.109156 ± 0.080036`, `tightB100 +0.704534`, `+3.1%` IPS) — **selected**

Also tested and rejected along the way:
- `exp_p15_costcand` (`5% cslide` + `dCost` cands) and `exp_p15_auglag`: `-11.7%..-14.6%` IPS due to `choose_weak_block_start` and 12-arg `eval_sa_delta` stack spills.
- `exp_p15_dyncost`: `-8.4%` IPS and diluted `cost-heavy`/`tight` when `dCost` cands ran below `0.97*B`.

## 3. Full Promotion Gate Results (`exp_p15_final.cpp` vs `src/solve.cpp`)

### Gate (b) Paired Interleaved `N=500` & Pooled `tightB`
- **`val500 @ 1.0`** (`144/144` valid both): **`+0.289151 ± 0.037309`** (`37.440648 -> 37.729799`, `REAL_LIKE +0.268247 ± 0.043582`, `+29.9%` IPS, **12/12 families positive**; `tightB100 +0.866932`, `loose +0.637840`, `maxvals +0.349300`, `wide-intervals +0.347699`, `tight +0.315050`, `narrow-intervals +0.015668`) — **PASS (`>= +0.10`)**
- **`val500 @ 0.5`** (`144/144` valid both): **`+0.355501 ± 0.041504`** (`37.184378 -> 37.539879`, `REAL_LIKE +0.365505 ± 0.052531`, `+31.7%` IPS, **12/12 families positive**) — **PASS (`>= -0.02`)**
- **`train500 @ 1.0`** (`144/144` valid both): **`+0.288195 ± 0.027599`** (`37.396519 -> 37.684714`, `REAL_LIKE +0.279052 ± 0.032007`, `+31.2%` IPS, **12/12 families positive**) — **PASS (`>= -0.05`)**
- **`train500 @ 0.5`** (`144/144` valid both): **`+0.351224 ± 0.037445`** (`37.154155 -> 37.505379`, `REAL_LIKE +0.351520 ± 0.044949`, `+31.5%` IPS, **12/12 families positive**) — **PASS (`>= -0.02`)**
- **`tightb_old`** (`114/114` valid both at each TS): all 3 groups positive (`1.0x`: `tightB100 +0.808294`, `tightB101 +0.046117`, `tightB105 +0.093276`; `0.5x`: `+0.883023`, `+0.091474`, `+0.084416`).
- **`pooled_tightb` (`93` instances)** — **PASS (`>= -0.05`)**:
  - `1.0x`: `ALL_tightB_pooled = +0.476043 ± 0.078019` (`tightB100_all(51) = +0.789405`, `tightB101_all(21) = +0.109429`, `tightB105_all(21) = +0.081635`, `new_500_tightB(36) = +0.319277`, `old_57_tightB(57) = +0.575053`).
  - `0.5x`: `ALL_tightB_pooled = +0.567838 ± 0.087711` (`tightB100_all(51) = +0.913245`, `tightB101_all(21) = +0.191455`, `tightB105_all(21) = +0.105377`, `new_500_tightB(36) = +0.466334`, `old_57_tightB(57) = +0.631946`).
- **Adversarial `stress500` (`48/48` valid)**: **`+0.850572 ± 0.262808`** (`37.365496 -> 38.216068`, `+34.5%` IPS; `pinned10 +3.608500`, `sparse-risk +0.682066`, `zipf-cost +0.392565`, `anti-corr +0.343212`, `clustered +0.077089`, `branch6-dag +0.000000`).

### Gates (a), (c), (d), (e), (f), (g)
- **Sequential `bench_run.py` (`TIME_SCALE=1.0`)**: `data/` (`22/22` valid, avg `31.955699`, max `4150.13 ms`), `data/val/` (`90/90` valid, avg `40.984719` vs previous `40.919120`, max `4150.22 ms`), `data/train/` (`99/99` valid, avg `39.538695`, max `4150.20 ms`).
- **Oracle**: `oracle1 = 120/120` (`MaxFirstOkMs = 34.12`, `min_diff = 0`, `max_diff = 1`); `oracle2 = 120/120` (`MaxFirstOkMs = 575.52`, `min_diff = 0`, `max_diff = 1`).
- **Planted (`243` instances)**: `ts=1.0` `243/243` valid (`mean_ratio = 1.000000`, `min_ratio = 1.000000`); `ts=0.5` `243/243` valid (`mean_ratio = 0.999924`, `min_ratio = 0.989752`).
- **Tiny Stress (`500` + `20` tight `N=2..8` vs brute force, seed `12345`)**: `508/520` feasible, `0` invalid, `1` suboptimal, `Valid avg ratio = 0.999986` (`min_ratio = 0.992922`, `overall_ratio = 0.999988`).
- **Timing Audit (`timing_audit.py`)**: `5x AUDIT max_internal = 4150.18 ms`, `max_wall = 4426.28 ms`, `Over4300 = 0.00`, `pass = True`; `NOISY_MAX max_internal = 4150.10 ms`, `max_wall = 4175.32 ms`, `Over4300 = 0.00`, `pass = True`.
- **Fuzz & `-D_GLIBCXX_DEBUG`**: `TEST_DELTAS` (`1M` -> `279967` applied, `0` mismatches; `_GLIBCXX_DEBUG` `50k` -> `885` applied, `0` mismatches), `TEST_FEAS` (`1M` -> `419284` applied, `0` mismatches; `_GLIBCXX_DEBUG` `50k` -> `20777` applied, `0` mismatches).
- **Promotion & Clean Submission (`src/submit.cpp`)**:
  - Previous `src/solve.cpp` preserved at `src/best_40.919120.cpp`; previous `src/submit.cpp` backed up to `src/submit_prev.cpp`.
  - Stripped and compacted `src/submit.cpp` (`58,955` bytes, `2,297` lines, under Codeforces 64 KB source limit), `0` forbidden regex hits (`DEBUG|TEST_|MINCOST|PROFILE|getenv|TIME_SCALE|stderr|cerr|argv|argc`), `0` compiler warnings under `-O2 -std=c++17 -static -Wall -Wextra -Werror` and `-O2 -std=c++20 -static -Wall -Wextra -Werror`, empty `stderr`, and `VALID` verified on `data/sample1.in`, `data/fail_385.in`, and `data/val500/tightB100_n500_s6.in`.

## 4. Next Step for Codeforces Submission
1. Submit [src/submit.cpp](src/submit.cpp) directly.
2. Optionally run [EXPERIMENT_JUDGE.md](EXPERIMENT_JUDGE.md) (`src/exp_p7_probe.cpp`) on Codeforces Custom Invocation to measure exact judge CPU vs wall throttling before considering a CPU-clock budget upgrade for `submit.cpp`.
