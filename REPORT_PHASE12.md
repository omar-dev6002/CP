# Phase 12 Report (`icpc-routing`)

Completed `2026-12-14` in `src/exp_p12_*.cpp` and `tools/`. **`src/exp_p12_mix.cpp` passed all promotion gates** and was promoted to `src/solve.cpp`, archived as `src/best_40.880316.cpp`, and stripped into `src/submit.cpp` (with previous `submit.cpp` preserved as `src/submit_prev.cpp`).

---

## 1. Repair Risk Audit on Previous `src/solve.cpp` (`30` Runs Quiet & `30` Under Load)

6 `tightB100` instances at `N=30` and `N=150` (`data/train` and `data/val`), `-DDEBUG` build; load = `4` parallel solver copies + `24` busy Python threads (`results/p12_repair_risk.csv`).

### Baseline (`best_40.634230.cpp`)
| Instance | Quiet `rep_ok` | Quiet `Cost<=B` | Quiet `Valid` | Quiet `first_ok_ms` (min / mean / max) | Load `rep_ok` | Load `Cost<=B` | Load `Valid` | Load `first_ok_ms` (min / mean / max) |
|---|---:|---:|---:|---|---:|---:|---:|---|
| `tightB100_n30_s0.in` | 12/30 | 12/30 | **12/30** | `-1.00 / 276.85 / 2364.06` | 7/30 | 7/30 | **7/30** | `-1.00 / 96.78 / 2001.34` |
| `tightB100_n30_s1.in` | 30/30 | 30/30 | 30/30 | `1.46 / 35.64 / 604.97` | 30/30 | 30/30 | 30/30 | `2.20 / 86.97 / 971.14` |
| `tightB100_n30_s2.in` | 30/30 | 30/30 | 30/30 | `0.56 / 3.12 / 13.59` | 30/30 | 30/30 | 30/30 | `0.34 / 18.26 / 105.97` |
| `tightB100_n150_s0.in` | 29/30 | 29/30 | **29/30** | `-1.00 / 326.14 / 2992.41` | 25/30 | 26/30 | **26/30** | `-1.00 / 1015.88 / 3942.01` |
| `tightB100_n150_s1.in` | 29/30 | 30/30 | 30/30 | `7.99 / 351.64 / 3722.68` | 26/30 | 30/30 | 30/30 | `30.39 / 1024.80 / 3846.75` |
| `tightB100_n150_s2.in` | 30/30 | 30/30 | 30/30 | `31.20 / 208.27 / 1430.84` | 28/30 | 29/30 | **29/30** | `-1.00 / 816.41 / 3938.71` |
| **Total (`180` runs)** | **160/180** | **161/180** | **161/180** | **max repair = `2992.41 ms`** | **146/180** | **152/180** | **152/180** | **max repair = `3435.30 ms`** |

- Quiet invalid: **`19/180`** (`20` repair failures). Load invalid: **`28/180`** (`34` repair failures).

---

## 2. Diagnosis & Repair Fix (`src/exp_p12_repfix.cpp`)

### Why Repair Took >1–3 s and Failed 18/30 Times at `N=30`
1. **Basin trapping in `run_restarts`**: Every restart copied `best_rep` (e.g., stuck at `Cost = 6930` or `7080` on `tightB100_n30_s0.in`, where `B = 6837`) and applied only `2..13` random block swaps, falling straight back into the same local minimum (`15,628+` restarts).
2. **Missing 2-agent swaps (`swap_two`)**: `repair_cost_descent` never checked `can_swap_two(i, j)` for escaping block-swap local minima.
3. **Slow `all_moves` loop for `N <= 60`**: `repair_cost_descent` allocated and shuffled `move_idx(4495)` on every outer Pass-2 iteration and took the **first** improving random move instead of checking `dCost < best_dc` first and taking exhaustive best-improvement.
4. **Late exit check**: Pass 1 / Pass 2 checked `st.cost <= b_lim` with `break` rather than returning immediately.

### Fix Applied (Zero Change on Easy Instances)
- Easy instances (`EDF cost <= B`) skip repair completely (`repair_needed == false`).
- `repair_cost_descent`: early `return true` as soon as `st.cost <= b_lim`; for `n <= 60`, removed `move_idx` shuffle and replaced it with **exhaustive best-improvement** across all `all_moves` block swaps + all `swap_two(i, j)` moves (`dCost < best_dc` checked before feasibility); for `n > 60`, added a bounded `swap_two` sweep (`|j - i| <= 32`) when Pass 1 & `splits` stall.
- `run_restarts`: alternates short **Cost-SA bursts** (`1200` steps for `n <= 60`, `2500` for `n > 60`, decaying `t_c` to `0`) from `best_rep` with strong (`4..24` move) perturbations from `init_rep` every 4th restart.

### After Fix (`results/p12_repfix_risk.csv`, 30x Quiet & 30x Load)
| Instance | Quiet `rep_ok` / `Valid` | Quiet `first_ok_ms` (min / mean / max) | Load `rep_ok` / `Valid` | Load `first_ok_ms` (min / mean / max) |
|---|---:|---|---:|---|
| `tightB100_n30_s0.in` | **30/30** / **30/30** | `0.48 / 3.71 / 17.36` | **30/30** / **30/30** | `0.83 / 91.14 / 800.88` |
| `tightB100_n30_s1.in` | **30/30** / **30/30** | `0.31 / 0.81 / 1.88` | **30/30** / **30/30** | `0.63 / 11.43 / 31.99` |
| `tightB100_n30_s2.in` | **30/30** / **30/30** | `0.24 / 0.36 / 0.64` | **30/30** / **30/30** | `0.37 / 8.18 / 36.02` |
| `tightB100_n150_s0.in` | **30/30** / **30/30** | `2.43 / 5.30 / 11.63` | **30/30** / **30/30** | `5.14 / 151.94 / 636.45` |
| `tightB100_n150_s1.in` | **30/30** / **30/30** | `1.49 / 3.77 / 14.91` | **30/30** / **30/30** | `3.43 / 184.41 / 1024.58` |
| `tightB100_n150_s2.in` | **30/30** / **30/30** | `1.73 / 7.43 / 15.21` | **30/30** / **30/30** | `3.28 / 168.19 / 798.24` |
| **Total (`180` runs)** | **180/180** / **180/180** | **max = `17.36 ms`** (`<< 300 ms`) | **180/180** / **180/180** | **max = `1024.58 ms` (`0` invalid)** |

*(10-seed check at `TIME_SCALE=0.1` on all 9 `tightB100` instances including `N=500` also gave `90/90` valid with max `17.87 ms` on `N=500`.)*

---

## 3–4. New `tightB100` Pool (`30` Instances) & Paired Interleaved Results

Generated 30 fresh `tightB100` instances (`N=30, 150, 500` x 10 each) in `data/tightB100_pool/` via `tools/tighten.py --pool30`: `30/30 OK` on `validate_input.py`, `30/30 VALID` witnesses on `my_scorer.exe`.

### Interleaved `exp_p12_mix` vs `exp_p12_repfix` on `tightB100_pool` (`results/p12_pool30.csv`)
| `TIME_SCALE` | Valid (`base` / `cand`) | `BaseMean` | `CandMean` | Overall Diff ± SE (`n=30`) | `N=30` (`n=10`) | `N=150` (`n=10`) | `N=500` (`n=10`) |
|---|---:|---:|---:|---:|---:|---:|---:|
| `1.0` | `60/60` / `60/60` | `24.505410` | `24.490707` | **`-0.014703 ± 0.061921`** | `-0.035676±0.035676` | `+0.055329±0.164711` | `-0.063763±0.088320` |
| `0.5` | `60/60` / `60/60` | `24.168402` | `24.214575` | **`+0.046173 ± 0.121883`** | `+0.000000±0.000000` | `+0.061638±0.368148` | `+0.076881±0.087761` |

### Interleaved `exp_p12_mix` vs `exp_p12_repfix` on `val` (`90`) + `train` (`99`)
| Split (`TIME_SCALE`) | Valid (`base` / `cand`) | `REAL_LIKE` Diff ± SE | `OVERALL` Base -> Cand | `OVERALL` Diff ± SE |
|---|---:|---:|---:|---:|
| `VAL (1.0)` | `180/180` / `180/180` | **`+0.104314 ± 0.022094`** | `40.650435 -> 40.790199` | **`+0.139764 ± 0.024370`** |
| `VAL (0.5)` | `180/180` / `180/180` | **`+0.143280 ± 0.028085`** | `40.509877 -> 40.678203` | **`+0.168325 ± 0.027437`** |
| `TRAIN (1.0)` | `198/198` / `198/198` | **`+0.108953 ± 0.018769`** | `39.281985 -> 39.411424` | **`+0.129439 ± 0.018881`** |
| `TRAIN (0.5)` | `198/198` / `198/198` | **`+0.128857 ± 0.031818`** | `39.154237 -> 39.304282` | **`+0.150045 ± 0.028536`** |

### Pooled `tightB100 / tightB101 / tightB105` Summary (`val` + `train` + `pool30`)
| Group | `Cnt` | `TS=1.0` Base -> Cand | `TS=1.0` Diff ± SE | `TS=0.5` Base -> Cand | `TS=0.5` Diff ± SE |
|---|---:|---:|---:|---:|---:|
| `tightB100_pooled` | 39 | `24.828908 -> 24.835971` | `+0.007063 ± 0.048532` | `24.526725 -> 24.569941` | `+0.043216 ± 0.099945` |
| `tightB101_vt` | 9 | `28.326441 -> 28.424875` | `+0.098434 ± 0.038610` | `28.180826 -> 28.324405` | `+0.143579 ± 0.056472` |
| `tightB105_vt` | 9 | `30.563964 -> 30.673047` | `+0.109083 ± 0.040110` | `30.433547 -> 30.563225` | `+0.129678 ± 0.070022` |
| **`ALL_tightB_pooled`** | **57** | **`26.286686 -> 26.324284`** | **`+0.037598 ± 0.034637`** | **`26.036344 -> 26.109059`** | **`+0.072715 ± 0.069672`** |

---

## 5–6. Subgroup Rule Update & Promotion Gates (`exp_p12_mix`)

Updated `AGENTS.md` Gate (b): subgroups with `< 20` instances cannot block promotion; `tightB100/101/105` uses the pooled result over `val`, `train`, and the `30` new `tightB100` instances requiring pooled mean diff `>= -0.05`.

All promotion gates passed for `src/exp_p12_mix.cpp`:
- **Gate (a) (`TIME_SCALE=1.0` sequential, [tools/bench_run.py](file:///C:/Users/omar%20farooq%20anis/OneDrive/Attachments/Desktop/CP/CP/Huewi%20CP/icpc-routing/tools/bench_run.py))**:
  - `data/` (`old22`): **`22/22` VALID**, `avg = 31.879042` (`max_time_ms = 4150.06`)
  - `data/val/`: **`90/90` VALID**, `avg = 40.880316` (`max_time_ms = 4150.04`, `+0.246` over `best_40.634230.cpp`)
  - `data/train/`: **`99/99` VALID**, `avg = 39.430041` (`max_time_ms = 4150.05`)
- **Gate (b) (Paired interleaved + pooled `tightB`)**: `VAL 1.0 = +0.1398 >= +0.06`, `VAL 0.5 = +0.1683 >= +0.04`, `TRAIN 1.0 = +0.1294 >= -0.02`, `TRAIN 0.5 = +0.1500 >= +0.03`, `REAL_LIKE` `+0.1043` to `+0.1433`, `ALL_tightB_pooled` `+0.0376` (`1.0`) and `+0.0727` (`0.5`) `>= -0.05`.
- **Gate (c) (`stress`, 520 brute-force cases)**: `feasible = 502/520`, `(a) invalid = 0/502`, `valid avg ratio = 0.999976` (`>= 0.9975`).
- **Gate (d) (`timing_audit.py`)**: `70/70` valid, `max_internal = 4150.15 ms` (`<= 4400 ms`); noisy `n500` + 4 copies: `10/10` valid, `max_internal = 4150.03 ms`.
- **Gate (e) (`TEST_DELTAS` & `TEST_FEAS`, `1e6` each on `tight_n500.in`)**: `0` mismatches (`490,134` and `825,392` feasible applied).
- **Oracle suites (`240/240`)**: `oracle1 = 120/120` (`MaxFirstOkMs = 30.26 ms`), `oracle2 = 120/120` (`MaxFirstOkMs = 241.69 ms`).
- **Planted suite (`243` instances, [results/p12_mix_planted.csv](file:///C:/Users/omar%20farooq%20anis/OneDrive/Attachments/Desktop/CP/CP/Huewi%20CP/icpc-routing/results/p12_mix_planted.csv))**:
  - `TS=1.0`: `243/243` valid, `mean_ratio = 0.999976`, `min_ratio = 0.994092`, `0/81 < 0.99` (`80/81` at `1.000000`).
  - `TS=0.5`: `243/243` valid, `mean_ratio = 0.999908`, `min_ratio = 0.994214`, `0/81 < 0.99` (improved `n500_low_w100_B150` from `0.9770` to `0.9972` and `n500_low_w100_B105` from `0.9879` to `1.0000`).
- **Promotion & Clean Submit**: Promoted to `src/solve.cpp`, archived to `src/best_40.880316.cpp`, backed up previous `submit.cpp` to `src/submit_prev.cpp`, regenerated `src/submit.cpp` (`grep` for `DEBUG|TEST_|MINCOST|PROFILE|getenv|TIME_SCALE|stderr|cerr|argv` returned empty, `-Wall -Wextra` clean, `4/4` sample/tightB checks valid).
