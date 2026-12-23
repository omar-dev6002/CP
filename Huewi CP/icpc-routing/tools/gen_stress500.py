#!/usr/bin/env python3
"""Generate adversarial N=500 structural stress benchmark in data/stress500/."""

import os
import random
import subprocess
import sys

TOOLS_DIR = os.path.dirname(os.path.abspath(__file__))
ROOT_DIR = os.path.dirname(TOOLS_DIR)
sys.path.insert(0, TOOLS_DIR)

import validate_input as val_mod

STRESS_FAMILIES = [
    "clustered",
    "branch6-dag",
    "anti-corr",
    "pinned10",
    "sparse-risk",
    "zipf-cost",
]


def r3(rng: random.Random, lo: float, hi: float) -> float:
    return round(rng.uniform(lo, hi), 3)


def make_edges_from_perm(rng: random.Random, perm, target_m: int):
    n = len(perm)
    edges_set = set()
    edges = []
    attempts = 0
    max_attempts = target_m * 12 + 200
    while len(edges) < target_m and attempts < max_attempts:
        attempts += 1
        i = rng.randrange(n - 1)
        j = rng.randrange(i + 1, n)
        pair = (perm[i], perm[j])
        if pair not in edges_set:
            edges_set.add(pair)
            edges.append(pair)
    return edges


def generate_stress(family: str, seed: int, n: int = 500):
    rng = random.Random(seed)
    perm = list(range(n))
    rng.shuffle(perm)
    pos = [0] * n
    for idx, u in enumerate(perm):
        pos[u] = idx + 1  # 1..N

    l0 = rng.randint(10, 50)
    q_vals = [r3(rng, 5.0, 50.0) for _ in range(n)]
    o_vals = [rng.randint(1, 10) for _ in range(n)]
    pin_vals = [rng.randint(1, 5) for _ in range(n)]
    pout_vals = [rng.randint(1, 5) for _ in range(n)]

    s_mat = [[0.0] * n for _ in range(n)]
    r_mat = [[0.0] * n for _ in range(n)]
    edges = []
    intervals = []

    if family == "clustered":
        # 8 clusters aligned with contiguous blocks of perm, plus strong intra-cluster S
        # and weak random inter-cluster S except planted cluster bridges.
        num_c = 8
        cluster_of = [0] * n
        for idx, u in enumerate(perm):
            cluster_of[u] = min(num_c - 1, (idx * num_c) // n)
        for i in range(n):
            for j in range(n):
                if i == j:
                    continue
                if cluster_of[i] == cluster_of[j]:
                    s_mat[i][j] = r3(rng, 65.0, 100.0)
                    r_mat[i][j] = r3(rng, 0.0, 0.25)
                else:
                    s_mat[i][j] = r3(rng, 0.0, 30.0)
                    r_mat[i][j] = r3(rng, 0.25, 0.85)
        for idx in range(n - 1):
            u, v = perm[idx], perm[idx + 1]
            if cluster_of[u] != cluster_of[v]:
                s_mat[u][v] = r3(rng, 90.0, 100.0)
                r_mat[u][v] = r3(rng, 0.0, 0.05)
        edges = make_edges_from_perm(rng, perm, n)
        for i in range(n):
            p = pos[i]
            intervals.append((max(1, p - rng.randint(60, 180)), min(n, p + rng.randint(60, 180))))
        slack_num, slack_den = 115, 100

    elif family == "branch6-dag":
        # 6 parallel DAG branches; each branch has internal precedence chain + sparse cross-edges.
        branches = [[] for _ in range(6)]
        for idx, u in enumerate(perm):
            branches[idx % 6].append(u)
        edge_set = set()
        for br in branches:
            for k in range(len(br) - 1):
                pair = (br[k], br[k + 1])
                edge_set.add(pair)
                edges.append(pair)
        extra = make_edges_from_perm(rng, perm, n // 2)
        for pair in extra:
            if pair not in edge_set:
                edge_set.add(pair)
                edges.append(pair)
        for i in range(n):
            for j in range(n):
                if i == j:
                    continue
                s_mat[i][j] = r3(rng, 0.0, 75.0)
                r_mat[i][j] = r3(rng, 0.05, 0.90)
        for idx in range(n - 1):
            u, v = perm[idx], perm[idx + 1]
            s_mat[u][v] = r3(rng, 88.0, 100.0)
            r_mat[u][v] = r3(rng, 0.0, 0.08)
        for i in range(n):
            p = pos[i]
            intervals.append((max(1, p - rng.randint(40, 150)), min(n, p + rng.randint(40, 150))))
        slack_num, slack_den = 110, 100

    elif family == "anti-corr":
        # Cost-heavy params where high S[i][j] correlates with Smith inversions (pin_i/O_i < pin_j/O_j).
        for i in range(n):
            o_vals[i] = rng.randint(15, 100)
            pin_vals[i] = rng.randint(5, 50)
            pout_vals[i] = rng.randint(5, 30)
        smith = [pin_vals[i] / o_vals[i] for i in range(n)]
        for i in range(n):
            for j in range(n):
                if i == j:
                    continue
                if smith[i] < smith[j]:
                    s_mat[i][j] = r3(rng, 65.0, 100.0)
                    r_mat[i][j] = r3(rng, 0.0, 0.35)
                else:
                    s_mat[i][j] = r3(rng, 0.0, 45.0)
                    r_mat[i][j] = r3(rng, 0.20, 0.95)
        edges = make_edges_from_perm(rng, perm, n)
        for i in range(n):
            p = pos[i]
            intervals.append((max(1, p - rng.randint(50, 250)), min(n, p + rng.randint(50, 250))))
        slack_num, slack_den = 103, 100

    elif family == "pinned10":
        # 10% nearly pinned checkpoints (width <= 2), 90% wide [1, N].
        for i in range(n):
            for j in range(n):
                if i != j:
                    s_mat[i][j] = r3(rng, 0.0, 100.0)
                    r_mat[i][j] = r3(rng, 0.0, 1.0)
        edges = make_edges_from_perm(rng, perm, n)
        for i in range(n):
            p = pos[i]
            if rng.random() < 0.10:
                lp = rng.randint(0, 1)
                rp = rng.randint(0, 1)
                intervals.append((max(1, p - lp), min(n, p + rp)))
            else:
                intervals.append((1, n))
        slack_num, slack_den = 115, 100

    elif family == "sparse-risk":
        # Sparse S (55% near zero) and sparse safe-risk backbone (8% low-R arcs, 92% high-R).
        for i in range(n):
            for j in range(n):
                if i == j:
                    continue
                if rng.random() < 0.55:
                    s_mat[i][j] = r3(rng, 0.0, 5.0)
                else:
                    s_mat[i][j] = r3(rng, 40.0, 100.0)
                if rng.random() < 0.08:
                    r_mat[i][j] = r3(rng, 0.0, 0.08)
                else:
                    r_mat[i][j] = r3(rng, 0.70, 1.0)
        edges = make_edges_from_perm(rng, perm, n)
        for i in range(n):
            p = pos[i]
            intervals.append((max(1, p - rng.randint(80, 250)), min(n, p + rng.randint(80, 250))))
        slack_num, slack_den = 125, 100

    elif family == "zipf-cost":
        # Bimodal/two-speed Cost: 10% heavy agents dominate Cost, 90% light agents.
        for i in range(n):
            if rng.random() < 0.10:
                o_vals[i] = rng.randint(2000, 10000)
                pin_vals[i] = rng.randint(500, 2500)
                pout_vals[i] = rng.randint(200, 1000)
            else:
                o_vals[i] = rng.randint(1, 5)
                pin_vals[i] = rng.randint(1, 3)
                pout_vals[i] = rng.randint(1, 3)
        for i in range(n):
            for j in range(n):
                if i != j:
                    s_mat[i][j] = r3(rng, 0.0, 100.0)
                    r_mat[i][j] = r3(rng, 0.0, 1.0)
        edges = make_edges_from_perm(rng, perm, n)
        for i in range(n):
            p = pos[i]
            intervals.append((max(1, p - rng.randint(60, 220)), min(n, p + rng.randint(60, 220))))
        slack_num, slack_den = 105, 100

    else:
        raise ValueError(family)

    rng.shuffle(edges)

    t = l0
    hidden_cost = 0
    for u in perm:
        hidden_cost += pin_vals[u] * t + pout_vals[u] * o_vals[u]
        t += o_vals[u]
    b_val = min(10**15, max(1, (hidden_cost * slack_num + slack_den - 1) // slack_den))

    lines = [f"{n} {l0} {b_val}"]
    for i in range(n):
        lines.append(f"{q_vals[i]:.3f} {o_vals[i]} {pin_vals[i]} {pout_vals[i]}")
    for i in range(n):
        lines.append(" ".join(f"{s_mat[i][j]:.3f}" for j in range(n)))
    for i in range(n):
        lines.append(" ".join(f"{r_mat[i][j]:.3f}" for j in range(n)))
    lines.append(str(len(edges)))
    for u, v in edges:
        lines.append(f"{u + 1} {v + 1}")
    for lb, rb in intervals:
        lines.append(f"{lb} {rb}")
    hid_str = " ".join(str(u + 1) for u in perm) + "\n"
    return "\n".join(lines) + "\n", hid_str


def main() -> int:
    out_dir = os.path.join(ROOT_DIR, "data", "stress500")
    os.makedirs(out_dir, exist_ok=True)
    scorer_bin = os.path.join(TOOLS_DIR, "my_scorer.exe")
    base_seed = 20261218
    total = 0
    for f_idx, fam in enumerate(STRESS_FAMILIES):
        for s_idx in range(4):
            seed = base_seed + f_idx * 100 + s_idx
            content, hid = generate_stress(fam, seed, 500)
            stem = f"{fam}_n500_s{s_idx}"
            in_path = os.path.join(out_dir, f"{stem}.in")
            hid_path = os.path.join(out_dir, f"{stem}.hid")
            with open(in_path, "w", encoding="utf-8", newline="\n") as f:
                f.write(content)
            with open(hid_path, "w", encoding="utf-8", newline="\n") as f:
                f.write(hid)
            val_mod.validate_file(in_path)
            res = subprocess.run([scorer_bin, in_path, hid_path], capture_output=True, text=True, check=True)
            out = res.stdout.strip()
            if not out.startswith("VALID"):
                raise RuntimeError(f"Witness failed scorer for {in_path}: {out}")
            total += 1
    print(f"VERIFIED {out_dir}: {total}/{total} inputs and witnesses VALID")
    return 0


if __name__ == "__main__":
    sys.exit(main())
