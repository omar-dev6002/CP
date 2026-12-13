# Timing Mystery Report (`REPORT_TIMING.md`)

## Conclusion
The `1.4–2.7 s` runtimes reported by Codeforces on `src/best_40.703823.cpp` are caused by **(a) judge measurement (CPU time vs wall clock)** — NOT an early exit in our solver.

`Deadline` uses `std::chrono::steady_clock` (wall clock). When the Codeforces judge machine runs concurrent workloads or throttles CPU shares, `steady_clock` reaches `4150 ms` wall time while the process only receives `1.4–2.7 s` of OS-scheduled CPU time, which is what the judge reports as execution time.

---

## 1. Every Early-Exit Condition in `src/best_40.703823.cpp`

1. **Empty input / EOF** (`main`, line 832): returns `0` immediately if reading `N, L0, B` fails.
2. **Invalid DAG / infeasible EDF** (`main`, lines 906 & 993): returns `1` if `topo.size() != n` (cycle) or no agent is ready at step `k`.
3. **Budget repair** (`repair_cost_descent`, lines 762–822; `run_restarts`, lines 1062–1088): skipped/exits as soon as `Cost <= B`, or past `REPAIR_SOFT_MS = 1500 ms` / `REPAIR_HARD_MS = 3500 ms` / `safety_ms = 4350 ms`. Never skips SA afterward.
4. **`N < 2`** (`main`, lines 1199 & 1305): skips both SA and polish loops immediately when `N <= 1`.
5. **SA loop** (`main`, lines 1199–1296): no stagnation exit and no exit when feasible moves are scarce — exits **only** when `dl.elapsed_ms() >= sa_deadline_ms` (`4000 ms`) or `> dl.safety_ms` (`4350 ms`), checked every 256 iterations.
6. **Hill-climbing polish loop** (`main`, lines 1305–1355): skipped **only** if `st.cost > inst.b_lim` (repair failed and SA never found a budget-feasible order), `n < 2`, or already past `search_ms` (`4150 ms`) / `safety_ms` (`4350 ms`). When `st.cost > B`, exit occurs at `4000 ms` (`OVER_BUDGET_SKIP_POLISH`), not `1.4–2.7 s`.

---

## 2. Full `data/val` + `data/train` Audit (`src/exp_p6_timing.cpp -DDEBUG`, `N=189` instances)

- **Instances with internal wall time `< 4100 ms`**: **`0 / 189`**
- **Wall time (`steady_clock`)**: `min = 4150.00 ms`, `max = 4150.06 ms`
- **Process CPU time (`GetProcessTimes`)**: `min = 4031.25 ms`, `max = 4187.50 ms` (with `4` workers on `12` logical threads)
- **Exit reason distribution**: `189 / 189` = `SEARCH_DEADLINE_4150`

---

## 3. Solo vs CPU-Contended Comparison (10 Instances)

Note: on Windows UCRT, `std::clock()` reports wall time (`clock_ms`), whereas `GetProcessTimes` (`os_cpu_ms`, analogous to Linux/judge CPU usage via `rusage`/`wait4`) measures actual scheduled CPU time.

| Instance | Solo `wall_ms` | Solo `os_cpu_ms` | Contended (24 CPU hogs) `wall_ms` | Contended `os_cpu_ms` | End Reason |
|---|---:|---:|---:|---:|---|
| `sample1.in` | 4150.01 | 4140.62 | 4228.44 | 1312.50 | `SEARCH_DEADLINE_4150` |
| `sample2.in` | 4150.01 | 4078.12 | 4212.68 | 937.50 | `SEARCH_DEADLINE_4150` |
| `loose_n30_s3.in` | 4150.01 | 4125.00 | 4213.37 | 875.00 | `SEARCH_DEADLINE_4150` |
| `tight_n150_s3.in` | 4150.01 | 4140.62 | 4171.10 | 953.12 | `SEARCH_DEADLINE_4150` |
| `tightB100_n150_s2.in` | 4150.01 | 4125.00 | 4193.70 | 796.88 | `SEARCH_DEADLINE_4150` |
| `cost-heavy_n500_s3.in` | 4150.02 | 4140.62 | 4150.03 | 2984.38 | `SEARCH_DEADLINE_4150` |
| `dense-dag_n500_s3.in` | 4150.03 | 4109.38 | 4150.04 | 953.12 | `SEARCH_DEADLINE_4150` |
| `gain-heavy_n500_s3.in` | 4150.02 | 4078.12 | 4202.22 | 921.88 | `SEARCH_DEADLINE_4150` |
| `maxvals_n500_s3.in` | 4150.02 | 4125.00 | 4152.89 | 796.88 | `SEARCH_DEADLINE_4150` |
| `wide-intervals_n500_s3.in` | 4150.02 | 4140.62 | 4175.21 | 1625.00 | `SEARCH_DEADLINE_4150` |

Under contention, `wall_ms` remains strictly pinned at `4150–4228 ms` while `os_cpu_ms` drops cleanly into the **`0.80–2.98 s`** range (matching Codeforces's `1.4–2.7 s` reported times). Keeping `Deadline` anchored to wall clock (`steady_clock`) remains desirable so the solver cannot trigger judge real-time / idleness timeouts under load.
