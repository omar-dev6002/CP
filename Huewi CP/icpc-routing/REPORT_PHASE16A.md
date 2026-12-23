# Phase 16A Report — Move Rejection Funnel & Feasibility-Aware Sampling

- **Baseline**: `src/solve.cpp` (Phase 15 `exp_p15_final.cpp`, `submit.cpp` `58,955` bytes)
- **Candidate**: `src/exp_p16_feasamp.cpp` (no `#pragma`, no `__int128`, deadlines unchanged)
- **Verdict**: **NOT PROMOTED** (`src/solve.cpp` and `src/submit.cpp` remain **unchanged**).
  - Fails `AGENTS.md` Gate (b) on `val500 @ 1.0` (`-0.019577 < +0.10`), `train500 @ 0.5` (`-0.036685 < -0.02`), and `pooled_tightb @ 0.5` (`-0.097707 < -0.05`).

---

## 1. Step 1 — Baseline `solve.cpp` Rejection Funnel (`6` `val500` `s6` instances, `TIME_SCALE=1.0`)
Measured via `src/exp_p16_prof.cpp` (`samp + pref + met + feas + acc == prop` verified on every row).
`mean_pts = 40.249173`, `mean_ips = 21,377,041`.

### Aggregate Across All 6 Instances
| Move | `Prop` | `Samp%` | `(a) Pref%` | `(b) Met%` | `(c) Feas%` | `[Win/DAG%]` | `(d) Acc%` | `NB` |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `blk` | `291,366,036` | `0.00%` | `29.37%` | `68.12%` | `0.63%` | `[0.20/0.42]` | `1.885%` | `2,836` |
| `swp2` | `26,484,150` | `0.00%` | `30.32%` | `68.00%` | `0.35%` | `[0.00/0.35]` | `1.329%` | `151` |
| `cand` | `132,464,311` | `5.09%` | `52.62%` | `39.20%` | `1.52%` | `[0.64/0.88]` | `1.568%` | `2,199` |
| `chain` | `52,995,525` | `7.58%` | `64.52%` | `25.49%` | `1.87%` | `[1.04/0.83]` | `0.536%` | `359` |
| `nab` | `26,497,594` | `8.96%` | `70.21%` | `19.68%` | `0.79%` | `[0.21/0.58]` | `0.358%` | `75` |

### Per-Instance Highlights (`(a) Pref%` / `(d) Acc%` / `NB`)
- `loose_n500_s6` (`pts=62.434896`, `ips=21,319,677`): `blk 8.94%/2.258%/515`, `swp2 9.24%/1.571%/35`, `cand 52.94%/1.866%/409`, `chain 69.19%/0.743%/97`, `nab 76.74%/0.504%/11`
- `tight_n500_s6` (`pts=35.384143`, `ips=18,319,252`): `blk 11.98%/2.171%/655`, `swp2 12.06%/1.590%/32`, `cand 47.43%/1.791%/511`, `chain 65.89%/0.678%/65`, `nab 74.97%/0.505%/19`
- `wide-intervals_n500_s6` (`pts=49.939936`, `ips=18,980,208`): `blk 1.60%/2.104%/549`, `swp2 1.53%/1.405%/25`, `cand 18.02%/2.530%/594`, `chain 29.11%/1.076%/124`, `nab 40.52%/0.594%/21`
- `dense-dag_n500_s6` (`pts=38.876469`, `ips=22,051,938`): `blk 9.68%/1.644%/494`, `swp2 10.89%/0.987%/21`, `cand 49.31%/1.256%/304`, `chain 58.73%/0.406%/40`, `nab 65.70%/0.212%/14`
- `tightB101_n500_s6` (`pts=29.357234`, `ips=18,836,709`): `blk 23.55%/3.081%/440`, `swp2 24.37%/2.447%/20`, `cand 47.31%/1.400%/247`, `chain 68.36%/0.472%/29`, `nab 76.16%/0.393%/6`
- `narrow-intervals_n500_s6` (`pts=25.502362`, `ips=28,754,463`): `blk 92.58%/0.688%/183`, `swp2 95.11%/0.465%/18`, `cand 84.38%/0.924%/134`, `chain 85.33%/0.079%/4`, `nab 81.37%/0.092%/4`

---

## 2. Step 2 & Step 3 — `exp_p16_feasamp.cpp` Verification & New Funnel
Changes (same `55/5/25/10/5` move weights; `swp2` and `nab` unchanged; profiling counters gated behind `#ifdef P16_FUNNEL`):
- `sample_cand_move`: compute `max_r = slackR[iu]`, `max_l = slackL[iu]`, filter `top_succ[u]` / `top_pred[u]` to targets within the allowed shift range, pick uniformly (skip if empty).
- `sample_chain_move`: compute `max_r = min slackR[a0..a1]`, `max_l = min slackL[a0..a1]`, filter `top_succ[tail]` / `top_pred[head]` to targets within the allowed shift range, pick uniformly (skip if empty).
- `sample_block_move_feas`: pick `lenA` and `a` first, compute `max_r = min slackR[a..b]`, and limit `lenB` to `min(max_r, usual_capB)` (skip if `max_r <= 0`).

### Fuzz Verification (`1e6` moves each; `0` warnings C++17 & C++20)
- `TEST_DELTAS` (initial bug in `sample_cand_move` `use_pred` flipped `iv < iu` caught immediately at `32,834` mismatches, fixed in `f4228a3`):
  - `tight_n500_s6.in`: `369,002` applied, **`0` mismatches**
  - `wide-intervals_n500_s6.in`: `377,597` applied, **`0` mismatches**
  - `narrow-intervals_n500_s6.in`: `71,422` applied, **`0` mismatches**
- `TEST_FEAS`:
  - `tightB101_n500_s6.in`: `523,270` applied, **`0` mismatches**
  - `dense-dag_n500_s6.in`: `286,316` applied, **`0` mismatches**
  - `narrow-intervals_n500_s6.in`: `83,850` applied, **`0` mismatches**

### New Funnel Aggregate (`-DP16_FUNNEL`, same `6` `val500` `s6` instances, `TIME_SCALE=1.0`)
`mean_pts = 40.187507` (vs `40.249173`), `mean_ips = 9,831,282` (**`-54.0%`** vs `21,377,041`).

| Move | `Prop` | `Samp%` | `(a) Pref%` | `(b) Met%` | `(c) Feas%` | `[Win/DAG%]` | `(d) Acc%` | `NB` |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| `blk` | `133,645,329` | `19.64%` | `8.57%` | `68.96%` | `0.64%` | `[0.10/0.54]` | `2.195%` | `1,958` |
| `swp2` | `12,140,663` | `0.00%` | `33.07%` | `65.30%` | `0.33%` | `[0.00/0.33]` | `1.300%` | `96` |
| `cand` | `60,748,972` | `2.44%` | `8.73%` | `81.96%` | `2.97%` | `[1.37/1.60]` | `3.901%` | `2,405` |
| `chain` | `24,300,643` | `24.72%` | `9.50%` | `59.87%` | `3.77%` | `[1.46/2.30]` | `2.148%` | `734` |
| `nab` | `12,143,721` | `9.20%` | `70.69%` | `18.93%` | `0.83%` | `[0.22/0.60]` | `0.363%` | `51` |

**Per-instance `ips` (`exp_p16_feasamp` vs `solve.cpp`)**:
- `loose`: `8.64M` (`pts=62.183622`) | `tight`: `8.93M` (`35.416855`) | `wide-intervals`: `8.52M` (`49.966297`)
- `dense-dag`: `9.14M` (`38.839589`) | `tightB101`: `9.20M` (`29.214779`) | `narrow-intervals`: `14.56M` (`25.503899`)

*(Feasible/accepted rate jumped `2.49x` on `cand` and `4.01x` on `chain`, doubling `chain` `NB` from `359 -> 734`, but scanning all `<= 24` candidates per call + sending `2x–3x` more `cand`/`chain` into `delta_cost`/`delta_ge`/`eval_sa_delta` dropped raw IPS by `-54%` and halved `blk`/`swp2`/`nab` proposals.)*

---

## 3. Step 4 — Paired Interleaved Gate (b) Benchmarks (`exp_p16_feasamp` vs `src/solve.cpp`, 2 seeds, 4 workers)

### Overall Summary
| Split | `TS` | Valid (Cand/Base) | `BaseMean` | `CandMean` | `Diff ± SE` | `REAL_LIKE` | `IPS%` | Gate |
|---|---|---:|---:|---:|---:|---:|---:|---|
| `val500` | `1.0` | `144/144` (`144/144`) | `37.834114` | `37.814537` | `-0.019577 ± 0.018423` | `-0.047621` | `-52.4%` | **FAIL** (`< +0.10`) |
| `val500` | `0.5` | `144/144` (`144/144`) | `37.659694` | `37.650320` | `-0.009374 ± 0.019635` | `-0.025838` | `-51.1%` | PASS (`>= -0.02`) |
| `train500` | `1.0` | `144/144` (`144/144`) | `37.839078` | `37.815608` | `-0.023470 ± 0.016108` | `-0.058561` | `-52.5%` | PASS (`>= -0.05`) |
| `train500` | `0.5` | `144/144` (`144/144`) | `37.668953` | `37.632269` | `-0.036685 ± 0.017202` | `-0.027917` | `-52.2%` | **FAIL** (`< -0.02`) |
| `tightb_old` | `1.0` | `114/114` (`114/114`) | — | — | `-0.037163 ± 0.020841` | — | — | — |
| `tightb_old` | `0.5` | `114/114` (`114/114`) | — | — | `-0.125710 ± 0.046533` | — | — | — |

### Per-Family Diffs (`TIME_SCALE=1.0` / `0.5`)
| Family | `val500` `1.0` | `val500` `0.5` | `train500` `1.0` | `train500` `0.5` |
|---|---:|---:|---:|---:|
| `cost-heavy` | `+0.032154` | `+0.012162` | `+0.016946` | `+0.117179` |
| `dense-dag` | `-0.076754` | `+0.090878` | `-0.081849` | `-0.024075` |
| `gain-heavy` | `+0.022428` | `-0.014781` | `-0.008479` | `-0.010065` |
| `loose` | `+0.075548` | `-0.020608` | `+0.205242` | `-0.147534` |
| `maxvals` | `+0.118552` | `+0.144581` | `+0.033167` | `-0.048648` |
| `narrow-intervals` | `+0.001001` | `+0.010260` | `-0.005679` | `-0.000863` |
| `risk-heavy` | `-0.000437` | `-0.003921` | `+0.006993` | `+0.007219` |
| `tight` | `-0.062706` | `+0.043673` | `-0.078510` | `-0.055360` |
| `tightB100` | `-0.108183` | `-0.151284` | `-0.093040` | `-0.103177` |
| `tightB101` | `-0.049448` | `-0.101432` | `-0.147536` | `-0.067384` |
| `tightB105` | `+0.056021` | `+0.036692` | `-0.034492` | `+0.066379` |
| `wide-intervals` | `-0.243099` | `-0.158711` | `-0.094407` | `-0.173883` |

### Pooled `tightB` (`93` instances total)
- **`ts=1.0`**: `tightB100_all(51) = -0.052678 ± 0.024422`, `tightB101_all(21) = -0.078737 ± 0.020255`, `tightB105_all(21) = -0.001825 ± 0.019211`, `new_500_tightB(36) = -0.062780 ± 0.020177`, `old_57_tightB(57) = -0.037163 ± 0.020841`, **`ALL_tightB_pooled(93) = -0.047079 ± 0.014956`**
- **`ts=0.5`**: `tightB100_all(51) = -0.158502 ± 0.051695`, `tightB101_all(21) = -0.066359 ± 0.020703`, `tightB105_all(21) = +0.018590 ± 0.022895`, `new_500_tightB(36) = -0.053368 ± 0.023245`, `old_57_tightB(57) = -0.125710 ± 0.046533`, **`ALL_tightB_pooled(93) = -0.097707 ± 0.030015`** — **FAIL (`< -0.05`)**

### Move Stats (`val500 ts=1.0`, `Base` vs `Cand`)
- `blk`: `acc 100.37M -> 49.52M` (`2.17% -> 2.26%`), `newbest 73,015 -> 47,777`
- `swp2`: `acc 6.52M -> 2.77M` (`1.55% -> 1.39%`), `newbest 3,851 -> 2,557`
- `cand`: `acc 35.23M -> 36.63M` (`1.68% -> 3.68%`), `newbest 50,320 -> 58,650` (**`+16.6%`**)
- `chain`: `acc 5.22M -> 10.18M` (`0.62% -> 2.56%`), `newbest 9,201 -> 20,453` (**`+122.3%`**)
- `nab`: `acc 1.83M -> 0.81M` (`0.44% -> 0.40%`), `newbest 2,046 -> 1,249`

---

## 4. `submit.cpp` Status & Takeaway for Next Phase
- **`src/submit.cpp` did NOT change** (still Phase 15 `exp_p15_final.cpp`, `58,955` bytes, `0` forbidden tokens).
- **Key insight**: Feasibility-aware filtering multiplied `chain` productivity (`+122%` newbests at half IPS!) and `cand` (`+17%`), proving that the slack filter was starving `chain` and `cand`. A full `24`-element candidate scan on every `cand` (`25%`) + `chain` (`10%`) call was too expensive (`-52.4%` raw IPS), starving `blk` (`-35%` newbests). Next logical probe: apply feasibility-aware target selection **only to `chain`** (`10%` of moves) and/or sample a bounded `2–4` partners instead of scanning all `24`.
