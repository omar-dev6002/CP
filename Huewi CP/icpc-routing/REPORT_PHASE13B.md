# Phase 13B Report (`icpc-routing`)

Completed `2026-12-14` in `src/exp_p13_chain*.cpp` (`tools/p13_eval.py`). Baseline for all experiments is `src/solve.cpp` (`best_40.880316.cpp`, promoted in Phase 12). **`src/exp_p13_chain.cpp` (`chain10`) passed every promotion gate and is promoted to `src/solve.cpp` (`src/best_40.919120.cpp`), with clean `src/submit.cpp` regenerated and `src/submit_prev.cpp` preserved.**

---

## 1. Audit of `sample_cand_move` and `swap_blocks` for Short Blocks (`len <= 6`) Across Long Spans

Audited `sample_cand_move`, `swap_blocks` (`apply_swap_blocks`), `delta_cost_swap_blocks`, `delta_ge_swap_blocks`, `can_swap_blocks_dag`, and `can_swap_blocks_window` in `src/solve.cpp` / `src/exp_p13_chain.cpp`:

1. **`swap_blocks(a, b, c)` relocation geometry**: `apply_swap_blocks(a, b, c, ...)` performs `std::rotate(p + a, p + (b + 1), p + (c + 1))`, exchanging `A = p[a..b]` (`lenA = b - a + 1`) and `B = p[b+1..c]` (`lenB = c - b`), and updates `pos`, `prefO`, `prefW`, `stL[0]`, `stR[0]`, `prefMask`, `zeroL`, `zeroR`, and the `5` sparse-table levels (`stL[1..4]`, `stR[1..4]`). Any short block `p[a0..a1]` of length `L in 2..6` moving either right before `v` (`iv = pos[v] > a1 + 1`) or left after `v` (`iv < a0 - 1`) maps cleanly to `swap_blocks` on either `(a0, a1, iv - 1)` (`lenA = L <= 6`, `lenB = iv - a1 - 1 <= N - L`) or `(iv + 1, a0 - 1, a1)` / `(iv, a0 - 1, a1)` (`lenA <= N - L`, `lenB = L <= 6`).
2. **`delta_cost_swap_blocks` and `delta_ge_swap_blocks` are strictly `O(1)`**:
   - `delta_cost_swap_blocks` computes `oB * wA - oA * wB` from `prefO`/`prefW` in `O(1)` `int64` arithmetic regardless of `lenA` or `lenB`.
   - `delta_ge_swap_blocks` updates only the `<= 3` boundary adjacencies at `a - 1 | a`, `b | b + 1`, and `c | c + 1` in `O(1)`.
3. **`can_swap_blocks_dag` works for `len <= 6` and `lenB` up to `N` in `O(1)`**:
   - Branches on `min(lenA, lenB)`: when `lenA <= lenB`, iterates `i in [a..b]` (`<= 6` elements) and intersects `desc[p[i]][w]` against `bmask[w] = prefMask[c+1][w] ^ prefMask[b+1][w]` across `W = (N + 63) >> 6 <= 8` `uint64_t` words (`<= 6 * 8 = 48` word ops); symmetrically when `lenB < lenA`, iterates `j in [b+1..c]` (`<= 6` elements) against `anc[p[j]] & amask`. Wait-free `O(min(lenA, lenB) * W) = O(1)` for `min(lenA, lenB) <= 6`.
4. **`can_swap_blocks_window` limit found (falls back to linear scan for `len >= 32`)**:
   - `zeroR[b+1] - zeroR[a]` and `zeroL[c+1] - zeroL[b+1]` are always `O(1)`.
   - However, `stL` and `stR` only maintain **`5` sparse-table levels (`j = 0..4`, max span `16`, RMQ up to `len <= 31`)**. Consequently, when `lenA > 31` or `lenB > 31`, `can_swap_blocks_window` remains **100% exact** for all `lenB` up to `N`, but falls back from `O(1)` RMQ to an **`O(len)` linear scan** over `stR[0][a..b]` or `stL[0][b+1..c]`.

---

## 2–3. Variants Implemented & Verification

All variants reuse `swap_blocks` (`can_swap_blocks`, `delta_cost_swap_blocks`, `delta_ge_swap_blocks`, `apply_swap_blocks`) and verify `0` mismatches against brute force:

1. **`src/exp_p13_chain.cpp` (`chain10` — PROMOTED)**:
   - Move weights **`60% blk / 5% swp2 / 25% cand / 10% chain`** (`10%` taken from `blk`: `70 -> 60`).
   - `sample_chain_move(st, rng, cur_kappa, a, b, c)`: chooses length `L` uniformly in `2..min(6, n-1)`. With prob `1/2`, chooses start `a0` uniformly in `0..n-L`; otherwise samples `3` edge indices `k in 0..n-2` picking the weakest `edge_weff(p[k], p[k+1], cur_kappa)` and sets `a0` to whichever incident endpoint has the weaker outer neighbor (`w_left < w_right` prefers ending at `best_k`, i.e., `a0 = best_k - L + 1`; otherwise `a0 = best_k + 1`, with bounds fallbacks). Sets `head = p[a0]`, `tail = p[a0+L-1]`. With prob `1/2` picks a random `v` in `top_succ[tail]` and relocates `[a0..a1]` immediately before `v` (`tail -> v`); otherwise picks a random `v` in `top_pred[head]` and relocates `[a0..a1]` immediately after `v` (`v -> head`), skipping no-op/overlapping positions and mapping to `(a, b, c)` for `swap_blocks`.
   - Tracks `mv_prop[4]`, `mv_feas[4]`, `mv_acc[4]`, `mv_newbest[4]`.
   - `TEST_DELTAS` (`1e6`, `wide-intervals_n500_s3`): `339,814` applied, **`0` mismatches**; (`tight_n500_s3`): `340,233` applied, **`0` mismatches**.
   - `TEST_FEAS` (`1e6`, `tight_n500_s3`): `562,880` applied, **`0` mismatches**; (`-D_GLIBCXX_DEBUG`, `wide-intervals_n500_s3`): `637,226` applied, **`0` mismatches**.
2. **`src/exp_p13_chain20.cpp` (`chain20`)**:
   - Move weights **`50% blk / 5% swp2 / 25% cand / 20% chain`**.
   - `TEST_DELTAS` (`1e6`, `wide-intervals_n500_s3`): `340,115` applied, **`0` mismatches**; `TEST_FEAS` (`1e6`, `wide-intervals_n500_s3`): `617,976` applied, **`0` mismatches**.
3. **`src/exp_p13_chain10w.cpp` (`chain10w`)**:
   - Move weights **`60% blk / 5% swp2 / 25% cand / 10% chain`**, plus `sample_block_move_weak`: `50%` uniform start `a` vs `50%` `3`-sample tournament choosing the placement `(a, b, c)` minimizing `block_cut_weff` (mean `edge_weff` of cut edges `a-1|a`, `b|b+1`, `c|c+1`).
   - `TEST_DELTAS` (`1e6`, `wide-intervals_n500_s3`): **`0` mismatches**; `TEST_FEAS` (`1e6`, `wide-intervals_n500_s3`): `603,073` applied, **`0` mismatches**.

---

## 4. Move Statistics Per Variant (`prop / feas / acc / newbest`)

### Sample `N=500` Instances (`val`, `TIME_SCALE=1.0`, `seed=1`, Interleaved CSV)
| Variant | Instance | `Points` | `ips` | `blk` (`p/f/a/nb`) | `swp2` (`p/f/a/nb`) | `cand` (`p/f/a/nb`) | `chain` (`p/f/a/nb`) |
|---|---|---:|---:|---|---|---|---|
| `base` | `loose_n500_s3` | `61.520687` | `9,950,758` | `28.78M/23.13M/746.9k/—` | `2.06M/1.77M/38.8k/—` | `10.28M/2.64M/232.2k/—` | `—` |
| `base` | `tight_n500_s3` | `34.289534` | `8,598,010` | `24.87M/18.48M/684.1k/—` | `1.78M/1.37M/35.8k/—` | `8.89M/1.77M/187.2k/—` | `—` |
| `base` | `dense-dag_n500_s3` | `38.326074` | `11,759,292` | `34.00M/17.29M/791.7k/—` | `2.43M/1.06M/35.3k/—` | `12.14M/1.90M/202.1k/—` | `—` |
| `base` | `wide-intervals_n500_s3` | `47.601001` | `7,037,385` | `20.39M/16.83M/521.0k/—` | `1.46M/1.20M/26.0k/—` | `7.28M/2.76M/212.5k/—` | `—` |
| `chain10` | `loose_n500_s3` | `61.976619` | `9,635,133` | `23.90M/19.57M/666.0k/576` | `1.99M/1.75M/40.8k/31` | `9.96M/2.72M/240.9k/409` | `3.99M/349.9k/39.9k/82` |
| `chain10` | `tight_n500_s3` | `34.186275` | `8,290,652` | `20.53M/14.98M/542.8k/622` | `1.71M/1.32M/33.0k/25` | `8.56M/1.71M/172.9k/421` | `3.42M/191.9k/26.4k/74` |
| `chain10` | `dense-dag_n500_s3` | `38.453590` | `11,654,333` | `28.92M/14.60M/645.3k/549` | `2.41M/1.04M/33.3k/23` | `12.05M/1.87M/191.4k/303` | `4.82M/195.8k/23.6k/35` |
| `chain10` | `wide-intervals_n500_s3` | `48.321833` | `6,550,567` | `16.20M/13.37M/387.5k/568` | `1.35M/1.11M/21.5k/20` | `6.75M/2.59M/188.4k/507` | `2.70M/326.8k/32.8k/109` |
| `chain20` | `loose_n500_s3` | `62.082912` | `8,923,187` | `18.46M/14.82M/472.6k/474` | `1.84M/1.60M/33.5k/33` | `9.23M/2.25M/205.8k/414` | `7.38M/594.4k/67.0k/161` |
| `chain20` | `tight_n500_s3` | `34.312018` | `7,660,497` | `15.83M/11.66M/402.9k/526` | `1.58M/1.23M/29.1k/26` | `7.91M/1.52M/151.1k/427` | `6.33M/382.8k/46.2k/127` |
| `chain20` | `dense-dag_n500_s3` | `38.368859` | `10,212,212` | `21.09M/10.71M/426.2k/514` | `2.11M/923.6k/26.1k/19` | `10.54M/1.62M/154.6k/278` | `8.44M/340.5k/38.5k/76` |
| `chain20` | `wide-intervals_n500_s3` | `48.342538` | `6,313,835` | `13.06M/10.97M/329.4k/459` | `1.30M/1.10M/22.4k/21` | `6.53M/2.34M/188.3k/445` | `5.22M/640.4k/64.5k/201` |
| `chain10w` | `loose_n500_s3` | `62.378837` | `8,057,172` | `20.00M/16.17M/521.1k/721` | `1.67M/1.46M/20.5k/24` | `8.34M/1.95M/145.1k/336` | `3.33M/292.7k/24.3k/78` |
| `chain10w` | `tight_n500_s3` | `34.330747` | `6,796,466` | `16.84M/12.18M/414.6k/809` | `1.40M/1.08M/16.1k/15` | `7.01M/1.36M/101.8k/284` | `2.81M/160.9k/16.0k/61` |
| `chain10w` | `dense-dag_n500_s3` | `38.445965` | `9,228,744` | `22.90M/10.51M/469.9k/651` | `1.91M/846.4k/16.7k/16` | `9.55M/1.49M/114.3k/206` | `3.82M/146.9k/14.2k/36` |
| `chain10w` | `wide-intervals_n500_s3` | `47.971582` | `5,854,189` | `14.53M/12.00M/378.3k/659` | `1.21M/1.01M/13.8k/16` | `6.05M/2.27M/139.5k/415` | `2.42M/282.7k/24.2k/67` |

### Aggregated Totals Across Full `VAL` (`180` runs) and `TRAIN` (`198` runs)
| Variant | Split (`TS`) | `blk` (`feas%` / `acc|f%` / `nb` `%`) | `swp2` (`feas%` / `acc|f%` / `nb` `%`) | `cand` (`feas%` / `acc|f%` / `nb` `%`) | `chain` (`prop` / `feas` (`%`) / `acc` (`% feas`) / `nb` (`%`)) |
|---|---|---|---|---|---|
| `base` | `VAL 1.0` | `37.8%` / `5.28%` | `37.3%` / `3.72%` | `20.5%` / `10.12%` | `—` |
| `base` | `TRAIN 1.0` | `37.3%` / `5.40%` | `37.2%` / `3.71%` | `19.5%` / `10.59%` | `—` |
| **`chain10`** | **`VAL 1.0`** | `38.4%` / `5.14%` / `41,373` (`54.1%`) | `37.8%` / `3.58%` / `2,095` (`2.7%`) | `20.5%` / `10.00%` / `27,803` (`36.4%`) | `953.82M` / `49.44M` (`5.2%`) / `6.06M` (`12.25%`) / `5,171` (`6.8%`) |
| **`chain10`** | **`VAL 0.5`** | `38.5%` / `5.11%` / `41,132` (`54.4%`) | `38.0%` / `3.57%` / `2,118` (`2.8%`) | `20.7%` / `9.87%` / `27,343` (`36.2%`) | `470.81M` / `24.50M` (`5.2%`) / `2.98M` (`12.16%`) / `4,957` (`6.6%`) |
| **`chain10`** | **`TRAIN 1.0`** | `38.3%` / `5.26%` / `43,530` (`54.2%`) | `38.3%` / `3.57%` / `2,087` (`2.6%`) | `19.7%` / `10.50%` / `29,204` (`36.4%`) | `917.76M` / `45.83M` (`5.0%`) / `5.84M` (`12.74%`) / `5,488` (`6.8%`) |
| **`chain10`** | **`TRAIN 0.5`** | `38.0%` / `5.31%` / `42,840` (`54.6%`) | `38.0%` / `3.62%` / `2,126` (`2.7%`) | `19.8%` / `10.48%` / `28,272` (`36.0%`) | `454.79M` / `22.77M` (`5.0%`) / `2.89M` (`12.70%`) / `5,284` (`6.7%`) |
| `chain20` | `VAL 1.0` | `38.8%` / `5.00%` / `35,575` (`47.1%`) | `38.5%` / `3.43%` / `2,279` (`3.0%`) | `20.6%` / `9.79%` / `28,015` (`37.1%`) | `1,801.14M` / `93.05M` (`5.2%`) / `11.29M` (`12.13%`) / `9,691` (`12.8%`) |
| `chain20` | `TRAIN 1.0` | `38.7%` / `5.10%` / `37,350` (`47.5%`) | `38.9%` / `3.42%` / `2,252` (`2.9%`) | `19.5%` / `10.33%` / `29,044` (`37.0%`) | `1,752.09M` / `87.06M` (`5.0%`) / `10.92M` (`12.54%`) / `9,936` (`12.6%`) |
| `chain10w` | `VAL 1.0` | `38.2%` / `5.24%` / `49,167` (`64.6%`) | `38.8%` / `2.48%` / `1,502` (`2.0%`) | `20.6%` / `7.94%` / `21,610` (`28.4%`) | `801.91M` / `41.48M` (`5.2%`) / `4.08M` (`9.84%`) / `3,851` (`5.1%`) |
| `chain10w` | `TRAIN 1.0` | `38.0%` / `5.45%` / `51,469` (`64.5%`) | `39.0%` / `2.52%` / `1,525` (`1.9%`) | `19.6%` / `8.56%` / `22,782` (`28.5%`) | `780.28M` / `39.05M` (`5.0%`) / `4.05M` (`10.38%`) / `4,054` (`5.1%`) |

- In `chain10`, `chain` moves account for only `1.6%–1.7%` of all feasible moves (`5.0%–5.2%` feasible rate on `10%` proposals) yet exhibit the **highest acceptance rate given feasibility (`12.16%–12.74%`)** of any move operator and generate **`6.6%–6.8%` of all `newbest` breakthroughs** (~`3.5–4x` the per-feasible `newbest` yield of `blk`).

---

## 5. Paired Interleaved Evaluation vs `src/solve.cpp` (`tools/p13_eval.py`, 4 Workers, 2 Seeds)

All runs across `val` (`90` x 2 seeds x 2 TS = `360`), `train` (`99` x 2 x 2 = `396`), and `pool30` (`30` x 2 x 2 = `120`) were **`100%` valid (`0` failures)** for `base`, `chain10`, `chain20`, and `chain10w` (note: two OS-stalled `tightB105_n150_s2.in` tuples in the initial `val` batch were cleanly re-run and updated in `results/p13b_val_ilv_*.csv`). `REAL_LIKE` follows `tools/p13_eval.py` (`tight`, `tightB100/101/105`, `cost-heavy`, `dense-dag`, `narrow-intervals`, `wide-intervals`, `gain-heavy`; `63` `val`, `72` `train`).

### Summary Table (All Variants vs `solve.cpp`)
| Variant | Split (`TS`) | `OVERALL` Mean | `OVERALL` Diff ± SE | `REAL_LIKE` Diff ± SE | `N=500` Diff ± SE | Overall `ips` (`Diff%`) | `ALL_tightB_pooled (57)` Diff ± SE |
|---|---|---:|---:|---:|---:|---:|---:|
| **`chain10`** | **`VAL (1.0)`** | **`40.878730`** | **`+0.075684 ± 0.019470`** | **`+0.047600 ± 0.019608`** | **`+0.192319 ± 0.046164`** | `12,819,930` (`-6.6%`) | **`-0.033351 ± 0.059874`** |
| **`chain10`** | **`VAL (0.5)`** | **`40.758180`** | **`+0.048635 ± 0.018625`** | **`+0.032324 ± 0.018408`** | **`+0.179187 ± 0.040463`** | `12,707,009` (`-5.8%`) | **`-0.011043 ± 0.052288`** |
| **`chain10`** | **`TRAIN (1.0)`** | **`39.447880`** | **`+0.080626 ± 0.019548`** | **`+0.072155 ± 0.021688`** | **`+0.211676 ± 0.041400`** | `11,215,111` (`-6.8%`) | `(included above)` |
| **`chain10`** | **`TRAIN (0.5)`** | **`39.317652`** | **`+0.064002 ± 0.016298`** | **`+0.049858 ± 0.018927`** | **`+0.182043 ± 0.030593`** | `11,163,421` (`-6.4%`) | `(included above)` |
| `chain20` | `VAL (1.0)` | `40.900936` | `+0.097890 ± 0.023232` | `+0.070361 ± 0.025912` | `+0.265667 ± 0.054378` | `12,102,723` (`-11.8%`) | **`-0.057033 ± 0.058693` (FAIL)** |
| `chain20` | `VAL (0.5)` | `40.806637` | `+0.097092 ± 0.021211` | `+0.086969 ± 0.025379` | `+0.267841 ± 0.042648` | `12,040,032` (`-10.7%`) | `+0.047750 ± 0.047054` |
| `chain20` | `TRAIN (1.0)` | `39.463525` | `+0.096271 ± 0.021363` | `+0.091088 ± 0.025062` | `+0.248544 ± 0.049868` | `10,704,985` (`-11.0%`) | `(included above)` |
| `chain20` | `TRAIN (0.5)` | `39.352943` | `+0.099293 ± 0.019519` | `+0.080508 ± 0.020412` | `+0.244059 ± 0.038827` | `10,477,019` (`-12.1%`) | `(included above)` |
| `chain10w` | `VAL (1.0)` | `40.875681` | `+0.072635 ± 0.021060` | `+0.052579 ± 0.024218` | `+0.199556 ± 0.042190` | `10,776,906` (`-21.5%`) | **`-0.158363 ± 0.074636` (FAIL)** |
| `chain10w` | `VAL (0.5)` | `40.772252` | `+0.062707 ± 0.018985` | `+0.038453 ± 0.021434` | `+0.179680 ± 0.035604` | `10,604,151` (`-21.4%`) | **`-0.062095 ± 0.084702` (FAIL)** |
| `chain10w` | `TRAIN (1.0)` | `39.442499` | `+0.075245 ± 0.020768` | `+0.061178 ± 0.024485` | `+0.212096 ± 0.043819` | `9,535,545` (`-20.8%`) | `(included above)` |
| `chain10w` | `TRAIN (0.5)` | `39.339082` | `+0.085433 ± 0.022681` | `+0.076518 ± 0.027108` | `+0.198089 ± 0.039512` | `9,386,756` (`-21.3%`) | `(included above)` |

### Per-Family Breakdown for Promoted `chain10` (`exp_p13_chain.cpp` vs `solve.cpp`)
| Family | `VAL 1.0` Diff ± SE (`IPS%`) | `VAL 0.5` Diff ± SE (`IPS%`) | `TRAIN 1.0` Diff ± SE (`IPS%`) | `TRAIN 0.5` Diff ± SE (`IPS%`) |
|---|---:|---:|---:|---:|
| `cost-heavy` (`9`) | `+0.099824 ± 0.037093` (`-4.8%`) | `+0.003714 ± 0.047594` (`-4.0%`) | `+0.131639 ± 0.054173` (`-4.5%`) | `+0.075058 ± 0.051897` (`-7.1%`) |
| `dense-dag` (`9`) | `+0.005406 ± 0.016439` (`-7.3%`) | `-0.013717 ± 0.016361` (`-6.1%`) | `-0.019455 ± 0.024128` (`-8.1%`) | `-0.004466 ± 0.015577` (`-6.9%`) |
| `gain-heavy` (`9`) | `+0.025898 ± 0.020564` (`-5.2%`) | `-0.000244 ± 0.028553` (`-5.5%`) | `+0.028654 ± 0.035516` (`-4.8%`) | `+0.074370 ± 0.038743` (`-4.9%`) |
| `loose` (`9`) | `+0.261518 ± 0.096570` (`-3.7%`) | `+0.111052 ± 0.121592` (`-4.3%`) | `+0.143465 ± 0.119004` (`-6.5%`) | `+0.152640 ± 0.066451` (`-4.9%`) |
| `maxvals` (`9`) | `+0.148455 ± 0.075813` (`-4.8%`) | `+0.135427 ± 0.059321` (`-6.5%`) | `+0.148836 ± 0.046165` (`-3.7%`) | `+0.139272 ± 0.060309` (`-6.9%`) |
| `narrow-intervals` (`9`) | `+0.000130 ± 0.001240` (`-10.9%`) | `-0.000608 ± 0.003333` (`-10.8%`) | `-0.003683 ± 0.001883` (`-14.9%`) | `+0.009898 ± 0.005193` (`-11.5%`) |
| `risk-heavy` (`9`) | `+0.013664 ± 0.009501` (`-5.4%`) | `+0.013606 ± 0.009562` (`-4.6%`) | `+0.017345 ± 0.012389` (`-3.1%`) | `+0.013248 ± 0.009679` (`-4.6%`) |
| `tight` (`9`) | `+0.048125 ± 0.059795` (`-5.9%`) | `+0.069590 ± 0.027626` (`-6.7%`) | `+0.118190 ± 0.049091` (`-5.3%`) | `+0.106197 ± 0.053113` (`-6.3%`) |
| `wide-intervals` (`9`) | `+0.154915 ± 0.109801` (`-7.7%`) | `+0.174513 ± 0.098722` (`-1.8%`) | `+0.274862 ± 0.109837` (`-5.4%`) | `+0.156310 ± 0.089257` (`-4.4%`) |
| `tightB100` (`3`/`6`) | `-0.007198 ± 0.038479` (`-6.0%`) | `-0.040187 ± 0.050663` (`-5.3%`) | `-0.044434 ± 0.083416` (`-7.4%`) | `-0.050038 ± 0.104085` (`-5.5%`) |
| `tightB101` (`3`/`6`) | `-0.019516 ± 0.019475` (`-14.1%`) | `-0.029501 ± 0.075756` (`-13.4%`) | `+0.043964 ± 0.031443` (`-3.9%`) | `+0.073977 ± 0.028727` (`-2.8%`) |
| `tightB105` (`3`/`6`) | `+0.023432 ± 0.061913` (`-4.4%`) | `+0.048748 ± 0.034195` (`+9.5%`) | `+0.071019 ± 0.065410` (`-6.3%`) | `-0.051696 ± 0.050202` (`-3.9%`) |
| `REAL_LIKE` (`63`/`72`) | `+0.047600 ± 0.019608` (`-7.4%`) | `+0.032324 ± 0.018408` (`-6.0%`) | `+0.072155 ± 0.021688` (`-7.6%`) | `+0.049858 ± 0.018927` (`-6.7%`) |
| `N=30` (`30`/`33`) | `+0.000000 ± 0.000000` (`-7.5%`) | `+0.000000 ± 0.000000` (`-6.8%`) | `-0.000467 ± 0.000467` (`-9.3%`) | `+0.000468 ± 0.001058` (`-8.0%`) |
| `N=150` (`30`/`33`) | `+0.034733 ± 0.025189` (`-6.0%`) | `-0.033281 ± 0.025613` (`-5.2%`) | `+0.030669 ± 0.031248` (`-5.5%`) | `+0.009495 ± 0.029138` (`-6.4%`) |
| `N=500` (`30`/`33`) | `+0.192319 ± 0.046164` (`-5.9%`) | `+0.179187 ± 0.040463` (`-4.8%`) | `+0.211676 ± 0.041400` (`-4.4%`) | `+0.182043 ± 0.030593` (`-3.4%`) |

### Pooled `tightB` Breakdown (`val + train + data/tightB100_pool`, `cnt = 57`)
| Variant | Subgroup (`cnt`) | `TS=1.0` Base -> Cand (`Diff ± SE`) | `TS=0.5` Base -> Cand (`Diff ± SE`) |
|---|---|---:|---:|
| **`chain10`** | `pool30` (`30`) | `24.417923 -> 24.340774` (`-0.077149 ± 0.111779`) | `24.044422 -> 24.031087` (`-0.013335 ± 0.096893`) |
| **`chain10`** | `tightB100_pooled` (`39`) | `24.784304 -> 24.717569` (`-0.066735 ± 0.086562`) | `24.425521 -> 24.404473` (`-0.021047 ± 0.075805`) |
| **`chain10`** | `tightB101_vt` (`9`) | `28.417969 -> 28.440773` (`+0.022804 ± 0.023568`) | `28.315881 -> 28.355365` (`+0.039484 ± 0.033459`) |
| **`chain10`** | `tightB105_vt` (`9`) | `30.611619 -> 30.666775` (`+0.055157 ± 0.046530`) | `30.574962 -> 30.556747` (`-0.018215 ± 0.037786`) |
| **`chain10`** | **`ALL_tightB_pooled` (`57`)** | **`26.278143 -> 26.244792` (`-0.033351 ± 0.059874`)** | **`26.010753 -> 25.999710` (`-0.011043 ± 0.052288`)** |
| `chain20` | `ALL_tightB_pooled` (`57`) | `26.183500 -> 26.126467` (`-0.057033 ± 0.058693`) | `25.989794 -> 26.037544` (`+0.047750 ± 0.047054`) |
| `chain10w` | `ALL_tightB_pooled` (`57`) | `26.245678 -> 26.087315` (`-0.158363 ± 0.074636`) | `26.037731 -> 25.975636` (`-0.062095 ± 0.084702`) |

- **Why `chain10` wins while `chain20` and `chain10w` fail Gate (b)**:
  - `chain20` doubles `chain` share (`10% -> 20%`, taking `blk` down to `50%`), losing `-11.0%–12.1%` `ips` and dropping `ALL_tightB_pooled` at `TS=1.0` to `-0.057033 < -0.05`.
  - `chain10w` computes `block_cut_weff` across 3 candidates on `50%` of `blk` moves, costing `-20.8%–21.5%` `ips` and breaking budget-saving windows on `tightB100` (`pool30 TS=1.0 = -0.274693`, `ALL_tightB_pooled = -0.158363`).
  - `chain10` limits `ips` cost to `-5.8%–6.8%`, preserves large-block Cost mobility (`ALL_tightB_pooled = -0.033351` / `-0.011043 >= -0.05`), and boosts `N=500` by `+0.179–0.212` across `loose`, `wide-intervals`, `maxvals`, `cost-heavy`, and `tight`.

---

## 6. Promotion Verification (`src/exp_p13_chain.cpp` -> `src/solve.cpp`, `src/submit.cpp`)

- **Gate (a) (`tools/bench_run.py`, `TIME_SCALE=1.0`, sequential)**:
  - `old22` (`data/`): **`22/22` valid**, `avg = 31.970538`, `max_time_ms = 4150.03`.
  - `val` (`data/val/`): **`90/90` valid**, `avg = 40.919120` (vs prev `solve.cpp` `40.880316`), `max_time_ms = 4150.07`.
  - `train` (`data/train/`): initial sweep hit 2 host-sleep TLEs (`risk-heavy_n500_s1.in`, `tightB100_n150_s0.in`); individual re-test passed (`12.818741` & `25.048075` in `4150.01 ms`), and clean `data/train` `run_suite` rerun passed **`99/99` valid**, `avg = 39.516118` (vs prev `39.430041`), `max_time_ms = 4150.05`.
- **Gate (b)**: `VAL 0.5 = +0.048635 >= +0.04`, `TRAIN 0.5 = +0.064002 >= +0.03`, `VAL 1.0 = +0.075684 >= -0.02`, `TRAIN 1.0 = +0.080626 >= -0.02`, `ALL_tightB_pooled = -0.033351` (`1.0`) / `-0.011043` (`0.5`) `>= -0.05`, no `cnt>=20` subgroup drop `> 0.3`. **PASS.**
- **Gate (c) (`seed=12345`, `520` tiny instances `N=2..8`)**: `502/520` feasible, **`0/502` invalid**, `valid avg ratio = 0.999976 >= 0.9975`. **PASS.**
- **Gate (d) (`tools/timing_audit.py`)**: 5x quiet across 14 diverse instances: `max_internal = 4150.04 ms`, `max_wall = 4410.84 ms`, `Over4300 = 0.00`, `70/70` valid; noisy machine test (`+4` copies across 10 `N=500`): `max_internal = 4150.06 ms`, `max_wall = 4216.14 ms`, `10/10` valid, **`pass=True`**. **PASS.**
- **Gate (e)**: `TEST_DELTAS` (`1e6`: `340,233` applied, `0` mismatches) & `TEST_FEAS` (`1e6`: `562,880` applied, `0` mismatches); `-D_GLIBCXX_DEBUG -DTEST_FEAS=10000` (`wide-intervals_n500_s3.in`: `637,226` feasible applied, `0` mismatches). (`-fsanitize=address,undefined` unavailable in MSYS2 UCRT64 `g++ 16.2.0`.) **PASS.**
- **Gate (f) & (g) (Clean submit & archiving)**:
  - Archived `src/best_40.919120.cpp` (kept `src/best_40.880316.cpp`), promoted `src/solve.cpp`, backed up `src/submit_prev.cpp`, and regenerated clean `src/submit.cpp` (`int main()`, 0 forbidden tokens `DEBUG|TEST_|MINCOST|PROFILE|getenv|TIME_SCALE|stderr|cerr|argv`, compiles cleanly with `-O2 -std=c++17 -static -Wall -Wextra`, `stderr` length `0`, `VALID` on `sample1.in` `14.071486`, `tightB100_n150_s2.in` `25.698454`, `tightB100_n500_s2.in` `29.137779`). **PASS.**
- **Extra Validation**:
  - `oracle1` (`120/120` valid, `min_diff=0`, `max_diff=1`), `oracle2` (`120/120` valid, `min_diff=0`, `max_diff=1`).
  - `planted` (`243` instances, `results/p13b_planted.csv`): `TS=1.0` = **`243/243` valid, `mean_ratio = 1.000000`, `min_ratio = 1.000000`**; `TS=0.5` = **`243/243` valid, `mean_ratio = 0.999969`, `min_ratio = 0.996130`** (`n500_low_w100_B105` `mean=0.997449`).
