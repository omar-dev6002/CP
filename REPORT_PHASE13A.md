# Phase 13A Report (`icpc-routing`)

Completed `2026-12-14` in `src/exp_p13_*.cpp` and `tools/p13_eval.py`. Baseline for all measurements is `src/solve.cpp` (`best_40.880316.cpp`).

---

## 1. SA Loop Profiling at `N=500` (`src/exp_p13_prof.cpp`)

Uninstrumented baseline (`src/solve.cpp`, `-DDEBUG`) and Win64 statistical RIP sampling (`~6,436–6,851` samples per `4.11 s` SA window, `<5%` sampling overhead) on 4 `data/val/` `N=500` instances:

### Uninstrumented Baseline Metrics (`src/solve.cpp`)
| Instance | `ips` | SA Proposals | Feasible (%) | Accepted (Prop % / Feas %) |
|---|---:|---:|---:|---:|
| `loose_n500_s3.in` | `14,954,870` | `61,756,672` | `41,111,494` (`66.57%`) | `1,696,637` (`2.75%` / `4.13%`) |
| `tight_n500_s3.in` | `16,176,869` | `66,814,720` | `41,208,669` (`61.68%`) | `1,847,433` (`2.77%` / `4.48%`) |
| `dense-dag_n500_s3.in` | `17,132,197` | `70,836,736` | `29,817,518` (`42.09%`) | `1,603,183` (`2.26%` / `5.38%`) |
| `wide-intervals_n500_s3.in` | `11,469,389` | `47,365,120` | `34,178,545` (`72.16%`) | `1,398,998` (`2.95%` / `4.09%`) |

### Time Share Breakdown (`exp_p13_prof.cpp` RIP Samples)
| Bucket | `loose_n500_s3` | `tight_n500_s3` | `dense-dag_n500_s3` | `wide-intervals_n500_s3` |
|---|---:|---:|---:|---:|
| Proposal sampling (`sample_*` + `roll`) | `20.84%` | `21.56%` | `30.54%` | `19.35%` |
| `O(1)` integer delta (`delta_cost` + `delta_ge`) | `26.32%` | `26.09%` | `16.58%` | `23.53%` |
| Objective `eval_phi` (incl. `libm log`) | `12.41%` (`9.51%` `log`) | `11.94%` (`9.31%` `log`) | `9.41%` (`7.50%` `log`) | `12.93%` (`10.08%` `log`) |
| Metropolis test | `4.80%` | `5.19%` | `3.36%` | `4.67%` |
| Feasibility — Window (`can_swap_*_window`) | `12.69%` | `12.83%` | `16.64%` | `11.83%` |
| Feasibility — DAG (`can_swap_*_dag`) | `12.29%` | `12.10%` | `16.01%` | `13.71%` |
| Feasibility callsite / bookkeeping | `1.09%` | `1.24%` | `1.23%` | `1.19%` |
| Apply & update on accept (`rotate`/`update_range`/`best`) | `8.25%` | `7.40%` | `3.68%` | `11.45%` |
| Schedule / `exp` / `rebuild_cand_lists` / IAT | `1.30%` | `1.64%` | `2.56%` | `1.33%` |
| **Total samples (`N`)** | **`6,436`** | **`6,766`** | **`6,851`** | **`6,448`** |

**Threshold triggers**:
- **Step 3 triggered (`>15%`)**: Window checks (`11.83%–16.64%`) + update-on-accept (`3.68%–11.45%`, dominated by `prefMask` `1.55%–6.34%` and sparse table `1.18%–3.74%`) total **`20.23%–23.28%`** across all 4 instances (and window checks alone reach `16.64%` on `dense-dag`).
- **Step 4 triggered (`>10%`)**: `libm` (`log` + `exp` + IAT trampoline) reaches **`10.28%`** on `wide-intervals_n500_s3` (and `9.56%–9.72%` on `tight`/`loose`; even higher once `exp_p13_order` evaluates `eval_phi` on 100% of proposals).

---

## 2–4. Variants Built & Verification

All variants stay strictly in `int64` (`O<=50000`, `pin<=10000`, `L0<=200000`, `N<=500`; no `__int128`), compile cleanly with `-O2 -std=c++17 -static -Wall -Wextra`, and pass `TEST_DELTAS` and `TEST_FEAS` with **`0` mismatches**:

1. **`src/exp_p13_order.cpp`** (Step 2): Reorders SA iterations to `sample -> draw threshold -> O(1) delta + eval_phi -> Metropolis reject -> DAG+window feasibility -> apply`.
   - `TEST_DELTAS` (`1e6`, `tight_n500_s3`): `469,808` feasible applied, **`0` mismatches**.
   - `TEST_FEAS` (`1e6`, `tight_n500_s3`): `802,109` feasible applied, **`0` mismatches**.
   - Counterbalanced ABBA `ips` vs `solve.cpp` (`TIME_SCALE=1.0`): `loose` `10.64M -> 14.40M` (`+35.44%`), `tight` `10.92M -> 14.05M` (`+28.60%`), `dense-dag` `13.08M -> 15.56M` (`+18.96%`), `wide-intervals` `9.84M -> 12.58M` (`+27.87%`).
2. **`src/exp_p13_slack.cpp`** (Step 3): Replaces `stL`/`stR` sparse tables and `zeroL`/`zeroR` suffix propagation with flat `slackL`/`slackR` arrays scanned directly over `[a..b]` and `[b+1..c]` (shorter side checked first) and updated strictly over `[a..c]`.
   - `TEST_FEAS` (`1e6` each): `tight_n30_s3` (`264,173` applied, `0` mismatches), `wide-intervals_n150_s3` (`751,583` applied, `0` mismatches), `tight_n500_s3` (`802,109` applied, `0` mismatches).
   - `TEST_DELTAS` (`1e6`, `wide-intervals_n500_s3`): `521,283` applied, **`0` mismatches**.
   - Standalone ABBA `ips` vs `solve.cpp`: `-2.60%` to `-13.96%` because removing `zeroL`/`zeroR` causes long `cand` spans to scan before Metropolis rejection.
3. **`src/exp_p13_fastlog.cpp`** (Step 4): Adds precomputed 65,536-entry `-log(u)` table (`neg_log_table`) + Padé `[3/3]` rational approximation of `log(1+x)` (`x*(60+x*(60+11*x))/(60+x*(90+x*(36+3*x)))`, max error `3.33e-13` for `|x| <= 0.05`) on top of `exp_p13_order`, refreshing and using exact `std::log` whenever `cur_true_obj > best_feas_obj - 1e-7` (or `!has_best_feas`) and every 256 iterations.
   - `TEST_DELTAS` / `TEST_FEAS` (`1e6`, `tight_n500_s3`): **`0` mismatches**.
4. **`src/exp_p13_combo.cpp`** (Steps 2+3+4): Combines `exp_p13_order` + `exp_p13_slack` + `exp_p13_fastlog`. Because `order` filters ~95–97% of moves before `can_swap_blocks_window`, flat `slack` adds speedup on top of `fastlog` without paying for long `cand` scans on rejected moves.
   - `TEST_DELTAS` / `TEST_FEAS` (`1e6`, `tight_n500_s3`): **`0` mismatches**.
   - Counterbalanced ABBA `ips` at `TIME_SCALE=1.0` (`BASE -> ORDER -> FASTLOG -> COMBO`):
     - `loose_n500_s3`: `15.15M -> 20.17M (+33.1%) -> 22.22M (+46.6%) -> 22.59M (+49.1%)`
     - `tight_n500_s3`: `16.03M -> 21.17M (+32.1%) -> 22.93M (+43.1%) -> 23.74M (+48.1%)`
     - `dense-dag_n500_s3`: `18.37M -> 21.84M (+18.9%) -> 23.83M (+29.7%) -> 24.22M (+31.8%)`
     - `wide-intervals_n500_s3`: `13.84M -> 19.86M (+43.5%) -> 21.57M (+55.9%) -> 22.36M (+61.6%)`
5. **`src/exp_p13_winfirst.cpp`** (Follow-up diagnostic): Runs flat `can_swap_*_window` before `delta`/`Metropolis` and `can_swap_*_dag` after `Metropolis` (`TEST_DELTAS`/`TEST_FEAS` `1e6`: `0` mismatches). Recovers `narrow-intervals` `ips` (`-37.2% -> +12.9%`) and `dense-dag` (`+15.1% -> +19.7%`), but drops `wide-intervals` (`+86.9% -> +30.8%`) due to `cand` window scans on 100% of proposals.

---

## 5. Paired Interleaved Evaluation vs `src/solve.cpp` (`tools/p13_eval.py`, 4 Workers, 2 Seeds)

100% valid across all runs (`180/180` on `VAL 1.0`, `180/180` on `VAL 0.5`, `198/198` on `TRAIN 1.0`, `198/198` on `TRAIN 0.5`).

| Variant | Split (`TS`) | `OVERALL` Mean | `OVERALL` Diff ± SE | `REAL_LIKE` Diff ± SE | `N=500` Diff ± SE | Overall `ips` (`Diff%`) | `N=500` `ips` (`Diff%`) |
|---|---|---:|---:|---:|---:|---:|---:|
| `base` (`solve.cpp`) | `VAL (1.0)` | `40.752105` | `—` | `—` | `—` | `9,632,498` | `7,220,258` |
| `base` (`solve.cpp`) | `VAL (0.5)` | `40.659430` | `—` | `—` | `—` | `9,714,251` | `7,216,684` |
| `base` (`solve.cpp`) | `TRAIN (1.0)` | `39.334560` | `—` | `—` | `—` | `9,384,798` | `6,965,614` |
| `base` (`solve.cpp`) | `TRAIN (0.5)` | `39.227551` | `—` | `—` | `—` | `9,457,949` | `6,898,808` |
| `exp_p13_order` | `VAL (1.0)` | `40.781170` | `+0.029065 ± 0.013135` | `+0.027546 ± 0.013296` | `+0.063593 ± 0.028451` | `9,610,970` (`-0.2%`) | `7,516,975` (`+4.1%`) |
| `exp_p13_order` | `VAL (0.5)` | `40.654959` | `-0.004471 ± 0.011833` | `-0.026723 ± 0.010372` | `-0.021270 ± 0.025487` | `9,347,608` (`-3.8%`) | `7,052,201` (`-2.3%`) |
| `exp_p13_order` | `TRAIN (1.0)` | `39.336451` | `+0.001891 ± 0.022041` | `-0.001462 ± 0.029492` | `+0.040020 ± 0.030467` | `9,223,774` (`-1.7%`) | `7,277,560` (`+4.5%`) |
| `exp_p13_order` | `TRAIN (0.5)` | `39.232647` | `+0.005096 ± 0.027235` | `+0.011014 ± 0.036843` | `+0.066205 ± 0.026388` | `9,021,294` (`-4.6%`) | `6,908,635` (`+0.1%`) |
| `exp_p13_slack` | `VAL (1.0)` | `40.749671` | `-0.002434 ± 0.015058` | `+0.002109 ± 0.014311` | `-0.027882 ± 0.035171` | `9,360,602` (`-2.8%`) | `6,925,609` (`-4.1%`) |
| `exp_p13_slack` | `VAL (0.5)` | `40.644532` | `-0.014898 ± 0.012582` | `-0.024950 ± 0.015095` | `-0.048850 ± 0.026856` | `9,462,961` (`-2.6%`) | `6,885,800` (`-4.6%`) |
| `exp_p13_slack` | `TRAIN (1.0)` | `39.316142` | `-0.018418 ± 0.019668` | `-0.023897 ± 0.025220` | `-0.033660 ± 0.028076` | `8,993,299` (`-4.2%`) | `6,605,424` (`-5.2%`) |
| `exp_p13_slack` | `TRAIN (0.5)` | `39.212107` | `-0.015444 ± 0.011666` | `-0.011423 ± 0.013122` | `-0.005555 ± 0.028709` | `8,929,432` (`-5.6%`) | `6,443,835` (`-6.6%`) |
| `exp_p13_fastlog` | `VAL (1.0)` | `40.791446` | `+0.039341 ± 0.016176` | `+0.043499 ± 0.017799` | `+0.106933 ± 0.038632` | `10,178,392` (`+5.7%`) | `8,283,575` (`+14.7%`) |
| `exp_p13_fastlog` | `VAL (0.5)` | `40.681720` | `+0.022289 ± 0.012518` | `+0.008652 ± 0.013936` | `+0.021458 ± 0.029405` | `9,771,930` (`+0.6%`) | `7,567,578` (`+4.9%`) |
| `exp_p13_fastlog` | `TRAIN (1.0)` | `39.366984` | `+0.032424 ± 0.014041` | `+0.031644 ± 0.015848` | `+0.060252 ± 0.026798` | `9,655,405` (`+2.9%`) | `7,864,464` (`+12.9%`) |
| `exp_p13_fastlog` | `TRAIN (0.5)` | `39.219685` | `-0.007866 ± 0.031951` | `-0.018288 ± 0.042545` | `+0.074526 ± 0.031569` | `9,550,301` (`+1.0%`) | `7,406,027` (`+7.4%`) |
| **`exp_p13_combo`** | **`VAL (1.0)`** | **`40.790409`** | **`+0.038304 ± 0.014019`** | **`+0.051694 ± 0.015257`** | **`+0.078086 ± 0.029239`** | **`10,390,922` (`+7.9%`)** | **`8,424,898` (`+16.7%`)** |
| **`exp_p13_combo`** | **`VAL (0.5)`** | **`40.696551`** | **`+0.037121 ± 0.012919`** | **`+0.028433 ± 0.016053`** | **`+0.091236 ± 0.026094`** | **`10,610,804` (`+9.2%`)** | **`8,654,039` (`+19.9%`)** |
| **`exp_p13_combo`** | **`TRAIN (1.0)`** | **`39.365273`** | **`+0.030713 ± 0.012414`** | **`+0.032327 ± 0.011544`** | **`+0.050363 ± 0.028856`** | **`9,873,195` (`+5.2%`)** | **`8,075,136` (`+15.9%`)** |
| **`exp_p13_combo`** | **`TRAIN (0.5)`** | **`39.272595`** | **`+0.045045 ± 0.013476`** | **`+0.047137 ± 0.015788`** | **`+0.098592 ± 0.031479`** | **`9,898,655` (`+4.7%`)** | **`7,995,362` (`+15.9%`)** |
| `exp_p13_winfirst` | `VAL (1.0)` | `40.767592` | `+0.010215 ± 0.011325` | `+0.004326 ± 0.011155` | `+0.028162 ± 0.028404` | `9,849,985` (`+3.7%`) | `7,814,790` (`+7.6%`) |
| `exp_p13_winfirst` | `VAL (0.5)` | `40.640724` | `+0.014412 ± 0.014798` | `+0.014412 ± 0.016563` | `+0.016306 ± 0.036802` | `9,676,959` (`+3.1%`) | `7,691,705` (`+10.3%`) |

*(Note: `exp_p13_winfirst` baseline was `VAL 1.0 = 40.757378`, `ips = 9,501,732` and `VAL 0.5 = 40.626312`, `ips = 9,387,046`.)*

---

## 6. Promotion Gate Verdict

- `exp_p13_combo` shows consistent `N=500` score gains (`+0.0781` / `+0.0912` on `VAL`, `+0.0504` / `+0.0986` on `TRAIN`), `+15.9%–19.9%` `N=500` `ips` (`+35.2%–41.4%` on `wide-intervals`), passes `TRAIN (0.5)` (`+0.0450 >= +0.03`), and is positive at `1.0x` (`+0.0383` / `+0.0307 >= -0.02`).
- However, because `N=30` (`0.000` headroom) and `narrow-intervals` (`-33.4%` `ips`) dilute the overall average, `exp_p13_combo` scores **`+0.037121` on `VAL (0.5)`**, `0.0029` below the standing Gate (b) threshold (`>= +0.04`).
- **Verdict**: **No candidate promoted in Phase 13A.** `src/solve.cpp` (`best_40.880316.cpp`) and `src/submit.cpp` remain unchanged. The `order + slack + fastlog` speedup remains an ideal candidate to pair with move-operator gains in Phase 13B/14.
