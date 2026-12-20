# REPORT_PHASE17

**Decision**: **NO PROMOTION**. `src/solve.cpp` and `src/submit.cpp` remain unchanged at the promoted Phase 15 solver (`exp_p15_final.cpp`).

- **`src/submit.cpp` changed?**: **No** (`58,955` bytes, `2,297` lines, `< 64,500` byte limit).
- **Clean-submit check**: **PASS** (`0` hits for `DEBUG|TEST_|MINCOST|PROFILE|getenv|TIME_SCALE|stderr|cerr|argv`, `0` hits for `#pragma` / `__int128`).
- **Constraints respected**: no `#pragma`, no `__int128`, deadlines unchanged (`4150.0` / `4350.0` ms), `eval_sa_delta` signature unchanged, new `E3` functions marked `[[gnu::noinline]]` and called only outside the SA hot loop, sequential execution (no concurrent jobs).

---

## 1. Screening Results (`val500` 72 & `stress500` 24, 1 seed, `TIME_SCALE=1.0`, 4 workers)

Screening pass rule: `overall > -0.02` AND no family `< -0.15`.

| Exp / Variant | Split | Valid | Diff ± SE | Base IPS | Cand IPS | IPS% | Worst Family | Best Family | `hc_acc` (base) | Screen |
|---|---:|---:|---:|---:|---:|---:|---|---|---:|---|
| E1 `jcA` (12/6/6) | val500 | 72/72 | `-0.064597 ± 0.025305` | 11,875,532 | 11,585,152 | -2.45% | `loose` `-0.310692` | `tight` `+0.140026` | 33 (57) | **DROP** |
| E1 `jcB` (12/0/12) | val500 | 72/72 | `-0.094886 ± 0.022113` | 11,875,532 | 11,679,754 | -1.65% | `loose` `-0.434495` | `gain-heavy` `+0.051606` | 59 (57) | **DROP** |
| E2 `gaus22` (c=2.2) | val500 | 72/72 | `+0.022407 ± 0.019049` | 9,347,726 | 9,294,418 | -0.57% | `tightB101` `-0.132634` | `tight` `+0.194254` | 76 (72) | PASS |
| E2 `gaus25` (c=2.5) | val500 | 72/72 | `+0.033306 ± 0.019850` | 9,347,726 | 9,269,761 | -0.83% | `cost-heavy` `-0.090693` | `tightB105` `+0.158276` | 82 (72) | **PASS (best E2)** |
| E2 `cap25` (hard cap) | val500 | 72/72 | `-0.078281 ± 0.016139` | 9,347,726 | 9,168,008 | -1.92% | `cost-heavy` `-0.205073` | `tightB105` `+0.001482` | 64 (72) | **DROP** |
| E3 `pol` (1a + oi) | val500 | 72/72 | `+0.012502 ± 0.021313` | 9,821,600 | 9,825,220 | +0.04% | `tightB105` `-0.110155` | `cost-heavy` `+0.187116` | 69 (71) | PASS |
| E3 `pol` (1a + oi) | stress500 | 24/24 | `+0.005042 ± 0.026842` | 9,104,895 | 9,071,089 | -0.37% | `pinned10` `-0.074646` | `sparse-risk` `+0.111856` | 65 (65) | PASS |
| Combo `gaus25` | val500 | 72/72 | `+0.026045 ± 0.018429` | 9,653,179 | 9,542,050 | -1.15% | `cost-heavy` `-0.097005` | `wide-intervals` `+0.151207` | 80 (66) | PASS |
| Combo `gaus25+pol` | val500 | 72/72 | `+0.020910 ± 0.018338` | 9,653,179 | 9,537,601 | -1.20% | `wide-intervals` `-0.110082` | `tight` `+0.132152` | 110 (66) | **PASS** |

*Note on advancement*: The strongest E2 variant (`gaus25`, wrapped as `src/exp_p17_gaus25.cpp` with default `ACC_MODE=2`) and the E2+E3 combination (`src/exp_p17_combo.cpp`) were advanced to the full 2-seed paired suite (`val500`, `train500`, `tightb_old`, pooled `tightB`). Standalone `gaus22` (dominated by `gaus25`) and standalone `pol` (marginal `+0.0125`, `0.0000` on `branch6-dag`) were not run through separate full paired suites once both `gaus25` and `combo` turned negative at `TIME_SCALE=1.0`.

### Quarterly Acceptance (`qacc`) in Screening

*(Note: `tools/p14_eval.py` logs move `stats[...]` rather than `qacc`, so quarterly acceptance is reported from the dedicated screening runs.)*

| Run | Split | Base `[Q1, Q2, Q3, Q4]` | Cand `[Q1, Q2, Q3, Q4]` |
|---|---|---|---|
| E1 `jcA` | val500 | `[0.08917, 0.00475, 0.00049, 0.00014]` | `[0.09189, 0.00501, 0.00051, 0.00014]` |
| E1 `jcB` | val500 | `[0.08917, 0.00475, 0.00049, 0.00014]` | `[0.09322, 0.00516, 0.00052, 0.00013]` |
| E2 `gaus22` | val500 | `[0.09048, 0.00476, 0.00051, 0.00015]` | `[0.09036, 0.00732, 0.00113, 0.00024]` |
| E2 `gaus25` | val500 | `[0.09048, 0.00476, 0.00051, 0.00015]` | `[0.09007, 0.00964, 0.00171, 0.00029]` |
| E2 `cap25` | val500 | `[0.09048, 0.00476, 0.00051, 0.00015]` | `[0.09059, 0.00414, 0.00032, 0.00010]` |
| E3 `pol` | val500 | `[0.09048, 0.00474, 0.00050, 0.00014]` | `[0.09024, 0.00474, 0.00052, 0.00014]` |
| E3 `pol` | stress500 | `[0.14280, 0.02543, 0.00440, 0.00040]` | `[0.14278, 0.02555, 0.00437, 0.00040]` |
| Combo `gaus25` | val500 | `[0.09125, 0.00479, 0.00049, 0.00014]` | `[0.09104, 0.00967, 0.00169, 0.00028]` |
| Combo `gaus25+pol` | val500 | `[0.09125, 0.00479, 0.00049, 0.00014]` | `[0.09093, 0.00966, 0.00170, 0.00030]` |

`gaus25` keeps Q1 identical (`t < 0.35`) and lifts Q2 `2.0x`, Q3 `3.4x`, and Q4 `2.0x` at `< 1.2%` IPS cost.

### E3 (`pol`) Commit Counts & `TEST_E3` Fuzz Verification

- **`TEST_E3` fuzzing**: `0` mismatches across all 4 checks (`tight_n500_s6`, `dense-dag_n500_s6`, `wide-intervals_n500_s6` at `1e6` each; `-D_GLIBCXX_DEBUG narrow-intervals_n500_s6` at `50k`).
- **Commit counts (`p17=[c=...;1a=...;oi=...]`)**:
  - `E3 pol` on `val500`: `calls=67 (0.93/inst)`, `1a=56 (0.78/inst)`, `oi=1 (0.01/inst)`. Highest `1a/inst`: `narrow-intervals` `4.50`, `tightB100` `1.00`, `dense-dag/maxvals/risk-heavy/tightB105` `0.67`; only `tightB100` had an `oi` commit (`0.17/inst`).
  - `E3 pol` on `stress500`: `calls=30 (1.25/inst)`, `1a=20 (0.83/inst)`, `oi=0 (0.00/inst)`. **`branch6-dag`**: `calls/i=4.00, 1a/i=0.00, oi/i=0.00, diff=+0.000000` (completely unchanged). Other `stress500` families: `anti-corr` `1a/i=3.50 (diff=-0.050021)`, `zipf-cost` `1a/i=1.00 (+0.002053)`, `sparse-risk` `1a/i=0.25 (+0.111856)`, `pinned10` `1a/i=0.25 (-0.074646)`, `clustered` `calls/i=0.00 (+0.041006)`.
  - `Combo gaus25+pol` on `val500`: `calls=87 (1.21/inst)`, `1a=1420 (19.72/inst)`, `oi=4 (0.06/inst)` (`gain-heavy` `43.67`, `tightB105` `33.00`, `tight` `27.83`, `wide-intervals` `24.83`, `maxvals` `23.00`). Because `gaus25` leaves `best_feas_p` warmer during stagnation checks, `1a` finds many more strictly improving moves, though it still does not translate to a net gain over `gaus25` at `TIME_SCALE=1.0`.

---

## 2. Full Paired Interleaved Results (`2` seeds, `TIME_SCALE=1.0` and `0.5`, 4 workers)

### Summary vs `src/solve.cpp` (Phase 15)

| Candidate | Split | TS | Valid (base) | BaseMean | CandMean | Diff ± SE | IPS% |
|---|---:|---:|---:|---:|---:|---:|---:|
| `gaus25` | val500 | 1.0 | 144/144 (144/144) | 37.759538 | 37.753195 | `-0.006344 ± 0.013721` | -1.1% |
| `gaus25` | val500 | 0.5 | 144/144 (144/144) | 37.536966 | 37.561521 | `+0.024554 ± 0.012679` | -1.6% |
| `gaus25` | train500 | 1.0 | 144/144 (144/144) | 37.721493 | 37.681612 | `-0.039881 ± 0.013833` | -1.0% |
| `gaus25` | train500 | 0.5 | 144/144 (144/144) | 37.506260 | 37.545858 | `+0.039598 ± 0.015083` | -1.7% |
| `gaus25` | all500 (144) | 1.0 | 288/288 | - | - | `-0.023112 ± 0.009808` | - |
| `gaus25` | all500 (144) | 0.5 | 288/288 | - | - | `+0.032076 ± 0.009838` | - |
| `combo` | val500 | 1.0 | 144/144 (144/144) | 37.759538 | 37.745922 | `-0.013616 ± 0.014215` | -0.9% |
| `combo` | val500 | 0.5 | 144/144 (144/144) | 37.536966 | 37.562672 | `+0.025706 ± 0.012852` | -1.1% |
| `combo` | train500 | 1.0 | 144/144 (144/144) | 37.721493 | 37.692409 | `-0.029084 ± 0.013471` | -2.1% |
| `combo` | train500 | 0.5 | 144/144 (144/144) | 37.506260 | 37.534318 | `+0.028058 ± 0.016555` | -1.3% |
| `combo` | all500 (144) | 1.0 | 288/288 | - | - | `-0.021350 ± 0.009779` | - |
| `combo` | all500 (144) | 0.5 | 288/288 | - | - | `+0.026882 ± 0.010443` | - |

**Interpretation**: Both `gaus25` and `combo` show a remarkably consistent **time-budget crossover** across both `val500` and `train500`:
- At `TS=0.5` (short budget), the warmer Q2–Q4 Gaussian tail helps (`+0.025..+0.040`, `all500 = +0.0321 ± 0.0098` for `gaus25`, `+0.0269 ± 0.0104` for `combo`).
- At `TS=1.0` (full budget), the extra late-run noise hurts final settling on `loose` (`-0.1078` / `-0.1318`), `wide-intervals` (`-0.0686` / `-0.1577`), and `gain-heavy` (`-0.0458` / `-0.0495`), pushing `all500` negative (`-0.0231 ± 0.0098` for `gaus25`, `-0.0214 ± 0.0098` for `combo`).

### Per-Family Full Paired Breakdown (`TIME_SCALE=1.0`)

| Family (n=6) | `val500` `gaus25` | `val500` `combo` | `train500` `gaus25` | `train500` `combo` |
|---|---:|---:|---:|---:|
| `cost-heavy` | `+0.009394` (-2.7%) | `-0.022874` (-1.7%) | `+0.027551` (-1.5%) | `+0.026579` (-2.6%) |
| `dense-dag` | `+0.026995` (-2.0%) | `+0.006439` (-0.7%) | `-0.052669` (-2.6%) | `-0.051700` (-2.8%) |
| `gain-heavy` | `-0.045806` (-2.9%) | `-0.012195` (-2.4%) | `-0.049544` (-1.6%) | `-0.023611` (-1.3%) |
| `loose` | `-0.107831` (-1.9%) | `+0.017300` (-0.9%) | `-0.131771` (-2.0%) | `-0.073244` (-0.6%) |
| `maxvals` | `+0.059137` (-2.2%) | `+0.050650` (-1.8%) | `-0.035326` (-2.4%) | `-0.049273` (-1.7%) |
| `narrow-intervals` | `-0.007729` (-0.4%) | `-0.005821` (-1.2%) | `+0.000215` (+0.7%) | `+0.012130` (-2.9%) |
| `risk-heavy` | `+0.017487` (+0.4%) | `+0.012123` (+0.2%) | `+0.014561` (-0.1%) | `-0.001787` (-2.3%) |
| `tight` | `-0.056920` (+0.0%) | `-0.038102` (-0.3%) | `+0.038465` (+0.2%) | `+0.007955` (-2.9%) |
| `tightB100` | `+0.005144` (+1.1%) | `-0.061959` (+1.3%) | `-0.041095` (-1.5%) | `-0.035503` (-4.0%) |
| `tightB101` | `+0.067785` (-0.9%) | `+0.022805` (+0.2%) | `-0.071461` (+1.2%) | `-0.014994` (-0.2%) |
| `tightB105` | `+0.024863` (-1.9%) | `-0.019887` (-1.1%) | `-0.019756` (-1.3%) | `+0.008762` (-1.3%) |
| `wide-intervals` | `-0.068642` (-0.3%) | `-0.111869` (-1.7%) | `-0.157737` (-2.0%) | `-0.154315` (-2.5%) |
| **`REAL_LIKE` (54)** | `-0.004991` (-1.1%) | `-0.027051` (-0.9%) | `-0.036226` (-0.9%) | `-0.024966` (-2.3%) |
| **`OVERALL` (72)** | **`-0.006344`** (-1.1%) | **`-0.013616`** (-0.9%) | **`-0.039881`** (-1.0%) | **`-0.029084`** (-2.1%) |

### Pooled `tightB` (93 instances: `val500` + `train500` + `old_val` + `old_train` + `pool30`)

All `tightb_old` runs: `114/114` valid for `base`, `gaus25`, and `combo` at both `TS=1.0` and `TS=0.5`.

| Group | Cnt | `gaus25` TS=1.0 | `gaus25` TS=0.5 | `combo` TS=1.0 | `combo` TS=0.5 |
|---|---:|---:|---:|---:|---:|
| `tightB100_all` | 51 | `+0.018344 ± 0.023731` | `+0.080047 ± 0.054451` | `-0.019177 ± 0.023262` | `+0.065087 ± 0.050303` |
| `tightB101_all` | 21 | `-0.009079 ± 0.024092` | `+0.034748 ± 0.025459` | `+0.006225 ± 0.023216` | `+0.043739 ± 0.029466` |
| `tightB105_all` | 21 | `-0.000788 ± 0.014243` | `+0.024981 ± 0.015864` | `-0.002147 ± 0.018201` | `+0.023208 ± 0.023623` |
| `new_500_tightB` | 36 | `-0.005753 ± 0.015913` | `+0.036926 ± 0.017511` | `-0.016796 ± 0.019398` | `+0.033337 ± 0.018629` |
| `old_57_tightB` | 57 | `+0.016412 ± 0.021301` | `+0.070304 ± 0.048752` | `-0.005048 ± 0.020020` | `+0.061846 ± 0.045553` |
| **`ALL_tightB_pooled`** | **93** | **`+0.007832 ± 0.014417`** | **`+0.057384 ± 0.030573`** | **`-0.009595 ± 0.014328`** | **`+0.050810 ± 0.028764`** |

*(No subgroup of `>= 20` instances dropped by `> 0.3` points.)*

---

## 3. Gate (b) Verdict & Clean-Submit Status

| Gate (b) Requirement | Threshold | `gaus25` | `combo` | Result |
|---|---:|---:|---:|---|
| `val500 @ 1.0` | `>= +0.10` | `-0.006344 ± 0.013721` | `-0.013616 ± 0.014215` | **FAIL** |
| `val500 @ 0.5` | `>= -0.02` | `+0.024554 ± 0.012679` | `+0.025706 ± 0.012852` | PASS |
| `train500 @ 0.5` | `>= -0.02` | `+0.039598 ± 0.015083` | `+0.028058 ± 0.016555` | PASS |
| `train500 @ 1.0` | `>= -0.05` | `-0.039881 ± 0.013833` | `-0.029084 ± 0.013471` | PASS |
| `pooled tightB (93)` @ 1.0 / 0.5 | `>= -0.05` | `+0.007832` / `+0.057384` | `-0.009595` / `+0.050810` | PASS |
| `>= 20` subgroup drop | `<= 0.30` | none | none | PASS |

- **Did `src/solve.cpp` change?**: **No** (stays Phase 15 `exp_p15_final.cpp`).
- **Did `src/submit.cpp` change?**: **No** (`58,955` bytes, `2,297` lines, `< 64,500` bytes).
- **Clean-submit check**: **PASS** (`0` hits for `DEBUG|TEST_|MINCOST|PROFILE|getenv|TIME_SCALE|stderr|cerr|argv`, `0` hits for `#pragma` / `__int128`).
