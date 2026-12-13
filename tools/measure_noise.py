#!/usr/bin/env python3
import concurrent.futures
import math
import os
import re
import subprocess
import sys

INSTANCES = [
    "icpc-routing/data/val/loose_n30_s3.in",
    "icpc-routing/data/val/risk-heavy_n30_s3.in",
    "icpc-routing/data/val/dense-dag_n30_s3.in",
    "icpc-routing/data/val/tightB100_n30_s2.in",
    "icpc-routing/data/val/tight_n150_s3.in",
    "icpc-routing/data/val/gain-heavy_n150_s3.in",
    "icpc-routing/data/val/narrow-intervals_n150_s3.in",
    "icpc-routing/data/val/tightB101_n150_s2.in",
    "icpc-routing/data/val/cost-heavy_n500_s3.in",
    "icpc-routing/data/val/wide-intervals_n500_s3.in",
    "icpc-routing/data/val/maxvals_n500_s3.in",
    "icpc-routing/data/val/tightB105_n500_s2.in",
]

SEEDS = [
    88172645463325252,
    12345678901234567,
    98765432109876543,
    11111111111111111,
    22222222222222223,
    33333333333333331,
    44444444444444447,
    55555555555555559,
]


def run_one(args):
    exe, scorer, path, seed, idx = args
    with open(path, "rb") as f:
        inp = f.read()
    r = subprocess.run([exe, "--seed", str(seed)], input=inp, capture_output=True)
    tmp_out = f"{path}.noise_{idx}.tmp"
    with open(tmp_out, "wb") as f:
        f.write(r.stdout)
    rs = subprocess.run([scorer, path, tmp_out], capture_output=True, text=True)
    try:
        os.remove(tmp_out)
    except OSError:
        pass
    out = rs.stdout.strip()
    valid = ("VALID" in out and "INVALID" not in out)
    m = re.search(r"points=([0-9.eE+-]+)", out)
    pts = float(m.group(1)) if (valid and m) else 0.0
    return (path, seed, valid, pts)


def main():
    exe = sys.argv[1]
    workers = int(sys.argv[2]) if len(sys.argv) > 2 else 2
    scorer = "icpc-routing/tools/my_scorer.exe"
    tasks = []
    idx = 0
    for p in INSTANCES:
        for s in SEEDS:
            tasks.append((exe, scorer, p, s, idx))
            idx += 1

    rows = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as ex:
        for res in ex.map(run_one, tasks):
            rows.append(res)

    by_inst = {p: [] for p in INSTANCES}
    for p, s, v, pts in rows:
        by_inst[p].append((v, pts))

    stds = []
    rms_sq = []
    print(f"{'Instance':<32} {'Valid':>6} {'Mean':>10} {'StdDev':>10} {'Min':>10} {'Max':>10}")
    for p in INSTANCES:
        vals = [pts for _, pts in by_inst[p]]
        v_cnt = sum(1 for v, _ in by_inst[p] if v)
        mean = sum(vals) / len(vals)
        var = sum((x - mean) ** 2 for x in vals) / (len(vals) - 1)
        sd = math.sqrt(var)
        stds.append(sd)
        rms_sq.append(var)
        print(f"{os.path.basename(p):<32} {v_cnt:>3}/{len(vals):<2} {mean:>10.6f} {sd:>10.6f} {min(vals):>10.6f} {max(vals):>10.6f}")

    mean_sd = sum(stds) / len(stds)
    rms_sd = math.sqrt(sum(rms_sq) / len(rms_sq))
    val_n = 90
    suite_noise_rms = rms_sd / math.sqrt(val_n)
    suite_noise_mean = mean_sd / math.sqrt(val_n)
    print(f"\nAvg per-instance StdDev: {mean_sd:.6f}")
    print(f"RMS per-instance StdDev: {rms_sd:.6f}")
    print(f"Estimated val-suite (N=90) avg noise (RMS/sqrt(90)): {suite_noise_rms:.6f}")
    print(f"Estimated val-suite (N=90) avg noise (mean_sd/sqrt(90)): {suite_noise_mean:.6f}")


if __name__ == "__main__":
    main()
