#!/usr/bin/env python3
import concurrent.futures
import glob
import math
import os
import re
import subprocess
import sys


def exact_cost(lines, perm_1idx):
    hdr = lines[0].split()
    n = int(hdr[0])
    l0 = int(hdr[1])
    o_vals, pin_vals, pout_vals = [], [], []
    for i in range(1, n + 1):
        parts = lines[i].split()
        o_vals.append(int(parts[1]))
        pin_vals.append(int(parts[2]))
        pout_vals.append(int(parts[3]))
    t = l0
    c = 0
    for a1 in perm_1idx:
        u = a1 - 1
        c += pin_vals[u] * t + pout_vals[u] * o_vals[u]
        t += o_vals[u]
    return c


def parse_q_u(lines):
    n = int(lines[0].split()[0])
    q_m = 0
    for i in range(1, n + 1):
        s = lines[i].split()[0]
        if "." in s:
            ip, fp = s.split(".")
            fp = (fp + "000")[:3]
            q_m += int(ip) * 1000 + int(fp)
        else:
            q_m += int(s) * 1000
    u_m = q_m + 100000 * (n - 1)
    return q_m / 1000.0, u_m / 1000.0


def run_one(args):
    solve_exe, mincost_exe, scorer, path, idx = args
    raw = open(path, "rb").read()
    lines = raw.decode("utf-8").splitlines()
    b_val = int(lines[0].split()[2])
    q_val, u_val = parse_q_u(lines)

    # Full solve
    rs_sol = subprocess.run([solve_exe], input=raw, capture_output=True)
    tmp_s = f"{path}.sol_{idx}.tmp"
    with open(tmp_s, "wb") as f:
        f.write(rs_sol.stdout)
    sc = subprocess.run([scorer, path, tmp_s], capture_output=True, text=True).stdout.strip()
    try:
        os.remove(tmp_s)
    except OSError:
        pass
    valid_s = ("VALID" in sc and "INVALID" not in sc)
    cost = int(re.search(r"cost=(\d+)", sc).group(1))
    g_val = float(re.search(r"G=([0-9.eE+-]+)", sc).group(1))
    e_val = float(re.search(r"E=([0-9.eE+-]+)", sc).group(1))
    real_pts = float(re.search(r"points=([0-9.eE+-]+)", sc).group(1)) if valid_s else 0.0

    # MinCost 1.5s
    rs_mc = subprocess.run([mincost_exe], input=raw, capture_output=True)
    perm_mc = [int(x) for x in rs_mc.stdout.decode().strip().split()]
    tmp_m = f"{path}.mc_{idx}.tmp"
    with open(tmp_m, "wb") as f:
        f.write(rs_mc.stdout)
    sc_m = subprocess.run([scorer, path, tmp_m], capture_output=True, text=True).stdout.strip()
    try:
        os.remove(tmp_m)
    except OSError:
        pass
    c_min = exact_cost(lines, perm_mc)
    valid_mc = ("VALID" in sc_m and "INVALID" not in sc_m)

    hyp_pts = 100.0 * ((q_val + g_val) / u_val) * math.exp(-c_min / b_val) * math.exp(-0.002 * e_val)
    headroom = hyp_pts - real_pts
    base = os.path.basename(path)
    fam = base.split("_")[0]
    return (base, fam, valid_s, valid_mc, cost, c_min, b_val, cost / b_val, c_min / b_val, real_pts, hyp_pts, headroom)


def main():
    solve_exe = sys.argv[1]
    mincost_exe = sys.argv[2]
    workers = int(sys.argv[3]) if len(sys.argv) > 3 else 2
    scorer = "icpc-routing/tools/my_scorer.exe"
    files = sorted(glob.glob("icpc-routing/data/val/*.in"))
    tasks = [(solve_exe, mincost_exe, scorer, p, i) for i, p in enumerate(files)]

    rows = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as ex:
        for res in ex.map(run_one, tasks):
            rows.append(res)

    out_csv = "icpc-routing/results/p6_headroom.csv"
    with open(out_csv, "w", encoding="utf-8", newline="\n") as f:
        f.write("instance,family,valid_sol,valid_mc,cost,c_min,B,cost_ratio,cmin_ratio,real_score,hyp_score,headroom\n")
        for r in rows:
            f.write(f"{r[0]},{r[1]},{r[2]},{r[3]},{r[4]},{r[5]},{r[6]},{r[7]:.6f},{r[8]:.6f},{r[9]:.6f},{r[10]:.6f},{r[11]:.6f}\n")

    print(f"{'Instance':<30} {'Cost':>15} {'C_min':>15} {'Cost/B':>8} {'Cmin/B':>8} {'Score':>9} {'Headroom':>9}")
    for r in rows:
        print(f"{r[0]:<30} {r[4]:>15} {r[5]:>15} {r[7]:>8.5f} {r[8]:>8.5f} {r[9]:>9.5f} {r[11]:>+9.5f}")

    fams = sorted(set(r[1] for r in rows))
    print("\nPer-Family Summary:")
    print(f"{'Family':<18} {'Cnt':>3} {'MeanScore':>10} {'MeanHeadroom':>13} {'MeanCost/B':>11} {'MeanCmin/B':>11}")
    for fam in fams:
        sub = [r for r in rows if r[1] == fam]
        n = len(sub)
        ms = sum(r[9] for r in sub) / n
        mh = sum(r[11] for r in sub) / n
        mcb = sum(r[7] for r in sub) / n
        mmb = sum(r[8] for r in sub) / n
        print(f"{fam:<18} {n:>3} {ms:>10.6f} {mh:>+13.6f} {mcb:>11.5f} {mmb:>11.5f}")

    n = len(rows)
    ms = sum(r[9] for r in rows) / n
    mh = sum(r[11] for r in rows) / n
    mcb = sum(r[7] for r in rows) / n
    mmb = sum(r[8] for r in rows) / n
    print(f"{'OVERALL':<18} {n:>3} {ms:>10.6f} {mh:>+13.6f} {mcb:>11.5f} {mmb:>11.5f}")


if __name__ == "__main__":
    main()
