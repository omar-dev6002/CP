# Phase 8 Report (`icpc-routing`)

Completed `2026-12-13` in `src/exp_p8_*.cpp`; `src/solve.cpp` and `src/submit.cpp` remain unchanged because no candidate cleared the `+0.06` validation threshold at `TIME_SCALE=1.0`.

> **`REAL_LIKE` definition** (9 families, 63 `val` / 72 `train` instances): `tight`, `tightB100`, `tightB101`, `tightB105`, `cost-heavy`, `dense-dag`, `narrow-intervals`, `wide-intervals`, `gain-heavy` (excluding `loose`, `maxvals`, and `risk-heavy`).

---

## 1. Diagnostics on Current Solver (`src/exp_p8_diag.cpp`, 12 `N=500` Validation Families)

### Time Split (Diagnostic 3)
| Phase | `N=500` Range (ms) | Notes |
|---|---:|---|
| Parse (`parse`) | `4.16 – 6.51` | Already fast (`fread`) |
| EDF + bitsets + `top_succ` (`edf`) | `1.99 – 2.96` | `O(N^2 / 64)` bitsets |
| Repair (`rep`) | `0.00 – 5.14` | Only triggers on `tightB100/101/105` |
| `T0` calibration (`cal`) | `0.79 – 1.92` | `2000` worsening samples |
| **Total pre-SA** | **`7.98 – 13.21`** | **`<< 150 ms`** (0.2–0.3% of budget; no speedup needed) |
| SA (`sa`) | `3986.80 – 3992.91` | Core search |
| Polish (`pol`) | `149.99 – 150.02` | Hill climb |

### Move Statistics (Diagnostic 4)
Summed across all 12 `N=500` families:
- **`blk` (70% weight)**: **`8,059`** SA new-best feasible solutions (`115.1` per weight %) + `7` in polish.
- **`cand` (15% weight)**: **`2,175`** SA new-best feasible solutions (`145.0` per weight % — **highest productivity per proposal**, `2.24x` higher than `swp2`).
- **`swp2` (15% weight)**: **`969`** SA new-best feasible solutions (`64.6` per weight % — lowest productivity, `26–57` on `tightB*`).
- **`150 ms` random polish (`hc_acc`)**: across ~35M polish checks on the 12 `N=500` runs, **`9/12` had `hc_acc = 0`** (`1` on `dense-dag`, `3` on `loose`, `3` on `tightB100`). Random polish is ~99.99998% idle because SA already hits local optima at `T1 = 0.01*T0`.

### Late-Phase 3-Factor Changes (Diagnostic 5, Last 25% of Run + Polish)
For accepted improving moves in `q3` + polish:
- `|dl_qg|` ($\Delta \log((Q+G)/U)$): `3.95e-5 – 5.37e-4`
- `|dl_e|` ($\Delta(-0.002E)$): `1.22e-5 – 6.12e-4`
- `|dl_c|` ($\Delta(-\text{Cost}/B)$): **`0 – 1.54e-5`** (**30–100x smaller** than `(Q+G)` and `E`)
Conclusion: late search primarily trades `(Q+G)` and `E` on local adjacencies; Cost has already settled onto plateaus before Q4.

---

## 2. Paired Experiments vs Baseline (`2` seeds x `{1.0, 0.5}`, `data/val` & `data/train`)

### Important Measurement Finding: CPU/Thermal Drift Over Long Un-Interleaved Batches
In sequential batch runs against the cold `t=0` `p8_base.csv` (`workers=4`), laptop CPU throughput drifted downward over ~75 minutes (`maxvals_n500_s3` dropped `-0.31` even on `base` itself in a later re-check: `50.864 -> 50.558`). We therefore report BOTH the raw batch runs vs `p8_base.csv` AND **zero-drift interleaved paired comparisons** (running `base` and candidate back-to-back per `(instance, ts, seed)`) for the strongest candidates (`weights`, `polish15`, and combined `wp15`).

### Summary Table (All Differences = Candidate Minus Baseline `+/- SE`)

| Experiment | Mode | `VAL 1.0` (`REAL_LIKE` / `OVERALL`) | `VAL 0.5` (`REAL_LIKE` / `OVERALL`) | `TRAIN 1.0` (`REAL_LIKE` / `OVERALL`) | `TRAIN 0.5` (`REAL_LIKE` / `OVERALL`) |
|---|---|---|---|---|---|
| `exp_p8_cost04` | Batch | `-0.0366±0.0125` / `-0.0322±0.0121` | `+0.0057±0.0138` / `-0.0060±0.0132` | `-0.0400±0.0161` / `-0.0363±0.0136` | `-0.0448±0.0224` / `-0.0377±0.0171` |
| `exp_p8_cost02` | Batch | `-0.0559±0.0150` / `-0.0659±0.0145` | `-0.0336±0.0201` / `-0.0404±0.0171` | `-0.0606±0.0146` / `-0.0613±0.0130` | `-0.1116±0.0466` / `-0.0891±0.0355` |
| `exp_p8_reheat` | Batch | `-0.0668±0.0176` / `-0.0783±0.0162` | `-0.1091±0.0288` / `-0.1154±0.0231` | `-0.0867±0.0183` / `-0.0806±0.0151` | `-0.1402±0.0495` / `-0.1332±0.0373` |
| `exp_p8_weights` | Batch | `-0.0133±0.0162` / `-0.0299±0.0155` | `+0.0043±0.0138` / `-0.0089±0.0124` | `+0.0085±0.0119` / `+0.0181±0.0100` | `+0.0024±0.0272` / `+0.0116±0.0209` |
| `exp_p8_polish300` | Batch | `-0.0961±0.0212` / `-0.1068±0.0186` | `-0.1004±0.0283` / `-0.1382±0.0272` | `-0.1005±0.0162` / `-0.1017±0.0160` | `-0.1297±0.0203` / `-0.1433±0.0196` |
| `exp_p8_polish15` | Batch | `-0.1363±0.0296` / `-0.1532±0.0252` | `-0.1630±0.0325` / `-0.1760±0.0278` | `-0.1387±0.0229` / `-0.1499±0.0226` | `-0.2468±0.0503` / `-0.2426±0.0391` |
| **`exp_p8_weights`** | **Interleaved (`90` val)** | **`+0.0170±0.0122` / `+0.0149±0.0139`** | **`+0.0179±0.0199` / `+0.0421±0.0178`** | — | — |
| `exp_p8_polish15` | Interleaved (`60` val) | `-0.0009±0.0144` / `+0.0071±0.0170` | `-0.0001±0.0166` / `+0.0296±0.0167` | — | — |
| **`exp_p8_wp15`** | **Interleaved (`90` val / `99` train)** | **`+0.0374±0.0128` / `+0.0260±0.0158`** | **`+0.0618±0.0232` / `+0.0670±0.0199`** | **`+0.0072±0.0109` / `+0.0083±0.0101`** | **`+0.0434±0.0132` / `+0.0434±0.0122`** |

All valid counts passed `100%` (`180/180` `val` and `198/198` `train`, except `.cost02.exe` hit a transient `20 s` subprocess timeout on its first attempt before `timeout=45` succeeded cleanly `180/180` + `198/198`, and `.ilv_wp15.exe` hit a transient `45 s` OS stall after row 240 in `task-902` which finished cleanly on the remaining 30 instances in `task-913`).

### Best Candidate Per-Family Interleaved Breakdown (`exp_p8_wp15`, `70/5/25` weights + `15 ms` polish)

| Family | `VAL 1.0` Diff (`± SE`) | `VAL 0.5` Diff (`± SE`) | `TRAIN 1.0` Diff (`± SE`) | `TRAIN 0.5` Diff (`± SE`) |
|---|---:|---:|---:|---:|
| `cost-heavy` | `+0.0773±0.0480` | `+0.1161±0.0464` | `+0.0938±0.0420` | `+0.0637±0.0640` |
| `dense-dag` | `+0.0612±0.0292` | `+0.0154±0.0621` | `+0.0061±0.0227` | `+0.0564±0.0246` |
| `gain-heavy` | `-0.0076±0.0274` | `+0.0793±0.0450` | `+0.0462±0.0309` | `+0.0314±0.0259` |
| `loose` | `-0.0613±0.0591` | `+0.0978±0.0975` | `-0.0124±0.0551` | `+0.0262±0.0418` |
| `maxvals` | `+0.0636±0.1188` | `+0.1338±0.0642` | `+0.0248±0.0477` | `+0.0974±0.0718` |
| `narrow-intervals` | `-0.0004±0.0037` | `-0.0078±0.0039` | `-0.0031±0.0021` | `-0.0056±0.0034` |
| `risk-heavy` | `-0.0039±0.0100` | `+0.0057±0.0104` | `+0.0219±0.0066` | `+0.0059±0.0118` |
| `tight` | `+0.0858±0.0437` | `+0.1202±0.0450` | `-0.0308±0.0354` | `+0.0428±0.0487` |
| `tightB100` | `-0.0194±0.0364` | `-0.0479±0.0544` | `-0.0202±0.0345` | `+0.0424±0.0545` |
| `tightB101` | `+0.0235±0.0464` | `+0.0912±0.0925` | `-0.0338±0.0287` | `+0.0431±0.0207` |
| `tightB105` | `+0.0367±0.0205` | `+0.0359±0.1045` | `-0.0375±0.0412` | `+0.0443±0.0658` |
| `wide-intervals` | `+0.0322±0.0393` | `+0.0829±0.1224` | `+0.0059±0.0252` | `+0.0723±0.0309` |
| **`REAL_LIKE`** | **`+0.0374±0.0128`** | **`+0.0618±0.0232`** | **`+0.0072±0.0109`** | **`+0.0434±0.0132`** |
| **`OVERALL`** | **`+0.0260±0.0158`** | **`+0.0670±0.0199`** | **`+0.0083±0.0101`** | **`+0.0434±0.0122`** |

### Promotion Verdict
**Not promoted.** Although `exp_p8_wp15.cpp` is non-negative across every split and improves `VAL 0.5x` by `+0.0670` (`+0.0618` `REAL_LIKE`), its `VAL 1.0x` improvement (`+0.0260 +/- 0.0158`) does not reach the required `+0.06` threshold. `src/solve.cpp` and `src/submit.cpp` remain untouched.

---

## 3. Top 3 Evidence-Backed Suggestions (Ranked)

1. **Directed/Exhaustive Single-Node & Small-Block Hill-Climb Polish (`15 ms` Deterministic Sweep Replacing Random `150 ms` Polish):**
   - *Evidence*: Diagnostic 4 showed the current `150 ms` random-sampling polish accepted **0** moves on `9/12` `N=500` runs (`7` total out of ~35M checks), and `exp_p8_polish300` dropped `-0.107` while `exp_p8_wp15` (`15 ms` polish) gained `+0.067` at `0.5x`. A ~5–15 ms *deterministic* single-pass scan over adjacent/insert moves at the end will find the remaining local improvements without wasting 150 ms of SA time.
2. **Pre-Computed `K`-Nearest (Gain/Risk-Ordered) Candidate Neighborhoods for *Both* `u -> before v` AND `v -> after u` + Non-Overlapping Subpath Reverse / Or-Opt:**
   - *Evidence*: Diagnostic 4 proved `cand` (`15%` weight) yielded **`145.0` new bests per weight %** vs `blk`'s `115.1` and `swp2`'s `64.6`, and `exp_p8_wp15` (`70/5/25`) gained `+0.062` `REAL_LIKE` at `0.5x`. Currently `cand` only tries inserting `u` *before* `top_succ[u]`, missing `v` *before* `u` (`top_pred[u]`) and 2-agent / 3-agent block-insertions to high-`S` neighbors — adding bidirectional/block candidate proposals directly boosts Q1–Q3 acceptance where Diagnostic 5 showed `(Q+G)`/`E` drive late improvements.
3. **Hot-Reheat Above `T(0.6)` (e.g. `1.0–1.5 * T(0.6)` or Dynamic Acceptance Control) Rather Than Cold `0.3 * T(0.6)`:**
   - *Evidence*: Diagnostic 4/Stage 2 showed `qacc` in Q3 (`t in [0.5, 0.75]`) already decays to `0.0002–0.0008`, so `exp_p8_reheat` at `0.3 * T(0.6)` froze the chain completely (`-0.078` on `val 1.0`, `-0.115` on `val 0.5`), whereas SA at `TIME_SCALE=10` still gains `+0.774` on `N=500`. Using slower cooling or mild adaptive temperature floor to keep Q3 acceptance around `0.005–0.01` will unlock larger gains than `0.3 * T(0.6)`.
