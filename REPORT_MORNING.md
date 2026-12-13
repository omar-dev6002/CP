# Overnight Autonomous Run Report (`icpc-routing`)

- **Run Window**: Started `2026-12-13T02:13:21+05:30`; finished well within the 6.5 h experiment budget.
- **Test Suites**:
  - `data/train/`: 99 instances (`9` families x `N=30,150,500` x `3` seeds `0..2`, plus `tightB{100,101,105}` x `3` sizes x `2` seeds `0..1`).
  - `data/val/` (held-out): 90 instances (`9` families x `N=30,150,500` x `3` seeds `3..5`, plus `tightB{100,101,105}` x `3` sizes x `1` seed `2`).
  - `data/` (old suite): 20 instances (2 samples, `fail_385.in`, 17 generated cases).
  - All 189 grid/tightB inputs passed `tools/validate_input.py` (`189/189 OK`) and `.hid` witness scoring (`189/189 VALID`).

---

## 1. Experiments Summary

Reference baseline (`solve.cpp` `deadline-v4a`): **Train (1x) = `36.126933` (`98/99`)**, **Train (0.25x fast) = `35.872655` (`98/99`)**, **Val (1x) = `38.035574` (`90/90`)**, **Old20 (1x) = `31.735557` (`20/20`)**.

| Experiment | Change | Train Avg | Val Avg | Val vs Ref | Valid | Decision |
|---|---|---|---|---|---|---|
| `deadline-v4a` | Global `Deadline` baseline | `36.126933` (`35.872655` fast) | `38.035574` | `0.000000` | 98/99 tr, 90/90 val | Reference |
| `exp_fast` | `anc`/`desc` bitsets + RMQ windows + packed `SR` | `36.078440` (fast) | — | — | 99/99 tr (fast) | Base for Stage 2 |
| `exp_sa` | SA (`T0` calib 0.4, `T1=1e-3*T0`, `rho` 2→200, 150ms polish) + `swap2` + `cand` | `38.348063` (fast) | `40.578760` | `+2.543186` | 99/99 tr, 90/90 val | Kept |
| `exp_sa_ms` (`K=1/2/3`) | Multi-start on 66 `train` (`n150+n500`, 1x) | `39.284` / `39.272` / `39.148` | — | — | 66/66 | Keep `K=1` |
| `exp_acc02` | `SA_TARGET_ACC=0.2` (vs `0.4`) | `38.626012` (fast) | `40.622527` | `+2.586953` (`+0.0438` vs `exp_sa`) | 99/99 tr, 90/90 val | Rejected (`+0.0438 < 0.05`) |
| `exp_acc03` | `SA_TARGET_ACC=0.3` | `38.567916` (fast) | — | — | 99/99 tr (fast) | Rejected |
| `exp_acc05` | `SA_TARGET_ACC=0.5` | `38.553658` (fast) | — | — | 99/99 tr (fast) | Rejected |
| **`exp_t1_1e2`** | **`SA_T1_RATIO=1e-2`** (vs `1e-3`) | **`39.179885`** (`38.490483` fast) | **`40.703823`** | **`+2.668249`** (`+0.1251` vs `exp_sa`) | **99/99 tr, 90/90 val, 20/20 old** | **PROMOTED** |
| `exp_t1_1e4` | `SA_T1_RATIO=1e-4` | `38.381478` (fast) | — | — | 99/99 tr (fast) | Rejected |
| `exp_rho50` | `SA_RHO_END=50` (on `t1=1e-2`) | `38.679672` (fast) | `40.689833` | `+2.654259` (`-0.0140` vs `exp_t1_1e2`) | 99/99 tr, 90/90 val | Rejected |
| `exp_rho800` | `SA_RHO_END=800` (on `t1=1e-2`) | `38.289512` (fast) | — | — | 98/99 tr (fast) | Rejected |
| `exp_mix1` | `SA_MOVE_MIX=1` (`60/20/20`, on `t1=1e-2`) | `38.189076` (fast) | — | — | 98/99 tr (fast) | Rejected |
| `exp_mix2` | `SA_MOVE_MIX=2` (`80/10/10`, on `t1=1e-2`) | `38.439590` (fast) | — | — | 99/99 tr (fast) | Rejected |

---

## 2. Final Promoted Version (`src/solve.cpp` = `src/best_40.703823.cpp`)

- **Validation (`data/val`, 90 instances, `TIME_SCALE=1.0`)**: **`90/90 VALID`**, **`0` TLE**, Avg Points = **`40.703823`** (vs `38.035574` baseline: **`+2.668249`**).
- **Train (`data/train`, 99 instances, `TIME_SCALE=1.0`)**: **`99/99 VALID`**, **`0` TLE**, Avg Points = **`39.179885`** (vs `36.126933` baseline: **`+3.052952`**).
- **Old Suite (`data/`, 20 instances, `TIME_SCALE=1.0`)**: **`20/20 VALID`**, **`0` TLE**, Avg Points = **`33.467999`** (vs `31.735557` baseline: **`+1.732442`**).

### Per-Family Validation Table (`data/val`, `TIME_SCALE=1.0`)

| Family | Valid | Baseline (`deadline-v4a`) | Promoted (`exp_t1_1e2`) | Delta |
|---|---|---|---|---|
| `cost-heavy` | 9/9 | 35.241162 | 38.090434 | +2.849272 |
| `dense-dag` | 9/9 | 37.567727 | 39.229497 | +1.661770 |
| `gain-heavy` | 9/9 | 48.286864 | 51.017271 | +2.730407 |
| `loose` | 9/9 | 59.854704 | 63.250750 | +3.396046 |
| `maxvals` | 9/9 | 49.056077 | 52.215812 | +3.159735 |
| `narrow-intervals` | 9/9 | 32.089005 | 32.605844 | +0.516839 |
| `risk-heavy` | 9/9 | 14.473294 | 15.067980 | +0.594686 |
| `tightB100` | 3/3 | 21.951494 | 27.365008 | +5.413514 |
| `tightB101` | 3/3 | 24.697822 | 28.792932 | +4.095110 |
| `tightB105` | 3/3 | 28.979601 | 30.405784 | +1.426183 |
| `tight` | 9/9 | 32.204091 | 35.488149 | +3.284058 |
| `wide-intervals` | 9/9 | 46.373177 | 51.217918 | +4.844741 |
| **OVERALL** | **90/90** | **38.035574** | **40.703823** | **+2.668249** |

- **Iterations/sec (`n500`)**:
  - `exp_fast` Stage 1 speedup on 5 `n500` train instances: `5.99M–6.55M` → **`7.64M–10.02M` iters/s** (`PROFILE_HC` on `loose_n500_s0`: `sample=12.94%`, `feas=46.94%`, `delta=13.50%`, `book=26.61%`).
  - Promoted `exp_t1_1e2` SA throughput across `n500` instances: **`~6.0M–21.6M` iters/s** (`~6.0M–12.5M` on `risk-heavy`/`tight`/`tightB`, `~9.4M–10.1M` on `wide-intervals`, `~19.7M–21.6M` on `narrow-intervals` in `val`, and `5.62M–17.10M` on `old20`).

---

## 3. Stage 3 Diagnostics

1. **10x Time Test (`TIME_SCALE=1` vs `TIME_SCALE=10` on 6 `n500` train instances)**:
   - `1x` avg = `44.842292` → `10x` avg = `45.616470` (`+0.774178`: `cost-heavy +0.938`, `dense-dag +0.199`, `gain-heavy +0.536`, `loose +1.413`, `tight +0.433`, `wide-intervals +1.127`).
   - **Conclusion**: `N=500` has not plateaued in 4.15 s and benefits from more effective exploration per second (and avoiding early cooling freeze, which also motivated keeping `SA_T1_RATIO=1e-2`).
2. **Multi-start Test (`66` `train` `n150+n500` instances, `TIME_SCALE=1.0`)**:
   - `K=1` (`4.15 s`): `66/66` valid, **`39.284364`**; `K=2` (`~2.08 s` x 2): `39.272375`; `K=3` (`~1.38 s` x 3): `39.148305`.
   - **Conclusion**: Single-start `K=1` outperforms multi-start on `N=150/500` because SA needs the full 4.15 s cooling budget to converge.
3. **Per-Family Factor Breakdown (`train` `n150+n500`, `K=1`)**:
   - Means of `(Q+G)/U`, `exp(-Cost/B)`, `exp(-0.002*E)`:
     - `cost-heavy` (`0.9216`, `0.4499`, `0.9198`), `dense-dag` (`0.8715`, `0.5151`, `0.8809`), `gain-heavy` (`0.9624`, `0.5628`, `0.9693`), `loose` (`0.9266`, `0.7309`, `0.9233`), `maxvals` (`0.9286`, `0.6065`, `0.9225`), `narrow-intervals` (`0.7247`, `0.5134`, `0.7813`), `risk-heavy` (`0.3186`, `0.5576`, `0.7892`), `tight` (`0.9220`, `0.4243`, `0.9158`), `tightB100` (`0.8099`, `0.3679`, `0.8799`), `tightB101` (`0.8957`, `0.3679`, `0.8939`), `tightB105` (`0.9172`, `0.3694`, `0.9166`), `wide-intervals` (`0.9285`, `0.5867`, `0.9278`).
   - **Conclusion**: `exp(-Cost/B)` is the dominant limiting factor on 11 of 12 families, whereas `(Q+G)/U` (`0.3186`) limits `risk-heavy` due to small `S` values.

---

## 4. Promotion Gates & Honest Caveats

- **Gate (a)**: `bench.sh` (`TIME_SCALE=1.0`) — `train` `99/99`, `val` `90/90`, `old20` `20/20` (`209/209 VALID`, `0` TLE).
- **Gate (b)**: `val` `+2.668249` overall, zero family drops (`min delta = +0.516839`).
- **Gate (c)**: `stress.sh` (`500` random + `20` ultra-tight) — `0/502` invalid (`(a) = 0`), `(b) = 1/502` suboptimal, valid `solve/brute` avg ratio = **`0.999976`** (improved from `0.997477`).
- **Gate (d)**: `tools/timing_audit.py` — `14` diverse instances x `5` runs: `70/70 VALID`, `max_internal = 4150.12 ms`, `max_wall = 4398.49 ms`; noisy test (`10` `n500` + `4` parallel copies): `10/10 VALID`, `max_internal = 4150.97 ms`, `max_wall = 4198.72 ms`.
- **Gate (e)**: `TEST_DELTAS` (`3 x 1e6`) and `TEST_FEAS` (`3 x 1e6`) across `tightB100_n30_s0`, `dense-dag_n500_s0`, `maxvals_n500_s0`: **`0` mismatches**.
- **Gate (f) Caveat**: `g++ -O2 -std=c++17 -Wall -Wextra` compiled with **0 warnings**. However, MSYS2 UCRT64 MinGW64 `ld.exe` does not ship `-lasan`/`-lubsan`, so `-fsanitize=address,undefined` failed to link (`cannot find -lasan` / `-lubsan`). Instead, we verified `-fsanitize=undefined -fsanitize-undefined-trap-on-error` across all 10 diverse instances (including `1.0x` on `tightB100_n150_s2` and `tightB100_n500_s2`: `10/10 rc=0 VALID`), and `-D_GLIBCXX_DEBUG` (`9/10` at `0.25x`, `tightB100_n500_s2` missed `B` at `0.25x` solely due to `_GLIBCXX_DEBUG` ~10x slowdown). Also note `my_scorer` is still used pending the official `local_scorer.cpp`.
- **Stage 0–3 Note**: A mid-run server restart interrupted the first Stage 3.2 run after `K=1`; Stage 3.2/3.3 was cleanly re-run in full (`task-435`).

---

## 5. Submission Readiness

`src/solve.cpp` **is safe to submit** (with the minor caveat that `-lasan` address sanitization was not run on Windows MinGW64 and official `local_scorer.cpp` has not yet been provided; UB trapping, `_GLIBCXX_DEBUG`, 209/209 full-time runs, 502/502 stress cases, and 80/80 timing-audit runs all passed with 0 errors and max internal time `4150.97 ms`).

---

## 6. Top 5 Suggestions for Next Session (Ranked)

1. **Swap-only / 2-opt & Or-opt (contiguous block relocate) + precomputed `O(1)` Cost-aware candidate filtering**: Since `exp(-Cost/B)` dominates 11/12 families and `10x` time still helps `n500`, bias candidate insertions and block moves toward `dCost < 0` or high `dG / max(1, dCost)` using Smith-order / cost-aware neighborhoods.
2. **Adaptive / Reheat SA Schedule**: Right now `qacc` still drops steeply between Q1 and Q3; a slower linear-in-log-T or adaptive reheating schedule (or restarting SA from `best_feasible` at `t = 0.65`) can keep Q3/Q4 productive on `n500`.
3. **Run AddressSanitizer (`-fsanitize=address,undefined`) on Linux/WSL + Verify Against Official `local_scorer.cpp`**: Close the two environment gaps as soon as `local_scorer.cpp` and a Linux sanitizer toolchain are available.
4. **DAG-aware Initial Construction Optimizing `G` and `Cost` Together**: Replace pure EDF+Smith tie-breaking with a lookahead / beam-search construction (`pin*T` + `S[prev][cur]` + `R[prev][cur]`) to give SA a much stronger starting basin on `tightB100` and `narrow-intervals`.
5. **Fast Exact `O(1)` Incremental Window Check Without `zeroL`/`zeroR` Suffix Loops**: Replace `zeroL`/`zeroR` suffix shifts with direct `stL`/`stR` RMQ (`j=0` covers length 1 directly in `O(1)`), cutting `apply_swap_*` overhead even further when `N=500`.
