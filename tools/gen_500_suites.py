#!/usr/bin/env python3
"""Generate data/train500 and data/val500 (72 N=500 instances each across 12 families)."""

import glob
import os
import subprocess
import sys

TOOLS_DIR = os.path.dirname(os.path.abspath(__file__))
ROOT_DIR = os.path.dirname(TOOLS_DIR)
sys.path.insert(0, TOOLS_DIR)

import gen as gen_mod
import tighten as tighten_mod
import validate_input as val_mod


def generate_split(out_dir: str, base_seed: int, sid_start: int, mincost_bin: str, scorer_bin: str) -> None:
    os.makedirs(out_dir, exist_ok=True)
    used_seeds = set()

    for fam_idx, fam in enumerate(gen_mod.FAMILIES):
        for offset in range(6):
            sid = sid_start + offset
            inst_seed = base_seed + fam_idx * 1000 + sid
            assert inst_seed not in used_seeds
            used_seeds.add(inst_seed)
            content, hid_str = gen_mod.generate_instance(fam, inst_seed, 500)
            stem = f"{fam}_n500_s{sid}"
            with open(os.path.join(out_dir, f"{stem}.in"), "w", encoding="utf-8", newline="\n") as f:
                f.write(content)
            with open(os.path.join(out_dir, f"{stem}.hid"), "w", encoding="utf-8", newline="\n") as f:
                f.write(hid_str)

    for pct_idx, pct in enumerate((100, 101, 105)):
        for offset in range(6):
            sid = sid_start + offset
            inst_seed = base_seed + 100000 + pct_idx * 1000 + sid
            assert inst_seed not in used_seeds
            used_seeds.add(inst_seed)
            content, _ = gen_mod.generate_instance("loose", inst_seed, 500)
            tmp_in = os.path.join(out_dir, f".tmp_loose_n500_s{sid}_p{pct}.in")
            with open(tmp_in, "w", encoding="utf-8", newline="\n") as f:
                f.write(content)
            try:
                tighten_mod.tighten_instance(
                    tmp_in, out_dir, f"n500_s{sid}", mincost_bin, scorer_bin, pcts=(pct,)
                )
            finally:
                if os.path.exists(tmp_in):
                    os.remove(tmp_in)


def verify_split(folder: str, scorer_bin: str) -> int:
    ins = sorted(glob.glob(os.path.join(folder, "*.in")))
    assert len(ins) == 72, f"Expected 72 .in files in {folder}, found {len(ins)}"
    for in_path in ins:
        val_mod.validate_file(in_path)
        hid_path = in_path[:-3] + ".hid"
        assert os.path.exists(hid_path), f"Missing witness {hid_path}"
        res = subprocess.run([scorer_bin, in_path, hid_path], capture_output=True, text=True, check=True)
        out = res.stdout.strip()
        if not out.startswith("VALID"):
            raise RuntimeError(f"Witness failed scorer for {in_path}: {out}")
    print(f"VERIFIED {folder}: {len(ins)}/72 inputs and witnesses VALID", flush=True)
    return len(ins)


def main() -> int:
    mincost_bin = os.path.join(TOOLS_DIR, "solve_mincost.exe")
    scorer_bin = os.path.join(TOOLS_DIR, "my_scorer.exe")
    train_dir = os.path.join(ROOT_DIR, "data", "train500")
    val_dir = os.path.join(ROOT_DIR, "data", "val500")

    print("Generating data/train500 (seeds 14100000..14202005)...", flush=True)
    generate_split(train_dir, 14100000, 0, mincost_bin, scorer_bin)
    print("Generating data/val500 (seeds 15100000..15202011)...", flush=True)
    generate_split(val_dir, 15100000, 6, mincost_bin, scorer_bin)

    verify_split(train_dir, scorer_bin)
    verify_split(val_dir, scorer_bin)
    return 0


if __name__ == "__main__":
    sys.exit(main())
