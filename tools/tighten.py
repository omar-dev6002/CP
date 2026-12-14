#!/usr/bin/env python3
"""Generate ultra-tight instances (B = ceil(1.00/1.01/1.05 * C*)) using -DMINCOST_ONLY."""

import argparse
import os
import subprocess
import sys
from typing import List


def compute_cost(lines: List[str], perm_1idx: List[int]) -> int:
    hdr = lines[0].split()
    n = int(hdr[0])
    l0 = int(hdr[1])
    o_vals = []
    pin_vals = []
    pout_vals = []
    for i in range(1, n + 1):
        parts = lines[i].split()
        o_vals.append(int(parts[1]))
        pin_vals.append(int(parts[2]))
        pout_vals.append(int(parts[3]))
    t = l0
    cost = 0
    for agent_1 in perm_1idx:
        u = agent_1 - 1
        cost += pin_vals[u] * t + pout_vals[u] * o_vals[u]
        t += o_vals[u]
    return cost


def tighten_instance(in_path: str, out_dir: str, stem_suffix: str, mincost_bin: str, scorer_bin: str, pcts=(100, 101, 105)) -> None:
    raw = open(in_path, "rb").read()
    res = subprocess.run([mincost_bin], input=raw, capture_output=True, check=True)
    perm_str = res.stdout.decode().strip()
    perm_1idx = [int(x) for x in perm_str.split()]

    text_lines = raw.decode().splitlines()
    c_star = compute_cost(text_lines, perm_1idx)
    hdr = text_lines[0].split()
    n_val, l0_val = hdr[0], hdr[1]

    for pct in pcts:
        b_new = (c_star * pct + 99) // 100
        if b_new < c_star:
            b_new = c_star
        new_lines = list(text_lines)
        new_lines[0] = f"{n_val} {l0_val} {b_new}"
        out_stem = f"tightB{pct}_{stem_suffix}"
        out_in = os.path.join(out_dir, f"{out_stem}.in")
        out_hid = os.path.join(out_dir, f"{out_stem}.hid")
        with open(out_in, "w", encoding="utf-8") as f:
            f.write("\n".join(new_lines) + "\n")
        with open(out_hid, "w", encoding="utf-8") as f:
            f.write(perm_str + "\n")

        sc = subprocess.run([scorer_bin, out_in, out_hid], capture_output=True, text=True, check=True).stdout.strip()
        if not sc.startswith("VALID"):
            raise RuntimeError(f"Witness failed scorer for {out_in}: {sc}")
        print(f"OK   {out_stem}: C*={c_star}, B={b_new} | {sc}")


def main() -> int:
    parser = argparse.ArgumentParser(description="Create tightB100/101/105 instances from loose instances.")
    parser.add_argument("--suite-dir", default="icpc-routing/data/suite", help="Directory containing loose_n*_s*.in")
    parser.add_argument("--out-dir", default="", help="Output directory (defaults to --suite-dir)")
    parser.add_argument("--mincost-bin", default="icpc-routing/tools/solve_mincost.exe", help="Compiled -DMINCOST_ONLY binary")
    parser.add_argument("--scorer-bin", default="icpc-routing/tools/my_scorer.exe", help="Compiled scorer binary")
    parser.add_argument("--only-b100", action="store_true", help="Only emit tightB100")
    parser.add_argument("--pool30", action="store_true", help="Generate 30 fresh tightB100 instances (N=30,150,500 x 10)")
    args = parser.parse_args()

    out_dir = args.out_dir or args.suite_dir
    os.makedirs(out_dir, exist_ok=True)
    pcts = (100,) if args.only_b100 else (100, 101, 105)

    if args.pool30:
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        import gen as gen_mod
        for n_val in (30, 150, 500):
            for idx in range(10):
                fresh_seed = 910000 + n_val * 100 + idx * 31
                content, _ = gen_mod.generate_instance("loose", fresh_seed, n_val)
                tmp_in = os.path.join(out_dir, f".tmp_loose_n{n_val}_p{idx:02d}.in")
                with open(tmp_in, "w", encoding="utf-8") as f:
                    f.write(content)
                try:
                    tighten_instance(tmp_in, out_dir, f"n{n_val}_p{idx:02d}", args.mincost_bin, args.scorer_bin, pcts=(100,))
                finally:
                    if os.path.exists(tmp_in):
                        os.remove(tmp_in)
        return 0

    for n_val in (30, 150, 500):
        for seed_id in (0, 1, 2):
            src_in = os.path.join(args.suite_dir, f"loose_n{n_val}_s{seed_id}.in")
            if not os.path.exists(src_in):
                raise FileNotFoundError(f"Missing {src_in}")
            tighten_instance(src_in, out_dir, f"n{n_val}_s{seed_id}", args.mincost_bin, args.scorer_bin, pcts=pcts)
    return 0


if __name__ == "__main__":
    sys.exit(main())
