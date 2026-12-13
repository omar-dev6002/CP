#!/usr/bin/env python3
import concurrent.futures
import glob
import math
import os
import re
import subprocess
import sys


def run_one(args):
    exe, scorer, path, idx = args
    with open(path, "rb") as f:
        inp = f.read()
    r = subprocess.run([exe], input=inp, capture_output=True)
    tmp = f"{path}.cdist_{idx}.tmp"
    with open(tmp, "wb") as f:
        f.write(r.stdout)
    rs = subprocess.run([scorer, path, tmp], capture_output=True, text=True)
    try:
        os.remove(tmp)
    except OSError:
        pass
    out = rs.stdout.strip()
    valid = ("VALID" in out and "INVALID" not in out)
    mc = re.search(r"cost=(\d+)", out)
    mb = re.search(r"B=(\d+)", out)
    mp = re.search(r"points=([0-9.eE+-]+)", out)
    cost = int(mc.group(1)) if mc else -1
    b = int(mb.group(1)) if mb else 1
    pts = float(mp.group(1)) if (valid and mp) else 0.0
    ratio = cost / b if b > 0 else 0.0
    return (os.path.basename(path), valid, cost, b, ratio, pts)


def main():
    exe = sys.argv[1]
    folder = sys.argv[2]
    workers = int(sys.argv[3]) if len(sys.argv) > 3 else 4
    scorer = "icpc-routing/tools/my_scorer.exe"
    files = sorted(glob.glob(os.path.join(folder, "*.in")))
    tasks = [(exe, scorer, p, i) for i, p in enumerate(files)]
    rows = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as ex:
        for res in ex.map(run_one, tasks):
            rows.append(res)

    print(f"{'Instance':<32} {'Valid':>5} {'Cost':>16} {'B':>16} {'Cost/B':>9} {'Points':>10}")
    for name, valid, cost, b, ratio, pts in rows:
        print(f"{name:<32} {str(valid):>5} {cost:>16} {b:>16} {ratio:>9.6f} {pts:>10.6f}")

    buckets = [
        ("<0.5", lambda x: x < 0.5),
        ("0.5-0.8", lambda x: 0.5 <= x < 0.8),
        ("0.8-0.95", lambda x: 0.8 <= x < 0.95),
        ("0.95-0.99", lambda x: 0.95 <= x < 0.99),
        ("0.99-1.0", lambda x: 0.99 <= x <= 1.0 + 1e-12),
    ]
    print("\nBucket Summary:")
    print(f"{'Bucket':<12} {'Count':>6} {'AvgPts':>12} {'AvgExpCostB':>14}")
    for label, pred in buckets:
        sub = [r for r in rows if pred(r[4])]
        cnt = len(sub)
        avg_pts = sum(r[5] for r in sub) / cnt if cnt else 0.0
        avg_ec = sum(math.exp(-r[4]) for r in sub) / cnt if cnt else 0.0
        print(f"{label:<12} {cnt:>6} {avg_pts:>12.6f} {avg_ec:>14.6f}")
    over = [r for r in rows if r[4] > 1.0 + 1e-12]
    print(f"Over 1.0 count: {len(over)}, Overall Valid: {sum(1 for r in rows if r[1])}/{len(rows)}, Overall AvgPts: {sum(r[5] for r in rows)/len(rows):.6f}")


if __name__ == "__main__":
    main()
