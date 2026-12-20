#!/usr/bin/env python3
"""Evaluation suite for Phase 14 (val500, train500, noise, ABBA ips, interleaved, pooled tightB)."""

import concurrent.futures
import csv
import datetime
import glob
import math
import os
import re
import subprocess
import sys
import time
from collections import defaultdict

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TMP_DIR = os.path.join(ROOT, ".eval_tmp")

REAL_LIKE = {
    "tight",
    "tightB100",
    "tightB101",
    "tightB105",
    "cost-heavy",
    "dense-dag",
    "narrow-intervals",
    "wide-intervals",
    "gain-heavy",
}


def run_cmd_killable(cmd, stdin_bytes=None, env=None, timeout_s=20.0):
    t0 = time.perf_counter()
    proc = subprocess.Popen(
        cmd,
        stdin=subprocess.PIPE if stdin_bytes is not None else subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        env=env,
    )
    try:
        out, err = proc.communicate(input=stdin_bytes, timeout=timeout_s)
        wall_ms = (time.perf_counter() - t0) * 1000.0
        return proc.returncode, out, err, False, wall_ms
    except subprocess.TimeoutExpired:
        proc.kill()
        out, err = proc.communicate()
        wall_ms = (time.perf_counter() - t0) * 1000.0
        return -1, out, err, True, wall_ms


def parse_err(err_b):
    err = err_b.decode("utf-8", errors="replace")
    m_ips = re.search(r"ips=([0-9.]+)", err)
    ips = float(m_ips.group(1)) if m_ips else 0.0
    m_tm = re.search(r"time_ms=([0-9.]+)", err)
    time_ms = float(m_tm.group(1)) if m_tm else 0.0
    m_n = re.search(r"N=(\d+)", err)
    n_val = int(m_n.group(1)) if m_n else 0
    m_st = re.search(r"stats\[([^\]]+)\]", err)
    stats_str = m_st.group(1).replace(" ", ";") if m_st else ""
    return n_val, ips, time_ms, stats_str


def eval_single(exe, scorer, path, split, ts, seed, tag, tid, use_seed_arg=True):
    os.makedirs(TMP_DIR, exist_ok=True)
    env = dict(os.environ, TIME_SCALE=str(ts))
    with open(path, "rb") as f:
        raw = f.read()
    cmd = [exe, "--seed", str(seed)] if use_seed_arg else [exe]
    rc, out, err_b, timed_out, wall_ms = run_cmd_killable(cmd, stdin_bytes=raw, env=env, timeout_s=20.0)
    n_val, ips, int_ms, stats_str = parse_err(err_b)

    tmp = os.path.join(TMP_DIR, f"{tag}_{tid}.out")
    valid = False
    pts = 0.0
    if not timed_out and rc == 0:
        with open(tmp, "wb") as f:
            f.write(out)
        sc_rc, sc_out, _, sc_to, _ = run_cmd_killable([scorer, path, tmp], timeout_s=15.0)
        sc = sc_out.decode(errors="replace").strip() if not sc_to and sc_rc == 0 else ""
        try:
            os.remove(tmp)
        except OSError:
            pass
        valid = ("VALID" in sc and "INVALID" not in sc)
        mp = re.search(r"points=([0-9.eE+-]+)", sc)
        pts = float(mp.group(1)) if (valid and mp) else 0.0

    base = os.path.basename(path)
    fam = base.split("_")[0]
    stalled = timed_out or (int_ms > 4400.0) or (wall_ms > 7000.0)
    return {
        "split": split,
        "instance": base,
        "family": fam,
        "n": n_val,
        "ts": ts,
        "seed": seed,
        "valid": valid,
        "points": pts,
        "ips": ips,
        "int_ms": int_ms,
        "wall_ms": wall_ms,
        "stats": stats_str,
        "stalled": stalled,
        "path": path,
    }


def compile_solver(cpp_path, out_exe):
    cpp_abs = cpp_path if os.path.isabs(cpp_path) else os.path.join(ROOT, cpp_path)
    subprocess.run(
        ["g++", "-O2", "-std=c++17", "-static", "-Wall", "-Wextra", "-DDEBUG", cpp_abs, "-o", out_exe],
        check=True,
    )


def append_log_csv(rows):
    log_csv = os.path.join(ROOT, "results", "log.csv")
    ts_str = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    with open(log_csv, "a", encoding="utf-8", newline="\n") as f:
        for tag, inst, fam, status, pts in rows:
            f.write(f"{ts_str},{tag},{inst},{fam},{status},{pts:.6f}\n")


def run_baseline(cpp_path, tag):
    exe = os.path.join(ROOT, "src", f".p14_base_{tag}.exe")
    scorer = os.path.join(ROOT, "tools", "my_scorer.exe")
    compile_solver(cpp_path, exe)
    try:
        for split in ("val500", "train500"):
            folder = os.path.join(ROOT, "data", split)
            paths = sorted(glob.glob(os.path.join(folder, "*.in")))
            out_csv = os.path.join(ROOT, "results", f"{tag}_{split}.csv")
            rows = []
            log_rows = []
            for idx, p in enumerate(paths):
                r = eval_single(exe, scorer, p, split, 1.0, 0, f"base_{tag}", idx, use_seed_arg=False)
                if r["stalled"]:
                    print(f"[STALL] Rerunning {r['instance']} alone (int={r['int_ms']:.2f}ms wall={r['wall_ms']:.2f}ms)", flush=True)
                    r = eval_single(exe, scorer, p, split, 1.0, 0, f"base_{tag}_re", idx, use_seed_arg=False)
                rows.append(r)
                status = "VALID" if (r["valid"] and r["int_ms"] <= 4400.0) else ("TLE" if r["int_ms"] > 5000.0 else "INVALID")
                log_rows.append((f"{tag}_{split}", r["instance"], r["family"], status, r["points"]))
            append_log_csv(log_rows)
            with open(out_csv, "w", encoding="utf-8", newline="\n") as f:
                w = csv.writer(f)
                w.writerow(["split", "instance", "family", "n", "valid", "points", "ips", "int_ms", "wall_ms", "stats"])
                for r in rows:
                    w.writerow([r["split"], r["instance"], r["family"], r["n"], r["valid"], f"{r['points']:.6f}", f"{r['ips']:.0f}", f"{r['int_ms']:.2f}", f"{r['wall_ms']:.2f}", r["stats"]])

            print(f"\n=== BASELINE {tag} {split} ({len(rows)} instances, TIME_SCALE=1.0) ===", flush=True)
            print(f"{'Family':<18} {'Valid':>6} {'MeanPts':>11} {'MeanIPS':>11} {'MaxIntMs':>9} {'MaxWallMs':>10}", flush=True)
            by_fam = defaultdict(list)
            for r in rows:
                by_fam[r["family"]].append(r)
            for fam in sorted(by_fam):
                sub = by_fam[fam]
                vc = sum(1 for x in sub if x["valid"])
                mp = sum(x["points"] for x in sub) / len(sub)
                mi = sum(x["ips"] for x in sub) / len(sub)
                mxi = max(x["int_ms"] for x in sub)
                mxw = max(x["wall_ms"] for x in sub)
                print(f"{fam:<18} {vc:>2}/{len(sub):<3} {mp:>11.6f} {mi:>11,.0f} {mxi:>9.2f} {mxw:>10.2f}", flush=True)
            vc_all = sum(1 for x in rows if x["valid"])
            mp_all = sum(x["points"] for x in rows) / len(rows)
            mi_all = sum(x["ips"] for x in rows) / len(rows)
            mxi_all = max(x["int_ms"] for x in rows)
            mxw_all = max(x["wall_ms"] for x in rows)
            print(f"{'OVERALL':<18} {vc_all:>2}/{len(rows):<3} {mp_all:>11.6f} {mi_all:>11,.0f} {mxi_all:>9.2f} {mxw_all:>10.2f}", flush=True)
            append_log_csv([(f"{tag}_{split}_summary", "OVERALL", "all", "VALID" if vc_all == len(rows) else "INVALID", mp_all)])
    finally:
        if os.path.exists(exe):
            os.remove(exe)


def run_noise(cpp_path, tag):
    exe = os.path.join(ROOT, "src", f".p14_noise_{tag}.exe")
    scorer = os.path.join(ROOT, "tools", "my_scorer.exe")
    compile_solver(cpp_path, exe)
    fams = [
        "loose", "tight", "gain-heavy", "risk-heavy", "cost-heavy", "dense-dag",
        "wide-intervals", "narrow-intervals", "maxvals", "tightB100", "tightB101", "tightB105"
    ]
    inst_paths = [os.path.join(ROOT, "data", "val500", f"{fam}_n500_s6.in") for fam in fams]
    seeds = [88172645463325252, 12345678901234567, 98765432109876543, 11111111111111111]
    out_csv = os.path.join(ROOT, "results", f"{tag}_noise.csv")
    try:
        rows = []
        idx = 0
        for p in inst_paths:
            for sd in seeds:
                r = eval_single(exe, scorer, p, "val500", 1.0, sd, f"noise_{tag}", idx, use_seed_arg=True)
                if r["stalled"]:
                    print(f"[STALL] Rerunning {r['instance']} seed={sd} alone", flush=True)
                    r = eval_single(exe, scorer, p, "val500", 1.0, sd, f"noise_{tag}_re", idx, use_seed_arg=True)
                rows.append(r)
                idx += 1

        with open(out_csv, "w", encoding="utf-8", newline="\n") as f:
            w = csv.writer(f)
            w.writerow(["instance", "family", "seed", "valid", "points", "ips", "int_ms", "wall_ms"])
            for r in rows:
                w.writerow([r["instance"], r["family"], r["seed"], r["valid"], f"{r['points']:.6f}", f"{r['ips']:.0f}", f"{r['int_ms']:.2f}", f"{r['wall_ms']:.2f}"])

        print(f"\n=== NOISE CHECK ({tag}, 4 seeds x 12 N=500 val500 s6 instances) ===", flush=True)
        print(f"{'Instance':<30} {'Valid':>5} {'Mean':>10} {'StdDev':>10} {'Min':>10} {'Max':>10}", flush=True)
        vars_list = []
        sds_list = []
        for p in inst_paths:
            base = os.path.basename(p)
            sub = [r for r in rows if r["instance"] == base]
            vc = sum(1 for x in sub if x["valid"])
            vals = [x["points"] for x in sub]
            mean = sum(vals) / len(vals)
            var = sum((v - mean) ** 2 for v in vals) / (len(vals) - 1)
            sd = math.sqrt(var)
            vars_list.append(var)
            sds_list.append(sd)
            print(f"{base:<30} {vc:>2}/{len(sub):<2} {mean:>10.6f} {sd:>10.6f} {min(vals):>10.6f} {max(vals):>10.6f}", flush=True)

        mean_sd = sum(sds_list) / len(sds_list)
        rms_sd = math.sqrt(sum(vars_list) / len(vars_list))
        print(f"Mean per-instance StdDev (4 seeds): {mean_sd:.6f}", flush=True)
        print(f"RMS  per-instance StdDev (4 seeds): {rms_sd:.6f}", flush=True)
        print(f"Estimated val500 (N=72) noise (RMS/sqrt(72)):  {rms_sd / math.sqrt(72):.6f}", flush=True)
        print(f"Estimated val500 (N=72) noise (Mean/sqrt(72)): {mean_sd / math.sqrt(72):.6f}", flush=True)
    finally:
        if os.path.exists(exe):
            os.remove(exe)


def run_abba_ips(base_cpp, cand_cpp, tag):
    ex_b = os.path.join(ROOT, "src", f".p14_abba_b_{tag}.exe")
    ex_c = os.path.join(ROOT, "src", f".p14_abba_c_{tag}.exe")
    scorer = os.path.join(ROOT, "tools", "my_scorer.exe")
    compile_solver(base_cpp, ex_b)
    compile_solver(cand_cpp, ex_c)
    insts = [
        "loose_n500_s6.in",
        "tight_n500_s6.in",
        "dense-dag_n500_s6.in",
        "wide-intervals_n500_s6.in",
        "narrow-intervals_n500_s6.in",
        "cost-heavy_n500_s6.in",
        "tightB100_n500_s6.in",
    ]
    try:
        print(f"\n=== QUIET ABBA IPS COMPARISON ({tag}, TIME_SCALE=1.0) ===", flush=True)
        print(f"{'Instance':<28} {'BaseIPS':>12} {'CandIPS':>12} {'Gain%':>8} {'BasePts':>10} {'CandPts':>10}", flush=True)
        b_all, c_all = [], []
        idx = 0
        for inst in insts:
            p = os.path.join(ROOT, "data", "val500", inst)
            # ABBA order with seeds (1, 1, 2, 2)
            r_b1 = eval_single(ex_b, scorer, p, "val500", 1.0, 1, f"abba_{tag}", idx); idx += 1
            r_c1 = eval_single(ex_c, scorer, p, "val500", 1.0, 1, f"abba_{tag}", idx); idx += 1
            r_c2 = eval_single(ex_c, scorer, p, "val500", 1.0, 2, f"abba_{tag}", idx); idx += 1
            r_b2 = eval_single(ex_b, scorer, p, "val500", 1.0, 2, f"abba_{tag}", idx); idx += 1
            bi = 0.5 * (r_b1["ips"] + r_b2["ips"])
            ci = 0.5 * (r_c1["ips"] + r_c2["ips"])
            bp = 0.5 * (r_b1["points"] + r_b2["points"])
            cp = 0.5 * (r_c1["points"] + r_c2["points"])
            b_all.append(bi)
            c_all.append(ci)
            pct = 100.0 * (ci - bi) / bi if bi > 0 else 0.0
            print(f"{inst:<28} {bi:>12,.0f} {ci:>12,.0f} {pct:>+7.1f}% {bp:>10.6f} {cp:>10.6f}", flush=True)
        bm = sum(b_all) / len(b_all)
        cm = sum(c_all) / len(c_all)
        print(f"{'MEAN':<28} {bm:>12,.0f} {cm:>12,.0f} {100.0 * (cm - bm) / bm:>+7.1f}%", flush=True)
    finally:
        for ex in (ex_b, ex_c):
            if os.path.exists(ex):
                os.remove(ex)


def load_eval_csv(path):
    data = {}
    with open(path, "r", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            key = (row["split"], row["instance"], float(row["ts"]), int(row["seed"]))
            data[key] = {
                "family": row["family"],
                "n": int(row["n"]),
                "valid": row["valid"] == "True",
                "points": float(row["points"]),
                "ips": float(row["ips"]),
                "int_ms": float(row.get("int_ms", row.get("time_ms", 0.0))),
                "wall_ms": float(row.get("wall_ms", 0.0)),
                "stats": row.get("stats", ""),
            }
    return data


def summarize_paired(cand_csv, base_csv, name):
    cand = load_eval_csv(cand_csv)
    base = load_eval_csv(base_csv)
    print(f"\n==================== {name} vs BASELINE ====================")
    splits = [sp for sp in ("val500", "train500", "tightb_old", "probe12", "stress500") if any(k[0] == sp for k in cand)]
    summary_stats = {}
    for split in splits:
        for ts in (1.0, 0.5):
            insts = sorted(set(k[1] for k in cand if k[0] == split and k[2] == ts))
            if not insts:
                continue
            rows = []
            vc_tot, vb_tot, runs_tot = 0, 0, 0
            for inst in insts:
                fam = cand[(split, inst, ts, 1)]["family"]
                nv = cand[(split, inst, ts, 1)]["n"]
                cv, bv, ci, bi = [], [], [], []
                for sd in (1, 2):
                    rc = cand[(split, inst, ts, sd)]
                    rb = base[(split, inst, ts, sd)]
                    vc_tot += int(rc["valid"])
                    vb_tot += int(rb["valid"])
                    runs_tot += 1
                    cv.append(rc["points"])
                    bv.append(rb["points"])
                    ci.append(rc["ips"])
                    bi.append(rb["ips"])
                rows.append((inst, fam, nv, sum(bv) / 2.0, sum(cv) / 2.0, (sum(cv) - sum(bv)) / 2.0, sum(bi) / 2.0, sum(ci) / 2.0))

            print(f"\n--- {split.upper()} (TIME_SCALE={ts}) valid={vc_tot}/{runs_tot} (base={vb_tot}/{runs_tot}) ---")
            print(f"{'Family':<18} {'Cnt':>3} {'BaseMean':>10} {'CandMean':>10} {'Diff':>10} {'SE':>8} {'BaseIPS':>10} {'CandIPS':>10} {'IPS%':>7}")
            fams = sorted(set(r[1] for r in rows))
            for fam in fams:
                sub = [r for r in rows if r[1] == fam]
                n = len(sub)
                if n == 0:
                    continue
                bm = sum(r[3] for r in sub) / n
                cm = sum(r[4] for r in sub) / n
                diffs = [r[5] for r in sub]
                md = sum(diffs) / n
                se = math.sqrt(sum((x - md) ** 2 for x in diffs) / max(1, n - 1) / n) if n > 1 else 0.0
                bi = sum(r[6] for r in sub) / n
                ci = sum(r[7] for r in sub) / n
                ipct = (100.0 * (ci - bi) / bi) if bi > 0 else 0.0
                print(f"{fam:<18} {n:>3} {bm:>10.6f} {cm:>10.6f} {md:>+10.6f} {se:>8.6f} {bi:>10,.0f} {ci:>10,.0f} {ipct:>+6.1f}%")

            for label, sub in [
                ("REAL_LIKE", [r for r in rows if r[1] in REAL_LIKE]),
                ("OVERALL", rows),
            ]:
                n = len(sub)
                if n == 0:
                    continue
                bm = sum(r[3] for r in sub) / n
                cm = sum(r[4] for r in sub) / n
                diffs = [r[5] for r in sub]
                md = sum(diffs) / n
                se = math.sqrt(sum((x - md) ** 2 for x in diffs) / max(1, n - 1) / n) if n > 1 else 0.0
                bi = sum(r[6] for r in sub) / n
                ci = sum(r[7] for r in sub) / n
                ipct = (100.0 * (ci - bi) / bi) if bi > 0 else 0.0
                print(f"{label:<18} {n:>3} {bm:>10.6f} {cm:>10.6f} {md:>+10.6f} {se:>8.6f} {bi:>10,.0f} {ci:>10,.0f} {ipct:>+6.1f}%")
                if label == "OVERALL":
                    summary_stats[(split, ts)] = (vc_tot, runs_tot, bm, cm, md, se, bi, ci)

            # Move stats
            for who, d_map in [("Base", base), ("Cand", cand)]:
                mv_totals = {}
                mv_order = []
                for inst in insts:
                    for sd in (1, 2):
                        st_s = d_map[(split, inst, ts, sd)]["stats"]
                        if not st_s:
                            continue
                        for tok in st_s.split(";"):
                            if ":" not in tok:
                                continue
                            k, vals = tok.split(":", 1)
                            nums = [int(x) for x in vals.split("/")]
                            if k not in mv_totals:
                                mv_totals[k] = [0] * len(nums)
                                mv_order.append(k)
                            for iv, vv in enumerate(nums):
                                mv_totals[k][iv] += vv
                if mv_totals:
                    print(f"Move stats [{who}] ({split} ts={ts}):")
                    for k in mv_order:
                        v = mv_totals[k]
                        if len(v) >= 4:
                            print(f"  {k:<6s}: prop={v[0]:>13,}  slot2(feas/met)={v[1]:>13,} ({100.0*v[1]/max(1,v[0]):5.1f}%)  acc={v[2]:>11,} ({100.0*v[2]/max(1,v[0]):5.2f}% prop, {100.0*v[2]/max(1,v[1]):5.2f}% s2)  newbest={v[3]:>8,}")
    return summary_stats


def pooled_tightb_summary(cand_500_csv, base_500_csv, cand_old_csv, base_old_csv):
    c5 = load_eval_csv(cand_500_csv)
    b5 = load_eval_csv(base_500_csv)
    co = load_eval_csv(cand_old_csv)
    bo = load_eval_csv(base_old_csv)
    print("\n=== POOLED tightB SUMMARY (ALL 93 instances: val500 + train500 + val + train + pool30) ===")
    for ts in (1.0, 0.5):
        per_inst = []
        for sp in ("val500", "train500"):
            insts = sorted(set(k[1] for k in c5 if k[0] == sp and k[2] == ts and k[1].startswith("tightB")))
            for inst in insts:
                fam = c5[(sp, inst, ts, 1)]["family"]
                bm = sum(b5[(sp, inst, ts, sd)]["points"] for sd in (1, 2)) / 2.0
                cm = sum(c5[(sp, inst, ts, sd)]["points"] for sd in (1, 2)) / 2.0
                per_inst.append((f"{sp}:{inst}", fam, bm, cm, cm - bm))
        old_insts = sorted(set((k[0], k[1]) for k in co if k[2] == ts))
        for sp, inst in old_insts:
            fam = co[(sp, inst, ts, 1)]["family"]
            bm = sum(bo[(sp, inst, ts, sd)]["points"] for sd in (1, 2)) / 2.0
            cm = sum(co[(sp, inst, ts, sd)]["points"] for sd in (1, 2)) / 2.0
            per_inst.append((f"{sp}:{inst}", fam, bm, cm, cm - bm))

        print(f"\n--- Pooled tightB (ts={ts}, total={len(per_inst)}) ---")
        for label, sub in [
            ("tightB100_all", [x for x in per_inst if x[1] == "tightB100"]),
            ("tightB101_all", [x for x in per_inst if x[1] == "tightB101"]),
            ("tightB105_all", [x for x in per_inst if x[1] == "tightB105"]),
            ("new_500_tightB", [x for x in per_inst if x[0].startswith(("val500:", "train500:"))]),
            ("old_57_tightB", [x for x in per_inst if not x[0].startswith(("val500:", "train500:"))]),
            ("ALL_tightB_pooled", per_inst),
        ]:
            if not sub:
                continue
            n = len(sub)
            bm = sum(x[2] for x in sub) / n
            cm = sum(x[3] for x in sub) / n
            diffs = [x[4] for x in sub]
            md = sum(diffs) / n
            se = math.sqrt(sum((d - md) ** 2 for d in diffs) / max(1, n - 1) / n) if n > 1 else 0.0
            print(f"  {label:<18s} cnt={n:>2} Base={bm:.6f} Cand={cm:.6f} Diff={md:+.6f} +/- {se:.6f}")


def run_interleaved_job(prefix, mode_split, workers, specs):
    scorer = os.path.join(ROOT, "tools", "my_scorer.exe")
    exes = []
    for nm, cpp in specs:
        ex = os.path.join(ROOT, "src", f".ilv14_{prefix}_{nm}.exe")
        compile_solver(cpp, ex)
        exes.append((nm, ex))

    task_items = []
    if mode_split in ("val500", "all500"):
        for p in sorted(glob.glob(os.path.join(ROOT, "data", "val500", "*.in"))):
            task_items.append(("val500", p))
    if mode_split in ("train500", "all500"):
        for p in sorted(glob.glob(os.path.join(ROOT, "data", "train500", "*.in"))):
            task_items.append(("train500", p))
    if mode_split == "probe12":
        for p in sorted(glob.glob(os.path.join(ROOT, "data", "train500", "*_s0.in"))):
            task_items.append(("probe12", p))
    if mode_split == "stress500":
        for p in sorted(glob.glob(os.path.join(ROOT, "data", "stress500", "*.in"))):
            task_items.append(("stress500", p))
    if mode_split == "tightb_old":
        for p in sorted(glob.glob(os.path.join(ROOT, "data", "val", "tightB*.in"))):
            task_items.append(("old_val", p))
        for p in sorted(glob.glob(os.path.join(ROOT, "data", "train", "tightB*.in"))):
            task_items.append(("old_train", p))
        for p in sorted(glob.glob(os.path.join(ROOT, "data", "tightB100_pool", "*.in"))):
            task_items.append(("pool30", p))

    ts_list = (1.0,) if mode_split in ("probe12", "stress500") else (1.0, 0.5)
    tasks = []
    idx = 0
    for sp, path in task_items:
        for ts in ts_list:
            for seed in (1, 2):
                tasks.append((exes, scorer, path, sp, ts, seed, idx))
                idx += 1

    def run_tuple(args):
        ex_list, sc_bin, path, sp, ts, seed, tid = args
        out = []
        for nm, ex in ex_list:
            r = eval_single(ex, sc_bin, path, sp, ts, seed, f"ilv14_{prefix}_{nm}", tid, use_seed_arg=True)
            out.append((nm, r))
        return (args, out)

    results_map = {}
    stalled_tuples = []
    try:
        with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
            done = 0
            for args, out in pool.map(run_tuple, tasks):
                _, _, path, sp, ts, seed, tid = args
                any_stall = any(r["stalled"] or not r["valid"] for _, r in out)
                if any_stall:
                    stalled_tuples.append((args, out))
                results_map[(sp, os.path.basename(path), ts, seed)] = out
                done += 1
                if done % 36 == 0 or done == len(tasks):
                    print(f"[PROGRESS] {done}/{len(tasks)} tuples", file=sys.stderr, flush=True)

        # Rerun any stalled/invalid tuple sequentially alone per Rule 3.
        if stalled_tuples:
            print(f"[STALL_CHECK] Rerunning {len(stalled_tuples)} stalled/anomalous tuples sequentially alone...", file=sys.stderr, flush=True)
            for args, prev_out in stalled_tuples:
                ex_list, sc_bin, path, sp, ts, seed, tid = args
                new_out = []
                for nm, ex in ex_list:
                    r = eval_single(ex, sc_bin, path, sp, ts, seed, f"ilv14_{prefix}_{nm}_re", tid, use_seed_arg=True)
                    print(f"  [RERUN] {nm} {sp}/{os.path.basename(path)} ts={ts} seed={seed}: valid={r['valid']} pts={r['points']:.6f} int={r['int_ms']:.2f}ms wall={r['wall_ms']:.2f}ms", file=sys.stderr, flush=True)
                    new_out.append((nm, r))
                results_map[(sp, os.path.basename(path), ts, seed)] = new_out

        # Write deterministic ordered CSVs.
        csv_suffix = "tightb_old" if mode_split == "tightb_old" else "ilv"
        files_csv = {}
        for nm, _ in exes:
            p = os.path.join(ROOT, "results", f"{prefix}_{csv_suffix}_{nm}.csv")
            f = open(p, "w", encoding="utf-8", newline="\n")
            f.write("split,instance,family,n,ts,seed,valid,points,ips,int_ms,wall_ms,stats\n")
            files_csv[nm] = f
        try:
            for _, _, path, sp, ts, seed, _ in tasks:
                base_nm = os.path.basename(path)
                for nm, r in results_map[(sp, base_nm, ts, seed)]:
                    files_csv[nm].write(
                        f"{r['split']},{r['instance']},{r['family']},{r['n']},{r['ts']},{r['seed']},{r['valid']},{r['points']:.6f},{r['ips']:.0f},{r['int_ms']:.2f},{r['wall_ms']:.2f},{r['stats']}\n"
                    )
        finally:
            for f in files_csv.values():
                f.close()

        base_nm = exes[0][0]
        base_csv = os.path.join(ROOT, "results", f"{prefix}_{csv_suffix}_{base_nm}.csv")
        if mode_split != "tightb_old":
            log_rows = []
            for nm, _ in exes[1:]:
                cand_csv = os.path.join(ROOT, "results", f"{prefix}_{csv_suffix}_{nm}.csv")
                stats = summarize_paired(cand_csv, base_csv, f"{prefix}_{nm}")
                for (sp, ts), (vc, rt, bm, cm, md, se, bi, ci) in sorted(stats.items()):
                    status = "VALID" if vc == rt else "INVALID"
                    log_rows.append((f"{prefix}_{nm}", f"{sp}_ts{ts}", "all500", status, cm))
                    log_rows.append((f"{prefix}_{base_nm}", f"{sp}_ts{ts}", "all500", "VALID", bm))
            append_log_csv(log_rows)
    finally:
        for _, ex in exes:
            if os.path.exists(ex):
                try:
                    os.remove(ex)
                except OSError:
                    pass


def main():
    mode = sys.argv[1]
    if mode == "baseline":
        run_baseline(sys.argv[2], sys.argv[3])
    elif mode == "noise":
        run_noise(sys.argv[2], sys.argv[3])
    elif mode == "abba_ips":
        run_abba_ips(sys.argv[2], sys.argv[3], sys.argv[4])
    elif mode == "interleaved":
        # interleaved <prefix> <val500|train500|all500|tightb_old> <workers> <name1:cpp1> <name2:cpp2> ...
        prefix = sys.argv[2]
        mode_split = sys.argv[3]
        workers = min(4, int(sys.argv[4]))
        specs = [s.split(":", 1) for s in sys.argv[5:]]
        run_interleaved_job(prefix, mode_split, workers, specs)
    elif mode == "compare":
        summarize_paired(sys.argv[2], sys.argv[3], sys.argv[4])
    elif mode == "pooled_tightb":
        pooled_tightb_summary(sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5])
    else:
        raise ValueError(f"Unknown mode: {mode}")


if __name__ == "__main__":
    main()
