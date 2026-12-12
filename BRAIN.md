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
  - `N`, `L0`, `B`
  - `N` lines: `Q O pin pout`
  - `N x N` matrix `S` (gain in `[0, 100]`)
  - `N x N` matrix `R` (risk in `[0, 1]`)
  - `M` precedence pairs `u v` (`u` before `v`)
  - `N` lines: `l r`
- **Objective & Cost**:
  - $T_k = L_0 + \sum_{j < k} O_{p_j}$
  - $\text{Cost} = \sum_{k=1}^N (\text{pin}_{p_k} \cdot T_k + \text{pout}_{p_k} \cdot O_{p_k}) = \text{const} + \sum_{j < k} O_{p_j} \cdot \text{pin}_{p_k}$
  - $G = \sum_{k=1}^{N-1} S[p_k][p_{k+1}]$, $E = \sum_{k=1}^{N-1} R[p_k][p_{k+1}]$, $Q = \sum_{i=1}^N Q_i$, $U = Q + 100(N-1)$
  - $\text{Points} = 100 \cdot \frac{Q + G}{U} \cdot \exp(-\text{Cost} / B) \cdot \exp(-0.002 \cdot E)$
- **Precision**: Real numbers have up to 3 decimals; parse as `int64` scaled by `1000` for exact arithmetic.

## Decisions
- Use `int64` (`long long` / `__int128` where needed for products) with x1000 fixed-point scaling.
- Keep `src/solve.cpp` single-file C++17 with no file I/O.
- Phase 0 is scaffold, memory, and benchmarking tooling only (no solver optimization yet).
- Official scorer pending; `my_scorer` verified on samples.
- Windows Git Bash builds use `-static` in `bench.sh` to avoid MSYS2/MinGW64 DLL mismatches.

## Status
- **Done**:
  - Phase 0: scaffold, `my_scorer.cpp`, `gen.py`, `bench.sh`, `results/log.csv`, and statement samples.
  - Phase 1A: generator audit passed — all 16 `.hid` permutations in `data/` scored `VALID` with expected `B/Cost` ratios (`1.02`–`3.00`).
  - Phase 1B: implemented `src/solve.cpp` v1 (`fread` scanner, `x1000` `int64` parsing, DAG forward/backward window tightening, EDF with Smith's rule `pin/O` tie-break, exact `Cost` check behind `-DDEBUG`).
  - Phase 1C: ran `bench.sh` (`edf-v1`): `17/18` valid (`sample1` = `14.071486`, `sample2` = `0.183632`; only `tight_small.in` was `OVER BUDGET`), overall avg `21.318533`. Archived `src/best_21.318533.cpp`.
- **In progress**:
  - Phase 1 complete; preparing Phase 2 (budget repair / optimization of Cost, G, E).
- **Next**:
  - Swap in `tools/local_scorer.cpp` when available.
  - Phase 2: fast delta evaluation (tested vs full recomputation) and local search / SA to fix over-budget instances and optimize `Cost`, `G`, and `E`.

## Experiments
| Run | Description | Avg Score | Verdict |
|---|---|---|---|
| `placeholder-1toN` | Trivial `1..N` output (`1/18` valid: `sample1.in` = `11.647903`) | `0.647106` | Phase 0 baseline |
| `edf-v1` | Tightened windows + EDF + Smith's rule tie-break (`17/18` valid; `tight_small.in` `OVER BUDGET`) | `21.318533` | New best (`src/best_21.318533.cpp`) |

## Ideas backlog
- Topological sort + greedy construction respecting intervals `[l, r]`.
- Exact delta evaluation for adjacent swaps, 2-opt, relocate/insert, and block moves (verify against full recomputation).
- Simulated annealing / Late Acceptance Hill Climbing / Iterated Local Search with adaptive penalty for budget/precedence/interval violations.
- Smith's rule / WSPT ordering intuition for $\sum_{j<k} O_{p_j} \text{pin}_{p_k}$ (ratio $O_i / \text{pin}_i$).
