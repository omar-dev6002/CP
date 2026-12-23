# Phase 5 Report (`icpc-routing`)

All Phase 5 tasks (Steps A–E) completed on `2026-12-13` without modifying `src/solve.cpp`.

---

## A. Submission Hygiene (`src/submit.cpp`)

### Audit of `src/solve.cpp` (1440 lines)
- **`getenv` / `TIME_SCALE`**: `std::getenv("TIME_SCALE")` and `std::strtod` in `Deadline::Deadline()` (lines 51–60), plus `<cstdlib>` (line 7).
- **`DEBUG` / Test Code**: `#ifdef TEST_DELTAS` (`run_delta_tests`, lines 586–679 and 1004–1006), `#ifdef TEST_FEAS` (`run_feas_tests`, lines 681–732 and 1007–1009), `#ifdef DEBUG` summary logging (lines 1374–1432), `<iomanip>` (line 8), CLI arguments `int main(int argc, char** argv)`, and debug-only telemetry counters (`mv_prop/feas/acc`, `q_prop/feas/acc`, `cur_q`, `hc_acc`, `init_obj`, `repair_needed`, `repaired`, `fallback_used`).
- **Windows-specific headers/calls**: None (`0`).
- **`stderr` output**: Lines 907 (`Error: precedence graph has a cycle`), 994 (`Error: no available agent at position ...`), and 1392–1416 (`#ifdef DEBUG`).

### Clean `src/submit.cpp` Verification
- **Size**: **`42,455` bytes** (`41.46` KiB / `42.46` KB decimal).
- **Compile command**: `g++ -O2 -std=c++17 -Wall -Wextra src/submit.cpp -o src/submit.exe` (**0 warnings**).
- **Hygiene scan**: 0 matches for `getenv`, `TIME_SCALE`, `DEBUG`, `TEST_`, `cerr`, `stderr`, `windows`, `WIN32`, `FILE`, `fopen`.
- **10-instance byte-identity check** (`solve.cpp` vs `submit.cpp`, compiled with `g++ -O2 -std=c++17`, same seed `88172645463325252`):
  - **`10/10` byte-identical stdout**, all ending with a single `\n` (`one_nl=True`) and empty `stderr` (`no_err=True`), across `sample1.in`, `sample2.in`, `fail_385.in`, `loose_n30_s3.in`, `tight_n30_s3.in`, `gain-heavy_n30_s3.in`, `risk-heavy_n30_s3.in`, `cost-heavy_n30_s3.in`, `dense-dag_n30_s3.in`, and `tightB100_n30_s2.in`.

---

## B. Minimum-Cost Oracles (`tools/gen_oracle.py`, `src/exp_p5_fix.cpp`)

Generated two exact integer oracles (`N in {50, 200, 500}`, 20 seeds each, both `B = C_opt` (`_b0`) and `B = C_opt + 1` (`_b1`), including `O=0` and `pin=1, pout=1` agents, plus `maxvals`-scale seeds when `s % 5 == 0`). All 240 inputs passed `tools/validate_input.py` and `.hid` witness checks.

1. **Oracle 1 (`M=0`, `l=1, r=N`, exact Smith's rule `C_opt`)**:
   - Baseline (`exp_p5_oracle.cpp` = `solve.cpp` + DEBUG `first_ok_ms`): **`120/120 VALID`**, `MaxFirstOkMs = 20.16 ms`, `Cost - C_opt in {0, 1}`, `REPAIR=NOT_NEEDED` on all 120.
   - Repaired (`exp_p5_fix.cpp`): **`120/120 VALID`**, `MaxFirstOkMs = 17.72 ms`, `Cost - C_opt in {0, 1}`.

2. **Oracle 2 (Disjoint chains, `l=1, r=N`, exact Sidney chain-merging `C_opt`, verified 1000/1000 vs brute force)**:
   - Baseline (`solve.cpp`): **`80/120 VALID`** (`REPAIR=FAILED` on **all 40/40 `n500` instances**).
     - `_n50_`: `40/40`, `max_first_ok = 3.79 ms`, `Cost - C_opt = 0`
     - `_n200_`: `40/40`, `max_first_ok = 2512.52 ms`, `Cost - C_opt in {0, 1}`
     - `_n500_`: **`0/40`**, `first_ok = -1.00 ms`, e.g. `ora2_n500_s00_b0`: `Cost = 9359436340021` vs `C_opt = 8992407309645`; `ora2_n500_s01_b0`: `Cost = 179354328` vs `C_opt = 169571675`.
   - **Root-Cause Diagnosis**: EDF compares individual `r_bound` (tightened by chain length, forcing long chains too early) and individual `pin/O` without Sidney chain merging. Then `repair_cost_descent` exhausted its 3500 ms budget because (a) its `order_i x order_t` scan broke on the first improving single-agent move (`O(N^3)`), and (b) once single-agent moves hit chain-block local minima (chains up to length 35), fallback only ran 40,000 random `lenA, lenB <= 20` block samples.
   - **Fix (`src/exp_p5_fix.cpp`)**: Strengthened `repair_cost_descent` with (1) a full sweep applying the best valid relocation per agent `u` (`l_bound[u]..r_bound[u]`), and (2) a bounded split-point block sweep (`lenA, lenB <= 64`, pruned by `stR`/`stL` slack and `dCost < best_dc` before checking DAG bitsets).
   - **Fixed Oracle 2 Results**: **`120/120 VALID`** (`_n50_`: `40/40`, `max_first_ok = 3.59 ms`, `diff=0`; `_n200_`: `40/40`, `max_first_ok = 32.38 ms`, `diff=0..1`; `_n500_`: `40/40`, `max_first_ok = 266.26 ms`, `diff=0..1`).
   - **Regression Tests & Gate Verification**: Added `data/reg_ora2_n500_s00_b0.in` and `data/reg_ora2_n500_s01_b0.in`. On `exp_p5_fix.cpp`: `data/` (`bench.sh 1.0x`) = **`22/22 VALID` (`31.693595`)**, `data/val/` (`bench.sh 1.0x`) = **`90/90 VALID` (`40.634230`)** (all 3 `tightB` families improved vs `40.703823`: `27.388`, `28.805`, `30.451`; overall `-0.0696` vs `best_40.703823` due to SA run variance, `+0.0225` above concurrent `cost_dist` run `40.611722`), `TEST_DELTAS=0`, `TEST_FEAS=0`, `stress.sh` = `0/502` invalid (`0.999976`). Kept `src/solve.cpp` unchanged per Phase 5 rule (promote `exp_p5_fix.cpp` under Gate (b)'s validity-fix clause after confirming `data/train/` and `timing_audit.py`).

---

## C. SA Seed Noise Measurement (`tools/measure_noise.py`, `TIME_SCALE=1.0`)

8 seeds on 12 diverse `data/val/` instances (`96/96 VALID`):

| Instance | N | Valid | Mean | StdDev | Min | Max |
|---|---:|---:|---:|---:|---:|---:|
| `loose_n30_s3.in` | 30 | 8/8 | 64.777707 | 0.000000 | 64.777707 | 64.777707 |
| `risk-heavy_n30_s3.in` | 30 | 8/8 | 16.439662 | 0.000000 | 16.439662 | 16.439662 |
| `dense-dag_n30_s3.in` | 30 | 8/8 | 36.892298 | 0.000000 | 36.892298 | 36.892298 |
| `tightB100_n30_s2.in` | 30 | 8/8 | 27.434257 | 0.000000 | 27.434257 | 27.434257 |
| `tight_n150_s3.in` | 150 | 8/8 | 35.877712 | 0.147640 | 35.693385 | 36.160423 |
| `gain-heavy_n150_s3.in` | 150 | 8/8 | 52.728684 | 0.096610 | 52.627550 | 52.891461 |
| `narrow-intervals_n150_s3.in` | 150 | 8/8 | 33.695928 | 0.000000 | 33.695928 | 33.695928 |
| `tightB101_n150_s2.in` | 150 | 8/8 | 28.842899 | 0.075374 | 28.734110 | 28.937626 |
| `cost-heavy_n500_s3.in` | 500 | 8/8 | 36.749746 | 0.181815 | 36.471342 | 37.041518 |
| `wide-intervals_n500_s3.in` | 500 | 8/8 | 47.151020 | 0.256141 | 46.828147 | 47.549919 |
| `maxvals_n500_s3.in` | 500 | 8/8 | 50.666317 | 0.224178 | 50.402649 | 51.026221 |
| `tightB105_n500_s2.in` | 500 | 8/8 | 30.159085 | 0.148604 | 29.976568 | 30.352187 |

- **Avg per-instance StdDev**: `0.094197`
- **RMS per-instance StdDev**: `0.131598`
- **Estimated `val` suite (N=90) average noise**: `RMS / sqrt(90) = 0.013872` (`mean_sd / sqrt(90) = 0.009929`).
- **Minimum real `val` improvement**: Any single-seed improvement on `data/val/` must be at least **`+0.06` points** (exceeding $3\sqrt{2} \times 0.013872 = 0.0589$ pairwise $3\sigma$ seed noise) to be considered real; `AGENTS.md` Gate (b) has been updated accordingly.

---

## D. Final `Cost/B` Distribution on `data/val/` (`src/solve.cpp`, `TIME_SCALE=1.0`, 90/90 VALID, Avg = `40.611722`)

| `Cost/B` Bucket | Count | Avg Points | Avg `exp(-Cost/B)` | Notes |
|---|---:|---:|---:|---|
| `< 0.5` | 11 | 61.550995 | 0.711806 | All 9 `loose` (~0.31) + 2 `wide-intervals` (~0.484); ~28.8% lost to `Cost/B`. |
| `0.5 – 0.8` | 55 | 39.553286 | 0.547707 | `maxvals` (all 9 at `0.5000`), `gain-heavy`, `risk-heavy`, `dense-dag`, `narrow-intervals`, 7 `wide-intervals`, 3 `cost-heavy`. |
| `0.8 – 0.95` | 15 | 36.273961 | 0.429589 | All 9 `tight` (`0.825–0.913`) + 6 `cost-heavy` (`0.800–0.820`). |
| `0.95 – 0.99` | 0 | 0.000000 | 0.000000 | — |
| `0.99 – 1.0` | 9 | 28.717099 | 0.368077 | All 9 `tightB100/101/105` (`0.9978–1.0000`); ~63.2% lost (`~e^{-1}`). |
| `> 1.0` | 0 | — | — | Zero budget violations. |

Across 70 of 90 `val` instances (`Cost/B in [0.5, 0.95]`), `exp(-Cost/B)` consumes 45–57% of maximum possible score even though `Cost` is comfortably away from the hard budget limit `B`, showing `Cost` minimization inside SA (not just feasibility repair) remains the largest continuous point lever.

---

## E. Failures, Caveats, & Top 3 Suggestions (Ranked)

- **Found failure**: `src/solve.cpp` failed `40/40` `ora2_n500` disjoint-chain oracle tests due to weak repair (`O(N^3)` single-node scan + random `<=20` block sampling). Fixed cleanly in `src/exp_p5_fix.cpp` (`120/120` Oracle 2, `22/22` `data/`), awaiting Gate (a)+(d) check on `data/train/` and `timing_audit.py` before replacing `src/solve.cpp` / `src/submit.cpp`.

### Top 3 Suggestions (Ranked)
1. **Promote `exp_p5_fix.cpp` (plus Sidney/DAG-prefix Cost tie-breaking in repair fallback)** after running `data/train/` and `timing_audit.py`, so both general `n500` block repair (`266 ms` max) and submission binary `src/submit.cpp` cover worst-case chain instances.
2. **Add `Cost`-biased Or-opt / contiguous block moves during SA**: Step D shows `70/90` `val` instances sit in `Cost/B in [0.5, 0.95]` (`exp(-Cost/B) ~ 0.43–0.55`). Biasing block moves by positive `w_new/O_new` difference or top Smith-gain insertions directly targets the dominant exponential factor.
3. **Adaptive SA reheat / slower Q3 cooling on `N=500`**: Step C shows `N=30` (`4/4`) and `narrow-intervals_n150` have zero seed noise (`0.000`), whereas `N=500` has `0.15–0.26` seed StdDev and leaves ~0.2s–0.7s gains untapped; keeping Q3/Q4 moves active slightly longer from `best_feasible` should raise `N=500` means cleanly above the `+0.06` Gate (b) bar.
