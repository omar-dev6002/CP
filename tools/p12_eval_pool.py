#!/usr/bin/env python3
"""Interleaved paired evaluation on data/tightB100_pool/ and pooled tightB summary."""

import concurrent.futures
import csv
import glob
import math
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import p8_eval


def eval_pool(base_cpp, cand_cpp, workers=4):
    scorer = "icpc-routing/tools/my_scorer.exe"
    ex_b = "icpc-routing/src/.ilv_p12pool_base.exe"
    ex_c = "icpc-routing/src/.ilv_p12pool_mix.exe"
    subprocess.run(["g++", "-O2", "-std=c++17", "-static", "-Wall", "-Wextra", base_cpp, "-o", ex_b], check=True)
    subprocess.run(["g++", "-O2", "-std=c++17", "-static", "-Wall", "-Wextra", cand_cpp, "-o", ex_c], check=True)

    paths = sorted(glob.glob("icpc-routing/data/tightB100_pool/*.in"))
    tasks = []
    idx = 0
    for p in paths:
        for ts in (1.0, 0.5):
            for sd in (1, 2):
                tasks.append((p, ts, sd, idx))
                idx += 1

    def run_tuple(args):
        p, ts, sd, tid = args
        _, _, _, _, _, vb, pb = p8_eval.eval_single((ex_b, scorer, p, "pool", ts, sd, "p12pool_base", tid))
        _, _, _, _, _, vc, pc = p8_eval.eval_single((ex_c, scorer, p, "pool", ts, sd, "p12pool_mix", tid))
        base = os.path.basename(p)
        return (base, ts, sd, vb, pb, vc, pc)

    out_csv = "icpc-routing/results/p12_pool30.csv"
    rows = []
    try:
        with open(out_csv, "w", encoding="utf-8", newline="\n") as f:
            w = csv.writer(f)
            w.writerow(["instance", "ts", "seed", "base_valid", "base_points", "cand_valid", "cand_points"])
            with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as ex:
                for res in ex.map(run_tuple, tasks):
                    rows.append(res)
                    w.writerow([res[0], res[1], res[2], res[3], f"{res[4]:.6f}", res[5], f"{res[6]:.6f}"])
                    f.flush()
    finally:
        for ex in (ex_b, ex_c):
            if os.path.exists(ex):
                try:
                    os.remove(ex)
                except OSError:
                    pass

    for ts in (1.0, 0.5):
        sub = [r for r in rows if r[1] == ts]
        insts = sorted(set(r[0] for r in sub))
        vb_cnt = sum(1 for r in sub if r[3])
        vc_cnt = sum(1 for r in sub if r[5])
        diffs = []
        b_means, c_means = [], []
        by_n = {30: [], 150: [], 500: []}
        for inst in insts:
            rs = [r for r in sub if r[0] == inst]
            bm = sum(r[4] for r in rs) / len(rs)
            cm = sum(r[6] for r in rs) / len(rs)
            d = cm - bm
            b_means.append(bm)
            c_means.append(cm)
            diffs.append(d)
            n_tag = int(inst.split("_")[1][1:])
            by_n[n_tag].append(d)
        n = len(diffs)
        md = sum(diffs) / n
        se = math.sqrt(sum((x - md) ** 2 for x in diffs) / max(1, n - 1) / n)
        print(
            f"\nPOOL30 tightB100 (ts={ts}): valid base={vb_cnt}/{len(sub)} cand={vc_cnt}/{len(sub)} "
            f"BaseMean={sum(b_means)/n:.6f} CandMean={sum(c_means)/n:.6f} Diff={md:+.6f} +/- {se:.6f}"
        )
        for nv in (30, 150, 500):
            ds = by_n[nv]
            m = sum(ds) / len(ds)
            s = math.sqrt(sum((x - m) ** 2 for x in ds) / max(1, len(ds) - 1) / len(ds))
            print(f"  N={nv:3d} (cnt={len(ds)}): Diff={m:+.6f} +/- {s:.6f}")


def pooled_summary(pool_csv, base_csv, cand_csv):
    b_vt = p8_eval.load_csv(base_csv)
    c_vt = p8_eval.load_csv(cand_csv)
    pool_rows = list(csv.DictReader(open(pool_csv, "r", encoding="utf-8")))
    print("\n=== POOLED tightB SUMMARY (val + train + pool30) ===")
    for ts in (1.0, 0.5):
        # Collect per-instance diffs grouped by tightB100, tightB101, tightB105, and all tightB
        per_inst = []
        vt_insts = sorted(set((k[0], k[1]) for k in b_vt if k[2] == ts and k[1].startswith("tightB")))
        for sp, inst in vt_insts:
            fam = inst.split("_")[0]
            bm = sum(b_vt[(sp, inst, ts, sd)][2] for sd in (1, 2)) / 2.0
            cm = sum(c_vt[(sp, inst, ts, sd)][2] for sd in (1, 2)) / 2.0
            per_inst.append((f"{sp}:{inst}", fam, bm, cm, cm - bm))
        p_insts = sorted(set(r["instance"] for r in pool_rows if float(r["ts"]) == ts))
        for inst in p_insts:
            rs = [r for r in pool_rows if float(r["ts"]) == ts and r["instance"] == inst]
            bm = sum(float(r["base_points"]) for r in rs) / len(rs)
            cm = sum(float(r["cand_points"]) for r in rs) / len(rs)
            per_inst.append((f"pool:{inst}", "tightB100", bm, cm, cm - bm))

        print(f"\n--- Pooled tightB (ts={ts}) ---")
        for label, sub in [
            ("tightB100_pooled", [x for x in per_inst if x[1] == "tightB100"]),
            ("tightB101_vt", [x for x in per_inst if x[1] == "tightB101"]),
            ("tightB105_vt", [x for x in per_inst if x[1] == "tightB105"]),
            ("ALL_tightB_pooled", per_inst),
        ]:
            n = len(sub)
            bm = sum(x[2] for x in sub) / n
            cm = sum(x[3] for x in sub) / n
            diffs = [x[4] for x in sub]
            md = sum(diffs) / n
            se = math.sqrt(sum((d - md) ** 2 for d in diffs) / max(1, n - 1) / n)
            print(f"  {label:<18s} cnt={n:>2} Base={bm:.6f} Cand={cm:.6f} Diff={md:+.6f} +/- {se:.6f}")


def main():
    mode = sys.argv[1]
    if mode == "pool":
        eval_pool(sys.argv[2], sys.argv[3], int(sys.argv[4]) if len(sys.argv) > 4 else 4)
    elif mode == "summary":
        pooled_summary(sys.argv[2], sys.argv[3], sys.argv[4])


if __name__ == "__main__":
    main()
