# AGENTS.md

Rules for working in `icpc-routing/`:

1. **Read `BRAIN.md` first** before planning, editing, or running experiments.
2. **Update `BRAIN.md` and `results/log.csv` after every change** (status, decisions, experiments, and benchmark rows).
3. **Never claim an improvement without running `tools/bench.sh`** on the full benchmark suite.
4. **Verify every fast delta formula** against full $O(N^2)$ / $O(N)$ recomputation on random small cases before using it in the solver.
5. **Never delete the best known `solve.cpp`**: before replacing or heavily refactoring a better solver, copy it to `src/best_<score>.cpp`.
6. **Keep `src/solve.cpp` single-file**: C++17, standard library only, stdin/stdout only, no file I/O, within 5 s and 256 MB.

## Promotion Gates

Before replacing `src/solve.cpp` with any `src/exp_*.cpp`:
- **Gate (a)**: `tools/bench.sh` at `TIME_SCALE=1.0` on `data/train/`, `data/val/`, and `data/` achieves 100% valid and 0 TLE.
- **Gate (b)**: Because the judge gives our process only 35–90% of the CPU, `TIME_SCALE=0.5` is the realistic setting. Promote if (`data/val` at `TIME_SCALE=0.5` improves by `>= +0.04` and `data/train` at `TIME_SCALE=0.5` improves by `>= +0.03`) AND (`data/val` and `data/train` at `TIME_SCALE=1.0` are not worse than `-0.02`, with no family of `>= 20` instances dropping by more than `0.3` points), AND all other gates pass. A subgroup with fewer than 20 instances is not allowed to block a promotion; for `tightB100/101/105`, use the pooled result over `data/val`, `data/train`, and the 30 `data/tightB100_pool` instances, requiring pooled mean difference `>= -0.05`. (Exception: a pure validity/oracle bug fix requires `100%` validity on all oracle/regression suites, no family drop `> 0.3`, and val average within noise `<= 0.06` of the previous best.)
- **Gate (c)**: `tools/stress.sh 500 12345` shows `0` invalid (`(a) = 0`) and valid `solve/brute` ratio at least `0.9975`.
- **Gate (d)**: `tools/timing_audit.py` passes with max internal time `<= 4400 ms`.
- **Gate (e)**: `TEST_FEAS` (`1e6`) and `TEST_DELTAS` (`1e6`) show `0` mismatches.
- **Gate (f)**: Clean compile with `g++ -O2 -std=c++17 -Wall -Wextra` and sanitizer verification.
- **Gate (g)**: Archive previous best to `src/best_<score>.cpp` and commit to git.
