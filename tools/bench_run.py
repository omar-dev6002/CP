#!/usr/bin/env python3
"""Windows-sandbox-safe sequential bench.sh equivalent at TIME_SCALE=1.0."""

import datetime
import glob
import os
import re
import subprocess
import sys
import time
from collections import defaultdict


def run_suite(tag, data_dir, src_cpp, exe_path, scorer_bin, log_csv):
    inputs = sorted(glob.glob(os.path.join(data_dir, "*.in")))
    if not inputs:
        raise FileNotFoundError(f"No .in files in {data_dir}")

    env = dict(os.environ, TIME_SCALE="1.0")
    ts_str = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    fam_pts = defaultdict(list)
    fam_val = defaultdict(int)
    total_pts = 0.0
    total_val = 0
    max_t = 0.0
    tmp_out = ".bench_py_tmp.out"

    print(f"\n=== BENCH {tag} ({data_dir}, {len(inputs)} instances, TIME_SCALE=1.0) ===", flush=True)
    rows_csv = []
    for path in inputs:
        base = os.path.basename(path)
        if base.startswith("sample"):
            fam = "sample"
        else:
            fam = re.sub(r"(_small|_n[0-9]+(_s[0-9]+)?|_[0-9]+)?\.in$", "", base)

        raw = open(path, "rb").read()
        t0 = time.perf_counter()
        proc = subprocess.Popen([exe_path], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env)
        try:
            out, err_b = proc.communicate(input=raw, timeout=7.0)
            rc = proc.returncode
            to = False
        except subprocess.TimeoutExpired:
            proc.kill()
            out, err_b = proc.communicate()
            rc = -1
            to = True
        wall_ms = (time.perf_counter() - t0) * 1000.0
        err = err_b.decode("utf-8", errors="replace")
        m_t = re.search(r"time_ms=([0-9.]+)", err)
        int_ms = float(m_t.group(1)) if m_t else wall_ms
        max_t = max(max_t, int_ms)

        status = "TLE" if (to or int_ms > 5000.0) else ("RE" if rc != 0 else "INVALID")
        pts = 0.0
        if not to and rc == 0 and int_ms <= 5000.0:
            with open(tmp_out, "wb") as f:
                f.write(out)
            sc = subprocess.run([scorer_bin, path, tmp_out], capture_output=True, text=True, timeout=15.0).stdout.strip()
            if sc.startswith("VALID"):
                status = "VALID"
                mp = re.search(r"points=([0-9.eE+-]+)", sc)
                pts = float(mp.group(1)) if mp else 0.0

        fam_pts[fam].append(pts)
        if status == "VALID":
            fam_val[fam] += 1
            total_val += 1
        total_pts += pts
        rows_csv.append(f"{ts_str},{tag},{base},{fam},{status},{pts:.6f}\n")

    if os.path.exists(tmp_out):
        os.remove(tmp_out)

    with open(log_csv, "a", encoding="utf-8", newline="\n") as f:
        f.writelines(rows_csv)

    for fam in sorted(fam_pts):
        cnt = len(fam_pts[fam])
        print(f"  {fam:<20} {fam_val[fam]:>3}/{cnt:<3} avg={sum(fam_pts[fam])/cnt:.6f}", flush=True)
    overall = total_pts / len(inputs)
    print(f"OVERALL {tag}: valid={total_val}/{len(inputs)} avg={overall:.6f} max_time_ms={max_t:.2f}", flush=True)
    return total_val, len(inputs), overall


def main():
    src_cpp = sys.argv[1]
    tag_prefix = sys.argv[2]
    exe_path = ".bench_py_solver.exe"
    scorer_bin = "tools/my_scorer.exe"
    log_csv = "results/log.csv"
    subprocess.run(["g++", "-O2", "-std=c++17", "-static", "-DDEBUG", src_cpp, "-o", exe_path], check=True)
    try:
        v1, n1, a1 = run_suite(f"{tag_prefix}_old22", "data", src_cpp, exe_path, scorer_bin, log_csv)
        v2, n2, a2 = run_suite(f"{tag_prefix}_val", "data/val", src_cpp, exe_path, scorer_bin, log_csv)
        v3, n3, a3 = run_suite(f"{tag_prefix}_train", "data/train", src_cpp, exe_path, scorer_bin, log_csv)
        if v1 != n1 or v2 != n2 or v3 != n3:
            return 1
        return 0
    finally:
        if os.path.exists(exe_path):
            os.remove(exe_path)


if __name__ == "__main__":
    sys.exit(main())
