# Phase 11B Report (`icpc-routing`)

Completed `2026-12-13` using [tools/gen_planted.py](file:///C:/Users/omar%20farooq%20anis/OneDrive/Attachments/Desktop/CP/CP/Huewi%20CP/icpc-routing/tools/gen_planted.py) and [tools/eval_planted.py](file:///C:/Users/omar%20farooq%20anis/OneDrive/Attachments/Desktop/CP/CP/Huewi%20CP/icpc-routing/tools/eval_planted.py) against `src/solve.cpp` (`best_40.634230.cpp`), without modifying any solver. Full per-instance data is saved in [results/p11b_planted.csv](file:///C:/Users/omar%20farooq%20anis/OneDrive/Attachments/Desktop/CP/CP/Huewi%20CP/icpc-routing/results/p11b_planted.csv).

---

## 1. Suite Validation (`243` Planted-Optimum Instances)
- Grid: `N in {30, 150, 500}` x `3` DAG densities (`low = 0.5N`, `med = 3N`, `high = 0.35*max` for `N<=60` else `12N`) x `3` window widths (`w5 = 5%`, `w20 = 20%`, `w100 = N`) x `3` budget factors (`B100 = 1.00*Cost(H)`, `B105 = 1.05*Cost(H)`, `B150 = 1.50*Cost(H)`) x `3` seeds = `243` instances.
- Hidden order `H` is sorted by Smith's rule (`pin/O` descending, `O=0` first), with `S[H[k]][H[k+1]] = 100`, `R[H[k]][H[k+1]] = 0`, and background `S in [0, 40]`, `R in [0.3, 1.0]`.
- `tools/validate_input.py`: **`243/243 OK`**.
- `tools/my_scorer.exe` on `H`: **`243/243 VALID`**, max `|points(H) - opt_points|` = `0.000000497`.

---

## 2. `score / optimum` Results (`src/solve.cpp`, `TIME_SCALE = 1.0` and `0.5`)

- **Overall (`243` instances)**:
  - `TIME_SCALE = 1.0`: `243/243` valid, `mean_ratio = 0.999945`, `min_ratio = 0.991441`, **`0/81` combinations below `0.99`**.
  - `TIME_SCALE = 0.5`: `243/243` valid, `mean_ratio = 0.999374`, `min_ratio = 0.964318`, **`2/81` combinations below `0.99`** (`n500_low_w100_B150` and `n500_low_w100_B105`).
- **`N=30` (`27/27` combinations) and `N=150` (`27/27` combinations)**:
  - Every single combination (`54/54`, `162/162` instances) achieved exact **`mean = 1.000000, min = 1.000000`** at both `TIME_SCALE = 1.0` and `0.5`.

### `N=500` Per-Combination Table (`27` Combinations, `3` Seeds Each)

| Combination | `TS=1.0` Mean | `TS=1.0` Min | `TS=0.5` Mean | `TS=0.5` Min | Flag (`<0.99` mean) |
|---|---:|---:|---:|---:|---|
| `n500_low_w5_B100` | 1.000000 | 1.000000 | 1.000000 | 1.000000 | — |
| `n500_low_w5_B105` | 1.000000 | 1.000000 | 1.000000 | 1.000000 | — |
| `n500_low_w5_B150` | 1.000000 | 1.000000 | 1.000000 | 1.000000 | — |
| `n500_low_w20_B100` | 1.000000 | 1.000000 | 0.996664 | 0.989991 | — |
| `n500_low_w20_B105` | 1.000000 | 1.000000 | 0.995003 | 0.985010 | — |
| `n500_low_w20_B150` | 1.000000 | 1.000000 | 1.000000 | 1.000000 | — |
| `n500_low_w100_B100` | 1.000000 | 1.000000 | 1.000000 | 1.000000 | — |
| `n500_low_w100_B105` | 0.998401 | 0.995202 | **0.987939** | 0.979239 | **`<0.99` (`TS=0.5`)** |
| `n500_low_w100_B150` | 0.997147 | 0.991441 | **0.977028** | 0.964318 | **`<0.99` (`TS=0.5`)** |
| `n500_med_w5_*` (all 3 `B`) | 1.000000 | 1.000000 | 1.000000 | 1.000000 | — |
| `n500_med_w20_*` (all 3 `B`) | 1.000000 | 1.000000 | 1.000000 | 1.000000 | — |
| `n500_med_w100_B100` | 1.000000 | 1.000000 | 1.000000 | 1.000000 | — |
| `n500_med_w100_B105` | 1.000000 | 1.000000 | 0.998042 | 0.994125 | — |
| `n500_med_w100_B150` | 1.000000 | 1.000000 | 0.994633 | 0.983898 | — |
| `n500_high_*` (all 9 combos) | 1.000000 | 1.000000 | 1.000000 | 1.000000 | — |

---

## 3. Worst 5 Combinations: Factor Decomposition & Planted Pair Share

*(At `TIME_SCALE = 1.0`, only 2 combinations were `< 1.000000`; the remaining 3 in the worst-5 list are tied at `1.000000`.)*

### `TIME_SCALE = 1.0`
| Combination | Ratio (Min) | Ours `(Q+G)/U` / `Opt` | Ours `exp(-Cost/B)` / `Opt` | Ours `exp(-0.002E)` / `Opt` | Planted Pair Share |
|---|---:|---|---|---|---:|
| `n500_low_w100_B150` | 0.997147 (0.991441) | `0.998485` / `1.000000` | `0.513312` / `0.513417` | `0.998859` / `1.000000` | **0.9973** |
| `n500_low_w100_B105` | 0.998401 (0.995202) | `0.999347` / `1.000000` | `0.385654` / `0.385821` | `0.999484` / `1.000000` | **0.9987** |
| `n500_low_w5_B150` *(tied)* | 1.000000 (1.000000) | `1.000000` / `1.000000` | `0.513417` / `0.513417` | `1.000000` / `1.000000` | 1.0000 |
| `n150_low_w20_B105` *(tied)* | 1.000000 (1.000000) | `1.000000` / `1.000000` | `0.385821` / `0.385821` | `1.000000` / `1.000000` | 1.0000 |
| `n500_high_w5_B150` *(tied)* | 1.000000 (1.000000) | `1.000000` / `1.000000` | `0.513417` / `0.513417` | `1.000000` / `1.000000` | 1.0000 |

### `TIME_SCALE = 0.5`
| Combination | Ratio (Min) | Ours `(Q+G)/U` / `Opt` | Ours `exp(-Cost/B)` / `Opt` | Ours `exp(-0.002E)` / `Opt` | Planted Pair Share |
|---|---:|---|---|---|---:|
| `n500_low_w100_B150` | 0.977028 (0.964318) | `0.988680` / `1.000000` | `0.511817` / `0.513417` | `0.991277` / `1.000000` | **0.9806** |
| `n500_low_w100_B105` | 0.987939 (0.979239) | `0.993888` / `1.000000` | `0.385378` / `0.385821` | `0.995145` / `1.000000` | **0.9893** |
| `n500_med_w100_B150` | 0.994633 (0.983898) | `0.997123` / `1.000000` | `0.513198` / `0.513417` | `0.997912` / `1.000000` | **0.9953** |
| `n500_low_w20_B105` | 0.995003 (0.985010) | `0.997710` / `1.000000` | `0.385756` / `0.385821` | `0.997441` / `1.000000` | **0.9960** |
| `n500_low_w20_B100` | 0.996664 (0.989991) | `0.998185` / `1.000000` | `0.367879` / `0.367879` | `0.998470` / `1.000000` | **0.9973** |

---

## 4. Likely Cause of the Gap & Top 3 Suggestions

### Likely Cause
1. **High-budget Q1 scrambling + incomplete long-range reassembly**: Every gap occurs on `N=500` with loose windows (`w100` / `w20`) and sparse DAG (`low` / `med`). Paradoxically, `B150` (50% budget slack) is harder than `B100` (`1.000000` across almost all combinations) because EDF initializes directly near Smith's order `H`, whereas `B150` allows Q1 SA to accept high-Cost, non-adjacent block/swap moves that break ~1–2% of the planted `S=100` chains; at `TS=0.5`, SA runs out of time with `~0.4–1.9%` of planted pairs still broken (`pair_share = 0.9806–0.9960`), losing roughly equally on `(Q+G)/U` (`-1.13%`) and `exp(-0.002E)` (`-0.87%`) while `exp(-Cost/B)` is already within `0.31%` of optimum.
2. **One-sided `cand` move (`15%`, `top_succ` only) & 150 ms dead polish**: `solve.cpp` lacks `top_pred`, allocates only 15% weight to `cand`, and spends 150 ms in random `hc` polish instead of SA. A spot-check of `exp_p11_mix.cpp` (seed 1) on the 6 `n500_low_w100_{B105,B150}` instances already recovers exact `1.000000` on `B150_s1` (`TS=1.0` & `0.5`) and `B105_s0` (`TS=0.5`), and improves `B150_s0` and `B150_s2` at `TS=0.5`.

### Top 3 Suggestions (with Evidence)
1. **Adopt `exp_p11_mix`-style bidirectional candidate moves (`top_succ` + `top_pred`, `70/5/25`, `15 ms` polish) with Cost-safe `tightB100` guarding**:
   - *Evidence*: `exp_p11_mix` beat `solve.cpp` by `+0.1230` (`VAL 1.0`), `+0.1658` (`VAL 0.5`), `+0.1366` (`TRAIN 1.0`), and `+0.1328` (`TRAIN 0.5`) — including `+0.31–0.36` on `loose` and `+0.19–0.28` on `wide-intervals`, the exact real-suite counterparts of `n500_low_w100_B150` — and recovered `1.000000` on planted `B150_s1` / `B105_s0` where `solve.cpp` dropped to `0.989–0.996`. Guarding `cand` proposals when headroom `(B - Cost)/B < 0.01` (e.g. rejecting/down-weighting `dCost > 0` `cand` proposals on `tightB100`) will resolve `exp_p11_mix`'s single blocker (`VAL 1.0` `tightB100 = -0.1525`).
2. **Add chain/block-stitching `cand` moves (moving a maximal `S`-high contiguous run `[l..r]` together before/after its top `S` partner)**:
   - *Evidence*: In `n500_low_w100_B150` at `TS=0.5`, `98.06%` of planted pairs are already formed — meaning the solution consists of ~10 intact planted sub-chains separated by ~10 broken joins. Single-agent `cand` moves break a sub-chain if they move one endpoint alone, whereas moving an entire contiguous sub-chain `[l..r]` (of length `2..20` with high internal `S`) directly before `top_succ[p[r]]` or after `top_pred[p[l]]` stitches two intact chains in 1 step!
3. **Avoid `REPAIR_SOFT_MS = 1500` borderline timeouts on `tightB100` (`first_ok_ms = 1172–1377 ms` on `n30_s0`)**:
   - *Evidence*: Phase 11A observed `tightB100_n30_s0.in` spending `1172–1377 ms` in `REPAIR` and timing out 1/198 on `exp_p11_combo` under 4-worker contention. Making `repair_cost_descent` slightly faster or allowing `REPAIR_SOFT_MS = 1800` when `n <= 60` eliminates rare repair timeouts without affecting larger instances.
