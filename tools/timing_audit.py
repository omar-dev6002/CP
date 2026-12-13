#!/usr/bin/env python3
"""Timing audit: 5 runs per instance on >=12 diverse instances + noisy n500 test."""

import glob
import os
import re
import subprocess
import sys
import time


def main() -> int:
    root = sys.argv[1] if len(sys.argv) > 1 else "icpc-routing"
    src_cpp = sys.argv[2] if len(sys.argv) > 2 else os.path.join(root, "src", "solve.cpp")
    exe = os.path.join(root, ".audit_solver.exe")
    scorer = os.path.join(root, "tools", "my_scorer.exe")

    subprocess.run(
        ["g++", "-O2", "-std=c++17", "-static", "-DDEBUG", src_cpp, "-o", exe],
        check=True,
    )

    diverse = [
        os.path.join(root, "data", "sample1.in"),
        os.path.join(root, "data", "fail_385.in"),
        os.path.join(root, "data", "val", "cost-heavy_n500_s3.in"),
        os.path.join(root, "data", "val", "dense-dag_n500_s3.in"),
        os.path.join(root, "data", "val", "gain-heavy_n500_s3.in"),
        os.path.join(root, "data", "val", "loose_n500_s3.in"),
        os.path.join(root, "data", "val", "maxvals_n500_s3.in"),
        os.path.join(root, "data", "val", "narrow-intervals_n500_s3.in"),
        os.path.join(root, "data", "val", "risk-heavy_n500_s3.in"),
        os.path.join(root, "data", "val", "tight_n500_s3.in"),
        os.path.join(root, "data", "val", "tightB100_n150_s2.in"),
        os.path.join(root, "data", "val", "tightB100_n500_s2.in"),
        os.path.join(root, "data", "val", "wide-intervals_n500_s3.in"),
        os.path.join(root, "data", "val", "tight_n30_s3.in"),
    ]
    diverse = [p for p in diverse if os.path.exists(p)]

    tmp_out = os.path.join(root, ".audit_tmp.out")
    bg_script = os.path.join(root, ".bg_load.py")
    bg_procs = []
    all_ok = True

    try:
        print(f"=== TIMING AUDIT (5 runs x {len(diverse)} diverse instances) ===", flush=True)
        print(f"{'Instance':<28} {'MaxInt(ms)':>10} {'MaxWall(ms)':>11} {'Over4300':>10} {'Valid':>8}", flush=True)
        print("-" * 72, flush=True)
        max_int_all = 0.0
        max_wall_all = 0.0

        for in_path in diverse:
            base = os.path.basename(in_path)
            data = open(in_path, "rb").read()
            max_int = 0.0
            max_wall = 0.0
            max_over = 0.0
            ok_cnt = 0

            for _ in range(5):
                env = dict(os.environ, TIME_SCALE="1.0")
                t0 = time.perf_counter()
                r = subprocess.run([exe], input=data, capture_output=True, env=env, timeout=10)
                wall_ms = (time.perf_counter() - t0) * 1000.0
                err = r.stderr.decode(errors="replace")
                m = re.search(r"time_ms=([0-9.]+)", err)
                int_ms = float(m.group(1)) if m else wall_ms
                over = max(0.0, int_ms - 4300.0)
                with open(tmp_out, "wb") as f:
                    f.write(r.stdout)
                sc = subprocess.run([scorer, in_path, tmp_out], capture_output=True, text=True).stdout.strip()
                valid = sc.startswith("VALID") and (int_ms <= 4400.0) and (r.returncode == 0)
                if valid:
                    ok_cnt += 1
                else:
                    all_ok = False
                max_int = max(max_int, int_ms)
                max_wall = max(max_wall, wall_ms)
                max_over = max(max_over, over)

            max_int_all = max(max_int_all, max_int)
            max_wall_all = max(max_wall_all, max_wall)
            print(f"{base:<28} {max_int:>10.2f} {max_wall:>11.2f} {max_over:>10.2f} {ok_cnt:>5}/5", flush=True)

        print("-" * 72, flush=True)
        print(f"5x AUDIT max_internal={max_int_all:.2f} ms, max_wall={max_wall_all:.2f} ms, pass={all_ok}", flush=True)

        n500_inputs = sorted(glob.glob(os.path.join(root, "data", "val", "*_n500_s3.in")))
        if os.path.exists(os.path.join(root, "data", "val", "tightB100_n500_s2.in")):
            n500_inputs.append(os.path.join(root, "data", "val", "tightB100_n500_s2.in"))

        with open(bg_script, "w", encoding="utf-8") as f:
            f.write(
                "import os, subprocess, sys, time\n"
                "exe, path = sys.argv[1], sys.argv[2]\n"
                "d = open(path, 'rb').read()\n"
                "env = dict(os.environ, TIME_SCALE='1.0')\n"
                "end = time.time() + 120\n"
                "while time.time() < end:\n"
                "    subprocess.run([exe], input=d, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=env)\n"
            )
        bg_procs = [
            subprocess.Popen([sys.executable, bg_script, exe, n500_inputs[i % len(n500_inputs)]])
            for i in range(4)
        ]
        time.sleep(0.5)

        print(f"\n=== NOISY MACHINE TEST ({len(n500_inputs)} n500 instances + 4 parallel solver copies) ===", flush=True)
        print(f"{'Instance':<28} {'Int(ms)':>10} {'Wall(ms)':>11} {'Over4300':>10} {'Valid':>8}", flush=True)
        print("-" * 72, flush=True)
        noisy_max_int = 0.0
        noisy_max_wall = 0.0

        for in_path in n500_inputs:
            base = os.path.basename(in_path)
            data = open(in_path, "rb").read()
            env = dict(os.environ, TIME_SCALE="1.0")
            t0 = time.perf_counter()
            r = subprocess.run([exe], input=data, capture_output=True, env=env, timeout=15)
            wall_ms = (time.perf_counter() - t0) * 1000.0
            err = r.stderr.decode(errors="replace")
            m = re.search(r"time_ms=([0-9.]+)", err)
            int_ms = float(m.group(1)) if m else wall_ms
            over = max(0.0, int_ms - 4300.0)
            with open(tmp_out, "wb") as f:
                f.write(r.stdout)
            sc = subprocess.run([scorer, in_path, tmp_out], capture_output=True, text=True).stdout.strip()
            valid = sc.startswith("VALID") and (int_ms <= 4400.0) and (r.returncode == 0)
            if not valid:
                all_ok = False
            noisy_max_int = max(noisy_max_int, int_ms)
            noisy_max_wall = max(noisy_max_wall, wall_ms)
            print(f"{base:<28} {int_ms:>10.2f} {wall_ms:>11.2f} {over:>10.2f} {str(valid):>8}", flush=True)

        print("-" * 72, flush=True)
        print(f"NOISY_MAX max_internal={noisy_max_int:.2f} ms, max_wall={noisy_max_wall:.2f} ms, pass={all_ok}", flush=True)
    finally:
        for p in bg_procs:
            p.terminate()
        for p in bg_procs:
            p.wait()
        for path in (tmp_out, bg_script, exe):
            if os.path.exists(path):
                try:
                    os.remove(path)
                except OSError:
                    pass

    return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main())
