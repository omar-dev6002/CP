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
- **Overnight autonomous run started**: `2026-12-13T02:13:21+05:30` (6.5h experiment cutoff: `2026-12-13T08:43:21+05:30`).
- Assumptions: `maxvals` uses `N=30, 150, 500` (`O=50000, pin=pout=10000, L0=200000`, `slack=2.0`) for a uniform `9 x 3 x 6 = 162` grid in `data/suite/`, plus `27` `tightB{100,101,105}` instances (`seeds 0-1` train, `seed 2` val). Total: `99` train, `90` val. `bench.sh` and `bench_fast.sh` accept optional `[tag] [data_dir] [solver_cpp]` so experiments stay in `src/exp_*.cpp` without touching `src/solve.cpp`.
- Parse `N, L0, B, O, pin, pout` as exact `int64`; parse `Q, S, R` as `int64` x1000.
- Keep `src/solve.cpp` single-file C++17 with `fread` fast input and no file I/O; debug output gated behind `-DDEBUG`.
- Official scorer pending; `my_scorer` verified on samples and updated for integer `L0, B, O, pin, pout`.
- Windows Git Bash builds use `-static` in `bench.sh` and `stress.sh` to avoid MSYS2/MinGW64 DLL mismatches.
- Hill-climbing objective: `log(Q+G) - Cost/B - 0.002*E`.
- **Rules: every long loop checks the global deadline** (`Deadline::elapsed_ms()` from start of `main`, at least every 256 iterations or outer pass; repair soft `1500 ms`, hard `3500 ms`, search `4150 ms` <= `4300 ms`, safety net `4350 ms`, print by `4400 ms` using `best_valid_p` from-scratch fallback).

## Status
- **Done**:
  - Phase 0–4a & Stage 0–2: scaffold, `189`-instance grid (`99` train, `90` val), `exp_fast.cpp` (`7.64–10.02M` ips), `exp_sa.cpp` (`train_fast=38.348063`, `val=40.578760`, `90/90` valid).
  - Stage 3 diagnostics:
    - 10x test (`6` `n500` train): `1x=44.842292 -> 10x=45.616470` (`+0.774178`), showing N=500 has not plateaued and benefits from higher throughput / slower cooling freeze.
    - Multi-start (`66` `train` `n150+n500`): `K=1` (`39.284364`) > `K=2` (`39.272375`) > `K=3` (`39.148305`); kept `K=1`.
    - Per-family factors: `exp(-Cost/B)` (`0.3679–0.7309`) limits every family except `risk-heavy`, where `(Q+G)/U` (`0.3186`) is lowest due to small `S`.
- **In progress**:
  - Stage 4: light tuning of `SA_TARGET_ACC`, `SA_T1_RATIO`, `SA_RHO_END`, `SA_MOVE_MIX`.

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
| `exp_t1_1e2` | `SA_T1_RATIO=1e-2` (vs `1e-3`) | `38.490483` (fast) | `40.703823` | 99/99 tr, 90/90 val | **KEPT** (`+0.125` on val >= 0.05) |
| `exp_t1_1e4` | `SA_T1_RATIO=1e-4` | `38.381478` (fast) | - | 99/99 tr (fast) | Behind `1e-2` |
| `exp_rho50` | `SA_RHO_END=50` (vs `200`, on `t1=1e-2`) | `38.679672` (fast) | `40.689833` | 99/99 tr, 90/90 val | Rejected: val `-0.014` vs `exp_t1_1e2` (`40.704`) |
| `exp_rho800` | `SA_RHO_END=800` (on `t1=1e-2`) | `38.289512` (fast) | - | 98/99 tr (fast) | Too steep penalty wall (`tightB100` 5/6) |
| `exp_mix1` | `SA_MOVE_MIX=1` (`60/20/20`, on `t1=1e-2`) | `38.189076` (fast) | - | 98/99 tr (fast) | Rejected (`tightB100` 5/6, below `38.490`) |
| `exp_mix2` | `SA_MOVE_MIX=2` (`80/10/10`, on `t1=1e-2`) | `38.439590` (fast) | - | 99/99 tr (fast) | Rejected (below `38.490`) |

## Ideas backlog
- Ultra-tight benchmark families: `B = 1.00`, `1.01`, `1.05` times the best cost found by the repair step, generated by a script that runs the cost-minimizer and rewrites `B` (the found order is a valid witness, so the instance stays feasible).
- Multi-start / randomized EDF tie-breaking + SA/ILS optimizing full `Points` (`(Q+G) * exp(-Cost/B) * exp(-0.002*E)`).
- Fast incremental `Points` evaluation (or `log(Points)` = `log(Q+G) - Cost/B - 0.002*E`) in SA/local search.
- Exact `pos[]`-based predecessor/successor checks + non-adjacent swap / 2-opt moves when valid.
