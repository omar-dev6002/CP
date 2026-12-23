# BRAIN.md

## Problem
- **Goal**: Find a permutation $p_1, \dots, p_N$ ($N \le 500$) of $N$ agents maximizing `Points`.
- **Constraints**:
  - Single-file C++17, stdin/stdout only, no file I/O.
  - Limits: 5 s time limit, 256 MB memory limit.
  - Precedence: $M$ pairs $(u, v)$ requiring $u$ before $v$.
  - Intervals: $N$ pairs $(l_i, r_i)$ requiring position of agent $i$ in $[l_i, r_i]$.
  - Budget: $\text{Cost} \le B$, otherwise score is `0`.
- **Input format**:
  - `N`, `L0`, `B` (integers; `B <= 1e15`)
  - `N` lines: `Q` (real) `O` `pin` `pout` (integers)
  - `N x N` matrix `S` (gain in `[0, 100]`, real)
  - `N x N` matrix `R` (risk in `[0, 1]`, real)
  - `M` precedence pairs `u v` (`u` before `v`, integers)
  - `N` lines: `l r` (integers, `1 <= l <= r <= N`)
- **Objective & Cost**:
  - $T_k = L_0 + \sum_{j < k} O_{p_j}$
  - $\text{Cost} = \sum_{k=1}^N (\text{pin}_{p_k} \cdot T_k + \text{pout}_{p_k} \cdot O_{p_k}) = \text{const} + \sum_{j < k} O_{p_j} \cdot \text{pin}_{p_k}$
  - $G = \sum_{k=1}^{N-1} S[p_k][p_{k+1}]$, $E = \sum_{k=1}^{N-1} R[p_k][p_{k+1}]$, $Q = \sum_{i=1}^N Q_i$, $U = Q + 100(N-1)$
  - $\text{Points} = 100 \cdot \frac{Q + G}{U} \cdot \exp(-\text{Cost} / B) \cdot \exp(-0.002 \cdot E)$
- **Precision**: Only `Q, S, R` are reals (1-3 digits, optional `.`, 1-3 decimals); parse as `int64` x1000. `N, L0, B, O, pin, pout, Cost` are exact `int64` integers (no x1000 scaling, avoiding overflow on `maxvals` up to `1e15`).

## Decisions
- **Phase 14 overnight run started**: `2026-12-15T00:59:29+05:30` (7h new-experiment cutoff: `2026-12-15T07:59:29+05:30`).
- **Phase 14 assumptions**:
  - `data/train500` (`s0..s5`, seeds `14100000..14202005`) and `data/val500` (`s6..s11`, seeds `15100000..15202011`) use fresh distinct per-instance seeds across all 12 families (`72` + `72` `N=500` instances; `tightB100/101/105` tightened via `tools/tighten.py` + `exp_p6_mincost.cpp` from distinct `loose` bases).
  - Pooled `tightB` in the new promotion rule covers all `93` `tightB*` instances (`data/val` `9` + `data/train` `18` + `data/tightB100_pool` `30` + `data/val500` `18` + `data/train500` `18`) at both `TIME_SCALE=1.0` and `0.5`.
  - Phase 14A noise measurement uses `4` seeds (`1..4`) sequentially on `12` `N=500` instances (`1` per family from `data/val500`, `s6`).
  - Phase 14B Step 3 variants (`nab5`, `nab10`, `chain10L`) test `5%` nab (from `blk`), `10%` nab (from `blk`), and chain length `2..10` (`10%` weight) independently against the post-14A `solve.cpp`.
  - Clean submit check verifies zero matches for `DEBUG|TEST_|MINCOST|PROFILE|getenv|TIME_SCALE|stderr|cerr|argv` and clean compilation with both `-std=c++17` and `-std=c++20` (`-Wall -Wextra`).
- **Overnight autonomous run started (Phase 0–13B)**: `2026-12-13T02:13:21+05:30` (6.5h experiment cutoff: `2026-12-13T08:43:21+05:30`).
- Assumptions: `maxvals` uses `N=30, 150, 500` (`O=50000, pin=pout=10000, L0=200000`, `slack=2.0`) for a uniform `9 x 3 x 6 = 162` grid in `data/suite/`, plus `27` `tightB{100,101,105}` instances (`seeds 0-1` train, `seed 2` val). Total: `99` train, `90` val. `bench.sh` and `bench_fast.sh` accept optional `[tag] [data_dir] [solver_cpp]` so experiments stay in `src/exp_*.cpp` without touching `src/solve.cpp`.
- Parse `N, L0, B, O, pin, pout` as exact `int64`; parse `Q, S, R` as `int64` x1000.
- Keep `src/solve.cpp` single-file C++17 with `fread` fast input and no file I/O; debug output gated behind `-DDEBUG`.
- `submit.cpp = solve.cpp with debug/test/env code removed; regenerate with the procedure in this prompt after every promotion.`
- Official scorer pending; `my_scorer` verified on samples and updated for integer `L0, B, O, pin, pout`.
- Windows Git Bash builds use `-static` in `bench.sh` and `stress.sh` to avoid MSYS2/MinGW64 DLL mismatches.
- Hill-climbing objective: `log(Q+G) - Cost/B - 0.002*E`.
- **Rules: every long loop checks the global deadline** (`Deadline::elapsed_ms()` from start of `main`, at least every 256 iterations or outer pass; repair soft `1500 ms`, hard `3500 ms`, search `4150 ms` <= `4300 ms`, safety net `4350 ms`, print by `4400 ms` using `best_valid_p` from-scratch fallback).

## Status
- **Done**:
  - Phase 0–5: scaffold, `189`-instance grid, `exp_fast`, `exp_sa`, `exp_t1_1e2`, `tools/gen_oracle.py`, noise floor `+0.06` (`AGENTS.md` Gate (b)), `Cost/B` bucketing (`REPORT_PHASE5.md`).
  - Phase 6 (`REPORT_TIMING.md`, `REPORT_PHASE6.md`):
    - Step A (Timing mystery): `0/189` below `4100 ms` wall time (`189/189 SEARCH_DEADLINE_4150`); under 24 CPU hogs, `wall_ms = 4150–4228 ms` while `os_cpu_ms = 797–2984 ms`. Cause is `(a) judge measurement (CPU vs wall)`.
    - Step B (Paired test, 2 seeds x 90 `val` sequentially): `Fix - Cur = -0.003256 +/- 0.011153` (`Cur=40.746853`, `Fix=40.743597`), proving Phase 5's `0.07` difference was seed/clock noise.
    - Step C (Promotion): `exp_p5_fix.cpp` passed all gates (`train 99/99=39.318006`, `val 90/90=40.634230 / paired 40.743597`, `old22 22/22=31.693595`, Oracle `240/240`, `stress 0/502` invalid, `TEST_DELTAS/FEAS=0`, `timing_audit max=4150.03/4150.04 ms`). Promoted to `src/solve.cpp`, archived `src/best_40.634230.cpp` (kept `best_40.703823.cpp`), regenerated `src/submit.cpp` (`44,435` bytes, `10/10` byte-identical stdout).
    - Step D (Cost headroom on `val`): `MeanScore=40.737146`, `MeanHeadroom=+1.124340` (`MeanCost/B=0.65192`, `MeanCmin/B=0.62480`).
  - Phase 7 (`REPORT_PHASE7.md`, `EXPERIMENT_JUDGE.md`):
    - Step A: `src/exp_p7_probe.cpp` (`GEN` + `GetProcessTimes`/`CLOCK_PROCESS_CPUTIME_ID` + `P w=... c=... it=... ips=... r=...`, `53–54` bytes) verified locally (`6` families + `sample1.in` `14.071486`).
    - Step B: `src/exp_p7_cpu.cpp` (`cpu=4100`, `wall=4600/4800`): quiet `val` = `90/90` (`40.750797`), `timing_audit.py` = `4413.60 ms` (`FAIL > 4400`), under `4 copies + 24 hogs` = `12/12` (`max_int_wall=4834.89 ms`, `20`-inst `Cpu-Sub = +0.0715 +/- 0.0688`). Kept `solve.cpp` / `submit.cpp` unchanged pending CF Custom Invocation probe results.
  - Phase 8 (`REPORT_PHASE8.md`):
    - Diagnostics (`12` `N=500` families): pre-SA = `7.98–13.21 ms` (`<<150`); SA new bests/pct: `cand=145.0`, `blk=115.1`, `swp2=64.6`; `150 ms` polish accepted `0` moves on `9/12` runs (`7` across 35M checks); late 25% improvements dominated by `(Q+G)/U` and `E` (`~1e-4`), Cost deltas `~1e-6`.
    - Paired experiments (`2` seeds x `1.0/0.5` on `val` & `train`): `cost04`, `cost02`, `reheat`, `polish300` all lost. Zero-drift interleaved runs: `wp15` (`70/5/25` weights + `15 ms` polish) gained `VAL 1.0 = +0.0260 +/- 0.0158` (`REAL_LIKE = +0.0374`), `VAL 0.5 = +0.0670 +/- 0.0199` (`REAL_LIKE = +0.0618`), `TRAIN 1.0 = +0.0083`, `TRAIN 0.5 = +0.0434`. Not promoted (`VAL 1.0 < +0.06`).
  - Phase 9A (Hang investigation): `task-902` stalled entering `risk-heavy_n500_s3.in` on `.ilv_wp15.exe --seed 1` (`TimeoutExpired` 45s after 554s gap). Static loop check: all loops in `exp_p8_wp15.cpp` watch `Deadline`. 720-run check on all 6 `risk-heavy_n500` (`s0..s5`, 30 seq + 30 load-4 each for `wp15` & `base`, 6s hard limit): `720/720` valid, `0` timeouts (`wp15` max_wall `4226.44`/`4217.80` ms, max_int `4151.18`/`4150.36` ms; `base` max_wall `4273.95`/`4282.44` ms, max_int `4150.37`/`4154.84` ms). Cause was machine OS stall + `p8_eval.py` non-`-static` build and unguarded `subprocess.run`; fixed `p8_eval.py` with `-static`, `Popen` + `kill()` on timeout, 15s scorer timeout, and transient retries.
  - Phase 10 (`REPORT_PHASE10.md`):
    - Part A (Candidate-list audit): `solve.cpp` ranks `top_succ` (`K=24`, no `top_pred`) by `S - 0.002*(Q+50(N-1))*R` with only DAG-reverse pruning. On 12 `val` `TS=10` solutions, adjacent-pair coverage improves `0.8565` (cur `K=24`) -> `0.8596` (`w_eff` `K=24`) -> `0.9391` (`w_eff` `K=48`) -> `0.9616` (`w_eff`+pruned `K=24`) / `0.9935` (`K=48`). `exp_p10_weff` (`top_succ`+`top_pred` `K=24`, pruned, refreshed at 25%/50%, interleaved vs `solve.cpp`): `VAL 1.0 = +0.0606±0.0126` (`REAL_LIKE +0.0566`), `VAL 0.5 = +0.0276±0.0145`, `TRAIN 1.0 = +0.0453±0.0124`, `TRAIN 0.5 = +0.0260±0.0157` (`100%` valid). Not promoted (`0.5x < +0.04/+0.03` Gate (b)).
    - Part B (Window-DP diagnostic, `tools/windp.cpp`): `0` mismatches vs brute force (`RANDOM` & `VAL` `W=8`: 1000 each, `W=10`: 200 each). On 90 `val` baseline solutions: `W=10` improved `13/60` (`+0.0041`) on `N=150+500`, `0/30` on `N=30`; `W=12` improved `25/60` (`+0.0071`) on `N=150+500`, `0/30` on `N=30` (`27.8%`, `+0.0047` overall). Skipped `exp_p10_windp` (`< +0.05` threshold).
    - Part C (`exp_p10_lam`, Modified Lam cooling): tracks target `qacc` (`~0.47, 0.44, 0.33, 0.017` vs base `~0.23, 0.015, <0.001`), but loses across all splits (`VAL 1.0 = -0.1575±0.0334`, `VAL 0.5 = -0.1513±0.0277`, `TRAIN 1.0 = -0.1506±0.0298`, `TRAIN 0.5 = -0.1599±0.0264`). Rejected.
  - Phase 11A (`REPORT_PHASE11A.md`):
    - Verified `exp_p10_weff.cpp` already included `top_pred` (50/50 succ/pred). Tested `exp_p11_combo` (`solve+weff+wp15`), `exp_p11_combo48` (`K=48`), and `exp_p11_mix` (`12` old + `12` pruned `w_eff`) interleaved vs `solve.cpp`:
      - `exp_p11_combo`: `VAL 1.0 = +0.0640±0.0185`, `VAL 0.5 = +0.0962±0.0187`, `TRAIN 0.5 = +0.0838±0.0178`, but `197/198` valid on `TRAIN 1.0` (`tightB100_n30_s0` repair timeout under 4-worker load).
      - `exp_p11_combo48`: `100%` valid, `VAL 1.0 = +0.0336±0.0152` (`< +0.06`), `VAL 0.5 = +0.0603±0.0149`, `TRAIN 1.0 = +0.0511±0.0160`, `TRAIN 0.5 = +0.0235±0.0130`.
      - `exp_p11_mix`: `100%` valid (`756/756`), `VAL 1.0 = +0.1230±0.0256` (`REAL_LIKE +0.0989`), `VAL 0.5 = +0.1658±0.0298` (`REAL_LIKE +0.1256`), `TRAIN 1.0 = +0.1366±0.0234` (`REAL_LIKE +0.1208`), `TRAIN 0.5 = +0.1328±0.0224` (`REAL_LIKE +0.1075`), but failed the Phase 11A `tightB >= -0.05` guard (`VAL 1.0` `tightB100 = -0.1525±0.2496`). None promoted.
  - Phase 11B (`REPORT_PHASE11B.md`):
    - Planted-optimum benchmark (`tools/gen_planted.py`, `243` instances: `N={30,150,500}` x `3` densities x `3` widths x `3` `B` factors x `3` seeds; `243/243` `validate_input.py` OK, `243/243` `my_scorer` VALID on `H`, max `|pts-opt|=0.000000497`).
    - `src/solve.cpp` achieved `243/243` valid at both `TS=1.0` (`mean=0.999945`, `min=0.991441`, `0/81 <0.99`) and `TS=0.5` (`mean=0.999374`, `min=0.964318`, `2/81 <0.99`: `n500_low_w100_B150` `0.977028` and `n500_low_w100_B105` `0.987939`). All `162/162` `N=30,150` instances hit `1.000000`. Gap is broken planted pairs (`pair_share=0.9806–0.9893`) on `N=500` sparse-DAG + wide-window + high-`B` instances.
  - Phase 12 (`REPORT_PHASE12.md`):
    - Repair risk on old `solve.cpp` (6 `tightB100` `N=30,150` x 30): `19/180` invalid quiet (`max_repair=2992.41 ms`), `28/180` invalid under load (`max_repair=3435.30 ms`), `tightB100_n30_s0` only `12/30` quiet / `7/30` load.
    - Fixed in `exp_p12_repfix.cpp` (best-improvement `N<=60` + `swap_two` + Cost-SA/init restarts): `180/180` valid quiet (`max=17.36 ms`), `180/180` valid load (`max=1024.58 ms`).
    - Generated 30 fresh `tightB100` instances (`data/tightB100_pool/`, `30/30` validated). Updated `AGENTS.md` Gate (b) (`<20` subgroup rule + pooled `tightB` >= -0.05).
    - `exp_p12_mix` (`exp_p11_mix` + repair fix) vs `exp_p12_repfix`: `VAL 1.0 = +0.1398±0.0244`, `VAL 0.5 = +0.1683±0.0274`, `TRAIN 1.0 = +0.1294±0.0189`, `TRAIN 0.5 = +0.1500±0.0285`, `pool30 = -0.0147` (`1.0`) / `+0.0462` (`0.5`), `ALL_tightB_pooled (57)` = `+0.0376` (`1.0`) / `+0.0727` (`0.5`).
    - Passed all gates (`old22 22/22=31.879042`, `val 90/90=40.880316`, `train 99/99=39.430041`, `oracle 240/240`, `planted 243/243` `0/81 <0.99`, `stress 0/502`, `TEST_DELTAS/FEAS=0`, `timing_audit max=4150.15 ms`). **PROMOTED** to `src/solve.cpp`, archived `src/best_40.880316.cpp`, updated `src/submit.cpp` (kept `src/submit_prev.cpp`).
  - Phase 13A (`REPORT_PHASE13A.md`):
    - SA profiling at `N=500` (`exp_p13_prof.cpp`): `11.47–17.13M` ips (`2.26%–2.95%` accepted of proposals); `O(1)` int delta `16.6%–26.3%`, `eval_phi` `9.4%–12.9%` (`libm log/exp` up to `10.28%`), `proposal_sampling` `19.4%–30.5%`, `feas_window` `11.8%–16.6%`, `feas_dag` `12.1%–16.0%`, `apply_update` `3.7%–11.5%`, `metropolis` `3.4%–5.2%`. Both Step 3 (`>15%` window+update) and Step 4 (`>10%` libm) triggered.
    - Built & verified (`0` `TEST_DELTAS`/`TEST_FEAS` mismatches) `exp_p13_order`, `exp_p13_slack`, `exp_p13_fastlog`, `exp_p13_combo`, and `exp_p13_winfirst`. Combined `exp_p13_combo` hit `+31.8%–61.6%` quiet `N=500` `ips` (`22.4–24.2M`).
    - Paired interleaved (`val` 90 + `train` 99, 2 seeds, 4 workers): `exp_p13_combo` achieved `100%` valid (`756/756`), `VAL 1.0 = +0.0383±0.0140` (`N500 +0.0781`, `ips +7.9%`), `VAL 0.5 = +0.0371±0.0129` (`N500 +0.0912`, `ips +9.2%`), `TRAIN 1.0 = +0.0307±0.0124` (`ips +5.2%`), `TRAIN 0.5 = +0.0450±0.0135` (`N500 +0.0986`, `ips +4.7%`). Not promoted (`VAL 0.5 = +0.0371 < +0.04` Gate (b)).
  - Phase 13B (`REPORT_PHASE13B.md`):
    - Audited `sample_cand_move` / `swap_blocks` for `lenA<=6`, `lenB<=N`: `delta_cost` / `delta_ge` `O(1)`, `can_swap_blocks_dag` `O(min(lenA,lenB)*W)`, `can_swap_blocks_window` exact via `stR[0]`/`stL[0]` linear scan above RMQ span `31`.
    - Built `exp_p13_chain` (`60/5/25/10` chain relocation `len 2..6` via `swap_blocks` onto `top_succ[tail]` / `top_pred[head]` with 50% uniform / 50% 3-sample weak-edge tournament), `exp_p13_chain20` (`50/5/25/20`), and `exp_p13_chain10w` (weak-edge tournament on `blk` cuts); all `0` `TEST_DELTAS`/`TEST_FEAS` mismatches.
    - Interleaved + `pool30`: `chain10` (`-5.8%..-6.8%` `ips`; `chain` achieves `12.16%–12.74%` acc/feas and `6.6%–6.8%` of `newbest`) beat `solve.cpp`: `VAL 1.0 = +0.0757±0.0195`, `VAL 0.5 = +0.0486±0.0186` (`>= +0.04`), `TRAIN 1.0 = +0.0806±0.0195`, `TRAIN 0.5 = +0.0640±0.0163` (`>= +0.03`), `N=500 +0.179..+0.212`, `ALL_tightB_pooled (57) = -0.0334` (`1.0`) / `-0.0110` (`0.5`) `>= -0.05`. `chain20` (`ALL_tightB 1.0 = -0.0570`) and `chain10w` (`ips -21%`, `ALL_tightB = -0.1584/-0.0621`) failed Gate (b).
    - `exp_p13_chain.cpp` passed all gates (`old22 22/22=31.970538`, `val 90/90=40.919120`, clean `train 99/99=39.516118`, `oracle 240/240`, `planted 243/243` `1.000000/0.999969`, `stress 0/502`, `_GLIBCXX_DEBUG 0` mismatches, `timing_audit max=4150.04/4150.06 ms`). **PROMOTED** to `src/solve.cpp`, archived `src/best_40.919120.cpp` (kept `best_40.880316.cpp`), regenerated clean `src/submit.cpp`, kept `src/submit_prev.cpp`.
  - Phase 14A (`val500` / `train500` baseline):
    - Generated & validated `data/val500` (`72/72` `N=500`, `s6..s11`) and `data/train500` (`72/72` `N=500`, `s0..s5`) with distinct fresh seeds (`14M..15M`); updated `AGENTS.md` Gate (b) (`val500 1.0 >= +0.10`, `val500/train500 0.5 >= -0.02`, `train500 1.0 >= -0.05`, pooled `tightB` `>= -0.05`).
    - Baseline `src/solve.cpp` (`TIME_SCALE=1.0`, sequential): `val500` = `72/72` valid, **`37.680485`** (`17.85M` ips, `max_int=4150.04 ms`); `train500` = `72/72` valid, **`37.671973`** (`16.91M` ips, `max_int=4150.10 ms`).
    - 4-seed noise on `12` `val500` `s6` instances (`48/48` valid): mean SD = `0.105497`, RMS SD = `0.119083`, est. `val500` (`N=72`) 1-seed noise = `0.014034` (`RMS/sqrt(72)`).
    - Built `src/exp_p14_cc.cpp` (`chain10` + Phase 13A combo: Metropolis-before-feasibility, flat `slackL`/`slackR`, `fast_log1p_small` + `neg_log_table`). Clean compile (`-std=c++17` and `-std=c++20`, `-Wall -Wextra`); `TEST_DELTAS` & `TEST_FEAS` (`1e6` each on `tight_n500_s6` & `wide-intervals_n500_s6`): `0` mismatches. Quiet ABBA `ips`: `+26.0%..+57.6%` on `dense-dag`/`tight`/`cost-heavy`/`loose`/`wide-intervals` (`18.67M -> 20.84M` mean over `7` families, `-41.7%` on `narrow-intervals`).
    - Paired interleaved vs `src/solve.cpp` (`144/144` valid each split, `228/228` valid old `tightB`): `VAL500 1.0 = +0.059808 ± 0.018144` (`+12.7%` `ips`), `VAL500 0.5 = +0.078239 ± 0.016730` (`+11.6%` `ips`), `TRAIN500 1.0 = +0.035609 ± 0.014103` (`+13.1%` `ips`), `TRAIN500 0.5 = +0.079749 ± 0.021230` (`+11.2%` `ips`), `ALL_tightB_pooled (93) = +0.065932` (`1.0`) / `+0.027083` (`0.5`). **Not promoted** (`VAL500 1.0 = +0.0598 < +0.10`); see `REPORT_PHASE14A.md`.
  - Phase 14B (`exp_p14_nab`, non-adjacent block exchange `A M B -> B M A`):
    - Built `src/exp_p14_nab.cpp` (`nab5`: `55/5/25/10/5`), `src/exp_p14_nab10.cpp` (`nab10`: `50/5/25/10/10`), and `src/exp_p14_chain10L.cpp` (chain length `2..10`).
    - Verified `0` mismatches in `TEST_DELTAS` & `TEST_FEAS` (`1e6` each on `wide-intervals_n500_s6`, `tight_n500_s6`, `dense-dag_n500_s6`, plus `-D_GLIBCXX_DEBUG` on `narrow-intervals_n500_s6` for `nab` and `wide-intervals_n500_s6` for `chain10L`), clean C++17/C++20 `-Wall -Wextra` build.
    - 4-way paired interleaved vs `src/solve.cpp` (`144/144` valid every split):
      - `nab5`: `VAL500 1.0 = +0.040959 ± 0.016642` (`-4.8%` `ips`), `VAL500 0.5 = +0.073159 ± 0.022813`, `TRAIN500 1.0 = +0.027555 ± 0.016141`, `TRAIN500 0.5 = +0.028480 ± 0.016359`.
      - `nab10`: `VAL500 1.0 = +0.037736 ± 0.015626` (`-7.5%` `ips`), `VAL500 0.5 = +0.042983 ± 0.020780`, `TRAIN500 1.0 = +0.020117 ± 0.018213`, `TRAIN500 0.5 = +0.010578 ± 0.019286`.
      - `chain10L`: `VAL500 1.0 = -0.013351 ± 0.017098` (`+0.3%` `ips`), `VAL500 0.5 = +0.022539 ± 0.018914`, `TRAIN500 1.0 = -0.014698 ± 0.017175`, `TRAIN500 0.5 = -0.020329 ± 0.019709`.
    - Built & verified `src/exp_p14_cc_nab5.cpp` (`exp_p14_cc` + `nab5`, `0` mismatches on `TEST_DELTAS` & `TEST_FEAS` `1e6` x 3 `N=500` + `-D_GLIBCXX_DEBUG`).
    - Paired interleaved `exp_p14_cc_nab5` vs `src/solve.cpp` (`144/144` valid every split): `VAL500 1.0 = +0.087781 ± 0.020634` (`+3.9%` `ips`, `-45.3%` `narrow-intervals`), `VAL500 0.5 = +0.123427 ± 0.023221`, `TRAIN500 1.0 = +0.058753 ± 0.019320`, `TRAIN500 0.5 = +0.054961 ± 0.022021`.
    - Built & verified `src/exp_p14_cc_nab5_ep.cpp` (`cc_nab5` + `O(1)` 4-endpoint slack filter before `delta`/`eval_sa_delta`): `0` mismatches (`TEST_DELTAS`/`TEST_FEAS` `1e6`), quiet ABBA `ips` = `+17.9%` mean (`18.51M -> 21.83M`, `narrow-intervals` `-45% -> -4.6%`, `tightB100` `-12% -> +4.9%`). Paired interleaved vs `src/solve.cpp` (`576/576` valid): `VAL500 1.0 = +0.074924 ± 0.015997` (`+19.6%` `ips`), `VAL500 0.5 = +0.156783 ± 0.020873`, `TRAIN500 1.0 = +0.078552 ± 0.018549`, `TRAIN500 0.5 = +0.131221 ± 0.020454`, `new500_tightB(36) = +0.041516` (`1.0`) / `+0.174613` (`0.5`). Diagnostic on `val500` `s6` revealed `qacc = [0.092–0.133, 0.004–0.008, 0.0001–0.0002, 0.0000]` and `hc_acc = 0` (`N=500` SA freezes after `t_norm ~ 0.5`).
    - Drafted and compiled cleanly (`-std=c++17` & `-std=c++20` `-Wall -Wextra`) three follow-up probes on `cc_nab5_ep`: `src/exp_p14_wcand.cpp`, `src/exp_p14_reheat2.cpp`, `src/exp_p14_tpow.cpp` (plus `probe12` split in `tools/p14_eval.py`); paused before server restart and halted new experiments at the 7h cutoff (`07:59:29 +05:30`; resumed `11:32 +05:30`). **No promotion in Phase 14**: `src/solve.cpp` & `src/submit.cpp` stay unchanged at `chain10` (`best_40.919120.cpp`). See `REPORT_PHASE14B.md` & `REPORT_MORNING.md`.
  - Phase 15 (`REPORT_PHASE15.md`):
    - Benchmarked Phase 14 follow-ups on `probe12` vs `exp_p14_cc_nab5_ep.cpp` (`24/24` valid): `reheat2` (`-0.115379`, `tightB100 -0.814973`) and `wcand` (`-0.053488`, `-8.7%` `ips`, `tightB100 -0.858479`) dropped; `tpow` (`+0.013608`, `tightB100 +0.325474`, `-3.6%` `ips`) confirmed slower mid-run cooling helps.
    - Step 1 (`exp_p15_sop3` + `exp_p15_plateau`): packed `uint32_t sr` (`(s<<12)|r`, `1.0 MB`), replaced dead `15 ms` random HC with deterministic multi-tier `SOP-3-exchange` polish, and switched `0.01^t` to a 3-piece crystallization plateau (`[0,0.35]: T0->0.18*T0`, `[0.35,0.90]: ->0.045*T0`, `[0.90,1.0]: ->0.005*T0`). `exp_p15_plateau` beat `cc_nab5_ep` by `+0.214341 ± 0.038395` on `probe12` (`24/24`, `+8.0%` `ips`), and beat `solve.cpp` on `val500` (`1.0x = +0.255672 ± 0.026636`, `0.5x = +0.273373 ± 0.023937`, 12/12 families positive) and `stress500` (`+0.805827` / `+0.745142`, `48/48`). Acceptance thermostat (`exp_p15_thermo`, `-0.666915`) overheated and was dropped.
    - Step 2 (`stress500` + `exp_p15_tightal`): generated & validated `data/stress500/` (`24/24` across `anti-corr`, `branch6-dag`, `clustered`, `pinned10`, `sparse-risk`, `zipf-cost`). `cslide` and unconditional 12-arg AugLag lost `-8.4%..-14.6%` `ips`; gating AugLag + `12/6/6` exact-`dCost` candidates strictly via `if constexpr (TIGHT_AL)` when `repair_needed || Cost >= 0.97*B` (mid-run switch at `>= 0.98*B`) kept zero ABI spill on loose suites and added `+0.098068 ± 0.058804` (`+0.084302` on repeat, `tightB100 +0.5247..+0.8630`) over `plateau` on `probe12`.
    - Step 3 (`exp_p15_final`): layered strictly-improving `Antichain K=24 LAPJV` disjoint-cycle polish (`40` draws + `SOP-3`, `polish_ms = 10.0`) and strictly-improving stagnation restarts (`tmp_st` from `best_feas_p`, `10` draws at `noise=0, tau=0`). Beat `plateau` on `probe12` by `+0.097739 ± 0.059755` (`+3.1%` `ips`, `tightB100 +0.704534`).
    - Gate Verification & Promotion of `src/exp_p15_final.cpp` vs `src/solve.cpp` (`chain10`):
      - `val500`: `144/144` valid each (`288` tuples): `1.0x = +0.289151 ± 0.037309` (`37.440648 -> 37.729799`, `+29.9%` `ips`, 12/12 positive); `0.5x = +0.355501 ± 0.041504` (`37.184378 -> 37.539879`, `+31.7%` `ips`, 12/12 positive).
      - `train500`: `144/144` valid each (`288` tuples): `1.0x = +0.288195 ± 0.027599` (`37.396519 -> 37.684714`, `+31.2%` `ips`, 12/12 positive); `0.5x = +0.351224 ± 0.037445` (`37.154155 -> 37.505379`, `+31.5%` `ips`, 12/12 positive).
      - `tightb_old` (`114/114` valid each TS) & `pooled_tightb` (`93` instances): `1.0x = +0.476043 ± 0.078019` (`tightB100_all +0.789405`), `0.5x = +0.567838 ± 0.087711` (`tightB100_all +0.913245`), zero `>=20`-instance subgroup drops.
      - `stress500` (`48/48` valid): `+0.850572 ± 0.262808` (`+34.5%` `ips`, `pinned10 +3.608500`, `sparse-risk +0.682066`, `zipf-cost +0.392565`, `anti-corr +0.343212`, `clustered +0.077089`).
      - Sequential `bench_run.py` (`1.0x`): `old22` `22/22` (`31.955699`), `val` `90/90` (`40.984719`), `train` `99/99` (`39.538695`). Oracle: `120/120` + `120/120` (`min_diff=0, max_diff=1`). Planted: `243/243` (`mean=1.000000` @1.0, `0.999924` @0.5). Brute stress (`520` tiny N=2..8 cases): `508/520` feasible, `0` invalid, avg ratio `0.999986`. Timing audit: `max_int = 4150.18 ms`, `NOISY_MAX = 4150.10 ms` (`0.00 Over4300`, `pass=True`). Fuzz + `_GLIBCXX_DEBUG`: `0` mismatches (`1M` & `50k` `TEST_DELTAS`/`TEST_FEAS`).
      - **PROMOTED** `src/exp_p15_final.cpp` -> `src/solve.cpp` (`src/best_40.919120.cpp` preserved), backed up `src/submit_prev.cpp`, and regenerated 1-stmt/line compacted `src/submit.cpp` (`58,955` bytes < 64 KB CF limit, `0` forbidden hits, `0` warnings `-Wall -Wextra -Werror` C++17 & C++20, `VALID` on `sample1`, `fail_385`, `tightB100_n500_s6`).
  - Phase 16A (`REPORT_PHASE16A.md`):
    - Step 1 (`src/exp_p16_prof.cpp`): move rejection funnel on 6 `val500` `s6` instances (`mean_ips=21.38M`): `(a) Pref` rejected `29.37%` `blk`, `30.32%` `swp2`, `52.62%` `cand`, `64.52%` `chain`, `70.21%` `nab`; `(d) Acc` was `1.885% / 1.329% / 1.568% / 0.536% / 0.358%`.
    - Step 2–3 (`src/exp_p16_feasamp.cpp`): feasibility-aware `cand`/`chain` target filtering over `top_succ`/`top_pred` + `blk` `lenB <= min(min slackR[A], capB)` (`0` `TEST_DELTAS`/`TEST_FEAS` mismatches across `1e6 x 3` instances after fixing flipped `iv < iu` in `sample_cand_move` `use_pred`). Raised `cand` `Acc` `1.568% -> 3.901%` and `chain` `0.536% -> 2.148%` (`chain NB 359 -> 734`), but raw IPS dropped `-54.0%` (`21.38M -> 9.83M`).
    - Step 4 (paired interleaved vs `solve.cpp`, `100%` valid): `val500 1.0 = -0.019577 ± 0.018423` (`-52.4%` IPS, `chain NB +122.3%`, `cand NB +16.6%`, `blk NB -34.6%`), `val500 0.5 = -0.009374 ± 0.019635`, `train500 1.0 = -0.023470 ± 0.016108`, `train500 0.5 = -0.036685 ± 0.017202`, `pooled_tightb(93) = -0.047079` (`1.0x`) / `-0.097707` (`0.5x`). **Not promoted** (`src/solve.cpp` and `src/submit.cpp` unchanged).
  - Phase 17 (`REPORT_PHASE17.md`):
    - E1 `exp_p17_jc` (joint `dCost` cands): `val500` screening `jcA = -0.064597` (`-2.45%` IPS, `loose -0.3107`), `jcB = -0.094886` (`-1.65%` IPS, `loose -0.4345`); dropped.
    - E2 `exp_p17_acc` (`t >= 0.35`): screening `gaus22 = +0.022407`, `gaus25 = +0.033306` (`qacc` Q2 `2.0x`, Q3 `3.4x`, Q4 `2.0x`, `-0.83%` IPS), `cap25 = -0.078281` (dropped). E3 `exp_p17_pol` (`[[gnu::noinline]]`, `TEST_E3 0` mismatches): `val500 = +0.012502` (`1a=0.78/i, oi=0.01/i`), `stress500 = +0.005042` (`branch6-dag +0.000000`). Combo `gaus25+pol` screening `+0.020910` (`1a=19.72/i`).
    - Full paired 2-seed vs `solve.cpp` (`100%` valid, `1260/1260` runs/solver): `gaus25` `val500 = -0.006344 / +0.024554`, `train500 = -0.039881 / +0.039598`, `pooled_tightb(93) = +0.007832 / +0.057384`; `combo` `val500 = -0.013616 / +0.025706`, `train500 = -0.029084 / +0.028058`, `pooled_tightb(93) = -0.009595 / +0.050810`. **Not promoted** (`val500 1.0 < +0.10`; `solve.cpp` & `submit.cpp` `58955B` clean, unchanged).
- **Next**:
  - Run [EXPERIMENT_JUDGE.md](EXPERIMENT_JUDGE.md) (`src/exp_p7_probe.cpp`) on Codeforces Custom Invocation to measure judge `w`, `c`, `it`, `ips`, and reported CF time before testing a CPU-time budget (`~4.70 s` CPU) for `submit.cpp`.
  - Run `-fsanitize=address,undefined` on Linux/WSL and verify against official `local_scorer.cpp` when available.

## Experiments
| Name | Change | Train Avg | Val Avg | Valid | Notes |
|---|---|---|---|---|---|
| `placeholder-1toN` | Trivial `1..N` | `0.647106` (old18) | - | 1/18 | Phase 0 baseline |
| `edf-v1` | Tightened windows + EDF + Smith's rule | `21.318533` (old18) | - | 17/18 | Archived `best_21.318533.cpp` |
| `edf-repair-v2` | Int64 Cost + block deltas + repair | `22.379309` (old19) | - | 19/19 | Archived `best_22.379309.cpp` |
| `hc-v3` | Strong repair + HC 4.3s | `29.455971` (old20) | - | 18/20 | Archived `best_29.455971.cpp` |
| `deadline-v4a` | Global `Deadline` + `SAFETY=4350` | `36.126933` (`35.872655` fast) | `38.035574` | 98/99 tr, 90/90 val | Reference `solve.cpp` / `best_31.735557.cpp` |
| `exp_fast` | `anc`/`desc` bitsets + RMQ windows + `SR` | `36.078440` (fast) | - | 99/99 tr (fast) | `7.64–10.02M` ips on `n500`, 0 delta/feas mismatches |
| `exp_sa` | SA (`T0` calib, `rho` 2->200) + swap2 + cand | `38.348063` (fast) | `40.578760` | 99/99 tr, 90/90 val | `+2.543` over `baseline-val` |
| `exp_sa_ms` | Multi-start `K=1,2,3` on train `n150+n500` | `39.284` (`K=1`) vs `39.272`/`39.148` | - | 66/66 | `K=1` wins; rejected `K=2,3` |
| `exp_acc02` | `SA_TARGET_ACC=0.2` (vs `0.4`) | `38.626012` (fast) | `40.622527` | 99/99 tr, 90/90 val | Rejected: val `+0.0438` < `0.05` threshold |
| `exp_acc03` | `SA_TARGET_ACC=0.3` | `38.567916` (fast) | - | 99/99 tr (fast) | Beats `0.4` (`+0.220`), behind `0.2` |
| `exp_acc05` | `SA_TARGET_ACC=0.5` | `38.553658` (fast) | - | 99/99 tr (fast) | Behind `0.2` |
| `exp_t1_1e2` | `SA_T1_RATIO=1e-2` (vs `1e-3`) | `38.490483` (fast) | `40.703823` | 99/99 tr, 90/90 val | Archived `best_40.703823.cpp` |
| `exp_t1_1e4` | `SA_T1_RATIO=1e-4` | `38.381478` (fast) | - | 99/99 tr (fast) | Behind `1e-2` |
| `exp_rho50` | `SA_RHO_END=50` (vs `200`, on `t1=1e-2`) | `38.679672` (fast) | `40.689833` | 99/99 tr, 90/90 val | Rejected: val `-0.014` vs `exp_t1_1e2` (`40.704`) |
| `exp_rho800` | `SA_RHO_END=800` (on `t1=1e-2`) | `38.289512` (fast) | - | 98/99 tr (fast) | Too steep penalty wall (`tightB100` 5/6) |
| `exp_mix1` | `SA_MOVE_MIX=1` (`60/20/20`, on `t1=1e-2`) | `38.189076` (fast) | - | 98/99 tr (fast) | Rejected (`tightB100` 5/6, below `38.490`) |
| `exp_mix2` | `SA_MOVE_MIX=2` (`80/10/10`, on `t1=1e-2`) | `38.439590` (fast) | - | 99/99 tr (fast) | Rejected (below `38.490`) |
| `exp_p5_fix` | Best-per-agent + split-point block sweep (`<=64`) in repair | `39.318006` (1x) | `40.634230` (`40.744` paired) | 99/99 tr, 90/90 val, 22/22 old, 240/240 ora | **PROMOTED** (`solve.cpp`, `submit.cpp`, `best_40.634230.cpp`) |
| `exp_p7_cpu` | CPU `4100 ms` + wall `4600/4800 ms` deadline | - | `40.750797` (quiet) | 90/90 quiet, 12/12 heavy load | `timing_audit=4413.60 ms` (`>4400`); under load `Cpu-Sub=+0.072+/-0.069` |
| `exp_p8_cost04` | `40%` Smith `dCost<0` block proposal bias | `39.2087` (`39.094` @0.5) | `40.6302` (`40.531` @0.5) | 180/180 val, 198/198 tr | Rejected (`VAL 1.0 = -0.0322 +/- 0.0121`) |
| `exp_p8_cost02` | `20%` Smith `dCost<0` block proposal bias | `39.1837` (`39.043` @0.5) | `40.5964` (`40.496` @0.5) | 180/180 val, 198/198 tr | Rejected (`VAL 1.0 = -0.0659 +/- 0.0145`) |
| `exp_p8_reheat` | Single `0.3*T(0.6)` restart at `t=0.6` from `best_feas` | `39.1644` (`38.999` @0.5) | `40.5840` (`40.421` @0.5) | 180/180 val, 198/198 tr | Rejected (`VAL 1.0 = -0.0783 +/- 0.0162`) |
| `exp_p8_weights` | Move weights `70/5/25` (`blk/swp2/cand`) | `39.2631` (`39.143` @0.5) | `40.5637` ilv (`+0.0149`) | 180/180 val, 198/198 tr | Rejected (`VAL 1.0 ilv = +0.0149 < 0.06`, `+0.0421` @0.5) |
| `exp_p8_polish300` | `300 ms` cost-aware HC polish | `39.1434` (`38.989` @0.5) | `40.5555` (`40.399` @0.5) | 180/180 val, 198/198 tr | Rejected (`VAL 1.0 = -0.1068 +/- 0.0186`) |
| `exp_p8_polish15` | `15 ms` HC polish (sa +135 ms) | `39.0951` (batch) | `+0.0071` ilv60 (`+0.0296` @0.5) | 180/180 val, 198/198 tr | Neutral at `1.0x` on interleaved check |
| `exp_p8_wp15` | Combined `70/5/25` weights + `15 ms` polish | `+0.0083` (`+0.0434` @0.5) ilv | `+0.0260` (`+0.0670` @0.5) ilv | 180/180 val, 198/198 tr | Not promoted (`VAL 1.0 +0.0260 < 0.06`, `REAL_LIKE +0.0374`) |
| `exp_p10_weff` | Pruned `w_eff` `top_succ`+`top_pred` (`K=24`), 25%/50% refresh | `39.2967` (`+0.0453` / `+0.0260` @0.5) | `40.7460` (`+0.0606` / `+0.0276` @0.5) | 360/360 val, 396/396 tr | Strong `1.0x` gain (`+0.0606`), `0.5x` below Gate (b) (`+0.0276 < +0.04`) |
| `exp_p10_lam` | Modified Lam cooling (target `1->0.44->0`, EMA `1/500`, `0.999`/512) | `39.1008` (`-0.1506` / `-0.1599` @0.5) | `40.5280` (`-0.1575` / `-0.1513` @0.5) | 360/360 val, 396/396 tr | Rejected (`qacc` too high in Q1-Q3) |
| `exp_p11_combo` | `solve` + `weff` (`top_succ`+`top_pred` `K=24`) + `wp15` (`70/5/25`, `15 ms`) | `39.2329` (`-0.0155` / `+0.0838` @0.5) | `40.7215` (`+0.0640` / `+0.0962` @0.5) | 360/360 val, 395/396 tr | 1 invalid on `tightB100_n30_s0` `TRAIN 1.0` |
| `exp_p11_combo48` | `exp_p11_combo` with `K=48` | `39.2994` (`+0.0511` / `+0.0235` @0.5) | `40.6910` (`+0.0336` / `+0.0603` @0.5) | 360/360 val, 396/396 tr | Rejected (`VAL 1.0 = +0.0336 < +0.06`) |
| `exp_p11_mix` | `exp_p11_combo` with `12` old + `12` pruned `w_eff` | `39.3849` (`+0.1366` / `+0.1328` @0.5) | `40.7805` (`+0.1230` / `+0.1658` @0.5) | 360/360 val, 396/396 tr | Huge gains (`+0.123`/`+0.166` val), blocked by `VAL 1.0` `tightB100 = -0.1525 < -0.05` |
| `exp_p12_repfix` | Repair fix (`N<=60` best-imp + `swap_two` + Cost-SA restarts) | `39.2820` (`39.154` @0.5) ilv | `40.6504` (`40.510` @0.5) ilv | 180/180 quiet, 180/180 load | Eliminated `tightB100` repair failures (`19/180 -> 0/180`, max `17.36 ms` quiet) |
| `exp_p12_mix` | `exp_p11_mix` + Step-2 repair fix | `39.4300` (1x) / `39.4114` ilv | `40.8803` (1x) / `40.7902` ilv | 90/90 val, 99/99 tr, 240/240 ora, 243/243 plt, 0/502 stress | **PROMOTED** (`solve.cpp`, `submit.cpp`, `best_40.880316.cpp`, `submit_prev.cpp`) |
| `exp_p13_order` | SA order: sample->thresh->delta->Metropolis->feas | `39.3365` (`+0.0051` @0.5) ilv | `40.7812` (`-0.0045` @0.5) ilv | 360/360 val, 396/396 tr | `+19–35%` quiet `N=500` `ips`, `-41%` on `narrow-intervals` |
| `exp_p13_slack` | Flat `slackL`/`slackR`, `[a..c]` only update | `39.3161` (`-0.0154` @0.5) ilv | `40.7497` (`-0.0149` @0.5) ilv | 360/360 val, 396/396 tr | `-2.6%` to `-14.0%` `ips` standalone (`0` `TEST_FEAS` mismatches) |
| `exp_p13_fastlog` | `exp_p13_order` + `-log(u)` tbl + Padé `[3/3]` `log1p` | `39.3670` (`-0.0079` @0.5) ilv | `40.7914` (`+0.0223` @0.5) ilv | 360/360 val, 396/396 tr | `+13–15%` `N=500` `ips` in `4x` workers (`+30–56%` quiet) |
| `exp_p13_combo` | `exp_p13_order` + `slack` + `fastlog` | `39.3653` (`+0.0450` @0.5) ilv | `40.7904` (`+0.0371` @0.5) ilv | 360/360 val, 396/396 tr | `+32–62%` quiet `N=500` `ips`; `N500 +0.091`/`+0.099` `@0.5`; `VAL 0.5 +0.0371 < +0.04` |
| `exp_p13_winfirst` | Flat `window` check before delta + `DAG` after Metropolis | - | `40.7676` (`+0.0144` @0.5) ilv | 360/360 val | Fixes `narrow-intervals` (`-1.9%`), loses `wide-intervals` (`+1.7%` vs `+38.9%`) |
| `exp_p13_chain` | `60/5/25/10` + `2..6` chain relocate (`top_succ`/`pred`, 50% weak edge) | `39.5161` (1x) / `39.4479` ilv | `40.9191` (1x) / `40.8787` ilv | 211/211 seq, 240/240 ora, 243/243 plt, 0/502 stress | **PROMOTED** (`solve.cpp`, `submit.cpp`, `best_40.919120.cpp`, `submit_prev.cpp`) |
| `exp_p13_chain20` | `50/5/25/20` chain relocation | `39.4635` (`+0.0993` @0.5) ilv | `40.9009` (`+0.0971` @0.5) ilv | 360/360 val, 396/396 tr, 120/120 pool30 | Stronger `val`/`tr` (`+0.097..+0.099`), fails `ALL_tightB 1.0 = -0.0570 < -0.05` |
| `exp_p13_chain10w` | `chain10` + weak-edge tournament on `blk` cut points | `39.4425` (`+0.0854` @0.5) ilv | `40.8757` (`+0.0627` @0.5) ilv | 360/360 val, 396/396 tr, 120/120 pool30 | `-21%` `ips`, fails `ALL_tightB` (`-0.1584` / `-0.0621 < -0.05`) |
| `exp_p14_cc` | `chain10` + Phase 13A combo (`order + slack + fastlog`) | `37.6271` (`+0.0356` / `+0.0797` @0.5) tr500 | `37.6379` (`+0.0598` / `+0.0782` @0.5) v500 | 576/576 500s, 228/228 old tightB | `+11.2%–13.1%` `ips`, `ALL_tightB_pooled(93)=+0.066/+0.027`; rejected (`val500 1.0 = +0.0598 < +0.10`) |
| `exp_p14_nab` | `solve` + 5% non-adj block swap (`nab5`, `55/5/25/10/5`) | `37.6135` (`+0.0276` / `+0.0285` @0.5) tr500 | `37.6340` (`+0.0410` / `+0.0732` @0.5) v500 | 576/576 500s | `-4.8%..-5.1%` `ips`, `new500_tightB=+0.030/+0.054`; rejected (`< +0.10`) |
| `exp_p14_nab10` | `solve` + 10% non-adj block swap (`nab10`, `50/5/25/10/10`) | `37.6061` (`+0.0201` / `+0.0106` @0.5) tr500 | `37.6308` (`+0.0377` / `+0.0430` @0.5) v500 | 576/576 500s | `-7.5%..-8.3%` `ips`, behind `nab5`; rejected |
| `exp_p14_chain10L` | `solve` + `chain` length `2..10` (vs `2..6`) | `37.5713` (`-0.0147` / `-0.0203` @0.5) tr500 | `37.5797` (`-0.0134` / `+0.0225` @0.5) v500 | 576/576 500s | Chain feas drops `5.1% -> 3.7%`, loses at `1.0x`; rejected |
| `exp_p14_cc_nab5` | `exp_p14_cc` + `nab5` | `37.6439` (`+0.0588` / `+0.0550` @0.5) tr500 | `37.6700` (`+0.0878` / `+0.1234` @0.5) v500 | 576/576 500s | Best `val500 1.0` (`+0.0878`), blocked by `-45%` `narrow` IPS & `< +0.10` |
| `exp_p14_cc_nab5_ep` | `cc_nab5` + `O(1)` 4-endpoint slack prefilter | `37.6405` (`+0.0786` / `+0.1312` @0.5) tr500 | `37.6797` (`+0.0749` / `+0.1568` @0.5) v500 | 576/576 500s | `+19.6%` `ips`, `narrow` restored (`-1.6%`); `< +0.10` due to `t>=0.5` SA freeze |
| `exp_p15_sop3` | `cc_nab5_ep` + `uint32_t sr` (1 MB) + multi-tier `SOP-3` polish | - | `+0.0857` over `cc_nab5_ep` (probe12) | 24/24 probe12 | `+7.1%` `ips`, deterministic `SOP-3` polish (`hc_acc > 0`) |
| `exp_p15_plateau` | `sop3` + 3-piece crystallization plateau (`0.18 -> 0.045 -> 0.005`) | - | `+0.2557` / `+0.2734` @0.5 over `solve` v500 | 288/288 v500, 48/48 stress500 | `+27.2%` `ips`, 12/12 families positive, `+0.8058` on `stress500` |
| `exp_p15_thermo` | Decaying-target acceptance thermostat (`0.20 -> 0.003`) | - | `-0.6669` over `cc_nab5_ep` (probe12) | 24/24 probe12 | Held `5.47%` `blk` acc (overheated, like Lam); rejected |
| `exp_p15_tightal` | `plateau` + `if constexpr (TIGHT_AL)` AugLag + `dCost` cands (`Cost>=0.97*B`) | - | `+0.0981` over `plateau` (probe12) | 24/24 probe12, 48/48 stress500 | `tightB100 +0.5247..+0.8630`, zero ABI spill on loose suites |
| `exp_p15_final` | `tightal` + strictly-improving `Antichain K=24 LAPJV` polish & stagnation restarts | `37.6847` (`+0.2882` / `+0.3512` @0.5) tr500 | `37.7298` (`+0.2892` / `+0.3555` @0.5) v500; `40.9847` val | 576/576 500s, 211/211 seq, 240/240 ora, 243/243 plt, 48/48 stress500 | **PROMOTED** (`solve.cpp`, `submit.cpp` `58955B`, `best_40.919120.cpp` kept) |
| `exp_p16_feasamp` | Feasibility-aware `cand`/`chain` target filter + `blk` `lenB <= min(slackR[A], cap)` | `37.8156` (`-0.0235` / `-0.0367` @0.5) tr500 | `37.8145` (`-0.0196` / `-0.0094` @0.5) v500 | 576/576 500s, 228/228 old tightB | `chain NB +122%`, `cand NB +17%`, but `-52.4%` raw IPS cut `blk NB -35%`; rejected (`pooled tightB 0.5 = -0.0977`) |
| `exp_p17_jcA` | Joint `dCost` cands `12/6/6` (refresh `t=0.12`, no lambda) | - | `-0.0646` (scr v500) | 72/72 scr | Dropped (`-2.45%` IPS, `loose -0.3107`) |
| `exp_p17_jcB` | Joint `dCost` cands `12/0/12` (refresh `t=0.12`, no lambda) | - | `-0.0949` (scr v500) | 72/72 scr | Dropped (`-1.65%` IPS, `loose -0.4345`) |
| `exp_p17_acc` | `t >= 0.35` acceptance: `gaus22`, `gaus25`, `cap25` | - | `+0.0224` / `+0.0333` / `-0.0783` (scr v500) | 72/72 each | `gaus25` best E2 (Q3 `3.4x`); `cap25` dropped |
| `exp_p17_pol` | `[[gnu::noinline]]` 1-agent sweep + order-ideal gather (`TEST_E3 0` mm) | - | `+0.0125` v500 / `+0.0050` s500 (scr) | 72/72, 24/24 | `1a=0.78/i, oi=0.01/i`; `branch6-dag +0.0000` |
| `exp_p17_gaus25` | `exp_p17_acc` (`ACC_MODE=2`, full 2-seed paired) | `37.6816` (`-0.0399` / `+0.0396` @0.5) tr500 | `37.7532` (`-0.0063` / `+0.0246` @0.5) v500 | 576/576 500s, 228/228 old tightB | Helps `0.5x`, hurts `1.0x` (`loose`/`wide`); not promoted (`pooled tightB +0.0078/+0.0574`) |
| `exp_p17_combo` | `gaus25 + pol` (full 2-seed paired) | `37.6924` (`-0.0291` / `+0.0281` @0.5) tr500 | `37.7459` (`-0.0136` / `+0.0257` @0.5) v500 | 576/576 500s, 228/228 old tightB | `1a=19.72/i` on scr; not promoted (`pooled tightB -0.0096/+0.0508`) |

## Ideas backlog
- Ultra-tight benchmark families: `B = 1.00`, `1.01`, `1.05` times the best cost found by the repair step, generated by a script that runs the cost-minimizer and rewrites `B` (the found order is a valid witness, so the instance stays feasible).
- Multi-start / randomized EDF tie-breaking + SA/ILS optimizing full `Points` (`(Q+G) * exp(-Cost/B) * exp(-0.002*E)`).
- Fast incremental `Points` evaluation (or `log(Points)` = `log(Q+G) - Cost/B - 0.002*E`) in SA/local search.
- Exact `pos[]`-based predecessor/successor checks + non-adjacent swap / 2-opt moves when valid.
