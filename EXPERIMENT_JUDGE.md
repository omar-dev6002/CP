# Codeforces Custom Invocation Judge Experiment (`EXPERIMENT_JUDGE.md`)

**Goal:** Determine whether Codeforces measures **CPU time** or **wall-clock time**, and how many SA iterations (`it`) and iterations/sec (`ips`) the solver achieves on the actual judge hardware.

---

## 1. File to Upload for Probing

- **Upload:** `icpc-routing/src/exp_p7_probe.cpp` (**never** submit this file for contest scoring — it prints a diagnostic header before the permutation).
- **Language:** `GNU G++17` (or `GNU G++20`).
- **Why this fits Custom Invocation limits:** Inputs are single lines (`<= 25` bytes vs `256 KB` cap), and the probe line `P w=... c=... it=... ips=... r=...` is printed **first** in ~`55` bytes (well inside Custom Invocation's `255`-byte output preview).

---

## 2. Inputs to Paste & Run Schedule

Run **5 times per input**, spaced **2–5 minutes apart** (to sample varying judge load):

1. `GEN 500 1 loose`
2. `GEN 500 2 tight`
3. `GEN 150 3 dense-dag`

Expected output line 1 format:
```text
P w=<wall_ms> c=<cpu_ms> it=<sa_iters> ips=<iters_per_wall_sec> r=<end_reason>
```

---

## 3. Sample 1 Verification (Probe vs Clean Submission)

Paste the full contents of `icpc-routing/data/sample1.in`:

```text
4 10 150
20.0 4 1 2
18.0 2 3 1
25.0 6 2 1
15.0 1 1 1
0 3 15 2
8 0 7 1
4 5 0 12
1 1 1 0
0 0.08 0.04 0.10
0.03 0 0.06 0.09
0.07 0.05 0 0.02
0.10 0.10 0.10 0
2
1 3
3 4
1 3
1 2
2 3
4 4
```

1. **With `src/exp_p7_probe.cpp`**: verify line 1 prints `P w=4150 c=... it=... ips=... r=POLISH_4150` and line 2 begins `2 1 3 4` (`14.071486` points).
2. **With `src/submit.cpp`**: switch the Custom Invocation code to `icpc-routing/src/submit.cpp` and run `sample1.in` (and once on normal submit). Verify output is **only** `2 1 3 4` (no `P` line, empty stderr), and record the Codeforces reported time.

---

## 4. Results Table (Fill In)

| Run | Input | `w` (ms) | `c` (ms) | `it` | `ips` | `r` | Codeforces Time (ms) |
|---:|---|---:|---:|---:|---:|---|---:|
| 1 | `GEN 500 1 loose` | | | | | | |
| 2 | `GEN 500 1 loose` | | | | | | |
| 3 | `GEN 500 1 loose` | | | | | | |
| 4 | `GEN 500 1 loose` | | | | | | |
| 5 | `GEN 500 1 loose` | | | | | | |
| 1 | `GEN 500 2 tight` | | | | | | |
| 2 | `GEN 500 2 tight` | | | | | | |
| 3 | `GEN 500 2 tight` | | | | | | |
| 4 | `GEN 500 2 tight` | | | | | | |
| 5 | `GEN 500 2 tight` | | | | | | |
| 1 | `GEN 150 3 dense-dag` | | | | | | |
| 2 | `GEN 150 3 dense-dag` | | | | | | |
| 3 | `GEN 150 3 dense-dag` | | | | | | |
| 4 | `GEN 150 3 dense-dag` | | | | | | |
| 5 | `GEN 150 3 dense-dag` | | | | | | |
| 1 | `sample1.in` (probe) | | | | | | |
| 1 | `sample1.in` (`submit.cpp`) | — | — | — | — | — | |

---

## 5. How to Read the Result

- If **Codeforces Time $\approx c$** (`1400–2700 ms`) while **`w` $\approx 4150\text{ ms}$**: the judge bills **process CPU time** while our wall-clock `Deadline` exits at `4150 ms` under host contention. Switching to `exp_p7_cpu.cpp` (with `WALL_SAFETY_MS` tuned safely below the judge real-time limit) lets us use more CPU budget under load.
- If **Codeforces Time $\approx w$** or `c` is already `~4150 ms`: keep `src/submit.cpp` (`wall <= 4150 ms`).
- Check **`ips`**: compare judge `ips` on `GEN 500 1 loose` against our local `~7.0M iters/sec` baseline.
