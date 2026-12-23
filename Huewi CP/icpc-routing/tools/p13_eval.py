#!/usr/bin/env python3
"""Paired interleaved evaluation with ips and move-stat logging for Phase 13."""

import concurrent.futures
import csv
import glob
import math
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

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
    proc = subprocess.Popen(
        cmd,
        stdin=subprocess.PIPE if stdin_bytes is not None else subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        env=env,
    )
    try:
        out, err = proc.communicate(input=stdin_bytes, timeout=timeout_s)
        return proc.returncode, out, err, False
    except subprocess.TimeoutExpired:
        proc.kill()
        out, err = proc.communicate()
        return -1, out, err, True


def eval_single(args):
    exe, scorer, path, split, ts, seed, tag, idx = args
    env = dict(os.environ, TIME_SCALE=str(ts))
    with open(path, "rb") as f:
        raw = f.read()
    rc, out, err_b, timed_out = -1, b"", b"", False
    for attempt in range(3):
        rc, out, err_b, timed_out = run_cmd_killable(
            [exe, "--seed", str(seed)], stdin_bytes=raw, env=env, timeout_s=20.0
        )
        if not timed_out:
            break
        print(
            f"[WARN] timeout attempt {attempt + 1} on {exe} {os.path.basename(path)} ts={ts} seed={seed}",
            file=sys.stderr,
            flush=True,
        )
    if timed_out:
        raise TimeoutError(f"{exe} timed out on {path} ts={ts} seed={seed} after 3 attempts")

    tmp = f"{path}.{tag}_{idx}.tmp"
    with open(tmp, "wb") as f:
        f.write(out)
    sc_rc, sc_out, _, sc_to = run_cmd_killable([scorer, path, tmp], timeout_s=15.0)
    sc = sc_out.decode(errors="replace").strip() if not sc_to and sc_rc == 0 else ""
    try:
        os.remove(tmp)
    except OSError:
        pass

    err = err_b.decode("utf-8", errors="replace")
    m_ips = re.search(r"ips=([0-9.]+)", err)
    ips = float(m_ips.group(1)) if m_ips else 0.0
    m_tm = re.search(r"time_ms=([0-9.]+)", err)
    time_ms = float(m_tm.group(1)) if m_tm else 0.0
    m_n = re.search(r"N=(\d+)", err)
    n_val = int(m_n.group(1)) if m_n else 0
    m_st = re.search(r"stats\[([^\]]+)\]", err)
    stats_str = m_st.group(1).replace(" ", ";") if m_st else ""

    valid = ("VALID" in sc and "INVALID" not in sc and rc == 0)
    mp = re.search(r"points=([0-9.eE+-]+)", sc)
    pts = float(mp.group(1)) if (valid and mp) else 0.0
    base = os.path.basename(path)
    fam = base.split("_")[0]
    return (split, base, fam, n_val, ts, seed, valid, pts, ips, time_ms, stats_str)


def load_csv(path):
    data = {}
    with open(path, "r", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            key = (row["split"], row["instance"], float(row["ts"]), int(row["seed"]))
            data[key] = (
                row["family"],
                int(row["n"]),
                row["valid"] == "True",
                float(row["points"]),
                float(row["ips"]),
                row.get("stats", ""),
            )
    return data


def summarize_paired(cand_csv, base_csv, name):
    cand = load_csv(cand_csv)
    base = load_csv(base_csv)
    print(f"\n==================== {name} vs BASELINE ====================")
    splits = [sp for sp in ("val", "train") if any(k[0] == sp for k in cand)]
    for split in splits:
        for ts in (1.0, 0.5):
            insts = sorted(set(k[1] for k in cand if k[0] == split and k[2] == ts))
            if not insts:
                continue
            rows = []
            all_valid_c = 0
            all_valid_b = 0
            total_runs = 0
            for inst in insts:
                fam, n_val, _, _, _, _ = cand[(split, inst, ts, 1)]
                c_vals, b_vals, c_ips, b_ips = [], [], [], []
                for sd in (1, 2):
                    _, _, vc, pc, ipsc, _ = cand[(split, inst, ts, sd)]
                    _, _, vb, pb, ipsb, _ = base[(split, inst, ts, sd)]
                    all_valid_c += int(vc)
                    all_valid_b += int(vb)
                    total_runs += 1
                    c_vals.append(pc)
                    b_vals.append(pb)
                    c_ips.append(ipsc)
                    b_ips.append(ipsb)
                cm = sum(c_vals) / len(c_vals)
                bm = sum(b_vals) / len(b_vals)
                ci = sum(c_ips) / len(c_ips)
                bi = sum(b_ips) / len(b_ips)
                rows.append((inst, fam, n_val, bm, cm, cm - bm, bi, ci))

            print(f"\n--- {split.upper()} (TIME_SCALE={ts}) valid={all_valid_c}/{total_runs} (base={all_valid_b}/{total_runs}) ---")
            print(f"{'Family':<18} {'Cnt':>3} {'BaseMean':>10} {'CandMean':>10} {'Diff':>10} {'SE':>8} {'BaseIPS':>10} {'CandIPS':>10} {'IPS%':>7}")
            fams = sorted(set(r[1] for r in rows))
            for fam in fams:
                sub = [r for r in rows if r[1] == fam]
                n = len(sub)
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
                ("N=30", [r for r in rows if r[2] == 30]),
                ("N=150", [r for r in rows if r[2] == 150]),
                ("N=500", [r for r in rows if r[2] == 500]),
            ]:
                if not sub:
                    continue
                n = len(sub)
                bm = sum(r[3] for r in sub) / n
                cm = sum(r[4] for r in sub) / n
                diffs = [r[5] for r in sub]
                md = sum(diffs) / n
                se = math.sqrt(sum((x - md) ** 2 for x in diffs) / max(1, n - 1) / n) if n > 1 else 0.0
                bi = sum(r[6] for r in sub) / n
                ci = sum(r[7] for r in sub) / n
                ipct = (100.0 * (ci - bi) / bi) if bi > 0 else 0.0
                print(f"{label:<18} {n:>3} {bm:>10.6f} {cm:>10.6f} {md:>+10.6f} {se:>8.6f} {bi:>10,.0f} {ci:>10,.0f} {ipct:>+6.1f}%")

            # Aggregated move stats if logged
            mv_totals = {}
            mv_order = []
            for inst in insts:
                for sd in (1, 2):
                    st_s = cand[(split, inst, ts, sd)][5]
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
                        for idx_v, val_v in enumerate(nums):
                            mv_totals[k][idx_v] += val_v
            if mv_totals:
                print(f"Move stats ({split} ts={ts}):")
                for k in mv_order:
                    v = mv_totals[k]
                    if len(v) >= 4:
                        print(f"  {k:<6s}: prop={v[0]:>13,}  feas={v[1]:>13,} ({100.0*v[1]/max(1,v[0]):5.1f}%)  acc={v[2]:>11,} ({100.0*v[2]/max(1,v[1]):5.2f}%)  newbest={v[3]:>8,}")
                    else:
                        print(f"  {k:<6s}: prop={v[0]:>13,}  feas={v[1]:>13,} ({100.0*v[1]/max(1,v[0]):5.1f}%)  acc={v[2]:>11,}")


def pooled_tightb_summary(pool_csv, base_csv, cand_csv):
    b_vt = load_csv(base_csv)
    c_vt = load_csv(cand_csv)
    pool_rows = list(csv.DictReader(open(pool_csv, "r", encoding="utf-8")))
    print("\n=== POOLED tightB SUMMARY (val + train + pool30) ===")
    for ts in (1.0, 0.5):
        per_inst = []
        vt_insts = sorted(set((k[0], k[1]) for k in b_vt if k[2] == ts and k[1].startswith("tightB")))
        for sp, inst in vt_insts:
            fam = inst.split("_")[0]
            bm = sum(b_vt[(sp, inst, ts, sd)][3] for sd in (1, 2)) / 2.0
            cm = sum(c_vt[(sp, inst, ts, sd)][3] for sd in (1, 2)) / 2.0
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
    if mode == "compare":
        summarize_paired(sys.argv[2], sys.argv[3], sys.argv[4])
        return
    if mode == "pooled":
        pooled_tightb_summary(sys.argv[2], sys.argv[3], sys.argv[4])
        return

    if mode == "interleaved":
        # interleaved <prefix> <split: val|train|all> <workers> <name1:cpp1> <name2:cpp2> ...
        prefix = sys.argv[2]
        split_arg = sys.argv[3]
        workers = int(sys.argv[4])
        specs = [s.split(":", 1) for s in sys.argv[5:]]
        scorer = os.path.join(ROOT, "tools", "my_scorer.exe")
        exes = []
        for nm, cpp in specs:
            cpp_abs = cpp if os.path.isabs(cpp) else os.path.join(ROOT, cpp)
            ex = os.path.join(ROOT, "src", f".ilv_{prefix}_{nm}.exe")
            subprocess.run(["g++", "-O2", "-std=c++17", "-static", "-Wall", "-Wextra", "-DDEBUG", cpp_abs, "-o", ex], check=True)
            exes.append((nm, ex))

        splits = []
        if split_arg in ("val", "all"):
            splits.append(("val", os.path.join(ROOT, "data", "val")))
        if split_arg in ("train", "all"):
            splits.append(("train", os.path.join(ROOT, "data", "train")))

        tasks = []
        idx = 0
        for sp, folder in splits:
            for path in sorted(glob.glob(os.path.join(folder, "*.in"))):
                for ts in (1.0, 0.5):
                    for seed in (1, 2):
                        tasks.append((exes, scorer, path, sp, ts, seed, idx))
                        idx += 1

        def run_tuple(args):
            ex_list, sc_bin, path, sp, ts, seed, tid = args
            out = []
            for nm, ex in ex_list:
                _, base_nm, fam, n_val, _, _, v, pts, ips, tm, stats_str = eval_single(
                    (ex, sc_bin, path, sp, ts, seed, f"ilv_{prefix}_{nm}", tid)
                )
                out.append((nm, sp, base_nm, fam, n_val, ts, seed, v, pts, ips, tm, stats_str))
            return out

        files_csv = {}
        for nm, _ in exes:
            p = os.path.join(ROOT, "results", f"{prefix}_ilv_{nm}.csv")
            f = open(p, "w", encoding="utf-8", newline="\n")
            f.write("split,instance,family,n,ts,seed,valid,points,ips,time_ms,stats\n")
            files_csv[nm] = f
        try:
            with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
                done = 0
                for res_list in pool.map(run_tuple, tasks):
                    for nm, sp, base_nm, fam, n_val, ts, sd, v, pts, ips, tm, stats_str in res_list:
                        files_csv[nm].write(f"{sp},{base_nm},{fam},{n_val},{ts},{sd},{v},{pts:.6f},{ips:.0f},{tm:.2f},{stats_str}\n")
                    for f in files_csv.values():
                        f.flush()
                    done += 1
                    if done % 30 == 0 or done == len(tasks):
                        print(f"[PROGRESS] {done}/{len(tasks)} tuples", file=sys.stderr, flush=True)
        finally:
            for f in files_csv.values():
                f.close()
            for _, ex in exes:
                if os.path.exists(ex):
                    try:
                        os.remove(ex)
                    except OSError:
                        pass

        base_nm = exes[0][0]
        base_path = os.path.join(ROOT, "results", f"{prefix}_ilv_{base_nm}.csv")
        for nm, _ in exes[1:]:
            cand_path = os.path.join(ROOT, "results", f"{prefix}_ilv_{nm}.csv")
            summarize_paired(cand_path, base_path, f"ILV_{prefix}_{nm}")
        return

    if mode == "pool":
        # pool <prefix> <workers> <base_cpp> <cand_cpp>
        prefix = sys.argv[2]
        workers = int(sys.argv[3])
        base_cpp = sys.argv[4]
        cand_cpp = sys.argv[5]
        base_abs = base_cpp if os.path.isabs(base_cpp) else os.path.join(ROOT, base_cpp)
        cand_abs = cand_cpp if os.path.isabs(cand_cpp) else os.path.join(ROOT, cand_cpp)
        scorer = os.path.join(ROOT, "tools", "my_scorer.exe")
        ex_b = os.path.join(ROOT, "src", f".ilv_{prefix}_pool_base.exe")
        ex_c = os.path.join(ROOT, "src", f".ilv_{prefix}_pool_cand.exe")
        subprocess.run(["g++", "-O2", "-std=c++17", "-static", "-Wall", "-Wextra", "-DDEBUG", base_abs, "-o", ex_b], check=True)
        subprocess.run(["g++", "-O2", "-std=c++17", "-static", "-Wall", "-Wextra", "-DDEBUG", cand_abs, "-o", ex_c], check=True)

        paths = sorted(glob.glob(os.path.join(ROOT, "data", "tightB100_pool", "*.in")))
        tasks = []
        idx = 0
        for p in paths:
            for ts in (1.0, 0.5):
                for sd in (1, 2):
                    tasks.append((p, ts, sd, idx))
                    idx += 1

        def run_tuple(args):
            p, ts, sd, tid = args
            _, base, _, nv, _, _, vb, pb, ib, _, _ = eval_single((ex_b, scorer, p, "pool", ts, sd, f"{prefix}_pb", tid))
            _, _, _, _, _, _, vc, pc, ic, _, _ = eval_single((ex_c, scorer, p, "pool", ts, sd, f"{prefix}_pc", tid))
            return (base, nv, ts, sd, vb, pb, ib, vc, pc, ic)

        out_csv = os.path.join(ROOT, "results", f"{prefix}_pool30.csv")
        rows = []
        try:
            with open(out_csv, "w", encoding="utf-8", newline="\n") as f:
                w = csv.writer(f)
                w.writerow(["instance", "n", "ts", "seed", "base_valid", "base_points", "base_ips", "cand_valid", "cand_points", "cand_ips"])
                with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as ex:
                    for res in ex.map(run_tuple, tasks):
                        rows.append(res)
                        w.writerow([res[0], res[1], res[2], res[3], res[4], f"{res[5]:.6f}", f"{res[6]:.0f}", res[7], f"{res[8]:.6f}", f"{res[9]:.0f}"])
                        f.flush()
        finally:
            for ex in (ex_b, ex_c):
                if os.path.exists(ex):
                    try:
                        os.remove(ex)
                    except OSError:
                        pass

        for ts in (1.0, 0.5):
            sub = [r for r in rows if r[2] == ts]
            insts = sorted(set(r[0] for r in sub))
            vb_cnt = sum(1 for r in sub if r[4])
            vc_cnt = sum(1 for r in sub if r[7])
            diffs, b_means, c_means = [], [], []
            by_n = {30: [], 150: [], 500: []}
            for inst in insts:
                rs = [r for r in sub if r[0] == inst]
                bm = sum(r[5] for r in rs) / len(rs)
                cm = sum(r[8] for r in rs) / len(rs)
                d = cm - bm
                b_means.append(bm)
                c_means.append(cm)
                diffs.append(d)
                by_n[rs[0][1]].append(d)
            n = len(diffs)
            md = sum(diffs) / n
            se = math.sqrt(sum((x - md) ** 2 for x in diffs) / max(1, n - 1) / n)
            print(f"\nPOOL30 tightB100 (ts={ts}): valid base={vb_cnt}/{len(sub)} cand={vc_cnt}/{len(sub)} BaseMean={sum(b_means)/n:.6f} CandMean={sum(c_means)/n:.6f} Diff={md:+.6f} +/- {se:.6f}")
            for nv in (30, 150, 500):
                ds = by_n[nv]
                m = sum(ds) / len(ds)
                s = math.sqrt(sum((x - m) ** 2 for x in ds) / max(1, len(ds) - 1) / len(ds))
                print(f"  N={nv:3d} (cnt={len(ds)}): Diff={m:+.6f} +/- {s:.6f}")


if __name__ == "__main__":
    main()
