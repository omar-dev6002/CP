#!/usr/bin/env python3
"""Evaluate src/solve.cpp on data/planted/ at TIME_SCALE=1.0 and 0.5."""

import concurrent.futures
import csv
import glob
import math
import os
import re
import subprocess
import sys
from collections import defaultdict


def run_cmd_killable(cmd, stdin_bytes=None, env=None, timeout_s=15.0):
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


def parse_opt(opt_path):
    d = {}
    with open(opt_path, "r", encoding="utf-8") as f:
        for line in f:
            if "=" in line:
                k, v = line.strip().split("=", 1)
                d[k] = float(v)
    return d


def eval_one(args):
    exe, scorer, path, ts, idx = args
    raw = open(path, "rb").read()
    env = dict(os.environ, TIME_SCALE=str(ts))
    rc, out, _, timed_out = -1, b"", b"", False
    for _ in range(3):
        rc, out, _, timed_out = run_cmd_killable([exe, "--seed", "1"], stdin_bytes=raw, env=env, timeout_s=15.0)
        if not timed_out:
            break
    if timed_out:
        raise TimeoutError(f"Timeout on {path} ts={ts}")

    tmp = f"{path}.p11b_{idx}.tmp"
    with open(tmp, "wb") as f:
        f.write(out)
    sc_rc, sc_out, _, sc_to = run_cmd_killable([scorer, path, tmp], timeout_s=15.0)
    sc = sc_out.decode(errors="replace").strip() if not sc_to and sc_rc == 0 else ""
    try:
        os.remove(tmp)
    except OSError:
        pass

    valid = ("VALID" in sc and "INVALID" not in sc and rc == 0)
    pts = float(re.search(r"points=([0-9.eE+-]+)", sc).group(1)) if (valid and re.search(r"points=([0-9.eE+-]+)", sc)) else 0.0
    cost = int(re.search(r"cost=([0-9]+)", sc).group(1)) if re.search(r"cost=([0-9]+)", sc) else 0
    b_val = int(re.search(r"B=([0-9]+)", sc).group(1)) if re.search(r"B=([0-9]+)", sc) else 1
    g_val = float(re.search(r"G=([0-9.eE+-]+)", sc).group(1)) if re.search(r"G=([0-9.eE+-]+)", sc) else 0.0
    e_val = float(re.search(r"E=([0-9.eE+-]+)", sc).group(1)) if re.search(r"E=([0-9.eE+-]+)", sc) else 0.0

    # Parse hidden order H and planted pairs, plus Q sum from .in.
    stem = path[:-3]
    opt = parse_opt(stem + ".opt")
    h_perm = [int(x) for x in open(stem + ".hid", "r", encoding="utf-8").read().split()]
    planted_pairs = {(h_perm[k], h_perm[k + 1]) for k in range(len(h_perm) - 1)}

    sol_tokens = out.decode(errors="replace").split()
    sol_perm = [int(x) for x in sol_tokens] if len(sol_tokens) == len(h_perm) else []
    hits = sum(1 for k in range(len(sol_perm) - 1) if (sol_perm[k], sol_perm[k + 1]) in planted_pairs)
    pair_share = hits / max(1, len(planted_pairs))

    # Compute (Q+G)/U from opt_points = 100 * 1.0 * cost_factor(H) * 1.0 and actual cost/e/pts,
    # and also directly from input Q lines.
    toks = raw.decode(errors="replace").split()
    n = int(toks[0])
    q_sum = sum(float(toks[3 + 4 * i]) for i in range(n))
    u_val = q_sum + 100.0 * (n - 1)
    qg_frac = (q_sum + g_val) / u_val if u_val > 0 else 0.0
    cost_fac = math.exp(-cost / float(b_val)) if valid else 0.0
    risk_fac = math.exp(-0.002 * e_val) if valid else 0.0

    base = os.path.basename(path)
    # planted_n{n}_{density}_{width}_{bfac}_s{sid}.in
    parts = base[:-3].split("_")
    combo = f"{parts[1]}_{parts[2]}_{parts[3]}_{parts[4]}"
    opt_pts = opt["opt_points"]
    ratio = pts / opt_pts if opt_pts > 0 else 0.0
    return (
        base, combo, parts[1], parts[2], parts[3], parts[4], ts, valid,
        pts, opt_pts, ratio, qg_frac, cost_fac, risk_fac,
        opt["qg_frac"], opt["cost_factor"], opt["risk_factor"], pair_share,
    )


def main():
    src_cpp = sys.argv[1] if len(sys.argv) > 1 else "src/solve.cpp"
    out_csv = sys.argv[2] if len(sys.argv) > 2 else "results/p11b_planted.csv"
    exe = "src/.p11b_solve.exe"
    scorer = "tools/my_scorer.exe"
    subprocess.run(["g++", "-O2", "-std=c++17", "-static", "-Wall", "-Wextra", src_cpp, "-o", exe], check=True)

    paths = sorted(glob.glob("data/planted/*.in"))
    tasks = []
    idx = 0
    for ts in (1.0, 0.5):
        for p in paths:
            tasks.append((exe, scorer, p, ts, idx))
            idx += 1

    rows = []
    try:
        with open(out_csv, "w", encoding="utf-8", newline="\n") as f:
            w = csv.writer(f)
            w.writerow([
                "instance", "combo", "n_tag", "density", "width", "b_factor", "ts", "valid",
                "points", "opt_points", "ratio", "qg_frac", "cost_factor", "risk_factor",
                "opt_qg_frac", "opt_cost_factor", "opt_risk_factor", "pair_share",
            ])
            with concurrent.futures.ThreadPoolExecutor(max_workers=4) as ex:
                for res in ex.map(eval_one, tasks):
                    rows.append(res)
                    w.writerow(res)
                    f.flush()
    finally:
        if os.path.exists(exe):
            os.remove(exe)

    for ts in (1.0, 0.5):
        sub = [r for r in rows if r[6] == ts]
        val_cnt = sum(1 for r in sub if r[7])
        mean_rat = sum(r[10] for r in sub) / len(sub)
        min_rat = min(r[10] for r in sub)
        print(f"\n=== PLANTED SUMMARY ts={ts} valid={val_cnt}/{len(sub)} mean_ratio={mean_rat:.6f} min_ratio={min_rat:.6f} ===")
        by_combo = defaultdict(list)
        for r in sub:
            by_combo[r[1]].append(r)
        combo_stats = []
        for c in sorted(by_combo):
            rs = by_combo[c]
            mr = sum(x[10] for x in rs) / len(rs)
            mn = min(x[10] for x in rs)
            combo_stats.append((mr, mn, c, rs))
            flag = " [<0.99]" if mr < 0.99 else ""
            print(f"  {c:24s} mean={mr:.6f} min={mn:.6f}{flag}")

        combo_stats.sort(key=lambda x: x[0])
        print(f"\n--- WORST 5 COMBINATIONS (ts={ts}) ---")
        for mr, mn, c, rs in combo_stats[:5]:
            qg = sum(x[11] for x in rs) / len(rs)
            cf = sum(x[12] for x in rs) / len(rs)
            rf = sum(x[13] for x in rs) / len(rs)
            oqg = sum(x[14] for x in rs) / len(rs)
            ocf = sum(x[15] for x in rs) / len(rs)
            orf = sum(x[16] for x in rs) / len(rs)
            ps = sum(x[17] for x in rs) / len(rs)
            print(f"  {c:24s} ratio={mr:.6f} (min={mn:.6f}) | ours: qg={qg:.6f} cf={cf:.6f} rf={rf:.6f} | opt: qg={oqg:.6f} cf={ocf:.6f} rf={orf:.6f} | pair_share={ps:.4f}")


if __name__ == "__main__":
    main()
