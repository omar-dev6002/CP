#!/usr/bin/env python3
import glob
import math
import os
import re
import subprocess
import sys

def eval_run(exe, scorer, path, seed):
    with open(path, "rb") as f:
        inp = f.read()
    r = subprocess.run([exe, "--seed", str(seed)], input=inp, capture_output=True)
    tmp = path + ".paired.tmp"
    with open(tmp, "wb") as f:
        f.write(r.stdout)
    rs = subprocess.run([scorer, path, tmp], capture_output=True, text=True)
    try:
        os.remove(tmp)
    except OSError:
        pass
    out = rs.stdout.strip()
    valid = ("VALID" in out and "INVALID" not in out)
    mp = re.search(r"points=([0-9.eE+-]+)", out)
    mc = re.search(r"cost=(\d+)", out)
    pts = float(mp.group(1)) if (valid and mp) else 0.0
    cost = int(mc.group(1)) if mc else -1
    return valid, pts, cost

def main():
    cur_exe = sys.argv[1]
    fix_exe = sys.argv[2]
    scorer = "icpc-routing/tools/my_scorer.exe"
    files = sorted(glob.glob("icpc-routing/data/val/*.in"))
    out_csv = "icpc-routing/results/p6_paired_val.csv"

    rows = []
    with open(out_csv, "w", encoding="utf-8", newline="\n") as f:
        f.write("instance,family,cur_v1,cur_s1,fix_v1,fix_s1,cur_v2,cur_s2,fix_v2,fix_s2,diff1,diff2,diff_mean\n")
        for p in files:
            base = os.path.basename(p)
            fam = base.split("_")[0]
            cv1, cs1, _ = eval_run(cur_exe, scorer, p, 1)
            fv1, fs1, _ = eval_run(fix_exe, scorer, p, 1)
            cv2, cs2, _ = eval_run(cur_exe, scorer, p, 2)
            fv2, fs2, _ = eval_run(fix_exe, scorer, p, 2)
            d1 = fs1 - cs1
            d2 = fs2 - cs2
            dm = 0.5 * (fs1 + fs2) - 0.5 * (cs1 + cs2)
            rows.append((base, fam, cv1, cs1, fv1, fs1, cv2, cs2, fv2, fs2, d1, d2, dm))
            f.write(f"{base},{fam},{cv1},{cs1:.6f},{fv1},{fs1:.6f},{cv2},{cs2:.6f},{fv2},{fs2:.6f},{d1:.6f},{d2:.6f},{dm:.6f}\n")
            f.flush()

    fams = sorted(set(r[1] for r in rows))
    print(f"{'Family':<18} {'Cnt':>3} {'Cur_S1':>10} {'Fix_S1':>10} {'Cur_S2':>10} {'Fix_S2':>10} {'Fix-Cur':>10} {'SE':>8}")
    for fam in fams:
        sub = [r for r in rows if r[1] == fam]
        n = len(sub)
        c1 = sum(r[3] for r in sub) / n
        f1 = sum(r[5] for r in sub) / n
        c2 = sum(r[7] for r in sub) / n
        f2 = sum(r[9] for r in sub) / n
        dms = [r[12] for r in sub]
        md = sum(dms) / n
        se = math.sqrt(sum((x - md) ** 2 for x in dms) / max(1, n - 1) / n) if n > 1 else 0.0
        print(f"{fam:<18} {n:>3} {c1:>10.6f} {f1:>10.6f} {c2:>10.6f} {f2:>10.6f} {md:>+10.6f} {se:>8.6f}")

    n = len(rows)
    c1 = sum(r[3] for r in rows) / n
    f1 = sum(r[5] for r in rows) / n
    c2 = sum(r[7] for r in rows) / n
    f2 = sum(r[9] for r in rows) / n
    d1s = [r[10] for r in rows]
    d2s = [r[11] for r in rows]
    dms = [r[12] for r in rows]
    md1 = sum(d1s) / n
    se1 = math.sqrt(sum((x - md1) ** 2 for x in d1s) / (n - 1) / n)
    md2 = sum(d2s) / n
    se2 = math.sqrt(sum((x - md2) ** 2 for x in d2s) / (n - 1) / n)
    mdm = sum(dms) / n
    sem = math.sqrt(sum((x - mdm) ** 2 for x in dms) / (n - 1) / n)
    v_all = sum(1 for r in rows if r[2] and r[4] and r[6] and r[8])
    print(f"{'OVERALL':<18} {n:>3} {c1:>10.6f} {f1:>10.6f} {c2:>10.6f} {f2:>10.6f} {mdm:>+10.6f} {sem:>8.6f}")
    print(f"All-valid instances (4 runs each): {v_all}/{n}")
    print(f"Paired seed1 Fix-Cur = {md1:+.6f} +/- {se1:.6f} (SE)")
    print(f"Paired seed2 Fix-Cur = {md2:+.6f} +/- {se2:.6f} (SE)")
    print(f"Paired mean  Fix-Cur = {mdm:+.6f} +/- {sem:.6f} (SE)")

if __name__ == "__main__":
    main()
