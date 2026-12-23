# Phase 11A Report (`icpc-routing`)

Completed `2026-12-13` in `src/exp_p11_*.cpp`. Baseline for all interleaved paired evaluations is `src/solve.cpp` (`best_40.634230.cpp`).

---

## 1. Check of `src/exp_p10_weff.cpp` & Conflict Analysis

### Step 1 (`exp_p10_weff.cpp` audit)
`src/exp_p10_weff.cpp` **already implemented predecessor lists (`top_pred[u]`)** alongside pruned `w_eff` successor lists (`top_succ[u]`). In `sample_cand_move` ([src/exp_p10_weff.cpp:556-592](file:///C:/Users/omar%20farooq%20anis/OneDrive/Attachments/Desktop/CP/CP/Huewi%20CP/icpc-routing/src/exp_p10_weff.cpp#L556-L592)), it picks `u` uniformly and with probability `1/2` inserts `u` right before a candidate in `top_succ[u]` and with probability `1/2` inserts `u` right after a candidate in `top_pred[u]`. Step 4 (`exp_p11_pred`) was therefore already part of `exp_p11_combo`.

### Step 2 (Function-level merge & conflict check)
- **`weff` changes**: `struct Instance` (`adj_ok`, `top_pred`), `sample_cand_move`, `rebuild_cand_lists` + `adj_ok` precomputation + initial `k0` refresh in `main()`, and `best_feas_g_m` tracking + `t_norm >= 0.25` / `0.50` refresh in SA.
- **`wp15` changes**: `PCT_BLK = 70`, `PCT_SWP = 5` (shifting `swp2` 15%->5%, `cand` 15%->25%), and `polish_ms = 15.0` (`0.01 * search_ms` if `<2000`).
- **Conflict**: **None** — completely disjoint code regions.

### Variants Evaluated
- `exp_p11_combo`: `solve.cpp + weff + wp15` (`K=24` pruned `w_eff` `top_succ` & `top_pred`, `70/5/25`, `15 ms` polish)
- `exp_p11_combo48`: `exp_p11_combo` with `K=48`
- `exp_p11_mix`: `exp_p11_combo` with `top_succ`/`top_pred` built as `12` entries from the old ranking (`S - 0.002*(Q+50(N-1))*R`, old DAG reverse pruning) plus `12` entries from the pruned `w_eff` ranking

---

## 2. Interleaved Paired Results vs `src/solve.cpp` (2 Seeds x `TIME_SCALE={1.0, 0.5}`)

### Overall & `REAL_LIKE` Summary

| Candidate | Split (`TS`) | Valid | `REAL_LIKE` Diff ± SE | `OVERALL` Base -> Cand | `OVERALL` Diff ± SE |
|---|---|---:|---:|---:|---:|
| `exp_p11_combo` | `VAL (1.0)` | 180/180 | `+0.067655 ± 0.022369` | `40.657484 -> 40.721485` | `+0.064001 ± 0.018505` |
| `exp_p11_combo` | `VAL (0.5)` | 180/180 | `+0.088160 ± 0.020086` | `40.516482 -> 40.612691` | `+0.096210 ± 0.018720` |
| `exp_p11_combo` | `TRAIN (1.0)` | **197/198** | `-0.054499 ± 0.141427` | `39.248348 -> 39.232894` | `-0.015454 ± 0.103550` |
| `exp_p11_combo` | `TRAIN (0.5)` | 198/198 | `+0.089462 ± 0.021084` | `39.124690 -> 39.208509` | `+0.083819 ± 0.017774` |
| `exp_p11_combo48` | `VAL (1.0)` | 180/180 | `+0.040060 ± 0.019179` | `40.657484 -> 40.691041` | `+0.033557 ± 0.015159` |
| `exp_p11_combo48` | `VAL (0.5)` | 180/180 | `+0.064877 ± 0.017006` | `40.516482 -> 40.576793` | `+0.060312 ± 0.014862` |
| `exp_p11_combo48` | `TRAIN (1.0)` | 198/198 | `+0.060663 ± 0.017377` | `39.248348 -> 39.299440` | `+0.051092 ± 0.015986` |
| `exp_p11_combo48` | `TRAIN (0.5)` | 198/198 | `+0.032592 ± 0.015617` | `39.124690 -> 39.148165` | `+0.023475 ± 0.012965` |
| **`exp_p11_mix`** | **`VAL (1.0)`** | **180/180** | **`+0.098880 ± 0.027614`** | **`40.657484 -> 40.780475`** | **`+0.122991 ± 0.025633`** |
| **`exp_p11_mix`** | **`VAL (0.5)`** | **180/180** | **`+0.125563 ± 0.030317`** | **`40.516482 -> 40.682241`** | **`+0.165759 ± 0.029842`** |
| **`exp_p11_mix`** | **`TRAIN (1.0)`** | **198/198** | **`+0.120757 ± 0.023541`** | **`39.248348 -> 39.384944`** | **`+0.136596 ± 0.023436`** |
| **`exp_p11_mix`** | **`TRAIN (0.5)`** | **198/198** | **`+0.107485 ± 0.024718`** | **`39.124690 -> 39.257447`** | **`+0.132757 ± 0.022404`** |

*(Note: `exp_p11_combo` had 1 invalid run on `train/tightB100_n30_s0.in` `ts=1.0 seed=1` under 4-worker load, where `repair` exceeds `1500 ms` on that instance — standalone `solve.cpp` took `1376.57 ms` and `combo` took `1172.45 ms` in `REPAIR` on the same input.)*

### `tightB100 / tightB101 / tightB105` Breakdown (Diff ± SE vs `solve.cpp`)

| Candidate | Split (`TS`) | `tightB100` | `tightB101` | `tightB105` |
|---|---|---:|---:|---:|
| `exp_p11_combo` | `VAL (1.0)` | `+0.131744 ± 0.071145` | `+0.016234 ± 0.097365` | `+0.082747 ± 0.055419` |
| `exp_p11_combo` | `VAL (0.5)` | `+0.061572 ± 0.058968` | `+0.076025 ± 0.044595` | `+0.101004 ± 0.078259` |
| `exp_p11_combo` | `TRAIN (1.0)` | `-1.681164 ± 1.664206` *(1 inv)* | `+0.080285 ± 0.047744` | `+0.020879 ± 0.009672` |
| `exp_p11_combo` | `TRAIN (0.5)` | `+0.149169 ± 0.124967` | `-0.002482 ± 0.055114` | `+0.109261 ± 0.056256` |
| `exp_p11_combo48` | `VAL (1.0)` | `+0.051618 ± 0.026128` | `-0.033201 ± 0.052330` | `+0.000718 ± 0.090972` |
| `exp_p11_combo48` | `VAL (0.5)` | `-0.007322 ± 0.172107` | `+0.012487 ± 0.046413` | `-0.010443 ± 0.030347` |
| `exp_p11_combo48` | `TRAIN (1.0)` | `+0.163369 ± 0.137128` | `-0.008367 ± 0.056860` | `+0.043302 ± 0.040624` |
| `exp_p11_combo48` | `TRAIN (0.5)` | `-0.032172 ± 0.061068` | `-0.049310 ± 0.064534` | `-0.013170 ± 0.030116` |
| `exp_p11_mix` | `VAL (1.0)` | **`-0.152484 ± 0.249633`** | `+0.097933 ± 0.101214` | `+0.090848 ± 0.048348` |
| `exp_p11_mix` | `VAL (0.5)` | `-0.012685 ± 0.193552` | `+0.114878 ± 0.064269` | `+0.153220 ± 0.102946` |
| `exp_p11_mix` | `TRAIN (1.0)` | `+0.058449 ± 0.127699` | `+0.094205 ± 0.087183` | `+0.125969 ± 0.059716` |
| `exp_p11_mix` | `TRAIN (0.5)` | `-0.032052 ± 0.081434` | `+0.049940 ± 0.066606` | `+0.210464 ± 0.090788` |

### `exp_p11_mix` Per-Family Breakdown (`Diff ± SE`)

| Family | `Cnt` | `VAL (1.0)` | `VAL (0.5)` | `TRAIN (1.0)` | `TRAIN (0.5)` |
|---|---:|---:|---:|---:|---:|
| `cost-heavy` | 9 | `+0.1876±0.0959` | `+0.1363±0.0849` | `+0.1159±0.0484` | `+0.1725±0.0834` |
| `dense-dag` | 9 | `+0.0357±0.0328` | `+0.0941±0.0524` | `+0.0936±0.0480` | `+0.0647±0.0379` |
| `gain-heavy` | 9 | `+0.1076±0.0328` | `+0.1241±0.0462` | `+0.0977±0.0455` | `+0.0867±0.0399` |
| `loose` | 9 | `+0.3134±0.1354` | `+0.3579±0.1462` | `+0.3590±0.1292` | `+0.3220±0.1117` |
| `maxvals` | 9 | `+0.1856±0.0813` | `+0.3622±0.1228` | `+0.1551±0.0982` | `+0.2222±0.0666` |
| `narrow-intervals` | 9 | `-0.0007±0.0015` | `+0.0043±0.0041` | `-0.0063±0.0037` | `-0.0070±0.0058` |
| `risk-heavy` | 9 | `+0.0388±0.0193` | `+0.0585±0.0217` | `+0.0224±0.0147` | `+0.0562±0.0224` |
| `tight` | 9 | `+0.1612±0.0877` | `+0.2155±0.0913` | `+0.1954±0.0654` | `+0.1072±0.0663` |
| `tightB100` | 3/6 | `-0.1525±0.2496` | `-0.0127±0.1936` | `+0.0584±0.1277` | `-0.0321±0.0814` |
| `tightB101` | 3/6 | `+0.0979±0.1012` | `+0.1149±0.0643` | `+0.0942±0.0872` | `+0.0499±0.0666` |
| `tightB105` | 3/6 | `+0.0908±0.0483` | `+0.1532±0.1029` | `+0.1260±0.0597` | `+0.2105±0.0908` |
| `wide-intervals` | 9 | `+0.1887±0.0961` | `+0.2195±0.1420` | `+0.2842±0.1014` | `+0.2835±0.1087` |
| **`REAL_LIKE`** | **63/72** | **`+0.0989±0.0276`** | **`+0.1256±0.0303`** | **`+0.1208±0.0235`** | **`+0.1075±0.0247`** |
| **`OVERALL`** | **90/99** | **`+0.1230±0.0256`** | **`+0.1658±0.0298`** | **`+0.1366±0.0234`** | **`+0.1328±0.0224`** |

---

## 3. Promotion Rule Check

- `exp_p11_combo`: Failed `100%` valid (`197/198` on `TRAIN 1.0`) and `tightB100` (`-1.6812`).
- `exp_p11_combo48`: Failed `VAL 1.0 >= +0.06` (`+0.0336`).
- `exp_p11_mix`: Passed `VAL 1.0 >= +0.06` (`+0.1230`), `VAL/TRAIN 0.5 >= -0.02` (`+0.1658` / `+0.1328`), `REAL_LIKE` (`+0.0989` to `+0.1256`), and `100%` valid (`756/756`), **but failed `no tightB family worse than -0.05`** (`VAL 1.0` `tightB100 = -0.1525 ± 0.2496`, driven by `tightB100_n150_s2.in` dropping `-0.908` / `-0.373` while `tightB100_n500_s2.in` gained `+0.199` / `+0.167`).

**Verdict**: **No candidate promoted.** `src/solve.cpp` and `src/submit.cpp` remain unchanged.
