# Phase 10 Report (`icpc-routing`)

Completed `2026-12-13` in `src/exp_p10_*.cpp`, `tools/audit_cand.cpp`, and `tools/windp.cpp`. Baseline for all paired evaluations is `src/solve.cpp` (`best_40.634230.cpp`, `70/15/15` move mix, `150 ms` polish). *(Note: uncommitted `p9b_wp15_*` gate runs from Phase 9B exist in `results/log.csv` and `data/oracle*/results.csv`, while `src/solve.cpp` and `src/submit.cpp` remained at `best_40.634230.cpp`.)*

---

## A. Candidate-List Audit & `exp_p10_weff`

### 1. Code Audit (`src/solve.cpp`)
- **Successor ranking (`src/solve.cpp:982–1004`)**: `top_succ[u]` keeps the top `K = 24` agents `v != u` (skipping only `anc[u][v]`, i.e., `v ->+ u`) maximizing `S[u][v] - r_weight * R[u][v]`, where `r_weight = 0.002 * est_qg` and `est_qg = Q + 50 * max(1, N - 1)`. So `R` **is** used with weight `0.002 * (Q + 50 * max(1, N - 1))` (equivalent to `w_eff` using a fixed estimate `G_est = 50(N-1)` instead of `G_best`).
- **Missing pruning**: Transitive intermediates (`u ->+ w ->+ v`, where `(u, v)` can never be adjacent) and window-incompatible pairs (`r_u + 1 < l_v` or `l_u + 1 > r_v`) are **not** pruned.
- **Predecessor lists**: **Do not exist.** `sample_cand_move` (`src/solve.cpp:555–574`) only inserts `u` immediately *before* a candidate `v` in `top_succ[u]`.

### 2. Coverage on 12 `val` Instances (`TIME_SCALE=10`, Seed 1)
Share of adjacent pairs `(a, b)` in the `TIME_SCALE=10` solution with `b` in `succ_cand[a]`:
- **(i)** Current list (`K=24`, fixed `est_qg`, DAG reverse pruned only)
- **(ii)** `w_eff(a,b) = kappa*S[a][b] - 0.002*R[a][b]` with `kappa = 1/(Q + G_best)`, `K=24`
- **(iii)** Same `w_eff`, `K=48`
- **(iv)** `w_eff` + pruning impossible adjacent pairs (DAG reverse `b ->+ a`, transitive intermediate `a ->+ w ->+ b`, incompatible windows `r_a+1 < l_b` or `l_a+1 > r_b`), reported at `K=24` and `K=48`

| Instance | `N` | Score (`TS=10`) | `G_best` | (i) Cur `K=24` | (ii) `w_eff` `K=24` | (iii) `w_eff` `K=48` | (iv) Pruned `K=24` | (iv) Pruned `K=48` |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `tight_n30_s3.in` | 30 | 36.207624 | 2332.629 | 1.0000 | 1.0000 | 1.0000 | 1.0000 | 1.0000 |
| `cost-heavy_n30_s4.in` | 30 | 36.979942 | 2388.631 | 1.0000 | 1.0000 | 1.0000 | 1.0000 | 1.0000 |
| `dense-dag_n30_s5.in` | 30 | 40.006658 | 2150.733 | 1.0000 | 1.0000 | 1.0000 | 1.0000 | 1.0000 |
| `tightB100_n30_s2.in` | 30 | 27.434257 | 2031.163 | 1.0000 | 1.0000 | 1.0000 | 1.0000 | 1.0000 |
| `gain-heavy_n150_s3.in` | 150 | 53.048778 | 14290.305 | 0.9329 | 0.9530 | 1.0000 | 0.9933 | 1.0000 |
| `narrow-intervals_n150_s4.in` | 150 | 32.657612 | 9595.165 | 0.2752 | 0.2819 | 0.5302 | **1.0000** | 1.0000 |
| `wide-intervals_n150_s5.in` | 150 | 54.909895 | 13783.700 | 0.9933 | 0.9799 | 0.9933 | 0.9799 | 0.9933 |
| `tightB101_n150_s2.in` | 150 | 28.936596 | 12428.589 | 0.6376 | 0.6510 | 0.8926 | **0.8121** | 0.9664 |
| `loose_n500_s3.in` | 500 | 62.360475 | 45231.590 | 0.8878 | 0.8958 | 0.9719 | 0.9519 | 0.9900 |
| `risk-heavy_n500_s4.in` | 500 | 12.319887 | 6418.902 | 0.8497 | 0.8457 | 0.9559 | 0.9279 | 0.9900 |
| `maxvals_n500_s5.in` | 500 | 51.095845 | 44802.613 | 0.8717 | 0.8717 | 0.9619 | 0.9539 | 0.9940 |
| `tightB105_n500_s2.in` | 500 | 30.740830 | 44365.645 | 0.8297 | 0.8357 | 0.9639 | 0.9198 | 0.9880 |
| **Mean (12 instances)** | — | — | — | **0.8565** | **0.8596** | **0.9391** | **0.9616** | **0.9935** |

Pruning impossible adjacent pairs raises `K=24` coverage from **`0.8565` to `0.9616`** (`narrow-intervals_n150_s4`: `0.2752 -> 1.0000`; `tightB101_n150_s2`: `0.6376 -> 0.8121`; `N=500`: `0.83–0.89 -> 0.92–0.95`).

### 3. `exp_p10_weff` Interleaved Paired Results vs `solve.cpp`
(`top_succ` and `top_pred` both `K=24` using (iv), initialized from post-repair `st.g_m` and refreshed at 25% and 50% of SA; 50/50 successor/predecessor move split; `TEST_DELTAS` 100k `0` mismatches, `TEST_FEAS` 100k `0` mismatches, 100% valid across all `756` runs.)

| Split (`TIME_SCALE`) | Valid | `REAL_LIKE` Diff ± SE | `OVERALL` Base -> Cand | `OVERALL` Diff ± SE |
|---|---:|---:|---:|---:|
| `VAL (1.0)` | `180/180` | **`+0.056629 ± 0.013330`** | `40.685448 -> 40.746013` | **`+0.060564 ± 0.012587`** |
| `VAL (0.5)` | `180/180` | `+0.034537 ± 0.019134` | `40.592499 -> 40.620137` | `+0.027638 ± 0.014520` |
| `TRAIN (1.0)` | `198/198` | **`+0.039952 ± 0.012629`** | `39.251385 -> 39.296706` | **`+0.045321 ± 0.012394`** |
| `TRAIN (0.5)` | `198/198` | `+0.028595 ± 0.019681` | `39.146783 -> 39.172797` | `+0.026014 ± 0.015663` |

Per-family highlights (`VAL 1.0` / `VAL 0.5`):
- `loose`: `+0.1404±0.0692` / `+0.0028±0.0557`
- `tight`: `+0.1034±0.0538` / `+0.0968±0.0496`
- `gain-heavy`: `+0.0852±0.0417` / `+0.0484±0.0433`
- `wide-intervals`: `+0.0830±0.0379` / `+0.0374±0.0954`
- `tightB105`: `+0.0529±0.0997` / `+0.0955±0.0478`
- `tightB100`: `+0.0536±0.0572` / `-0.1213±0.0697` (`TRAIN 0.5`: `-0.1884±0.1562`)

**Gate (b) check**: Fails the `TIME_SCALE=0.5` promotion threshold (`VAL 0.5 = +0.0276 < +0.04`, `TRAIN 0.5 = +0.0260 < +0.03`), despite strong `1.0x` gains (`+0.0606` val, `+0.0453` train). **Not promoted.**

---

## B. Exact Window-Reordering Diagnostic (`tools/windp.cpp`)

### 1–2. Implementation & Brute-Force Validation
Implemented `dp[mask][last]` for windows `L..L+W-1` (`W <= 12`) using `-O_sum[mask]*pin[v]/B + kappa*S - 0.002*R` with boundary edges `p[L-1]->win[0]` and `win[W-1]->p[L+W]`, `pos = L + popcount(mask)` bounds, and `pred_mask[v] & mask == pred_mask[v]`, followed by exact full-permutation verification and strict `Cost <= B` + true-objective improvement check.
- `RANDOM W=8` (1000 windows): **`0` mismatches**
- `RANDOM W=10` (200 windows): **`0` mismatches**
- `VAL W=8` (1000 windows across 12 val instances): **`0` mismatches**
- `VAL W=10` (200 windows across 12 val instances): **`0` mismatches**

### 3. Diagnostic on All 90 `val` Baseline Solutions (`stride = W/2`, `<= 300 ms`)

| Subset | `W=10` Improved | `W=10` Mean Gain | `W=10` Max Gain | `W=10` ms/sweep | `W=12` Improved | `W=12` Mean Gain | `W=12` Max Gain | `W=12` ms/sweep |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `N=150+500` (60) | 13/60 (21.7%) | `+0.004070` | `+0.095686` | 15.42 | 25/60 (41.7%) | `+0.007117` | `+0.095686` | 52.28 |
| `N=30` (30) | 0/30 (0.0%) | `+0.000000` | `+0.000000` | 0.99 | 0/30 (0.0%) | `+0.000000` | `+0.000000` | 2.80 |
| **ALL VAL (90)** | **13/90 (14.4%)** | **`+0.002714`** | **`+0.095686`** | **10.61** | **25/90 (27.8%)** | **`+0.004745`** | **`+0.095686`** | **35.79** |

Per-family breakdown on `N=150+500`:

| Family | `W=10` Imp | `W=10` Mean Gain | `W=10` ms/sw | `W=12` Imp | `W=12` Mean Gain | `W=12` ms/sw |
|---|---:|---:|---:|---:|---:|---:|
| `cost-heavy` | 1/6 | `+0.000838` | 17.51 | 1/6 | `+0.001242` | 53.53 |
| `dense-dag` | 2/6 | `+0.003260` | 12.50 | 4/6 | `+0.006077` | 45.30 |
| `gain-heavy` | 3/6 | `+0.006803` | 17.00 | 6/6 | `+0.013075` | 65.17 |
| `loose` | 1/6 | `+0.003113` | 16.78 | 4/6 | `+0.011650` | 64.03 |
| `maxvals` | 2/6 | `+0.018232` | 18.59 | 3/6 | `+0.018460` | 58.52 |
| `narrow-intervals` | 2/6 | `+0.003619` | 8.48 | 2/6 | `+0.004913` | 21.91 |
| `risk-heavy` | 0/6 | `+0.000000` | 13.40 | 0/6 | `+0.000000` | 59.93 |
| `tight` | 0/6 | `+0.000000` | 17.51 | 1/6 | `+0.002353` | 53.26 |
| `tightB100` | 0/2 | `+0.000000` | 14.44 | 0/2 | `+0.000000` | 43.94 |
| `tightB101` | 1/2 | `+0.006188` | 17.57 | 1/2 | `+0.006188` | 46.39 |
| `tightB105` | 0/2 | `+0.000000` | 14.34 | 0/2 | `+0.000000` | 53.65 |
| `wide-intervals` | 1/6 | `+0.002775` | 16.99 | 3/6 | `+0.011338` | 53.15 |

**B.4 Decision**: Skipped `exp_p10_windp` because mean gain (`+0.0071` on `N=150+500`, `+0.0047` overall) is ~7–10x below the `+0.05` threshold (`ALL_VAL` `27.8%` is also below `30%`). SA already leaves negligible locally improvable window structure for `W <= 12`.

---

## C. Modified Lam Cooling (`src/exp_p10_lam.cpp`)

### Per-Quarter Acceptance Rates (`-DDEBUG`, 12 `N=500` `val` Families, Seed 1)
- **Current (`solve.cpp`)**: `Q1 = 0.1817–0.2635`, `Q2 = 0.0085–0.0586`, `Q3 = 0.0001–0.0147`, `Q4 = 0.0000–0.0073`.
- **Modified Lam (`exp_p10_lam`)**: `Q1 = 0.4669–0.4862`, `Q2 = 0.4395–0.4401`, `Q3 = 0.3220–0.3423`, `Q4 = 0.0157–0.0194`.

### Interleaved Paired Results vs `solve.cpp`

| Split (`TIME_SCALE`) | Valid | `REAL_LIKE` Diff ± SE | `OVERALL` Base -> Cand | `OVERALL` Diff ± SE |
|---|---:|---:|---:|---:|
| `VAL (1.0)` | `180/180` | `-0.142470 ± 0.040616` | `40.685448 -> 40.527979` | `-0.157469 ± 0.033396` |
| `VAL (0.5)` | `180/180` | `-0.124236 ± 0.029095` | `40.592499 -> 40.441243` | `-0.151256 ± 0.027747` |
| `TRAIN (1.0)` | `198/198` | `-0.125131 ± 0.028738` | `39.251385 -> 39.100759` | `-0.150625 ± 0.029763` |
| `TRAIN (0.5)` | `198/198` | `-0.127525 ± 0.027790` | `39.146783 -> 38.986883` | `-0.159899 ± 0.026444` |

Modified Lam keeps `T` too hot for the first 65% of the run (44% acceptance), wasting ~2/3 of the budget in near-random walk and leaving only 35% to cool (`~1.7%` acceptance even in Q4). **Rejected.**

---

## D. Promotion Verdict & Top 3 Evidence-Backed Suggestions

- **Promotion**: None of the Phase 10 candidates met all `AGENTS.md` Gate (b) criteria (`exp_p10_weff` fell short at `TIME_SCALE=0.5`; `exp_p10_lam` lost by `-0.15`; `exp_p10_windp` did not meet the diagnostic trigger). `src/solve.cpp` and `src/submit.cpp` remain unchanged.

### Top 3 Next-Step Suggestions
1. **Combine `exp_p10_weff` + `exp_p8_wp15` (`70/5/25` weights + `15 ms` polish) and test `K=48` vs `K=24`**:
   - *Evidence*: `exp_p10_weff` gained **`+0.0606 ± 0.0126`** at `VAL 1.0` (`+0.0453 ± 0.0124` at `TRAIN 1.0`) with only 15% `cand` weight, while `exp_p8_wp15` raised `cand` weight to 25% and cut idle polish to `15 ms`, gaining **`+0.0670 ± 0.0199`** at `VAL 0.5` and **`+0.0434 ± 0.0122`** at `TRAIN 0.5`. Combining both directly targets both `1.0x` and `0.5x` gates. Testing `K=48` is also motivated by A.2 (`tightB101` coverage rose from `0.8121 -> 0.9664` and `N=500` from `0.92–0.95 -> 0.99`).
2. **Focus on larger-neighborhood structural moves rather than tighter local cooling or small-window polish**:
   - *Evidence*: Part B.3 proved `W<=12` exact window DP improves `0/30` `N=30` solutions and only `+0.0071` mean on `N=150+500` (`risk-heavy`, `tight`, `tightB100`, `tightB105` all `<= +0.0024`), while Part C proved holding high acceptance longer (`0.44` via Modified Lam) costs `-0.15` points. The remaining gap is non-local structure (`loose +0.1404` and `wide-intervals +0.0830` under `weff`), such as relocating adjacent pairs `(u, v)` together or larger block moves.
3. **Add Cost-headroom awareness to `cand` moves on tight-budget families (`tightB100`/`tightB101`)**:
   - *Evidence*: `exp_p10_weff` improved `tightB100` at `VAL 1.0` (`+0.0536`) but dropped `-0.1213 ± 0.0697` (`VAL 0.5`) and `-0.1884 ± 0.1562` (`TRAIN 0.5`), because `w_eff` ignores `Cost` and half-time runs have less time to recover from high-Cost `cand` insertions when `B = 1.00 * C_min`. Weighting/filtering `cand` moves by `dCost <= headroom` (or falling back to `dCost <= 0` when headroom is near zero) can eliminate that regression.
