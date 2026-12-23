# Phase 14A Report (`icpc-routing`)

Completed `2026-12-15` (`src/exp_p14_cc.cpp`, `tools/gen_500_suites.py`, `tools/p14_eval.py`). Baseline for all evaluations is `src/solve.cpp` (`best_40.919120.cpp`, promoted in Phase 13B). **`src/exp_p14_cc.cpp` was NOT promoted** because `val500` at `TIME_SCALE=1.0` improved by `+0.059808 ± 0.018144`, below the `+0.10` threshold in the new `AGENTS.md` promotion rule.

---

## 1. New `N=500` Suites (`data/val500` and `data/train500`)

Generated `72` `N=500` instances in `data/train500/` (`s0..s5`, distinct seeds `14100000..14202005`) and `72` `N=500` instances in `data/val500/` (`s6..s11`, distinct seeds `15100000..15202011`) across all `12` families (`6` per family per split; `tightB100`, `tightB101`, `tightB105` generated from distinct fresh `loose` seeds via `tools/tighten.py` + `exp_p6_mincost.cpp`).
- **Validation**: `72/72` `data/train500` and `72/72` `data/val500` passed `tools/validate_input.py`, and all `144/144` `.hid` witnesses passed `tools/my_scorer.exe` (`VALID`).
- **Disjointness**: All seeds (`14.1M–15.2M`) are disjoint from `data/` (`1..1e6`), `data/suite/` (`420k`), `data/tightB100_pool/` (`910k–960k`), `data/oracle1/2/` (`100k–260k`), and `data/planted/` (`20.26M+`).

---

## 2. Updated Standing Promotion Rule (`AGENTS.md`)

Updated `AGENTS.md` Gate (b) to evaluate candidates via paired interleaved runs on `data/val500` and `data/train500` (`2` seeds, `TIME_SCALE=1.0` and `0.5`, max `4` workers):
1. `val500` at `1.0` improves by `>= +0.10` (report SE);
2. `val500` and `train500` at `0.5` are `>= -0.02`;
3. `train500` at `1.0` is `>= -0.05`;
4. Pooled `tightB` over all `tightB` instances (`93` total across `val500`, `train500`, `val`, `train`, `tightB100_pool`) is `>= -0.05` at both `1.0` and `0.5`, with no `>= 20` subgroup dropping `> 0.3`;
5. All older gates pass (`bench_run.py` on old suites, `oracle1/2` `240/240`, `planted` `243/243`, `stress.sh`, `TEST_DELTAS`, `TEST_FEAS`, `timing_audit.py` max `<= 4400 ms`, clean C++17 & C++20 `-Wall -Wextra` build).

---

## 3. Baseline & 4-Seed Noise (`src/solve.cpp`)

### Sequential Baseline (`TIME_SCALE=1.0`, default seed)
| Family (`6` each) | `val500` Valid | `val500` Mean | `val500` Mean IPS | `train500` Valid | `train500` Mean | `train500` Mean IPS |
|---|---:|---:|---:|---:|---:|---:|
| `cost-heavy` | 6/6 | 37.752416 | 15,666,634 | 6/6 | 37.349299 | 15,743,131 |
| `dense-dag` | 6/6 | 38.279634 | 17,995,860 | 6/6 | 38.199574 | 17,792,798 |
| `gain-heavy` | 6/6 | 52.079357 | 16,333,546 | 6/6 | 52.379206 | 15,844,377 |
| `loose` | 6/6 | 62.320249 | 15,644,458 | 6/6 | 62.019272 | 14,650,052 |
| `maxvals` | 6/6 | 51.739081 | 15,269,598 | 6/6 | 51.370423 | 8,457,548 |
| `narrow-intervals` | 6/6 | 25.636511 | 32,742,115 | 6/6 | 25.410506 | 30,113,505 |
| `risk-heavy` | 6/6 | 12.301921 | 16,540,775 | 6/6 | 12.368465 | 16,202,989 |
| `tight` | 6/6 | 34.805534 | 16,106,494 | 6/6 | 34.950583 | 15,960,973 |
| `tightB100` | 6/6 | 26.823252 | 19,832,879 | 6/6 | 27.341915 | 19,445,146 |
| `tightB101` | 6/6 | 28.969443 | 18,675,919 | 6/6 | 28.744718 | 18,662,981 |
| `tightB105` | 6/6 | 30.603807 | 16,733,232 | 6/6 | 30.659847 | 16,811,412 |
| `wide-intervals` | 6/6 | 50.854613 | 12,691,140 | 6/6 | 51.269862 | 13,185,568 |
| **OVERALL (`72`)** | **72/72** | **37.680485** | **17,852,721** | **72/72** | **37.671973** | **16,905,873** |

*(Max internal time: `4150.04 ms` on `val500`, `4150.10 ms` on `train500`; max wall time: `4323.10 ms` / `4176.51 ms`.)*

### 4-Seed Noise on `12` `val500` (`s6`) Instances (`48/48` Valid, Sequential `TIME_SCALE=1.0`)
| Instance | Mean | StdDev | Min | Max |
|---|---:|---:|---:|---:|
| `loose_n500_s6.in` | 61.688497 | 0.148122 | 61.511941 | 61.847583 |
| `tight_n500_s6.in` | 35.120757 | 0.084229 | 35.060989 | 35.243235 |
| `gain-heavy_n500_s6.in` | 51.553308 | 0.058098 | 51.499611 | 51.621434 |
| `risk-heavy_n500_s6.in` | 12.302411 | 0.029331 | 12.262645 | 12.324776 |
| `cost-heavy_n500_s6.in` | 37.589751 | 0.105279 | 37.493606 | 37.729250 |
| `dense-dag_n500_s6.in` | 38.702123 | 0.161024 | 38.533884 | 38.883583 |
| `wide-intervals_n500_s6.in` | 49.744855 | 0.162865 | 49.561784 | 49.948141 |
| `narrow-intervals_n500_s6.in` | 25.497788 | 0.007549 | 25.487204 | 25.504004 |
| `maxvals_n500_s6.in` | 51.854022 | 0.077551 | 51.750077 | 51.916188 |
| `tightB100_n500_s6.in` | 27.672054 | 0.165615 | 27.526656 | 27.910299 |
| `tightB101_n500_s6.in` | 29.295049 | 0.180080 | 29.039561 | 29.458633 |
| `tightB105_n500_s6.in` | 30.331834 | 0.086219 | 30.244995 | 30.450646 |

- Mean per-instance StdDev: `0.105497`, RMS per-instance StdDev: `0.119083`.
- Estimated single-seed `val500` (`N=72`) suite noise (`RMS / sqrt(72)`): **`0.014034`** (`mean_sd / sqrt(72) = 0.012433`).

---

## 4. `src/exp_p14_cc.cpp` Verification & Quiet ABBA `ips`

Combined `src/solve.cpp` (`chain10`) with Phase 13A combo (`exp_p13_combo.cpp`: Metropolis test before feasibility, flat `slackL`/`slackR` arrays with `[a..c]`-only updates, `neg_log_table` + `fast_log1p_small` Padé `[3/3]` `log1p`, keeping `cur_kappa` tracking for `sample_chain_move` and `chain` in polish).
- Clean compile with `-O2 -static -Wall -Wextra` under both `-std=c++17` and `-std=c++20`.
- `TEST_DELTAS` (`1e6`, `N=500`): `tight_n500_s6` (`360,081` applied, **`0` mismatches**), `wide-intervals_n500_s6` (`401,087` applied, **`0` mismatches**).
- `TEST_FEAS` (`1e6`, `N=500`): `tight_n500_s6` (`584,449` applied, **`0` mismatches**), `wide-intervals_n500_s6` (`638,328` applied, **`0` mismatches**).

### Quiet ABBA `ips` Comparison (`TIME_SCALE=1.0`, seeds `1, 2`)
| Instance | `solve.cpp` IPS | `exp_p14_cc` IPS | Gain | `solve.cpp` Pts | `exp_p14_cc` Pts |
|---|---:|---:|---:|---:|---:|
| `loose_n500_s6.in` | 15,274,892 | 21,112,106 | +38.2% | 61.782120 | 61.885942 |
| `tight_n500_s6.in` | 15,658,877 | 21,134,284 | +35.0% | 34.954907 | 35.334372 |
| `dense-dag_n500_s6.in` | 17,533,658 | 22,093,668 | +26.0% | 38.749208 | 38.647328 |
| `wide-intervals_n500_s6.in` | 13,242,896 | 20,876,560 | +57.6% | 49.943425 | 49.903713 |
| `narrow-intervals_n500_s6.in` | 33,389,822 | 19,467,370 | -41.7% | 25.484032 | 25.493130 |
| `cost-heavy_n500_s6.in` | 15,668,309 | 21,274,766 | +35.8% | 37.504784 | 37.653379 |
| `tightB100_n500_s6.in` | 19,920,440 | 19,904,709 | -0.1% | 27.515798 | 27.655068 |
| **Mean (`7` instances)** | **18,669,842** | **20,837,638** | **+11.6%** | — | — |

---

## 5. Paired Interleaved Evaluation (`exp_p14_cc` vs `src/solve.cpp`, 4 Workers, 2 Seeds)

100% valid across all runs: `144/144` on each of `val500 1.0`, `val500 0.5`, `train500 1.0`, `train500 0.5`, and `228/228` on old `tightB` (`val + train + tightB100_pool`).

### Split Summary
| Split (`TS`) | Valid | `BaseMean` | `CandMean` | `Diff ± SE` | `BaseIPS` | `CandIPS` (`IPS%`) |
|---|---:|---:|---:|---:|---:|---:|
| `val500 (1.0)` | 144/144 | 37.578114 | 37.637922 | **`+0.059808 ± 0.018144`** | 11,934,555 | 13,445,260 (`+12.7%`) |
| `val500 (0.5)` | 144/144 | 37.369008 | 37.447247 | **`+0.078239 ± 0.016730`** | 11,866,594 | 13,247,493 (`+11.6%`) |
| `train500 (1.0)` | 144/144 | 37.591498 | 37.627106 | **`+0.035609 ± 0.014103`** | 11,721,513 | 13,254,655 (`+13.1%`) |
| `train500 (0.5)` | 144/144 | 37.336512 | 37.416261 | **`+0.079749 ± 0.021230`** | 11,598,613 | 12,893,164 (`+11.2%`) |

### Per-Family Breakdown (`Diff ± SE`, `IPS%`)
| Family (`6` each) | `val500 1.0` | `val500 0.5` | `train500 1.0` | `train500 0.5` |
|---|---|---|---|---|
| `cost-heavy` | `+0.066995 ± 0.034500` (`+30.9%`) | `+0.149390 ± 0.087014` (`+29.4%`) | `-0.000421 ± 0.046424` (`+32.4%`) | `+0.142148 ± 0.056242` (`+25.7%`) |
| `dense-dag` | `+0.072077 ± 0.048598` (`+18.4%`) | `-0.055162 ± 0.031537` (`+16.2%`) | `+0.007177 ± 0.033075` (`+15.6%`) | `+0.126911 ± 0.047424` (`+15.0%`) |
| `gain-heavy` | `-0.002155 ± 0.056099` (`+22.6%`) | `+0.101194 ± 0.034921` (`+21.9%`) | `+0.022556 ± 0.034506` (`+24.5%`) | `+0.076266 ± 0.044997` (`+23.9%`) |
| `loose` | `+0.182717 ± 0.050426` (`+30.3%`) | `+0.223019 ± 0.067821` (`+26.0%`) | `+0.115079 ± 0.040768` (`+31.3%`) | `+0.315446 ± 0.098242` (`+31.4%`) |
| `maxvals` | `+0.126301 ± 0.075450` (`+32.4%`) | `+0.086797 ± 0.051997` (`+32.8%`) | `+0.051685 ± 0.047052` (`+32.3%`) | `+0.141206 ± 0.065765` (`+30.7%`) |
| `narrow-intervals` | `-0.012851 ± 0.003509` (`-39.5%`) | `-0.003947 ± 0.006714` (`-40.8%`) | `-0.007741 ± 0.005963` (`-41.5%`) | `-0.035456 ± 0.006510` (`-41.1%`) |
| `risk-heavy` | `+0.002880 ± 0.010090` (`+25.5%`) | `+0.013242 ± 0.010067` (`+27.8%`) | `-0.001896 ± 0.007247` (`+28.4%`) | `+0.037891 ± 0.012343` (`+28.0%`) |
| `tight` | `+0.028269 ± 0.056448` (`+26.4%`) | `+0.044911 ± 0.048521` (`+26.4%`) | `+0.148094 ± 0.082315` (`+27.0%`) | `+0.048654 ± 0.077313` (`+25.1%`) |
| `tightB100` | `-0.087756 ± 0.085535` (`-4.7%`) | `+0.019353 ± 0.084335` (`-6.8%`) | `-0.025089 ± 0.071153` (`+1.6%`) | `-0.147705 ± 0.102985` (`-3.4%`) |
| `tightB101` | `+0.040295 ± 0.029282` (`+5.3%`) | `+0.071177 ± 0.024779` (`+7.0%`) | `+0.002509 ± 0.032314` (`+5.8%`) | `-0.022001 ± 0.048391` (`+3.5%`) |
| `tightB105` | `+0.051448 ± 0.034522` (`+21.5%`) | `+0.107296 ± 0.032120` (`+20.9%`) | `-0.014614 ± 0.056377` (`+21.1%`) | `+0.066877 ± 0.050798` (`+17.8%`) |
| `wide-intervals` | `+0.249477 ± 0.101200` (`+50.7%`) | `+0.181595 ± 0.070941` (`+48.7%`) | `+0.129965 ± 0.035058` (`+50.4%`) | `+0.206749 ± 0.041441` (`+46.1%`) |
| `REAL_LIKE` (`54`) | `+0.045089 ± 0.021185` (`+8.0%`) | `+0.068423 ± 0.019171` (`+6.8%`) | `+0.029160 ± 0.017221` (`+8.1%`) | `+0.051383 ± 0.022664` (`+5.9%`) |

### Pooled `tightB` Across All `93` Instances (`val500 + train500 + val + train + pool30`)
| Subgroup (`cnt`) | `TS=1.0` Base -> Cand (`Diff ± SE`) | `TS=0.5` Base -> Cand (`Diff ± SE`) |
|---|---|---|
| `tightB100_all` (`51`) | `25.176155 -> 25.271109` (`+0.094954 ± 0.090464`) | `25.015381 -> 25.023070` (`+0.007689 ± 0.091882`) |
| `tightB101_all` (`21`) | `28.641795 -> 28.668967` (`+0.027173 ± 0.013223`) | `28.494988 -> 28.533039` (`+0.038051 ± 0.025798`) |
| `tightB105_all` (`21`) | `30.602953 -> 30.637162` (`+0.034209 ± 0.020565`) | `30.448288 -> 30.511502` (`+0.063215 ± 0.021945`) |
| `new_500_tightB` (`36`) | `28.794518 -> 28.788984` (`-0.005534 ± 0.022455`) | `28.474590 -> 28.490423` (`+0.015833 ± 0.027916`) |
| `old_57_tightB` (`57`) | `26.167034 -> 26.278103` (`+0.111069 ± 0.079707`) | `26.114175 -> 26.148363` (`+0.034188 ± 0.081245`) |
| **`ALL_tightB_pooled` (`93`)** | **`27.184125 -> 27.250057` (`+0.065932 ± 0.049795`)** | **`27.027884 -> 27.054967` (`+0.027083 ± 0.050776`)** |

---

## 6. Promotion Gate Decision

- `val500` at `TS=1.0`: **`+0.059808 ± 0.018144`** (**FAIL**: `< +0.10`).
- `val500` at `TS=0.5`: **`+0.078239 ± 0.016730`** (PASS `>= -0.02`).
- `train500` at `TS=1.0`: **`+0.035609 ± 0.014103`** (PASS `>= -0.05`).
- `train500` at `TS=0.5`: **`+0.079749 ± 0.021230`** (PASS `>= -0.02`).
- `ALL_tightB_pooled` (`93`): **`+0.065932` (`1.0`) / `+0.027083` (`0.5`)** (PASS `>= -0.05`).
- **Verdict**: **Do NOT promote `exp_p14_cc`.** `src/solve.cpp` and `src/submit.cpp` stay at Phase 13B's `chain10` (`best_40.919120.cpp`). While `exp_p14_cc` gains `+11.2%–13.1%` overall `ips` (`+15%–51%` on loose/wide/cost/tight/gain/risk/maxvals/dense-dag, while losing `-40%` on `narrow-intervals`), at `4.15 s` (`TS=1.0`) the extra iterations yield `+0.060` on `val500` and `+0.036` on `train500`, short of the `+0.10` promotion bar.
