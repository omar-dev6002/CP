# icpc-routing

Single-file C++17 solver for a constrained permutation routing problem (`N <= 500`, 5 s time limit, 256 MB memory).

The current promoted solver is [src/solve.cpp](src/solve.cpp) (Phase 15, `exp_p15_final.cpp`), compacted for Codeforces submission at [src/submit.cpp](src/submit.cpp) (`58,955` bytes, `2,297` lines, under the 64 KB source limit). From Phase 0 to Phase 17, validation mean moved from `0.647106` (1/18 valid) to `40.984719` on `data/val` (90/90 valid), `37.729799` on `data/val500` (144/144 valid), `240/240` oracle pass, and `243/243` planted-optimum (`mean_ratio = 1.000000` at `TIME_SCALE=1.0`).

---

## Problem Formulation

Find a permutation `p_1, ..., p_N` (`N <= 500`) maximizing `Points`:

```text
T_k   = L0 + sum_{j < k} O[p_j]
Cost  = sum_{k=1..N} (pin[p_k] * T_k + pout[p_k] * O[p_k])
      = const + sum_{j < k} O[p_j] * pin[p_k]

G     = sum_{k=1..N-1} S[p_k][p_{k+1}]      // gain in [0, 100]
E     = sum_{k=1..N-1} R[p_k][p_{k+1}]      // risk in [0, 1]
Q     = sum_{i=1..N} Q_i
U     = Q + 100 * (N - 1)

Points = 100 * ((Q + G) / U) * exp(-Cost / B) * exp(-0.002 * E)
```

Constraints:
- `M` precedence edges `(u, v)` requiring `pos[u] < pos[v]`.
- `N` position intervals `[l_i, r_i]` requiring `l_i <= pos[i] <= r_i`.
- Budget `Cost <= B`, otherwise score is `0`.
- Single-file C++17, standard library only, stdin/stdout only, no file I/O.

Precision rules: `Q`, `S`, `R` are parsed as `int64` scaled by `1000`. `N`, `L0`, `B`, `O`, `pin`, `pout`, and `Cost` stay exact `int64` to avoid overflow up to `B <= 1e15`. Simulated annealing optimizes `log(Q + G) - Cost / B - 0.002 * E`.

---

## Final Solver Architecture (`src/solve.cpp` / `src/submit.cpp`)

- **I/O and memory**: Fast `fread` parser. Edge weights are packed into `uint32_t sr` (`(s << 12) | r`, `1.0 MB` instead of `2.0 MB` `struct SR`) to halve hot-loop cache footprint.
- **Feasibility and incremental evaluation**: Transitive `anc`/`desc` bitsets for `O(min(lenA, lenB) * W)` DAG checks. Flat `slackL`/`slackR` arrays with `[a..c]`-only updates and an `O(1)` 4-endpoint slack prefilter before `eval_sa_delta`. Exact `O(1)` delta calculations for `(G, E, Cost)`.
- **Hot-loop ordering**: `sample -> threshold -> delta -> Metropolis -> feasibility`, using a `-log(u)` lookup table and Padé `[3/3]` `fast_log1p_small`.
- **Move mix**: Adjacent block swap (`blk`), two-element swap (`swp2`), mixed candidate relocation (`cand`: 12 legacy + 12 pruned `w_eff`, covering `top_succ` and `top_pred`, refreshed at 25% and 50%), chain relocation (`chain10`, length `2..6`, 50% uniform / 50% 3-sample weak-edge tournament), and non-adjacent block exchange (`nab5`: `A M B -> B M A`).
- **Cooling schedule**: Three-piece crystallization plateau (`[0, 0.35]: T0 -> 0.18*T0`, `[0.35, 0.90]: 0.18*T0 -> 0.045*T0`, `[0.90, 1.0]: 0.045*T0 -> 0.005*T0`), fixing late-run freezing observed with open-loop `0.01^t` at `N=500`.
- **Tight-budget mode**: Compile-time `if constexpr (TIGHT_AL)` branch switched on only when `repair_needed || Cost >= 0.97*B` (mid-run switch at `Cost >= 0.98*B`). Enables a smooth Augmented Lagrangian dual price `lambda` and `12 old + 6 (S, R) + 6 exact-dCost` candidates with zero ABI stack spill on loose instances.
- **Polish and stagnation recovery**: Deterministic multi-tier `SOP-3-exchange` (exact `L_succ`/`R_pred` prefix/suffix bitsets plus slack-pruned scan: short `<= 6` passes, candidate-cut macro pass, and `dont_look` pass) paired with `Antichain K=24 LAPJV` disjoint-cycle matching (`10` strictly improving stagnation draws from `best_feas_p` and `40` post-SA polish draws, `polish_ms = 10.0`).
- **Repair**: Best-improvement pass for `N <= 60`, `swap_two`, and Cost-SA/init restarts.
- **Deadlines**: Checked inside every long loop against `Deadline::elapsed_ms()` (repair soft `1500 ms` / hard `3500 ms`, search `4150 ms`, safety net `4350 ms`, output by `4400 ms` via `best_valid_p` fallback).

---

## Score Progression (Promoted Checkpoints)

| Phase | Archived File | Change | Key Suite Mean | Valid |
|---:|---|---|---|---:|
| 0 | (placeholder) | Trivial `1..N` output | `0.647106` (old18) | 1/18 |
| 1 | [src/best_21.318533.cpp](src/best_21.318533.cpp) | Tightened windows, EDF, Smith's rule | `21.318533` (old18) | 17/18 |
| 2 | [src/best_22.379309.cpp](src/best_22.379309.cpp) | Exact `int64` Cost, block deltas, repair | `22.379309` (old19) | 19/19 |
| 3 | [src/best_29.455971.cpp](src/best_29.455971.cpp) | Strong repair + 4.3 s hill climbing | `29.455971` (old20) | 18/20 |
| 4a | [src/best_31.735557.cpp](src/best_31.735557.cpp) | Global `Deadline`, 189-instance grid | `38.035574` (val) | 90/90 val |
| 4b | [src/best_40.703823.cpp](src/best_40.703823.cpp) | Bitsets/RMQ, SA, `T1=1e-2` sweep | `40.703823` (val) | 90/90 val |
| 6 | [src/best_40.634230.cpp](src/best_40.634230.cpp) | Phase 5 repair fix (paired parity + safer) | `40.634230` (val) / `40.743597` (paired) | 90/90 val |
| 12 | [src/best_40.880316.cpp](src/best_40.880316.cpp) | `exp_p12_mix` (mixed cands + `wp15` + repair fix) | `40.880316` (val) | 90/90 val |
| 13B | [src/best_40.919120.cpp](src/best_40.919120.cpp) | `exp_p13_chain` (`chain10` relocation) | `40.919120` (val) / `37.680485` (val500) | 90/90 val |
| 15 | [src/solve.cpp](src/solve.cpp) | `exp_p15_final` (`SOP-3` + plateau + `TIGHT_AL` + `LAPJV`) | `40.984719` (val) / `37.729799` (val500) | 144/144 val500 |

`src/best_40.634230.cpp` scored lower on a single sequential `val` run than `40.703823`, and paired 2-seed evaluation confirmed that gap was seed/clock noise (`Fix - Cur = -0.003256 +/- 0.011153`).

---

## Phase-by-Phase Log

### Phase 0 to 1: Scaffold and Greedy Baseline
- **What we did**: Built the project scaffold, `tools/gen.py`, `tools/my_scorer.cpp`, `tools/bench.sh`, and initial dataset. Replaced the `1..N` placeholder (`0.647106`, `1/18` valid) with a constructive solver.
- **Approach**: Window tightening from DAG reachability, Earliest Deadline First (EDF) ordering, and Smith's rule ordering to reduce `Cost`.
- **Result**: `21.318533` on `old18` (`17/18` valid; `tight_small.in` invalid). Archived to [src/best_21.318533.cpp](src/best_21.318533.cpp).

### Phase 2: Exact Cost, Repair, and Stress Testing
- **What we did**: Fixed integer scaling so `L0, B, O, pin, pout, Cost` stay exact `int64` (preventing overflow on large budgets). Added `tools/brute.cpp`, `tools/stress.sh`, and `tools/validate_input.py`.
- **Approach**: Block-delta evaluation and an initial feasibility repair pass when EDF exceeded `B`.
- **Result**: `22.379309` on `old19` (`19/19` valid). Archived to [src/best_22.379309.cpp](src/best_22.379309.cpp).

### Phase 3: Strong Repair and Hill Climbing
- **What we did**: Extended the solver with a stronger cost-repair routine and a 4.3 s hill-climbing loop optimizing `Points`.
- **Approach**: Spend remaining time budget after finding a valid permutation exploring improving moves.
- **Result**: `29.455971` on `old20` (`18/20` valid). Archived to [src/best_29.455971.cpp](src/best_29.455971.cpp).

### Phase 4a: Global Deadline and Benchmark Grid
- **What we did**: Enforced a single `Deadline` class across all long loops (`SAFETY=4350 ms`) and created the uniform `9 x 3 x 6 = 162` instance grid plus `27` `tightB{100,101,105}` cases (`99` train, `90` val).
- **Approach**: Standardized evaluation via `bench.sh` accepting optional `[tag] [data_dir] [solver_cpp]` so experiments stay in `src/exp_*.cpp`.
- **Result**: `36.126933` train (`98/99` valid), `38.035574` val (`90/90` valid). Archived to [src/best_31.735557.cpp](src/best_31.735557.cpp).

### Phase 4b: Fast Engine, Simulated Annealing, and Parameter Sweeps
- **What we did**: Built `exp_fast.cpp` (transitive `anc`/`desc` bitsets, RMQ window checks, `SR` cache) hitting `7.64-10.02M` ips on `N=500` with `0` delta/feasibility mismatches. Built `exp_sa.cpp` and swept `K` (multi-start), `SA_TARGET_ACC`, `SA_T1_RATIO`, `SA_RHO_END`, and move mixes.
- **Approach**: Replace pure hill climbing with SA calibrating `T0` and ramping penalty `rho` (`2 -> 200`), adding `swap2` and candidate-list moves.
- **Result**: `exp_sa` jumped to `40.578760` val (`+2.543` over `38.035574`). Multi-start `K=2,3` lost to `K=1`. `exp_t1_1e2` (`SA_T1_RATIO=1e-2`) reached `40.703823` val / `39.179885` train (`209/209` valid) and was **PROMOTED** ([src/best_40.703823.cpp](src/best_40.703823.cpp)). `acc02`, `rho50`, `rho800`, `mix1`, and `mix2` were rejected.

### Phase 5: Hygiene, Oracle Suites, and Noise Floor
- **What we did**: Generated two oracle suites (`tools/gen_oracle.py`, `240` instances total), measured run-to-run noise floor (`+0.06` threshold in Gate (b)), added `Cost/B` bucketing, and drafted the split-point repair fix (`exp_p5_fix.cpp`).
- **Details**: See [REPORT_PHASE5.md](REPORT_PHASE5.md).

### Phase 6: Timing Audit, Paired Test, and Repair-Fix Promotion
- **What we did**: Investigated wall-vs-CPU timing under contention (`24` CPU hogs yielded `4150-4228 ms` wall time while `os_cpu_ms` was `797-2984 ms`). Ran a sequential 2-seed paired test on `val`, promoted `exp_p5_fix.cpp`, and measured cost headroom (`MeanCost/B = 0.65192` vs `MeanCmin/B = 0.62480`, headroom `+1.124340`).
- **Result**: `Fix - Cur = -0.003256 +/- 0.011153` on paired `val`, proving Phase 5's `0.07` gap was noise. Passed all gates (`240/240` oracle, `0/502` stress invalid, `timing_audit max=4150.04 ms`). **PROMOTED** to `src/solve.cpp` and clean `src/submit.cpp` (`44,435` bytes).
- **Details**: See [REPORT_TIMING.md](REPORT_TIMING.md) and [REPORT_PHASE6.md](REPORT_PHASE6.md).

### Phase 7: Judge Probe and CPU-Deadline Experiment
- **What we did**: Built [src/exp_p7_probe.cpp](src/exp_p7_probe.cpp) (prints `P w=... c=... it=... ips=... r=...` in ~54 bytes) and `src/exp_p7_cpu.cpp` (`cpu=4100 ms`, `wall=4600/4800 ms`).
- **Result**: Under heavy load (`4` copies + `24` hogs), `Cpu - Sub = +0.0715 +/- 0.0688`, but `timing_audit.py` hit `4413.60 ms` (`> 4400`). Kept `solve.cpp` unchanged pending Codeforces Custom Invocation results ([EXPERIMENT_JUDGE.md](EXPERIMENT_JUDGE.md)).
- **Details**: See [REPORT_PHASE7.md](REPORT_PHASE7.md).

### Phase 8: SA Diagnostics and Paired Ablations
- **What we did**: Instrumented pre-SA time (`7.98-13.21 ms`), move new-best rates (`cand=145.0`, `blk=115.1`, `swp2=64.6`), and late polish (accepted `0` moves on `9/12` runs). Ran paired `2`-seed ablations at `TIME_SCALE=1.0` and `0.5` for `cost04`, `cost02`, `reheat`, `polish300`, `polish15`, `weights` (`70/5/25`), and `wp15`.
- **Result**: `cost04`, `cost02`, `reheat`, and `polish300` all lost. `wp15` (`70/5/25` + `15 ms` polish) gained `+0.0260 +/- 0.0158` on `VAL 1.0` and `+0.0670 +/- 0.0199` on `VAL 0.5`. **Not promoted** (`VAL 1.0 < +0.06`).
- **Details**: See [REPORT_PHASE8.md](REPORT_PHASE8.md).

### Phase 9A: Hang Investigation and Evaluator Hardening
- **What we did**: Investigated a `45 s` timeout in `task-902` on `risk-heavy_n500_s3.in`. Audited all loops in `exp_p8_wp15.cpp` (all checked `Deadline`) and ran a `720`-run stress check across all `6` `risk-heavy_n500` instances sequentially and at load-4.
- **Result**: `720/720` valid, `0` timeouts (`max_int = 4154.84 ms`). Cause was an OS stall plus `p8_eval.py` missing `-static` and proper subprocess kill-on-timeout. Hardened `tools/p8_eval.py`.

### Phase 10: Candidate-List Audit, Window-DP, and Modified Lam
- **What we did**: Audited `top_succ` (`K=24`) adjacent-pair coverage on `12` `val` solutions (`0.8565` current -> `0.9616` pruned `w_eff` `K=24` / `0.9935` `K=48`). Tested `exp_p10_weff` (`top_succ` + `top_pred`, pruned, refreshed at 25%/50%), `tools/windp.cpp` (exact window DP up to `W=12`, verified vs brute force), and `exp_p10_lam` (Modified Lam cooling).
- **Result**: `exp_p10_weff` gained `+0.0606 +/- 0.0126` (`VAL 1.0`) and `+0.0276` (`VAL 0.5`, below `+0.04`). `windp` `W=12` only gained `+0.0047` overall (`< +0.05`, skipped). `exp_p10_lam` lost `-0.1575` on `VAL 1.0` (kept acceptance too high early). **None promoted**.
- **Details**: See [REPORT_PHASE10.md](REPORT_PHASE10.md).

### Phase 11A: Mixed Candidate Lists and `wp15` Combos
- **What we did**: Tested `exp_p11_combo` (`weff + wp15`), `exp_p11_combo48` (`K=48`), and `exp_p11_mix` (`12` old + `12` pruned `w_eff`) interleaved against `solve.cpp`.
- **Result**: `exp_p11_mix` hit `756/756` valid and `+0.1230 +/- 0.0256` (`VAL 1.0`), `+0.1658 +/- 0.0298` (`VAL 0.5`), `+0.1366` (`TRAIN 1.0`), `+0.1328` (`TRAIN 0.5`), but was blocked by `VAL 1.0` `tightB100 = -0.1525 < -0.05` (only `3` instances in `val`). `combo` had `1/198` repair timeout on `tightB100_n30_s0`. **None promoted**.
- **Details**: See [REPORT_PHASE11A.md](REPORT_PHASE11A.md).

### Phase 11B: Planted-Optimum Benchmark
- **What we did**: Built `tools/gen_planted.py` producing `243` instances (`N={30,150,500}` x `3` densities x `3` widths x `3` `B` factors x `3` seeds) with known optimum (`max |pts - opt| = 4.97e-7`).
- **Result**: `solve.cpp` scored `243/243` valid with `mean = 0.999945` (`TS=1.0`, `0/81 < 0.99`) and `0.999374` (`TS=0.5`, `2/81 < 0.99`). All `162/162` `N=30,150` cases hit `1.000000`. Remaining gap was broken planted pairs on wide-window sparse-DAG `N=500` cases.
- **Details**: See [REPORT_PHASE11B.md](REPORT_PHASE11B.md).

### Phase 12: Repair Risk Fix, `pool30`, and `exp_p12_mix` Promotion
- **What we did**: Measured repair risk on `6` `tightB100` (`N=30,150`) instances x `30` seeds: old `solve.cpp` failed `19/180` quiet and `28/180` under load. Fixed repair in `exp_p12_repfix.cpp` (`N <= 60` best-improvement + `swap_two` + Cost-SA restarts), reaching `180/180` valid quiet (`max = 17.36 ms`) and `180/180` load. Generated `30` fresh `tightB100` instances (`data/tightB100_pool/`) and added the `>= 20` subgroup rule plus pooled `tightB` gate to [AGENTS.md](AGENTS.md).
- **Result**: `exp_p12_mix` (`exp_p11_mix` + repair fix) gained `+0.1398` (`VAL 1.0`), `+0.1683` (`VAL 0.5`), `+0.1294` (`TRAIN 1.0`), `+0.1500` (`TRAIN 0.5`), and `+0.0376 / +0.0727` on pooled `tightB (57)`. Passed all gates (`240/240` oracle, `243/243` planted, `0/502` stress). **PROMOTED** ([src/best_40.880316.cpp](src/best_40.880316.cpp)).
- **Details**: See [REPORT_PHASE12.md](REPORT_PHASE12.md).

### Phase 13A: Win64 RIP Profiling and Hot-Loop Speedups
- **What we did**: Profiled SA at `N=500` (`exp_p13_prof.cpp`): `11.47-17.13M` ips; `proposal_sampling` `19-31%`, `O(1)` delta `17-26%`, `feas_window` `12-17%`, `feas_dag` `12-16%`, `eval_phi` `9-13%` (`libm log/exp` up to `10.3%`), `apply_update` `4-12%`, `metropolis` `3-5%`. Built `exp_p13_order` (Metropolis before feasibility), `exp_p13_slack` (flat `slackL`/`slackR`), `exp_p13_fastlog` (`-log(u)` table + Padé `[3/3]` `log1p`), `exp_p13_combo`, and `exp_p13_winfirst`.
- **Result**: `exp_p13_combo` reached `+31.8-61.6%` quiet `N=500` ips (`22.4-24.2M`), `756/756` valid, `VAL 1.0 = +0.0383 +/- 0.0140`, `VAL 0.5 = +0.0371 +/- 0.0129`. **Not promoted** (`VAL 0.5 < +0.04`).
- **Details**: See [REPORT_PHASE13A.md](REPORT_PHASE13A.md).

### Phase 13B: Chain Relocation (`chain10`) Promotion
- **What we did**: Audited `swap_blocks` complexity and added a `len 2..6` chain relocation move onto `top_succ[tail]` / `top_pred[head]` (50% uniform / 50% 3-sample weak-edge tournament). Tested `exp_p13_chain` (`10%`), `exp_p13_chain20` (`20%`), and `exp_p13_chain10w` (weak-edge tournament on `blk` cuts).
- **Result**: `chain10` (`-5.8..-6.8%` ips; `chain` accounted for `6.6-6.8%` of new bests) gained `+0.0757` (`VAL 1.0`), `+0.0486` (`VAL 0.5`), `+0.0806` (`TRAIN 1.0`), `+0.0640` (`TRAIN 0.5`), `+0.179..+0.212` on `N=500`, and `-0.0334 / -0.0110` on pooled `tightB (57)`. `chain20` and `chain10w` failed the `tightB` guard. Passed all gates. **PROMOTED** ([src/best_40.919120.cpp](src/best_40.919120.cpp)).
- **Details**: See [REPORT_PHASE13B.md](REPORT_PHASE13B.md).

### Phase 14A: Dedicated `N=500` Suites and Rebased Hot-Loop Combo
- **What we did**: Generated fresh `N=500` suites (`data/val500` `72` instances, `data/train500` `72` instances) with distinct seeds across all `12` families, updated Gate (b) (`val500 1.0 >= +0.10`, pooled `tightB` across `93` instances), measured 4-seed noise (`RMS SD = 0.119083`, est. 1-seed `val500` SE `= 0.014034`), and benchmarked `exp_p14_cc` (`chain10` + Phase 13A combo).
- **Result**: Baseline `solve.cpp` scored `37.680485` (`val500`) / `37.671973` (`train500`). `exp_p14_cc` boosted ips `+11.2-13.1%` (though `-41.7%` on `narrow-intervals`) and gained `+0.0598 +/- 0.0181` on `VAL500 1.0` and `+0.0782` on `VAL500 0.5`. **Not promoted** (`< +0.10`).
- **Details**: See [REPORT_PHASE14A.md](REPORT_PHASE14A.md).

### Phase 14B: Non-Adjacent Block Exchange (`nab5`) and SA Freeze Diagnosis
- **What we did**: Built `exp_p14_nab` (`5%`), `exp_p14_nab10` (`10%`), `exp_p14_chain10L` (length `2..10`), `exp_p14_cc_nab5`, and `exp_p14_cc_nab5_ep` (adding an `O(1)` 4-endpoint slack prefilter before `delta`/`eval_sa_delta`).
- **Result**: The 4-endpoint prefilter restored `narrow-intervals` ips from `-45.3%` to `-4.6%` quiet (`-1.6%` paired) and raised mean ips `+19.6%`. `exp_p14_cc_nab5_ep` hit `+0.0749 +/- 0.0160` (`VAL500 1.0`), `+0.1568` (`VAL500 0.5`), `+0.0786` (`TRAIN500 1.0`), `+0.1312` (`TRAIN500 0.5`). Quarterly diagnostics found the real bottleneck: `qacc = [0.092-0.133, 0.004-0.008, 0.0001-0.0002, 0.0000]` and `hc_acc = 0` (SA froze past `t ~ 0.5` at `N=500`). **No promotion**.
- **Details**: See [REPORT_PHASE14B.md](REPORT_PHASE14B.md) and [REPORT_MORNING.md](REPORT_MORNING.md).

### Phase 15: `SOP-3`, Crystallization Plateau, Conditional AugLag, and `LAPJV` (Current Solver)
- **What we did**: Rebased on `exp_p14_cc_nab5_ep` and shipped four layered upgrades in `exp_p15_final.cpp`, validated on `val500`, `train500`, and a new `24`-instance adversarial `data/stress500/` suite (`anti-corr`, `branch6-dag`, `clustered`, `pinned10`, `sparse-risk`, `zipf-cost`):
  1. `exp_p15_sop3`: Packed `uint32_t sr` (`1.0 MB`) + deterministic multi-tier `SOP-3-exchange` polish (`+0.0857` over `cc_nab5_ep` on `probe12`).
  2. `exp_p15_plateau`: 3-piece crystallization plateau cooling (`+0.2143` over `cc_nab5_ep` on `probe12`, `+0.2557` over `solve.cpp` on `val500`).
  3. `exp_p15_tightal`: `if constexpr (TIGHT_AL)` Augmented Lagrangian + exact-`dCost` candidates gated on `Cost >= 0.97*B` (`+0.0981` over `plateau`, `tightB100 +0.5247..+0.8630`).
  4. `exp_p15_final`: Strictly improving `Antichain K=24 LAPJV` disjoint-cycle polish and stagnation restarts (`+0.0977` over `plateau`).
- **Result**: Passed every gate vs `chain10`:
  - `val500`: `1.0x = +0.289151 +/- 0.037309` (`+29.9%` ips, `12/12` families up); `0.5x = +0.355501 +/- 0.041504` (`+31.7%` ips, `12/12` up).
  - `train500`: `1.0x = +0.288195 +/- 0.027599` (`+31.2%` ips); `0.5x = +0.351224 +/- 0.037445` (`+31.5%` ips).
  - `pooled_tightb (93)`: `1.0x = +0.476043 +/- 0.078019`; `0.5x = +0.567838 +/- 0.087711`.
  - `stress500 (48)`: `+0.850572 +/- 0.262808` (`pinned10 +3.608500`, `+34.5%` ips).
  - Sequential `bench_run.py`: `old22 = 31.955699` (`22/22`), `val = 40.984719` (`90/90`), `train = 39.538695` (`99/99`).
  - Oracle `240/240`, planted `243/243` (`mean = 1.000000` @1.0, `0.999924` @0.5), tiny brute stress `0` invalid (`ratio = 0.999986`), `timing_audit max = 4150.18 ms`, `TEST_DELTAS`/`TEST_FEAS` `0` mismatches.
- **PROMOTED** to [src/solve.cpp](src/solve.cpp) and compacted [src/submit.cpp](src/submit.cpp) (`58,955` bytes, `0` warnings under C++17 and C++20 `-Wall -Wextra -Werror`).
- **Details**: See [REPORT_PHASE15.md](REPORT_PHASE15.md).

### Phase 16A: Rejection Funnel Profiler and Feasibility-Aware Sampling
- **What we did**: Profiled the move rejection funnel (`exp_p16_prof.cpp`): precedence rejected `29.4%` (`blk`), `30.3%` (`swp2`), `52.6%` (`cand`), `64.5%` (`chain`), and `70.2%` (`nab`). Tested feasibility-aware target filtering (`exp_p16_feasamp.cpp`) for `cand`, `chain`, and `blk`.
- **Result**: Acceptance rates rose (`chain` `0.536% -> 2.148%`, `chain NB +122.3%`), but raw ips fell `-52.4%` (`21.38M -> 9.83M`), cutting `blk NB -34.6%`. Overall scores dropped (`val500 1.0 = -0.0196`, `train500 1.0 = -0.0235`, `pooled_tightb 0.5 = -0.0977`). **Not promoted**.
- **Details**: See [REPORT_PHASE16A.md](REPORT_PHASE16A.md).

### Phase 17: Joint `dCost` Candidates, Late-Run Acceptance Tail, and Order-Ideal Polish
- **What we did**: Screened three independent ideas on `val500` and `stress500`: joint `dCost` candidates (`exp_p17_jc`), softer acceptance at `t >= 0.35` (`exp_p17_acc`: `gaus22`, `gaus25`, `cap25`), and `[[gnu::noinline]]` 1-agent + order-ideal polish (`exp_p17_pol`). Advanced `gaus25` and `combo` (`gaus25 + pol`) to full 2-seed paired suites (`1,260/1,260` runs per solver).
- **Result**: `jcA` (`-0.0646`), `jcB` (`-0.0949`), and `cap25` (`-0.0783`) failed screening. Both `gaus25` and `combo` showed a time-budget crossover: helpful at `TS=0.5` (`+0.0246..+0.0396`), negative at `TS=1.0` (`val500 = -0.0063` / `-0.0136`, `train500 = -0.0399` / `-0.0291`) because late-run noise hurt final settling on `loose`, `wide-intervals`, and `gain-heavy`. **Not promoted**.
- **Details**: See [REPORT_PHASE17.md](REPORT_PHASE17.md).

---

## Key Rejected Approaches

| Experiment | Phase | Measured Outcome | Why Dropped |
|---|---:|---|---|
| Multi-start `K=2,3` | 4b | `39.272 / 39.148` vs `39.284` (`K=1`) | Splitting budget hurt convergence |
| `exp_p8_cost02/04` | 8 | `-0.0659 / -0.0322` (`VAL 1.0`) | Smith `dCost<0` bias distorted search |
| `exp_p8_reheat`, `exp_p14_reheat2` | 8, 14 | `-0.0783` (`VAL 1.0`), `-0.1154` (`probe12`) | Disrupted settling, wrecked `tightB100` |
| `exp_p8_polish300` | 8 | `-0.1068` (`VAL 1.0`) | Stole budget from SA; accepted almost nothing |
| `tools/windp.cpp` (`W=12`) | 10 | `+0.0047` on `val` | Below `+0.05` payoff threshold |
| `exp_p10_lam` (Modified Lam) | 10 | `-0.1575` (`VAL 1.0`) | Kept acceptance too high in Q1-Q3 |
| `exp_p14_chain10L` (len `2..10`) | 14B | `-0.0134` (`VAL500 1.0`) | Feasibility fell `5.1% -> 3.7%` |
| `exp_p14_wcand` | 15 | `-0.0535` (`probe12`, `-8.7%` ips) | `tightB100` dropped `-0.8585` |
| `exp_p15_thermo` | 15 | `-0.6669` (`probe12`) | Thermostat overheated SA like Modified Lam |
| `exp_p15_costcand` / `auglag` / `dyncost` | 15 | `-8.4%..-14.6%` ips | Unconditional 12-arg `eval_sa_delta` spilled stack |
| `exp_p16_feasamp` | 16A | `-0.0196` (`VAL500 1.0`), `-52.4%` ips | Filtering cost outweighed higher acceptance |
| `exp_p17_jcA/B`, `cap25` | 17 | `-0.0646 / -0.0949 / -0.0783` (scr) | Hurt `loose` / `cost-heavy` |
| `exp_p17_gaus25`, `combo` | 17 | `-0.0063 / -0.0136` (`VAL500 1.0`) | Helped `0.5x`, hurt `1.0x` final settling |

---

## Promotion Gates and Suites

Defined in [AGENTS.md](AGENTS.md). A candidate `src/exp_*.cpp` replaces `src/solve.cpp` only if all gates pass:

- **Gate (a)**: `100%` valid, `0` TLE at `TIME_SCALE=1.0` on `data/`, `data/train/`, `data/val/`, `data/train500/`, and `data/val500/`.
- **Gate (b)**: Paired interleaved runs (`2` seeds, `TIME_SCALE=1.0` and `0.5`, max `4` workers): `val500 @ 1.0 >= +0.10`, `val500/train500 @ 0.5 >= -0.02`, `train500 @ 1.0 >= -0.05`, pooled `tightB` (`93` instances) `>= -0.05` at both `1.0` and `0.5`, no `>= 20`-instance subgroup dropping `> 0.30`.
- **Gate (c)**: `tools/stress.sh 500 12345`: `0` invalid and valid `solve/brute` ratio `>= 0.9975`.
- **Gate (d)**: `tools/timing_audit.py`: max internal time `<= 4400 ms`.
- **Gate (e)**: `TEST_FEAS` (`1e6`) and `TEST_DELTAS` (`1e6`): `0` mismatches.
- **Gate (f)**: Clean compile with `-std=c++17` and `-std=c++20` (`-Wall -Wextra`), zero forbidden tokens in `submit.cpp` (`DEBUG|TEST_|MINCOST|PROFILE|getenv|TIME_SCALE|stderr|cerr|argv`), and `_GLIBCXX_DEBUG` / sanitizer check.
- **Gate (g)**: Archive previous best to `src/best_<score>.cpp` and `src/submit_prev.cpp`, regenerate `src/submit.cpp`, and commit.

Benchmark datasets under `data/`:
- Tracked: `data/` (`22` root instances), `data/train` (`99`), `data/val` (`90`), `data/tightB100_pool` (`30`), `data/train500` (`72`), `data/val500` (`72`), `data/stress500` (`24`).
- Ignored locally (regenerate via scripts): `data/oracle1` (`120`, CSV tracked), `data/oracle2` (`120`, CSV tracked), `data/planted` (`243`).

---

## Build, Run, and Verify

Run commands from `icpc-routing/`:

```bash
# Build clean submission binary (matches Codeforces check flags)
g++ -O2 -std=c++17 -static -Wall -Wextra -Werror src/submit.cpp -o submit.exe
g++ -O2 -std=c++20 -static -Wall -Wextra -Werror src/submit.cpp -o submit20.exe

# Run on a single instance
./submit.exe < data/sample1.in

# Fuzz delta and feasibility invariants
g++ -O2 -std=c++17 -static -DTEST_DELTAS src/solve.cpp -o test_deltas.exe
g++ -O2 -std=c++17 -static -DTEST_FEAS   src/solve.cpp -o test_feas.exe
./test_deltas.exe < data/val500/tight_n500_s6.in
./test_feas.exe   < data/val500/wide-intervals_n500_s6.in

# Sequential benchmarks (data/, data/val, data/train)
python tools/bench_run.py src/solve.cpp check_tag

# Timing audit (run from parent dir, or pass ".")
python tools/timing_audit.py . src/solve.cpp

# Small-N stress test vs brute force
bash tools/stress.sh 500 12345
```

Note: `-static` is used on Windows Git Bash to avoid MSYS2/MinGW64 DLL mismatches. Omit `-static` on Linux/macOS if not needed.

---

## Repository Layout

- `src/solve.cpp`: Full promoted solver with `#ifdef DEBUG` / `TEST_*` hooks.
- `src/submit.cpp`: Clean, compacted single-file submission (`58,955` bytes).
- `src/submit_prev.cpp`: Previous promoted submission backup (Phase 13B).
- `src/best_*.cpp`: Archived checkpoints for every promoted milestone.
- `src/exp_*.cpp`: Experimental variants across Phases 4b to 17.
- `tools/`: Generators (`gen.py`, `gen_500_suites.py`, `gen_oracle.py`, `gen_planted.py`, `gen_stress500.py`, `tighten.py`), scorers (`my_scorer.cpp`, `official_local_scorer.cpp`), verifiers (`brute.cpp`, `windp.cpp`, `validate_input.py`), and evaluators (`bench.sh`, `bench_run.py`, `p8_eval.py`, `p12_eval_pool.py`, `p13_eval.py`, `p14_eval.py`, `stress.sh`, `timing_audit.py`).
- `results/log.csv`: Append-only benchmark history (`2,421` data rows).
- Docs: [BRAIN.md](BRAIN.md) (running state & metrics table), [AGENTS.md](AGENTS.md) (rules & promotion gates), [EXPERIMENT_JUDGE.md](EXPERIMENT_JUDGE.md) (CF probe plan), and phase reports (`REPORT_PHASE5.md` through `REPORT_PHASE17.md`, `REPORT_TIMING.md`, `REPORT_MORNING.md`).

---

## Open Work

1. Run [EXPERIMENT_JUDGE.md](EXPERIMENT_JUDGE.md) (`src/exp_p7_probe.cpp`) on Codeforces Custom Invocation to measure judge CPU vs wall-clock billing and real `ips` before deciding whether to adopt a CPU-time deadline (`~4.70 s` CPU).
2. Run `-fsanitize=address,undefined` on Linux/WSL and cross-check full suites against [tools/official_local_scorer.cpp](tools/official_local_scorer.cpp).
