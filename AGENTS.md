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
- **Gate (a)**: `tools/bench_run.py` / `tools/bench.sh` at `TIME_SCALE=1.0` on `data/train/`, `data/val/`, `data/`, `data/train500/`, and `data/val500/` achieves 100% valid and 0 TLE.
- **Gate (b)**: Promotion uses `data/val500` (`72` `N=500` instances) and `data/train500` (`72` `N=500` instances) in paired interleaved runs (`2` seeds `1, 2`, `TIME_SCALE=1.0` and `0.5`, max `4` workers). Promote if:
  1. `data/val500` at `TIME_SCALE=1.0` improves by `>= +0.10` (report the standard error);
  2. `data/val500` and `data/train500` at `TIME_SCALE=0.5` do not get worse than `-0.02` (both `>= -0.02`);
  3. `data/train500` at `TIME_SCALE=1.0` does not get worse than `-0.05` (`>= -0.05`);
  4. The pooled `tightB` result over all `tightB` instances (including `data/val`, `data/train`, `data/tightB100_pool`, `data/val500`, and `data/train500`, `93` total) is not worse than `-0.05` (`>= -0.05` at both `1.0` and `0.5`), with no subgroup of `>= 20` instances dropping by more than `0.3` points; and
  5. All other gates pass (valid counts on the old suites, oracle suites `240/240`, planted suite `243/243`, `stress.sh`, `TEST_DELTAS`, `TEST_FEAS`, `timing_audit` max `<= 4400 ms`).
  *(Exception: a pure validity/oracle bug fix requires `100%` validity on all oracle/regression suites, no family drop `> 0.3`, and val500 average within noise of the previous best.)*
- **Gate (c)**: `tools/stress.sh 500 12345` shows `0` invalid (`(a) = 0`) and valid `solve/brute` ratio at least `0.9975`.
- **Gate (d)**: `tools/timing_audit.py` passes with max internal time `<= 4400 ms`.
- **Gate (e)**: `TEST_FEAS` (`1e6`) and `TEST_DELTAS` (`1e6`) show `0` mismatches.
- **Gate (f)**: Clean compile with `g++ -O2 -std=c++17 -Wall -Wextra` and `-std=c++20 -Wall -Wextra`, clean `submit.cpp` check (0 matches for `DEBUG|TEST_|MINCOST|PROFILE|getenv|TIME_SCALE|stderr|cerr|argv`), and sanitizer / `_GLIBCXX_DEBUG` verification.
- **Gate (g)**: Before replacing `src/solve.cpp` / `src/submit.cpp`, archive previous best to `src/best_<score>.cpp` and `src/submit_prev.cpp`, regenerate clean `src/submit.cpp`, and commit to git.
