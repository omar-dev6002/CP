# Phase 7 Report (`icpc-routing`)

Completed `2026-12-13` without modifying `src/solve.cpp` or `src/submit.cpp`.

---

## A. Judge Probe (`src/exp_p7_probe.cpp`)

Built from `src/submit.cpp` with:
- Cross-platform process CPU timer (`GetProcessTimes` on `_WIN32`, `clock_gettime(CLOCK_PROCESS_CPUTIME_ID)` elsewhere).
- Single-line `P w=<wall_ms> c=<cpu_ms> it=<sa_iters> ips=<iters/wall_s> r=<end_reason>` probe line (`53–54` bytes) printed first before the permutation.
- Built-in `GEN <N> <seed> <family>` instance generator supporting `loose`, `tight`, `gain-heavy`, `cost-heavy`, `dense-dag`, and `narrow-intervals`.

Local verification (`g++ -O2 -std=c++17 -Wall -Wextra`, 0 warnings):

| Input | Probe Line | Bytes | Valid Perm | Extra Notes |
|---|---|---:|---|---|
| `GEN 500 1 loose` | `P w=4150 c=4109 it=29149952 ips=7024049 r=POLISH_4150` | 53 | `True` (`N=500`) | `stderr=0`, `Cost<=B` |
| `GEN 500 2 tight` | `P w=4150 c=4047 it=30529280 ips=7356418 r=POLISH_4150` | 53 | `True` (`N=500`) | `stderr=0`, `Cost<=B` |
| `GEN 150 3 dense-dag` | `P w=4150 c=4094 it=45628160 ips=10994691 r=POLISH_4150` | 54 | `True` (`N=150`) | `stderr=0`, `Cost<=B` |
| `GEN 30 4 gain-heavy` | `P w=4150 c=3984 it=54157568 ips=13049970 r=POLISH_4150` | 54 | `True` (`N=30`) | `stderr=0`, `Cost<=B` |
| `GEN 30 5 cost-heavy` | `P w=4150 c=4125 it=52670464 ips=12691664 r=POLISH_4150` | 54 | `True` (`N=30`) | `stderr=0`, `Cost<=B` |
| `GEN 30 6 narrow-intervals` | `P w=4150 c=4094 it=76425728 ips=18415788 r=POLISH_4150` | 54 | `True` (`N=30`) | `stderr=0`, `Cost<=B` |
| `data/sample1.in` | `P w=4150 c=4094 it=79459584 ips=19146844 r=POLISH_4150` | 54 | `True` (`N=4`) | `VALID 14.071486`, `Cost=113` |

---

## B. CPU-Based Deadline Variant (`src/exp_p7_cpu.cpp`)

Built from `src/submit.cpp` with `#define` limits (`CPU_SEARCH_MS=4100.0`, `WALL_SEARCH_MS=4600.0`, `WALL_SAFETY_MS=4800.0`, `CPU_REPAIR_SOFT_MS=1500.0`, `CPU_REPAIR_HARD_MS=3500.0`, `WALL_REPAIR_HARD_MS=4000.0`, `POLISH_MS=150.0`) and cooling progress `t_norm = max(cpu_ms / 4100, wall_ms / 4600)`.

### 1. Quiet Benchmarks & `timing_audit.py`
- **`bench.sh` on `data/val` (90 instances, quiet)**: **`90/90 VALID`**, `Avg = 40.750797` (vs `solve.cpp` `40.746853` paired mean: within noise).
- **`timing_audit.py`**: **`FAIL` (`max_internal = 4413.60 ms > 4400 ms`)** — `narrow-intervals_n500_s3.in` (`4/5`, `4413.60 ms`) and `risk-heavy_n500_s3.in` (`4/5`, `4401.05 ms`) slightly exceeded `4400 ms` because `150 ms` polish runs *after* `CPU_SEARCH_MS = 4100 ms` plus Windows `GetProcessTimes` `15.6 ms` tick granularity (`NOISY_MAX` wall/int was `4373.54 ms`).

### 2. Heavy Load Test (`4 parallel copies + 24 busy threads`, 12 instances)
- Initial (`4770 ms` safety): `12/12 VALID`, `max_int_wall = 4816.40 ms`, `max_py_wall = 5461.48 ms`, `max_cpu = 4125.00 ms`.
- Tightened (`4680 ms` safety cap): `12/12 VALID`, `max_int_wall = 4834.89 ms` (`11/12 <= 4793.40 ms`; 1 OS preemption of ~155 ms pushed `narrow-intervals_n500_s3` to `4834.89 ms`), `max_py_wall = 5644.99 ms`, `max_cpu = 3703.12 ms`.

### 3. Under-Load Paired Comparison (`exp_p7_cpu` vs `submit`, `4 copies + 24 busy threads`)

| Slice | Valid | `submit.cpp` Mean | `exp_p7_cpu.cpp` Mean | `Cpu - Sub` | SE | Max Wall (`Sub` / `Cpu`) |
|---|---:|---:|---:|---:|---:|---|
| `N=150` (10 val) | 10/10 | 41.490550 | 41.501839 | +0.011290 | 0.091438 | `4721.9` / `5073.4 ms` |
| `N=500` (10 val) | 10/10 | 37.636662 | 37.768400 | +0.131738 | 0.104080 | `4619.2` / `5169.6 ms` |
| **OVERALL (20)** | **20/20** | **39.563606** | **39.635119** | **+0.071514** | **0.068824** | **`4721.9` / `5169.6 ms`** |

---

## C. Codeforces Experiment Guide ([EXPERIMENT_JUDGE.md](EXPERIMENT_JUDGE.md))

Prepared upload instructions for `src/exp_p7_probe.cpp`, single-line `GEN` inputs (`GEN 500 1 loose`, `GEN 500 2 tight`, `GEN 150 3 dense-dag`), `sample1.in` probe vs `submit.cpp` check, and a 5-runs-per-input results template.

---

## D. Recommendation

**Keep `src/solve.cpp` and `src/submit.cpp` unchanged (`4150 ms` wall-clock cap)** until the user runs [EXPERIMENT_JUDGE.md](EXPERIMENT_JUDGE.md) on Codeforces Custom Invocation:
1. Even under severe 28-process contention, `exp_p7_cpu.cpp` gained only `+0.072 +/- 0.069` points while pushing internal wall time up to `4.83 s` and outer wall time to `5.17–5.64 s` (dangerously close to a 5 s real-time limit, and failing `timing_audit.py`'s `4400 ms` quiet threshold at `4413.60 ms`).
2. If Custom Invocation shows Codeforces reports `c ~ 1400–2700 ms` while `w = 4150 ms` AND tolerates `4.6–4.8 s` wall time cleanly, then a tuned `exp_p7_cpu` (with polish inside `CPU_SEARCH_MS = 4000–4050 ms` and `WALL_SAFETY_MS = 4600 ms`) can safely harvest the unused CPU budget without failing `4400 ms` quiet audits or risking real-time TLE.
