# AGENTS.md

Rules for working in `icpc-routing/`:

1. **Read `BRAIN.md` first** before planning, editing, or running experiments.
2. **Update `BRAIN.md` and `results/log.csv` after every change** (status, decisions, experiments, and benchmark rows).
3. **Never claim an improvement without running `tools/bench.sh`** on the full benchmark suite.
4. **Verify every fast delta formula** against full $O(N^2)$ / $O(N)$ recomputation on random small cases before using it in the solver.
5. **Never delete the best known `solve.cpp`**: before replacing or heavily refactoring a better solver, copy it to `src/best_<score>.cpp`.
6. **Keep `src/solve.cpp` single-file**: C++17, standard library only, stdin/stdout only, no file I/O, within 5 s and 256 MB.
