#!/usr/bin/env python3
"""Evaluate solver on data/val and data/train across seeds (1,2) and TIME_SCALE (1.0, 0.5), paired vs baseline."""

import concurrent.futures
import csv
import glob
import math
import os
import re
import subprocess
import sys

REAL_LIKE = {
    "tight",
    "tightB100",
    "tightB101",
    "tightB105",
    "cost-heavy",
    "dense-dag",
    "narrow-intervals",
    "wide-intervals",
    "gain-heavy",
}


def run_cmd_killable(cmd, stdin_bytes=None, env=None, timeout_s=15.0):
    proc = subprocess.Popen(
        cmd,
        stdin=subprocess.PIPE if stdin_bytes is not None else subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        env=env,
    )
    try:
        out, err = proc.communicate(input=stdin_bytes, timeout=timeout_s)
        return proc.returncode, out, err, False
    except subprocess.TimeoutExpired:
        proc.kill()
        out, err = proc.communicate()
        return -1, out, err, True


def eval_single(args):
    exe, scorer, path, split, ts, seed, tag, idx = args
    env = dict(os.environ, TIME_SCALE=str(ts))
    raw = open(path, "rb").read()
    # Retry up to 2 times on a transient OS stall, always killing timed-out children.
    rc, out, _, timed_out = -1, b"", b"", False
    for attempt in range(3):
        rc, out, _, timed_out = run_cmd_killable(
            [exe, "--seed", str(seed)], stdin_bytes=raw, env=env, timeout_s=15.0
        )
        if not timed_out:
            break
        print(
            f"[WARN] timeout attempt {attempt + 1} on {exe} {os.path.basename(path)} ts={ts} seed={seed}",
            file=sys.stderr,
            flush=True,
        )
    if timed_out:
        raise TimeoutError(f"{exe} timed out on {path} ts={ts} seed={seed} after 3 attempts")
    tmp = f"{path}.{tag}_{idx}.tmp"
    with open(tmp, "wb") as f:
        f.write(out)
    sc_rc, sc_out, _, sc_to = run_cmd_killable([scorer, path, tmp], timeout_s=15.0)
    sc = sc_out.decode(errors="replace").strip() if not sc_to and sc_rc == 0 else ""
    try:
        os.remove(tmp)
    except OSError:
        pass
    valid = ("VALID" in sc and "INVALID" not in sc and rc == 0)
    mp = re.search(r"points=([0-9.eE+-]+)", sc)
    pts = float(mp.group(1)) if (valid and mp) else 0.0
    base = os.path.basename(path)
    fam = base.split("_")[0]
    return (split, base, fam, ts, seed, valid, pts)


def load_csv(path):
    data = {}
    with open(path, "r", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            key = (row["split"], row["instance"], float(row["ts"]), int(row["seed"]))
            data[key] = (row["family"], row["valid"] == "True", float(row["points"]))
    return data


def summarize_paired(cand_csv, base_csv, name):
    cand = load_csv(cand_csv)
    base = load_csv(base_csv)
    print(f"\n==================== {name} vs BASELINE ====================")
    for split in ("val", "train"):
        for ts in (1.0, 0.5):
            # Per-instance mean over seeds 1,2
            insts = sorted(set(k[1] for k in cand if k[0] == split and k[2] == ts))
            if not insts:
                continue
            rows = []
            all_valid_c = 0
            all_valid_b = 0
            total_runs = 0
            for inst in insts:
                fam = cand[(split, inst, ts, 1)][0]
                c_vals, b_vals = [], []
                for sd in (1, 2):
                    _, vc, pc = cand[(split, inst, ts, sd)]
                    _, vb, pb = base[(split, inst, ts, sd)]
                    all_valid_c += int(vc)
                    all_valid_b += int(vb)
                    total_runs += 1
                    c_vals.append(pc)
                    b_vals.append(pb)
                cm = sum(c_vals) / len(c_vals)
                bm = sum(b_vals) / len(b_vals)
                rows.append((inst, fam, bm, cm, cm - bm))

            print(f"\n--- {split.upper()} (TIME_SCALE={ts}) valid={all_valid_c}/{total_runs} (base={all_valid_b}/{total_runs}) ---")
            print(f"{'Family':<18} {'Cnt':>3} {'BaseMean':>10} {'CandMean':>10} {'Diff':>10} {'SE':>8}")
            fams = sorted(set(r[1] for r in rows))
            for fam in fams:
                sub = [r for r in rows if r[1] == fam]
                n = len(sub)
                bm = sum(r[2] for r in sub) / n
                cm = sum(r[3] for r in sub) / n
                diffs = [r[4] for r in sub]
                md = sum(diffs) / n
                se = math.sqrt(sum((x - md) ** 2 for x in diffs) / max(1, n - 1) / n) if n > 1 else 0.0
                print(f"{fam:<18} {n:>3} {bm:>10.6f} {cm:>10.6f} {md:>+10.6f} {se:>8.6f}")

            for label, sub in [
                ("REAL_LIKE", [r for r in rows if r[1] in REAL_LIKE]),
                ("OVERALL", rows),
            ]:
                n = len(sub)
                bm = sum(r[2] for r in sub) / n
                cm = sum(r[3] for r in sub) / n
                diffs = [r[4] for r in sub]
                md = sum(diffs) / n
                se = math.sqrt(sum((x - md) ** 2 for x in diffs) / max(1, n - 1) / n) if n > 1 else 0.0
                print(f"{label:<18} {n:>3} {bm:>10.6f} {cm:>10.6f} {md:>+10.6f} {se:>8.6f}")


def main():
    mode = sys.argv[1]  # run or compare
    if mode == "compare":
        summarize_paired(sys.argv[2], sys.argv[3], sys.argv[4])
        return

    if mode == "interleaved":
        # interleaved <split: val|all> <workers> <name1:cpp1> <name2:cpp2> ...
        split_arg = sys.argv[2]
        workers = int(sys.argv[3])
        specs = [s.split(":", 1) for s in sys.argv[4:]]
        scorer = "icpc-routing/tools/my_scorer.exe"
        exes = []
        for nm, cpp in specs:
            ex = f"icpc-routing/src/.ilv_{nm}.exe"
            subprocess.run(["g++", "-O2", "-std=c++17", "-static", "-Wall", "-Wextra", cpp, "-o", ex], check=True)
            exes.append((nm, ex))

        splits = [("val", "icpc-routing/data/val")]
        if split_arg == "all":
            splits.append(("train", "icpc-routing/data/train"))

        tasks = []
        idx = 0
        for sp, folder in splits:
            for path in sorted(glob.glob(os.path.join(folder, "*.in"))):
                for ts in (1.0, 0.5):
                    for seed in (1, 2):
                        tasks.append((exes, scorer, path, sp, ts, seed, idx))
                        idx += 1

        def run_tuple(args):
            ex_list, sc_bin, path, sp, ts, seed, tid = args
            out = []
            for nm, ex in ex_list:
                _, _, _, _, _, v, pts = eval_single((ex, sc_bin, path, sp, ts, seed, f"ilv_{nm}", tid))
                out.append((nm, sp, os.path.basename(path), os.path.basename(path).split("_")[0], ts, seed, v, pts))
            return out

        files_csv = {nm: open(f"icpc-routing/results/p8_ilv_{nm}.csv", "w", encoding="utf-8", newline="\n") for nm, _ in exes}
        for f in files_csv.values():
            f.write("split,instance,family,ts,seed,valid,points\n")
        try:
            with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
                for res_list in pool.map(run_tuple, tasks):
                    for nm, sp, base_nm, fam, ts, sd, v, pts in res_list:
                        files_csv[nm].write(f"{sp},{base_nm},{fam},{ts},{sd},{v},{pts:.6f}\n")
                    for f in files_csv.values():
                        f.flush()
        finally:
            for f in files_csv.values():
                f.close()
            for _, ex in exes:
                if os.path.exists(ex):
                    try:
                        os.remove(ex)
                    except OSError:
                        pass

        base_nm = exes[0][0]
        base_path = f"icpc-routing/results/p8_ilv_{base_nm}.csv"
        for nm, _ in exes[1:]:
            cand_path = f"icpc-routing/results/p8_ilv_{nm}.csv"
            summarize_paired(cand_path, base_path, f"ILV_{nm}")
        return

    src_cpp = sys.argv[2]
    tag = sys.argv[3]
    workers = int(sys.argv[4]) if len(sys.argv) > 4 else 4
    base_csv = sys.argv[5] if len(sys.argv) > 5 else ""

    exe = f"icpc-routing/src/.{tag}.exe"
    scorer = "icpc-routing/tools/my_scorer.exe"
    subprocess.run(["g++", "-O2", "-std=c++17", "-static", "-Wall", "-Wextra", src_cpp, "-o", exe], check=True)

    tasks = []
    idx = 0
    for split, folder in [("val", "icpc-routing/data/val"), ("train", "icpc-routing/data/train")]:
        for path in sorted(glob.glob(os.path.join(folder, "*.in"))):
            for ts in (1.0, 0.5):
                for seed in (1, 2):
                    tasks.append((exe, scorer, path, split, ts, seed, tag, idx))
                    idx += 1

    out_csv = f"icpc-routing/results/p8_{tag}.csv"
    rows = []
    try:
        with open(out_csv, "w", encoding="utf-8", newline="\n") as f:
            f.write("split,instance,family,ts,seed,valid,points\n")
            with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as ex:
                for res in ex.map(eval_single, tasks):
                    rows.append(res)
                    f.write(f"{res[0]},{res[1]},{res[2]},{res[3]},{res[4]},{res[5]},{res[6]:.6f}\n")
                    f.flush()
    finally:
        if os.path.exists(exe):
            try:
                os.remove(exe)
            except OSError:
                pass

    # Print standalone summary
    for split in ("val", "train"):
        for ts in (1.0, 0.5):
            sub = [r for r in rows if r[0] == split and r[3] == ts]
            val_cnt = sum(1 for r in sub if r[5])
            rl = [r for r in sub if r[2] in REAL_LIKE]
            print(f"{tag} {split} ts={ts}: valid={val_cnt}/{len(sub)} real_like={sum(r[6] for r in rl)/len(rl):.6f} overall={sum(r[6] for r in sub)/len(sub):.6f}")

    if base_csv:
        summarize_paired(out_csv, base_csv, tag)


if __name__ == "__main__":
    main()
