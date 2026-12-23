#!/usr/bin/env python3
import glob
import math
import os
import re
import subprocess
import sys
import time

N500 = [
    "icpc-routing/data/val/cost-heavy_n500_s3.in",
    "icpc-routing/data/val/dense-dag_n500_s3.in",
    "icpc-routing/data/val/gain-heavy_n500_s3.in",
    "icpc-routing/data/val/loose_n500_s3.in",
    "icpc-routing/data/val/maxvals_n500_s3.in",
    "icpc-routing/data/val/narrow-intervals_n500_s3.in",
    "icpc-routing/data/val/risk-heavy_n500_s3.in",
    "icpc-routing/data/val/tight_n500_s3.in",
    "icpc-routing/data/val/wide-intervals_n500_s3.in",
    "icpc-routing/data/val/tightB100_n500_s2.in",
]

N150 = [
    "icpc-routing/data/val/cost-heavy_n150_s3.in",
    "icpc-routing/data/val/dense-dag_n150_s3.in",
    "icpc-routing/data/val/gain-heavy_n150_s3.in",
    "icpc-routing/data/val/loose_n150_s3.in",
    "icpc-routing/data/val/maxvals_n150_s3.in",
    "icpc-routing/data/val/narrow-intervals_n150_s3.in",
    "icpc-routing/data/val/risk-heavy_n150_s3.in",
    "icpc-routing/data/val/tight_n150_s3.in",
    "icpc-routing/data/val/wide-intervals_n150_s3.in",
    "icpc-routing/data/val/tightB101_n150_s2.in",
]


def run_one(exe, scorer, path):
    raw = open(path, "rb").read()
    t0 = time.perf_counter()
    r = subprocess.run([exe], input=raw, capture_output=True, timeout=15)
    py_wall_ms = (time.perf_counter() - t0) * 1000.0
    err = r.stderr.decode("utf-8", errors="replace")
    mw = re.search(r"time_ms=([0-9.]+)", err)
    mc = re.search(r"cpu_ms=([0-9.]+)", err)
    int_wall = float(mw.group(1)) if mw else py_wall_ms
    int_cpu = float(mc.group(1)) if mc else -1.0
    tmp = path + ".p7load.tmp"
    open(tmp, "wb").write(r.stdout)
    sc = subprocess.run([scorer, path, tmp], capture_output=True, text=True).stdout.strip()
    try:
        os.remove(tmp)
    except OSError:
        pass
    valid = ("VALID" in sc and "INVALID" not in sc and r.returncode == 0)
    mp = re.search(r"points=([0-9.eE+-]+)", sc)
    pts = float(mp.group(1)) if (valid and mp) else 0.0
    return valid, pts, int_wall, py_wall_ms, int_cpu


def main():
    cpu_dbg_exe = sys.argv[1]
    cpu_rel_exe = sys.argv[2]
    sub_rel_exe = sys.argv[3]
    scorer = "icpc-routing/tools/my_scorer.exe"

    bg_script = "icpc-routing/.p7_bg.py"
    with open(bg_script, "w", encoding="utf-8") as f:
        f.write(
            "import subprocess, sys, time\n"
            "exe, path = sys.argv[1], sys.argv[2]\n"
            "d = open(path, 'rb').read()\n"
            "end = time.time() + 400\n"
            "while time.time() < end:\n"
            "    subprocess.run([exe], input=d, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)\n"
        )

    hogs = [
        subprocess.Popen([sys.executable, "-c", "x=1\nwhile True:\n x=(x*3+1)&0xffffffff"])
        for _ in range(24)
    ]
    copies = [
        subprocess.Popen([sys.executable, bg_script, cpu_rel_exe, N500[i % len(N500)]])
        for i in range(4)
    ]
    time.sleep(0.5)

    try:
        print("=== B.3 UNDER LOAD (4 parallel copies + 24 busy threads) on 12 instances ===")
        b3_list = N500[:6] + N150[:4] + ["icpc-routing/data/val/loose_n30_s3.in", "icpc-routing/data/val/tightB100_n30_s2.in"]
        max_w_int, max_w_py, max_c_int = 0.0, 0.0, 0.0
        b3_valid = 0
        for p in b3_list:
            v, pts, wi, wp, ci = run_one(cpu_dbg_exe, scorer, p)
            b3_valid += int(v)
            max_w_int = max(max_w_int, wi)
            max_w_py = max(max_w_py, wp)
            max_c_int = max(max_c_int, ci)
            print(f"  {os.path.basename(p):<28} valid={v} pts={pts:9.5f} int_wall={wi:7.2f} py_wall={wp:7.2f} cpu={ci:7.2f}")
        print(f"B.3 Summary: valid={b3_valid}/{len(b3_list)}, max_int_wall={max_w_int:.2f} ms, max_py_wall={max_w_py:.2f} ms, max_cpu={max_c_int:.2f} ms")
        if len(sys.argv) > 4 and sys.argv[4] == "b3":
            return

        print("\n=== B.4 PAIRED COMPARISON UNDER LOAD (exp_p7_cpu vs submit) ===")
        all20 = N150 + N500
        rows = []
        print(f"{'Instance':<28} {'N':>4} {'SubPts':>10} {'CpuPts':>10} {'Diff':>10} {'SubWall':>8} {'CpuWall':>8}")
        for p in all20:
            n_val = 150 if p in N150 else 500
            vs, ps, _, ws, _ = run_one(sub_rel_exe, scorer, p)
            vc, pc, _, wc, _ = run_one(cpu_rel_exe, scorer, p)
            diff = pc - ps
            rows.append((os.path.basename(p), n_val, vs, ps, vc, pc, diff, ws, wc))
            print(f"{os.path.basename(p):<28} {n_val:>4} {ps:>10.6f} {pc:>10.6f} {diff:>+10.6f} {ws:>8.1f} {wc:>8.1f}")

        for label, pred in [("N=150", lambda r: r[1] == 150), ("N=500", lambda r: r[1] == 500), ("OVERALL", lambda r: True)]:
            sub = [r for r in rows if pred(r)]
            cnt = len(sub)
            ms = sum(r[3] for r in sub) / cnt
            mc = sum(r[5] for r in sub) / cnt
            diffs = [r[6] for r in sub]
            md = sum(diffs) / cnt
            se = math.sqrt(sum((x - md) ** 2 for x in diffs) / max(1, cnt - 1) / cnt)
            v_cnt = sum(1 for r in sub if r[2] and r[4])
            print(f"{label:<8}: valid={v_cnt}/{cnt} Sub={ms:.6f} Cpu={mc:.6f} Cpu-Sub={md:+.6f} +/- {se:.6f} (SE)")
    finally:
        for proc in hogs + copies:
            proc.terminate()
        for proc in hogs + copies:
            proc.wait()
        try:
            os.remove(bg_script)
        except OSError:
            pass


if __name__ == "__main__":
    main()
