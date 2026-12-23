# Morning Overnight Run Report — Phase 14 (`icpc-routing`)

- **Run Window**: Started `2026-12-15 00:59:29 +05:30` (7-hour new-experiment cutoff: `2026-12-15 07:59:29 +05:30`). Active experiments ran until ~`03:02 +05:30`, after which the server paused across the overnight sleep and resumed at `11:32:13 +05:30` (`2026-12-15T06:02:13Z`), past the 7-hour cutoff; no new experiments were started after wakeup per Rule 6.
- **`src/solve.cpp` / `src/submit.cpp` Status**: **UNCHANGED** (neither `src/solve.cpp` nor `src/submit.cpp` was modified). Both remain at Phase 13B's promoted `chain10` solver (`src/best_40.919120.cpp`, SHA256 `A9C1090ACB4B1535B5FE80E4FA3E2B410FB50ABDE6C6637B94F04CE7DAC2D0AD`), and `src/submit.cpp` remains clean (`0` grep hits for `DEBUG|TEST_|MINCOST|PROFILE|getenv|TIME_SCALE|stderr|cerr|argv`, compiles cleanly with `-Wall -Wextra` under `-std=c++17` and `-std=c++20`).

---

## 1. What Was Done & Promotion Outcomes

### Phase 14A (`REPORT_PHASE14A.md` — Complete)
1. **New `N=500` Suites (`data/train500/` & `data/val500/`)**: Generated `72` `N=500` instances in `train500` (`s0..s5`, distinct seeds `14100000..14202005`) and `72` `N=500` instances in `val500` (`s6..s11`, distinct seeds `15100000..15202011`) across all `12` families (`6` each per split; `tightB*` tightened with `tools/tighten.py` + `exp_p6_mincost.cpp`). `72/72` + `72/72` inputs passed `tools/validate_input.py`, and all `144/144` `.hid` witnesses passed `tools/my_scorer.exe` (`VALID`).
2. **Updated `AGENTS.md` Gate (b)**: Standing promotion rule switched to `data/val500` + `data/train500` (`2` seeds, `TIME_SCALE=1.0` & `0.5`, max `4` workers): require `val500 @ 1.0 >= +0.10`, `val500 @ 0.5 >= -0.02`, `train500 @ 0.5 >= -0.02`, `train500 @ 1.0 >= -0.05`, pooled `tightB` across all `93` instances `>= -0.05` at both `1.0` and `0.5`, no `>= 20` subgroup drop `> 0.3`, and all prior gates passing.
3. **Baseline & Noise (`src/solve.cpp`)**:
   - Sequential (`TIME_SCALE=1.0`): `val500` = `72/72` valid, **`37.680485`** (`17,852,721` IPS); `train500` = `72/72` valid, **`37.671973`** (`16,905,873` IPS).
   - 4-seed noise on `12` `val500` (`s6`) instances (`48/48` valid): mean per-instance SD = `0.105497`, RMS SD = `0.119083`, estimated 1-seed `val500` (`N=72`) suite noise (`RMS / sqrt(72)`) = **`0.014034`**.
4. **Built, Verified, & Evaluated `src/exp_p14_cc.cpp`** (`chain10` + Phase 13A combo: Metropolis-before-feasibility, flat `slackL`/`slackR`, `neg_log_table` + `fast_log1p_small`):
   - `0` mismatches in `TEST_DELTAS` & `TEST_FEAS` (`1e6`, `2` `N=500` instances), clean C++17 & C++20 `-Wall -Wextra`, `+11.6%` quiet ABBA IPS (`18.67M -> 20.84M`).
   - Paired interleaved (`val500`, `train500`, and `228/228` old `tightB`): **`val500 1.0 = +0.059808 ± 0.018144`** (`+12.7%` IPS). **Not promoted** (`+0.0598 < +0.10` Gate b).

### Phase 14B (`REPORT_PHASE14B.md` — Complete Through Follow-Up Diagnostics)
1. **Implemented & Verified Non-Adjacent Block Exchange (`nab`) & Variants**:
   - `src/exp_p14_nab.cpp` (`nab5`: `55/5/25/10/5`), `src/exp_p14_nab10.cpp` (`nab10`: `50/5/25/10/10`), `src/exp_p14_chain10L.cpp` (chain `2..10`), `src/exp_p14_cc_nab5.cpp` (`exp_p14_cc + nab5`), `src/exp_p14_cc_nab5_ep.cpp` (`cc_nab5` + `O(1)` 4-endpoint slack prefilter before `delta`/`eval_sa_delta`).
   - Every variant achieved **`0` mismatches** on `TEST_DELTAS` & `TEST_FEAS` (`1e6`, `N=500`, including `-D_GLIBCXX_DEBUG` checks) and compiled cleanly under C++17 & C++20 `-Wall -Wextra`.
2. **Paired Interleaved Evaluations (`4` workers, `2` seeds, `val500` & `train500`, `100%` valid across all `2,880` candidate runs)**:
   - None reached the `+0.10` bar on `val500 @ 1.0`: `nab5 = +0.040959`, `nab10 = +0.037736`, `chain10L = -0.013351`, `cc_nab5 = +0.087781`, `cc_nab5_ep = +0.074924`. Notice `cc_nab5_ep` achieved **`+19.6%` IPS** (eliminating `narrow-intervals`' `-45%` slowdown) and **`+0.156783 ± 0.020873`** at `val500 @ 0.5`, yet gained only `+0.0749` at `1.0`. **None promoted.**
3. **Quarantine Diagnostic (`task-228.log`) & Follow-Up Drafts**:
   - Diagnosed why `TS=0.5` gains (`+0.157`) shrink at `TS=1.0` (`+0.075`): SA freezes around `t_norm ~ 0.5` (`qacc = [0.092–0.133, 0.004–0.008, 0.0001–0.0002, 0.0000]`, `hc_acc = 0`).
   - Drafted `src/exp_p14_wcand.cpp` (weak-edge `cand` + deterministic 2-pass `top_succ`/`top_pred`/adjacent polish), `src/exp_p14_reheat2.cpp` (two-stage cooling/reheat at `t_norm = 0.55`), and `src/exp_p14_tpow.cpp` (`t_norm * sqrt(t_norm)` cooling) + `probe12` in `tools/p14_eval.py`. All three compiled cleanly (`-std=c++17` & `-std=c++20`, `-Wall -Wextra`), with benchmarking deferred due to the 7h cutoff.

---

## 2. Key Tables

### Table 1 — `src/solve.cpp` Baseline on `val500` & `train500` (`TIME_SCALE=1.0`, Sequential) + `s6` 4-Seed Noise
| Family (`6` each) | `val500` Mean | `val500` IPS | `train500` Mean | `train500` IPS | `s6` 4-Seed Mean ± SD (`val500`) |
|---|---:|---:|---:|---:|---:|
| `cost-heavy` | 37.752416 | 15,666,634 | 37.349299 | 15,743,131 | `37.589751 ± 0.105279` |
| `dense-dag` | 38.279634 | 17,995,860 | 38.199574 | 17,792,798 | `38.702123 ± 0.161024` |
| `gain-heavy` | 52.079357 | 16,333,546 | 52.379206 | 15,844,377 | `51.553308 ± 0.058098` |
| `loose` | 62.320249 | 15,644,458 | 62.019272 | 14,650,052 | `61.688497 ± 0.148122` |
| `maxvals` | 51.739081 | 15,269,598 | 51.370423 | 8,457,548 | `51.854022 ± 0.077551` |
| `narrow-intervals` | 25.636511 | 32,742,115 | 25.410506 | 30,113,505 | `25.497788 ± 0.007549` |
| `risk-heavy` | 12.301921 | 16,540,775 | 12.368465 | 16,202,989 | `12.302411 ± 0.029331` |
| `tight` | 34.805534 | 16,106,494 | 34.950583 | 15,960,973 | `35.120757 ± 0.084229` |
| `tightB100` | 26.823252 | 19,832,879 | 27.341915 | 19,445,146 | `27.672054 ± 0.165615` |
| `tightB101` | 28.969443 | 18,675,919 | 28.744718 | 18,662,981 | `29.295049 ± 0.180080` |
| `tightB105` | 30.603807 | 16,733,232 | 30.659847 | 16,811,412 | `30.331834 ± 0.086219` |
| `wide-intervals` | 50.854613 | 12,691,140 | 51.269862 | 13,185,568 | `49.744855 ± 0.162865` |
| **OVERALL (`72`)** | **37.680485** (72/72) | **17,852,721** | **37.671973** (72/72) | **16,905,873** | **RMS SD=`0.119083` (`SE=0.014034`)** |

### Table 2 — Master Comparison of All Phase 14 Candidates (Paired Interleaved vs `src/solve.cpp`, 4 Workers, 2 Seeds)
| Variant | Valid | `val500 1.0` (`± SE`, `IPS%`) | `val500 0.5` (`± SE`, `IPS%`) | `train500 1.0` (`± SE`, `IPS%`) | `train500 0.5` (`± SE`, `IPS%`) | `new500_tightB` `1.0` / `0.5` | Gate (b) Verdict |
|---|---|---|---|---|---|---|---|
| `exp_p14_cc` | 576/576 | `+0.059808 ± 0.018144` (`+12.7%`) | `+0.078239 ± 0.016730` (`+11.6%`) | `+0.035609 ± 0.014103` (`+13.1%`) | `+0.079749 ± 0.021230` (`+11.2%`) | `-0.0055` / `+0.0158` | FAIL (`val500 1.0 < +0.10`) |
| `exp_p14_nab` (`nab5`) | 576/576 | `+0.040959 ± 0.016642` (`-4.8%`) | `+0.073159 ± 0.022813` (`-5.0%`) | `+0.027555 ± 0.016141` (`-4.8%`) | `+0.028480 ± 0.016359` (`-5.1%`) | `+0.0303` / `+0.0538` | FAIL (`val500 1.0 < +0.10`) |
| `exp_p14_nab10` | 576/576 | `+0.037736 ± 0.015626` (`-7.5%`) | `+0.042983 ± 0.020780` (`-8.3%`) | `+0.020117 ± 0.018213` (`-8.2%`) | `+0.010578 ± 0.019286` (`-7.6%`) | `+0.0007` / `+0.0327` | FAIL (`val500 1.0 < +0.10`) |
| `exp_p14_chain10L` | 576/576 | `-0.013351 ± 0.017098` (`+0.3%`) | `+0.022539 ± 0.018914` (`-0.3%`) | `-0.014698 ± 0.017175` (`+0.2%`) | `-0.020329 ± 0.019709` (`+1.0%`) | `-0.0077` / `-0.0140` | FAIL (`val500 1.0 < +0.10`) |
| `exp_p14_cc_nab5` | 576/576 | **`+0.087781 ± 0.020634`** (`+3.9%`) | `+0.123427 ± 0.023221` (`+3.0%`) | `+0.058753 ± 0.019320` (`+3.3%`) | `+0.054961 ± 0.022021` (`+1.3%`) | `+0.0336` / `+0.0668` | FAIL (`val500 1.0 < +0.10`) |
| `exp_p14_cc_nab5_ep` | 576/576 | `+0.074924 ± 0.015997` (**`+19.6%`**) | **`+0.156783 ± 0.020873`** (`+19.1%`) | **`+0.078552 ± 0.018549`** (`+19.5%`) | **`+0.131221 ± 0.020454`** (`+17.9%`) | **`+0.0415` / `+0.1746`** | FAIL (`val500 1.0 < +0.10`) |

### Table 3 — `exp_p14_cc` Pooled `tightB` Across All `93` Instances (`val500 + train500 + val + train + pool30`)
*(Only `exp_p14_cc` ran the full `old_57_tightB` batch; `tightb_old` was skipped in Phase 14B after `val500 1.0` failed `< +0.10`.)*
| Subgroup (`cnt`) | `TS=1.0` Base → Cand (`Diff ± SE`) | `TS=0.5` Base → Cand (`Diff ± SE`) |
|---|---|---|
| `tightB100_all` (`51`) | `25.176155 → 25.271109` (`+0.094954 ± 0.090464`) | `25.015381 → 25.023070` (`+0.007689 ± 0.091882`) |
| `tightB101_all` (`21`) | `28.641795 → 28.668967` (`+0.027173 ± 0.013223`) | `28.494988 → 28.533039` (`+0.038051 ± 0.025798`) |
| `tightB105_all` (`21`) | `30.602953 → 30.637162` (`+0.034209 ± 0.020565`) | `30.448288 → 30.511502` (`+0.063215 ± 0.021945`) |
| `new_500_tightB` (`36`) | `28.794518 → 28.788984` (`-0.005534 ± 0.022455`) | `28.474590 → 28.490423` (`+0.015833 ± 0.027916`) |
| `old_57_tightB` (`57`) | `26.167034 → 26.278103` (`+0.111069 ± 0.079707`) | `26.114175 → 26.148363` (`+0.034188 ± 0.081245`) |
| **`ALL_tightB_pooled` (`93`)** | **`27.184125 → 27.250057` (`+0.065932 ± 0.049795`)** | **`27.027884 → 27.054967` (`+0.027083 ± 0.050776`)** |

### Table 4 — Per-Family Highlights at `TIME_SCALE=1.0` (`val500`, `Diff`, `IPS%`) for Top 3 Candidates
| Family | `exp_p14_cc` | `exp_p14_cc_nab5` | `exp_p14_cc_nab5_ep` |
|---|---|---|---|
| `cost-heavy` | `+0.066995` (`+30.9%`) | `+0.115954` (`+22.6%`) | `+0.013318` (`+29.7%`) |
| `dense-dag` | `+0.072077` (`+18.4%`) | `+0.066097` (`+9.3%`) | `+0.109373` (`+20.4%`) |
| `gain-heavy` | `-0.002155` (`+22.6%`) | `+0.020734` (`+15.4%`) | `+0.017185` (`+26.0%`) |
| `loose` | `+0.182717` (`+30.3%`) | `+0.231024` (`+20.7%`) | `+0.206269` (`+33.9%`) |
| `maxvals` | `+0.126301` (`+32.4%`) | `+0.133301` (`+25.7%`) | `+0.126881` (`+31.3%`) |
| `narrow-intervals` | `-0.012851` (`-39.5%`) | `-0.003207` (`-45.3%`) | `-0.008046` (`-1.6%`) |
| `risk-heavy` | `+0.002880` (`+25.5%`) | `+0.014845` (`+19.1%`) | `+0.019612` (`+26.7%`) |
| `tight` | `+0.028269` (`+26.4%`) | `+0.095587` (`+14.5%`) | `+0.063945` (`+25.7%`) |
| `tightB100` | `-0.087756` (`-4.7%`) | `+0.163597` (`-12.0%`) | `+0.103934` (`+4.4%`) |
| `tightB101` | `+0.040295` (`+5.3%`) | `-0.014368` (`-4.0%`) | `-0.074120` (`+11.9%`) |
| `tightB105` | `+0.051448` (`+21.5%`) | `+0.049562` (`+10.2%`) | `+0.054202` (`+22.7%`) |
| `wide-intervals` | `+0.249477` (`+50.7%`) | `+0.180251` (`+34.8%`) | `+0.266533` (`+36.2%`) |
| `REAL_LIKE` (`54`) | `+0.045089` (`+8.0%`) | `+0.074912` (`-1.1%`) | `+0.060703` (`+16.6%`) |
| **`OVERALL` (`72`)** | **`+0.059808`** (`+12.7%`) | **`+0.087781`** (`+3.9%`) | **`+0.074924`** (`+19.6%`) |

*(Full per-family matrices for `TS=0.5`, `train500`, `nab5`, `nab10`, `chain10L`, and move statistics are in `REPORT_PHASE14A.md` and `REPORT_PHASE14B.md`.)*

---

## 3. Anything Suspicious / Honest Caveats

1. **Premature SA Freeze at `t_norm ~ 0.5` on `N=500`**: `task-228.log` proved that `T0 = 0.00134..0.00162` with `0.01^t` cooling collapses quarterly acceptance to `qacc = [0.09–0.13, 0.004–0.008, 0.0001–0.0002, 0.0000]` and random `15 ms` HC polish accepts `0` moves (`hc_acc = 0`). That explains why a `+19.6%` IPS speedup (`cc_nab5_ep`) yields **`+0.1568`** at `TS=0.5` (`2.075 s`) vs only **`+0.0749`** at `TS=1.0` (`4.15 s`): extra iterations mostly spin inside a frozen basin during `t_norm > 0.5`.
2. **Host Slowdown Late in `p14b_ep` (`train500`)**: During the final third of `p14b_ep` (`02:55–02:59 AM`, right before the machine slept/paused), host CPU throughput dropped ~20% (`train500_first20` `BaseIPS=10.36M` vs `train500_last20` `6.96M`; `wide-intervals` `8.65M -> 7.01M` Base, `11.47M -> 9.56M` Cand). Because runs were interleaved ABBA pairs, both binaries felt equal slowdown (preserving `+19.5%`/`+17.9%` relative IPS gain), though `Base train500 0.5` dipped slightly (`37.300` vs `37.370–37.374` in prior batches), modestly inflating `train500 0.5` Diff (`+0.1312`).
3. **`Metropolis-Before-Feasibility` Trade-off on `narrow-intervals`**: Skipping window checks before `delta_cost` hurt `narrow-intervals` IPS by `-39.5%` to `-48.2%` (`cc` / `cc_nab5`). Adding the `O(1)` 4-endpoint slack prefilter (`cc_nab5_ep`) restored `narrow-intervals` to `-1.6%` paired (`-4.6%` quiet ABBA) and turned `tightB100` IPS from `-12.0%` to `+4.4%`.
4. **Overnight Sleep / Server Restart Across `task-264`**: `task-264` (`TEST_DELTAS` / `TEST_FEAS` on `exp_p14_wcand`) was interrupted by server pause/restart (`03:04` -> `11:32 +05:30`), past the 7-hour experiment cutoff (`07:59:29 +05:30`). Thus `exp_p14_wcand.cpp`, `exp_p14_reheat2.cpp`, and `exp_p14_tpow.cpp` are compiled cleanly (`exit=0`, `-Wall -Wextra`, `-std=c++17` & `-std=c++20`) but remain unbenchmarked.
5. **Runtime & Validity Safety**: Across all **15 Phase 14 CSVs (`6,408` total solver runs)**, there were **`0` invalid outputs** and **`0` runs above `4400 ms`** (`max int_ms = 4150.57 ms`, `max wall_ms = 4368.1 ms`).
6. **External Caveats Unchanged from Phase 13B**: Still using `tools/my_scorer.exe` pending official `local_scorer.cpp`, and `-fsanitize=address,undefined` still needs Linux/WSL (`ld.exe` on Windows MSYS2 lacks `-lasan`).

---

## 4. Top 3 Suggestions

1. **Unfreeze Q3/Q4 SA & Polish First (`reheat2` + `tpow` + `wcand`)**: Benchmark the already-compiled `exp_p14_reheat2.cpp`, `exp_p14_tpow.cpp`, and `exp_p14_wcand.cpp` via `probe12` and combine the winning cooling/reheat schedule with `wcand` (deterministic 2-pass `top_succ`/`top_pred`/adjacent polish + weak-edge `cand` selection) on top of `cc_nab5_ep` (`+19.6%` IPS). Breaking the `t_norm >= 0.5` freeze is the highest-leverage path past `+0.10` on `val500 1.0`.
2. **Pre-SA Cost Margin Warmup & Cost-Biased Candidate Lists**: Because `exp(-Cost/B)` dominates `11/12` families and `tightB100`/`101`/`wide-intervals` show the largest `N=500` headroom, add a `~50 ms` Cost-focused warm-start or explicit `dCost`-aware candidate scoring inside `top_succ`/`top_pred` (using `Smith` ratio / current `T_k`) to open slack before optimizing `G` and `E`.
3. **Verify Judge Behavior (`EXPERIMENT_JUDGE.md`) + Linux ASan/UBSan + Official `local_scorer.cpp`**: Run the 53-byte CF Custom Invocation diagnostic probe to confirm whether CF charges wall or process CPU time (potentially unlocking `cpu=4100 ms` budget when loaded), run `-fsanitize=address,undefined` on Linux/WSL, and cross-check `src/submit.cpp` against the official `local_scorer.cpp`.
