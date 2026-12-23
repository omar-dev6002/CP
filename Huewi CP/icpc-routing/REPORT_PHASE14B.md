# Phase 14B Report (`icpc-routing`)

Completed `2026-12-15` (`src/exp_p14_nab*.cpp`, `src/exp_p14_chain10L.cpp`, `src/exp_p14_cc_nab5*.cpp`, `tools/p14_eval.py`). Baseline for all evaluations is `src/solve.cpp` (`best_40.919120.cpp`, Phase 13B `chain10`). **No Phase 14B variant was promoted** (`src/solve.cpp` and `src/submit.cpp` remain unchanged at `chain10` / `best_40.919120.cpp`): the strongest full-suite candidates reached `+0.087781 ± 0.020634` (`exp_p14_cc_nab5`) and `+0.074924 ± 0.015997` (`exp_p14_cc_nab5_ep`) on `val500` at `TIME_SCALE=1.0`, below the `+0.10` Gate (b) requirement in `AGENTS.md`.

---

## 1. Non-Adjacent Block Exchange (`nab`) & Variants Implemented

Added a non-adjacent block exchange neighborhood (`swap_nab`) exchanging two disjoint contiguous blocks `A = [a1..b1]` and `B = [a2..b2]` across a middle block `M = [b1+1..a2-1]` (`A M B -> B M A`, `0 <= a1 <= b1 < a2 <= b2 < n`), falling back cleanly to `swap_blocks(a1, b1, b2)` whenever `M` is empty (`a2 == b1 + 1`):

- **Exact `O(1)` Cost Delta** (`delta_cost_swap_nab`):
  $$\Delta\text{Cost} = (O_B - O_A)\cdot W_M + O_M \cdot (W_A - W_B) + (O_B \cdot W_A - O_A \cdot W_B)$$
  computed directly from `prefO` and `prefW` in exact `int64` arithmetic.
- **Exact `O(1)` Gain/Risk Delta** (`delta_ge_swap_nab`): updates the `<= 4` changed boundary edges `(a1-1|a1 -> a1-1|a2)`, `(b1|b1+1 -> b2|b1+1)`, `(a2-1|a2 -> a2-1|a1)`, and `(b2|b2+1 -> b1|b2+1)`.
- **Exact Feasibility**:
  - **DAG** (`can_swap_nab_dag`): forms bitmasks from `prefMask` for `M union B` and `A union M`; verifies `(desc[p[i]] & mask(M union B)) == 0` for all `i in [a1..b1]` and `(anc[p[j]] & mask(A union M)) == 0` for all `j in [a2..b2]`.
  - **Windows** (`can_swap_nab_window`): checks right shift `b2 - b1` on `A` (`zeroR`/`stR`), left shift `a2 - a1` on `B` (`zeroL`/`stL`), and if `|A| != |B|`, checks the shifted middle `M = [b1+1..a2-1]` against `zeroR`/`stR` (when `|B| > |A|`) or `zeroL`/`stL` (when `|A| > |B|`) via `check_min_slack` (no check on `M` when `|A| == |B|`).
- **Proposal** (`sample_nab_move`): chooses block sizes `lenX, lenY in 1..min(4, n-1)` with `lenX == lenY` half the time; selects the first block start via `choose_weak_block_start` (`50%` uniform, `50%` 3-sample weak-edge tournament matching `chain`) and places the second block adjacent to a random `top_succ[tail]` (right before `v`) or `top_pred[head]` (right after `v`) candidate.

### Variants Evaluated & Drafted
1. **`src/exp_p14_nab.cpp` (`nab5`)**: `solve.cpp` + `nab` at `5%` weight taken from `blk` (`55% blk / 5% swp2 / 25% cand / 10% chain / 5% nab`).
2. **`src/exp_p14_nab10.cpp` (`nab10`)**: `nab` at `10%` weight (`50/5/25/10/10`).
3. **`src/exp_p14_chain10L.cpp` (`chain10L`)**: `solve.cpp` with `chain` length range `2..10` instead of `2..6`.
4. **`src/exp_p14_cc_nab5.cpp` (`cc_nab5`)**: combined `exp_p14_cc` (Metropolis-before-feasibility, flat `slackL`/`slackR`, `neg_log_table` + `fast_log1p_small`) with `nab5`.
5. **`src/exp_p14_cc_nab5_ep.cpp` (`cc_nab5_ep`)**: `cc_nab5` + an `O(1)` 4-endpoint slack prefilter before `delta_cost`/`delta_ge`/`eval_sa_delta`:
   - `blk`/`cand`/`chain`: `slackR[a] < lenB || slackR[b] < lenB || slackL[b+1] < lenA || slackL[c] < lenA`
   - `swp2`: `j > inst.r_bound[st.p[i]] || i < inst.l_bound[st.p[j]]`
   - `nab`: `slackR[a1] < shiftA || slackR[b1] < shiftA || slackL[a2] < shiftB || slackL[b2] < shiftB`
6. **Follow-up drafts (compiled cleanly, NOT benchmarked before the 7h experiment cutoff)**:
   - `src/exp_p14_wcand.cpp`: weak-edge-biased `sample_cand_move` + deterministic 2-pass `top_succ`/`top_pred`/adjacent polish sweep before random polish.
   - `src/exp_p14_reheat2.cpp`: two-stage cooling/reheat at `t_norm = 0.55` from `best_feas_p` (`0.25*t0`, `rho: 100 -> 300`).
   - `src/exp_p14_tpow.cpp`: sublinear-exponent cooling (`t_cool = t_norm * sqrt(t_norm)`).

---

## 2. Correctness Verification (`TEST_DELTAS`, `TEST_FEAS`, Build)

Every evaluated variant compiled cleanly with `0` warnings under `-O2 -Wall -Wextra` (`-std=c++17` and `-std=c++20`) and showed **`0` mismatches** on `1e6`-move `N=500` fuzz checks against full `O(N^2)`/`O(N)` recomputation:

- **`exp_p14_nab` / `exp_p14_nab10`** (`1e6` each):
  - `TEST_DELTAS`: `wide-intervals_n500_s6` (`298,906` applied), `tight_n500_s6` (`260,938`), `dense-dag_n500_s6` (`122,635`) — **`0` mismatches**.
  - `TEST_FEAS`: `wide-intervals_n500_s6` (`441,628` applied), `tight_n500_s6` (`396,771`), `dense-dag_n500_s6` (`222,206`), plus `-D_GLIBCXX_DEBUG` on `narrow-intervals_n500_s6` (`28,461`) — **`0` mismatches**.
- **`exp_p14_chain10L`**: `TEST_DELTAS` (`387,364` applied) & `TEST_FEAS` + `-D_GLIBCXX_DEBUG` on `wide-intervals_n500_s6` (`624,905` applied) — **`0` mismatches**.
- **`exp_p14_cc_nab5`**: identical `TEST_DELTAS` (`298,906` / `260,938` / `122,635`) and `TEST_FEAS` (`441,628` / `396,771` / `222,206` / `28,461` `_GLIBCXX_DEBUG`) counts — **`0` mismatches**.
- **`exp_p14_cc_nab5_ep`**: `TEST_DELTAS` (`tight_n500_s6`, `260,938` applied) and `TEST_FEAS` (`tight_n500_s6`, `396,771` applied) — **`0` mismatches**.
- **`exp_p14_wcand`, `exp_p14_reheat2`, `exp_p14_tpow`**: verified clean compilation (`-O2 -Wall -Wextra`, both `-std=c++17` and `-std=c++20`, `exit=0`).

---

## 3. Quiet ABBA `ips` & SA Freeze Diagnostic (`cc_nab5_ep`)

### Quiet ABBA `ips` Comparison (`exp_p14_cc_nab5_ep` vs `src/solve.cpp`, `TIME_SCALE=1.0`)
| Instance | `solve.cpp` IPS | `cc_nab5_ep` IPS | IPS Gain | `solve.cpp` Pts | `cc_nab5_ep` Pts |
|---|---:|---:|---:|---:|---:|
| `loose_n500_s6.in` | 15,246,472 | 20,780,007 | +36.3% | 61.714043 | 61.860130 |
| `tight_n500_s6.in` | 15,906,152 | 20,348,391 | +27.9% | 35.175317 | 35.228926 |
| `dense-dag_n500_s6.in` | 17,567,416 | 21,467,852 | +22.2% | 38.619095 | 38.839304 |
| `wide-intervals_n500_s6.in` | 13,131,830 | 18,235,390 | +38.9% | 49.625068 | 49.885260 |
| `narrow-intervals_n500_s6.in` | 33,050,650 | 31,525,356 | -4.6% | 25.490547 | 25.503245 |
| `cost-heavy_n500_s6.in` | 15,366,386 | 20,190,122 | +31.4% | 37.476123 | 37.784686 |
| `tightB100_n500_s6.in` | 19,322,470 | 20,275,472 | +4.9% | 27.645221 | 27.584063 |
| **Mean (`7` instances)** | **18,513,054** | **21,831,799** | **+17.9%** | — | — |

The 4-endpoint slack prefilter completely eliminated the `-41.7%` / `-45.3%` `narrow-intervals` regression (`-4.6%` quiet ABBA, `-1.6%` paired `val500 1.0`) and swung `tightB100` from `-12.0%` (`cc_nab5`) to `+4.9%` quiet / `+4.4%` paired.

### SA Quarterly Acceptance & Polish Diagnostic (`cc_nab5_ep`, `TIME_SCALE=1.0`)
- `loose_n500_s6`: `T0=0.00134`, `ips=16.74M`, `qacc=[0.0924, 0.0042, 0.0001, 0.0000]`, `hc_acc=0`, `score=61.881677`
- `tight_n500_s6`: `T0=0.00140`, `ips=16.74M`, `qacc=[0.1084, 0.0060, 0.0001, 0.0000]`, `hc_acc=0`, `score=35.185495`
- `wide-intervals_n500_s6`: `T0=0.00152`, `ips=14.68M`, `qacc=[0.1325, 0.0079, 0.0002, 0.0000]`, `hc_acc=0`, `score=49.998113`
- `tightB100_n500_s6`: `T0=0.00162`, `ips=18.39M`, `qacc=[0.1151, 0.0051, 0.0002, 0.0000]`, `hc_acc=0`, `score=27.659878`

**Key finding**: Across all `N=500` runs, SA freezes around `t_norm = 0.5` (`qacc` drops to `0.0001` in Q3 and `0.0000` in Q4, and random `15 ms` HC polish accepts `0` moves), which explains why `+19.6%` higher IPS delivers `+0.156783` at `TS=0.5` but only `+0.074924` at `TS=1.0`.

---

## 4. Move Statistics (`val500`, `TIME_SCALE=1.0`, `144` runs)

Note: In `Base`, `nab5`, `nab10`, and `chain10L`, `slot2` counts **feasible** moves; in `cc_nab5` and `cc_nab5_ep`, Metropolis runs before feasibility checks, so `slot2` counts moves passing the **prefix/Metropolis test** (before DAG/window verification).

| Variant | Move | Proposed (`M`) | `slot2` (`M`, `% prop`) | Accepted (`M`, `% prop`) | NewBest |
|---|---|---:|---:|---:|---:|
| `Base` (`p14b`) | `blk` / `swp2` / `cand` / `chain` | `4,262.8` / `355.1` / `1,776.2` / `710.5` | `2,516.0` (59.0%) / `221.5` (62.4%) / `313.4` (17.6%) / `36.1` (5.1%) | `92.37` (2.17%) / `5.52` (1.56%) / `30.00` (1.69%) / `4.43` (0.62%) | `66,427` / `3,259` / `44,699` / `8,177` |
| `nab5` | `blk` / `swp2` / `cand` / `chain` / **`nab`** | `3,720.6` / `338.1` / `1,691.0` / `676.6` / **`338.1`** | `2,213.4` (59.5%) / `212.7` (62.9%) / `300.3` (17.8%) / `34.7` (5.1%) / **`19.9`** (5.9%) | `81.17` (2.18%) / `5.28` (1.56%) / `28.69` (1.70%) / `4.25` (0.63%) / **`1.53`** (0.45%) | `62,529` / `3,266` / `45,709` / `8,615` / **`1,875`** |
| `nab10` | `blk` / `swp2` / `cand` / `chain` / **`nab`** | `3,284.7` / `328.4` / `1,642.5` / `656.9` / **`656.9`** | `1,970.1` (60.0%) / `208.4` (63.5%) / `294.4` (17.9%) / `33.9` (5.2%) / **`39.0`** (5.9%) | `70.93` (2.16%) / `5.05` (1.54%) / `27.58` (1.68%) / `4.08` (0.62%) / **`2.92`** (0.44%) | `58,327` / `3,532` / `46,388` / `8,666` / **`3,799`** |
| `chain10L` | `blk` / `swp2` / `cand` / **`chain`** | `4,276.4` / `356.2` / `1,781.8` / **`712.7`** | `2,521.9` (59.0%) / `221.8` (62.3%) / `316.2` (17.7%) / **`26.6`** (3.7%) | `93.47` (2.19%) / `5.62` (1.58%) / `30.25` (1.70%) / **`3.32`** (0.47%) | `67,590` / `3,306` / `46,001` / **`6,609`** |
| `cc_nab5` | `blk` / `swp2` / `cand` / `chain` / **`nab`** | `4,053.1` / `368.6` / `1,843.0` / `737.0` / **`368.6`** | `209.8` (5.2%) / `14.6` (4.0%) / `230.7` (12.5%) / `111.1` (15.1%) / **`39.1`** (10.6%) | `93.35` (2.30%) / `6.08` (1.65%) / `33.10` (1.80%) / `5.07` (0.69%) / **`1.80`** (0.49%) | `63,001` / `3,356` / `45,930` / `8,619` / **`1,880`** |
| `cc_nab5_ep` | `blk` / `swp2` / `cand` / `chain` / **`nab`** | `4,680.8` / `425.4` / `2,127.7` / `851.3` / **`425.5`** | `132.3` (2.8%) / `8.1` (1.9%) / `69.1` (3.2%) / `20.9` (2.5%) / **`4.8`** (1.1%) | `104.94` (2.24%) / `6.83` (1.61%) / `37.16` (1.75%) / `5.57` (0.65%) / **`2.00`** (0.47%) | `62,816` / `3,429` / `46,061` / `8,454` / **`1,949`** |

- Extending `chain` from `2..6` to `2..10` (`chain10L`) reduced `chain` feasibility from `5.1%` to `3.7%` and `chain` `newbest` from `8,177` to `6,609`.
- `nab` achieves `5.9%` feasibility (`7.67%` acceptance when feasible in `nab5`), contributing `1,875–2,009` new bests at `5%` weight (`3,799` at `10%` weight), while trading off `-4.8%` (`nab5`) to `-7.5%` (`nab10`) IPS unless paired with `cc` + endpoint filtering (`+19.6%` IPS).

---

## 5. Paired Interleaved Results vs `src/solve.cpp` (4 Workers, 2 Seeds)

Every variant achieved **`100%` validity (`576/576` runs per variant, `0` runs `> 4400 ms`)** across `val500` and `train500` at both `TIME_SCALE=1.0` and `0.5`.

### Overall Summary Across Phase 14B Variants
| Variant | `val500 1.0` (`± SE`, `IPS%`) | `val500 0.5` (`± SE`, `IPS%`) | `train500 1.0` (`± SE`, `IPS%`) | `train500 0.5` (`± SE`, `IPS%`) | `new500_tightB` `1.0` / `0.5` (`36` inst) | Gate (b) |
|---|---|---|---|---|---|---|
| `nab5` | `+0.040959 ± 0.016642` (`-4.8%`) | `+0.073159 ± 0.022813` (`-5.0%`) | `+0.027555 ± 0.016141` (`-4.8%`) | `+0.028480 ± 0.016359` (`-5.1%`) | `+0.030337` / `+0.053759` | FAIL (`< +0.10`) |
| `nab10` | `+0.037736 ± 0.015626` (`-7.5%`) | `+0.042983 ± 0.020780` (`-8.3%`) | `+0.020117 ± 0.018213` (`-8.2%`) | `+0.010578 ± 0.019286` (`-7.6%`) | `+0.000713` / `+0.032660` | FAIL (`< +0.10`) |
| `chain10L` | `-0.013351 ± 0.017098` (`+0.3%`) | `+0.022539 ± 0.018914` (`-0.3%`) | `-0.014698 ± 0.017175` (`+0.2%`) | `-0.020329 ± 0.019709` (`+1.0%`) | `-0.007704` / `-0.013959` | FAIL (`< +0.10`) |
| `cc_nab5` | **`+0.087781 ± 0.020634`** (`+3.9%`) | `+0.123427 ± 0.023221` (`+3.0%`) | `+0.058753 ± 0.019320` (`+3.3%`) | `+0.054961 ± 0.022021` (`+1.3%`) | `+0.033624` / `+0.066842` | FAIL (`< +0.10`) |
| `cc_nab5_ep` | `+0.074924 ± 0.015997` (**`+19.6%`**) | **`+0.156783 ± 0.020873`** (`+19.1%`) | **`+0.078552 ± 0.018549`** (`+19.5%`) | **`+0.131221 ± 0.020454`** (`+17.9%`) | **`+0.041516`** / **`+0.174613`** | FAIL (`< +0.10`) |

### Per-Family Breakdown for `exp_p14_cc_nab5_ep` (`Diff ± SE`, `IPS%`)
| Family (`6` each) | `val500 1.0` | `val500 0.5` | `train500 1.0` | `train500 0.5` |
|---|---|---|---|---|
| `cost-heavy` | `+0.013318 ± 0.056444` (`+29.7%`) | `+0.192663 ± 0.068606` (`+31.3%`) | `+0.103991 ± 0.066450` (`+27.6%`) | `+0.138629 ± 0.051908` (`+27.8%`) |
| `dense-dag` | `+0.109373 ± 0.042043` (`+20.4%`) | `+0.035909 ± 0.043824` (`+21.8%`) | `+0.029095 ± 0.063023` (`+22.1%`) | `+0.084874 ± 0.075960` (`+22.3%`) |
| `gain-heavy` | `+0.017185 ± 0.015534` (`+26.0%`) | `+0.149773 ± 0.031260` (`+26.6%`) | `+0.064640 ± 0.056251` (`+23.9%`) | `+0.145545 ± 0.040737` (`+23.9%`) |
| `loose` | `+0.206269 ± 0.064371` (`+33.9%`) | `+0.279427 ± 0.064101` (`+30.4%`) | `+0.191457 ± 0.098927` (`+35.8%`) | `+0.287035 ± 0.067179` (`+31.9%`) |
| `maxvals` | `+0.126881 ± 0.047470` (`+31.3%`) | `+0.215681 ± 0.068476` (`+30.9%`) | `+0.187996 ± 0.085347` (`+33.8%`) | `+0.108646 ± 0.085310` (`+30.8%`) |
| `narrow-intervals` | `-0.008046 ± 0.004812` (`-1.6%`) | `+0.019170 ± 0.008540` (`-2.0%`) | `-0.003229 ± 0.009744` (`-0.4%`) | `+0.002742 ± 0.005573` (`-1.0%`) |
| `risk-heavy` | `+0.019612 ± 0.007848` (`+26.7%`) | `+0.046094 ± 0.025129` (`+28.2%`) | `+0.023318 ± 0.013957` (`+22.4%`) | `+0.035211 ± 0.013098` (`+18.4%`) |
| `tight` | `+0.063945 ± 0.027468` (`+25.7%`) | `+0.019141 ± 0.076080` (`+25.8%`) | `+0.078428 ± 0.034803` (`+28.9%`) | `+0.196553 ± 0.062223` (`+27.0%`) |
| `tightB100` | `+0.103934 ± 0.050492` (`+4.4%`) | `+0.418996 ± 0.106452` (`+2.5%`) | `+0.095379 ± 0.094643` (`+3.3%`) | `+0.225802 ± 0.131532` (`+4.1%`) |
| `tightB101` | `-0.074120 ± 0.041886` (`+11.9%`) | `+0.154418 ± 0.064660` (`+11.0%`) | `+0.055436 ± 0.043632` (`+8.7%`) | `+0.095539 ± 0.061493` (`+4.0%`) |
| `tightB105` | `+0.054202 ± 0.038070` (`+22.7%`) | `+0.098563 ± 0.034877` (`+22.2%`) | `+0.014268 ± 0.051494` (`+21.9%`) | `+0.054358 ± 0.039614` (`+20.8%`) |
| `wide-intervals` | `+0.266533 ± 0.075610` (`+36.2%`) | `+0.251559 ± 0.038330` (`+32.2%`) | `+0.101843 ± 0.079663` (`+36.4%`) | `+0.199716 ± 0.083948` (`+32.6%`) |
| `REAL_LIKE` (`54`) | `+0.060703 ± 0.018367` (`+16.6%`) | `+0.148910 ± 0.024773` (`+16.2%`) | `+0.059983 ± 0.019206` (`+16.1%`) | `+0.127084 ± 0.023458` (`+15.1%`) |
| **`OVERALL` (`72`)** | **`+0.074924 ± 0.015997`** (`+19.6%`) | **`+0.156783 ± 0.020873`** (`+19.1%`) | **`+0.078552 ± 0.018549`** (`+19.5%`) | **`+0.131221 ± 0.020454`** (`+17.9%`) |

*(Note: During the `train500` half of the `p14b_ep` run immediately prior to the overnight pause, absolute host throughput dipped ~20% on both interleaved processes — e.g. `train500` tail `wide-intervals` `BaseIPS` fell from `~8.65M` to `7.01M` — so both `Base` and `Cand` ran on equal slower CPU while preserving the `+19.5%`/`+17.9%` relative speedup.)*

---

## 6. Decision & Follow-Up Cutoff

- **Gate (b) Decision**: Every Phase 14B candidate passed `val500 0.5 >= -0.02`, `train500 1.0 >= -0.05`, `train500 0.5 >= -0.02`, and `new500_tightB >= -0.05`, and no subgroup of `>= 20` dropped `> 0.3`; however, **`val500 @ 1.0`** (`+0.0878` max on `cc_nab5`, `+0.0749` on `cc_nab5_ep`, `+0.0410` on `nab5`) missed the required `+0.10` threshold. Consequently, `tightb_old` and old promotion gates were not triggered, and **`src/solve.cpp` and `src/submit.cpp` were NOT modified**.
- **7-Hour Cutoff**: After diagnosing SA's `t_norm >= 0.5` freezing, three probe variants (`exp_p14_wcand.cpp`, `exp_p14_reheat2.cpp`, `exp_p14_tpow.cpp`) and a `probe12` helper in `tools/p14_eval.py` were drafted and compiled cleanly (`-std=c++17` / `-std=c++20`, `-Wall -Wextra`). Because the server resumed past the 7-hour cutoff (`07:59:29 +05:30`, resumed `11:32 +05:30`), no new benchmark experiments were launched per Rule 6.
