#!/usr/bin/env python3
"""Phase 12 Step 1: Run solver 30x quiet and 30x under load on 6 tightB100 instances."""

import csv
import os
import re
import subprocess
import sys
import time

INSTS = [
    "data/train/tightB100_n30_s0.in",
    "data/train/tightB100_n30_s1.in",
    "data/val/tightB100_n30_s2.in",
    "data/train/tightB100_n150_s0.in",
    "data/train/tightB100_n150_s1.in",
    "data/val/tightB100_n150_s2.in",
]

BG_INSTS = [
    "data/val/cost-heavy_n500_s3.in",
    "data/val/dense-dag_n500_s3.in",
    "data/val/gain-heavy_n500_s3.in",
    "data/val/loose_n500_s3.in",
]


def run_once(exe, scorer, path, seed):
    raw = open(path, "rb").read()
    t0 = time.perf_counter()
    proc = subprocess.Popen(
        [exe, "--seed", str(seed)],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    try:
        out, err_b = proc.communicate(input=raw, timeout=20.0)
        rc = proc.returncode
        to = False
    except subprocess.TimeoutExpired:
        proc.kill()
        out, err_b = proc.communicate()
        rc = -1
        to = True
    wall_ms = (time.perf_counter() - t0) * 1000.0
    err = err_b.decode("utf-8", errors="replace")

    m_rep = re.search(r"REPAIR=(SUCCEEDED|FAILED)", err)
    rep_status = m_rep.group(1) if m_rep else "NOT_NEEDED"
    m_ok = re.search(r"first_ok_ms=([-0-9.]+)", err)
    first_ok = float(m_ok.group(1)) if m_ok else -1.0
    m_cost = re.search(r"Cost=([0-9]+)\s+B=([0-9]+)", err)
    cost_ok = (int(m_cost.group(1)) <= int(m_cost.group(2))) if m_cost else False
    m_t = re.search(r"time_ms=([0-9.]+)", err)
    time_ms = float(m_t.group(1)) if m_t else wall_ms

    tmp = path + ".p12s1.tmp"
    with open(tmp, "wb") as f:
        f.write(out)
    sc = subprocess.run([scorer, path, tmp], capture_output=True, text=True, timeout=15.0).stdout.strip()
    try:
        os.remove(tmp)
    except OSError:
        pass
    valid = (not to) and (rc == 0) and ("VALID" in sc and "INVALID" not in sc)
    mp = re.search(r"points=([0-9.eE+-]+)", sc)
    pts = float(mp.group(1)) if (valid and mp) else 0.0
    return {
        "rep_status": rep_status,
        "first_ok_ms": first_ok,
        "cost_le_b": cost_ok,
        "valid": valid,
        "points": pts,
        "time_ms": time_ms,
        "wall_ms": wall_ms,
    }


def run_mode(mode, exe_dbg, exe_rel, scorer, writer):
    bg_procs = []
    bg_script = ".p12_bg.py"
    if mode == "load":
        with open(bg_script, "w", encoding="utf-8") as f:
            f.write(
                "import subprocess, sys, time\n"
                "exe, path = sys.argv[1], sys.argv[2]\n"
                "d = open(path, 'rb').read()\n"
                "end = time.time() + 1800\n"
                "while time.time() < end:\n"
                "    subprocess.run([exe], input=d, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)\n"
            )
        for _ in range(24):
            bg_procs.append(
                subprocess.Popen([sys.executable, "-c", "x=1\nwhile True:\n x=(x*3+1)&0xffffffff"])
            )
        for i in range(4):
            bg_procs.append(subprocess.Popen([sys.executable, bg_script, exe_rel, BG_INSTS[i % len(BG_INSTS)]]))
        time.sleep(0.5)

    try:
        print(f"\n=== MODE: {mode.upper()} ===", flush=True)
        overall_max_rep = 0.0
        overall_invalid = 0
        overall_rep_fail = 0
        for p in INSTS:
            name = os.path.basename(p)
            rep_times = []
            rep_succ = 0
            cost_ok_cnt = 0
            valid_cnt = 0
            for sd in range(1, 31):
                r = run_once(exe_dbg, scorer, p, sd)
                writer.writerow([
                    mode, name, sd, r["rep_status"], f"{r['first_ok_ms']:.2f}",
                    r["cost_le_b"], r["valid"], f"{r['points']:.6f}",
                    f"{r['time_ms']:.2f}", f"{r['wall_ms']:.2f}",
                ])
                if r["rep_status"] == "SUCCEEDED":
                    rep_succ += 1
                    rep_times.append(r["first_ok_ms"])
                    overall_max_rep = max(overall_max_rep, r["first_ok_ms"])
                elif r["rep_status"] == "FAILED":
                    overall_rep_fail += 1
                    rep_times.append(r["first_ok_ms"])
                else:
                    rep_times.append(r["first_ok_ms"])
                cost_ok_cnt += int(r["cost_le_b"])
                valid_cnt += int(r["valid"])
                if not r["valid"]:
                    overall_invalid += 1
            mx = max(rep_times) if rep_times else -1.0
            mn = min(rep_times) if rep_times else -1.0
            avg = sum(rep_times) / len(rep_times) if rep_times else -1.0
            print(
                f"  {name:24s}: rep_ok={rep_succ}/30 cost<=B={cost_ok_cnt}/30 valid={valid_cnt}/30 "
                f"first_ok_ms min={mn:.2f} mean={avg:.2f} max={mx:.2f}",
                flush=True,
            )
        print(
            f"SUMMARY {mode.upper()}: max_repair_ms={overall_max_rep:.2f}, "
            f"repair_failed={overall_rep_fail}/180, invalid={overall_invalid}/180",
            flush=True,
        )
    finally:
        for pr in bg_procs:
            pr.terminate()
        for pr in bg_procs:
            pr.wait()
        if os.path.exists(bg_script):
            try:
                os.remove(bg_script)
            except OSError:
                pass


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else "src/solve.cpp"
    out_csv = sys.argv[2] if len(sys.argv) > 2 else "results/p12_repair_risk.csv"
    exe_dbg = ".p12_dbg.exe"
    exe_rel = ".p12_rel.exe"
    scorer = "tools/my_scorer.exe"
    subprocess.run(["g++", "-O2", "-std=c++17", "-static", "-DDEBUG", src, "-o", exe_dbg], check=True)
    subprocess.run(["g++", "-O2", "-std=c++17", "-static", src, "-o", exe_rel], check=True)
    try:
        with open(out_csv, "w", encoding="utf-8", newline="\n") as f:
            w = csv.writer(f)
            w.writerow(["mode", "instance", "seed", "rep_status", "first_ok_ms", "cost_le_b", "valid", "points", "time_ms", "wall_ms"])
            run_mode("quiet", exe_dbg, exe_rel, scorer, w)
            f.flush()
            run_mode("load", exe_dbg, exe_rel, scorer, w)
    finally:
        for ex in (exe_dbg, exe_rel):
            if os.path.exists(ex):
                for _ in range(5):
                    try:
                        os.remove(ex)
                        break
                    except OSError:
                        time.sleep(0.2)


if __name__ == "__main__":
    main()
