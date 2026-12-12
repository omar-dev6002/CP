#!/usr/bin/env python3
"""Random feasible instance generator for icpc-routing."""

import argparse
import math
import os
import random
from typing import List, Tuple

FAMILIES = [
    "loose",
    "tight",
    "gain-heavy",
    "risk-heavy",
    "cost-heavy",
    "dense-dag",
    "wide-intervals",
    "narrow-intervals",
]


def rand_3dec(rng: random.Random, lo: float, hi: float) -> float:
    return round(rng.uniform(lo, hi), 3)


def to_milli(x: float) -> int:
    return int(round(x * 1000.0))


def generate_instance(family: str, seed: int, n: int) -> Tuple[str, str]:
    if family not in FAMILIES:
        raise ValueError(f"Unknown family: {family}. Choose from {FAMILIES}")

    rng = random.Random(seed)

    # 1. Hidden feasible permutation (0-indexed agents, 1-indexed positions).
    perm = list(range(n))
    rng.shuffle(perm)
    pos = [0] * n
    for idx, agent in enumerate(perm):
        pos[agent] = idx + 1  # 1..N

    # 2. Parameters based on family.
    slack = 1.5
    if family == "loose":
        slack = 3.0
    elif family == "tight":
        slack = 1.02
    elif family == "cost-heavy":
        slack = 1.15

    l0 = rand_3dec(rng, 0.5, 20.0)
    if family == "cost-heavy":
        l0 = rand_3dec(rng, 10.0, 50.0)

    q_vals: List[float] = []
    o_vals: List[float] = []
    pin_vals: List[float] = []
    pout_vals: List[float] = []

    for _ in range(n):
        if family == "gain-heavy":
            q_vals.append(rand_3dec(rng, 1.0, 20.0))
        else:
            q_vals.append(rand_3dec(rng, 5.0, 50.0))

        if family == "cost-heavy":
            o_vals.append(rand_3dec(rng, 20.0, 100.0))
            pin_vals.append(rand_3dec(rng, 10.0, 50.0))
            pout_vals.append(rand_3dec(rng, 5.0, 30.0))
        else:
            o_vals.append(rand_3dec(rng, 0.5, 10.0))
            pin_vals.append(rand_3dec(rng, 0.2, 5.0))
            pout_vals.append(rand_3dec(rng, 0.2, 5.0))

    # 3. Matrices S (0..100) and R (0..1).
    s_mat: List[List[float]] = [[0.0] * n for _ in range(n)]
    r_mat: List[List[float]] = [[0.0] * n for _ in range(n)]

    for i in range(n):
        for j in range(n):
            if i == j:
                continue
            if family == "gain-heavy":
                s_mat[i][j] = rand_3dec(rng, 40.0, 100.0)
                r_mat[i][j] = rand_3dec(rng, 0.0, 0.2)
            elif family == "risk-heavy":
                s_mat[i][j] = rand_3dec(rng, 0.0, 15.0)
                r_mat[i][j] = rand_3dec(rng, 0.3, 1.0)
            else:
                s_mat[i][j] = rand_3dec(rng, 0.0, 100.0)
                r_mat[i][j] = rand_3dec(rng, 0.0, 1.0)

    # 4. Precedence pairs (u, v) consistent with hidden order: pos[u] < pos[v].
    max_possible = n * (n - 1) // 2
    if family == "dense-dag":
        target_m = min(max_possible, max(n, int(0.35 * max_possible)) if n <= 60 else min(max_possible, 12 * n))
    else:
        target_m = min(max_possible, rng.randint(max(0, n // 3), max(1, (3 * n) // 2)))

    edges_set = set()
    if max_possible <= 20000:
        all_pairs = [(perm[i], perm[j]) for i in range(n) for j in range(i + 1, n)]
        edges = rng.sample(all_pairs, target_m)
    else:
        edges = []
        attempts = 0
        max_attempts = target_m * 10 + 100
        while len(edges) < target_m and attempts < max_attempts:
            attempts += 1
            i = rng.randrange(n - 1)
            j = rng.randrange(i + 1, n)
            pair = (perm[i], perm[j])
            if pair not in edges_set:
                edges_set.add(pair)
                edges.append(pair)
    rng.shuffle(edges)

    # 5. Intervals [l, r] containing hidden position pos[agent].
    intervals: List[Tuple[int, int]] = []
    for i in range(n):
        p = pos[i]
        if family == "narrow-intervals":
            left_pad = rng.randint(0, max(1, min(3, n // 5)))
            right_pad = rng.randint(0, max(1, min(3, n // 5)))
        elif family == "wide-intervals":
            left_pad = rng.randint(max(0, n // 3), n)
            right_pad = rng.randint(max(0, n // 3), n)
        else:
            left_pad = rng.randint(0, max(1, n // 2))
            right_pad = rng.randint(0, max(1, n // 2))
        l_bound = max(1, p - left_pad)
        r_bound = min(n, p + right_pad)
        intervals.append((l_bound, r_bound))

    # 6. Exact hidden cost in milli-units (x1000) -> Cost * 10^6.
    t_milli = to_milli(l0)
    cost_micro = 0
    for agent in perm:
        o_m = to_milli(o_vals[agent])
        pin_m = to_milli(pin_vals[agent])
        pout_m = to_milli(pout_vals[agent])
        cost_micro += pin_m * t_milli + pout_m * o_m
        t_milli += o_m

    # Compute exact B in milli-units so B_m * 1000 >= ceil(cost_micro * slack).
    slack_num = int(round(slack * 100))
    slack_den = 100
    b_milli = (cost_micro * slack_num + slack_den * 1000 - 1) // (slack_den * 1000)
    b_val = b_milli / 1000.0

    # 7. Format output.
    lines: List[str] = []
    lines.append(f"{n} {l0:.3f} {b_val:.3f}")
    for i in range(n):
        lines.append(f"{q_vals[i]:.3f} {o_vals[i]:.3f} {pin_vals[i]:.3f} {pout_vals[i]:.3f}")
    for i in range(n):
        lines.append(" ".join(f"{s_mat[i][j]:.3f}" for j in range(n)))
    for i in range(n):
        lines.append(" ".join(f"{r_mat[i][j]:.3f}" for j in range(n)))
    lines.append(str(len(edges)))
    for u, v in edges:
        lines.append(f"{u + 1} {v + 1}")
    for l_bound, r_bound in intervals:
        lines.append(f"{l_bound} {r_bound}")

    hidden_str = " ".join(str(agent + 1) for agent in perm) + "\n"
    return "\n".join(lines) + "\n", hidden_str


def main() -> None:
    parser = argparse.ArgumentParser(description="Generate feasible icpc-routing instances.")
    parser.add_argument("--family", choices=FAMILIES + ["suite"], required=True, help="Instance family or 'suite'.")
    parser.add_argument("--seed", type=int, default=42, help="Random seed.")
    parser.add_argument("--n", type=int, default=50, help="Number of agents (ignored for 'suite').")
    parser.add_argument("--out", type=str, default="", help="Output file path (or directory when --family suite).")
    args = parser.parse_args()

    if args.family == "suite":
        out_dir = args.out or os.path.join(os.path.dirname(__file__), "..", "data")
        os.makedirs(out_dir, exist_ok=True)
        rng = random.Random(args.seed)
        for fam in FAMILIES:
            n_small = rng.randint(5, 20)
            s_small = rng.randint(1, 10**6)
            content_small, hid_small = generate_instance(fam, s_small, n_small)
            path_small = os.path.join(out_dir, f"{fam}_small.in")
            hid_path_small = os.path.join(out_dir, f"{fam}_small.hid")
            with open(path_small, "w", encoding="utf-8") as f:
                f.write(content_small)
            with open(hid_path_small, "w", encoding="utf-8") as f:
                f.write(hid_small)

            s_large = rng.randint(1, 10**6)
            content_large, hid_large = generate_instance(fam, s_large, 500)
            path_large = os.path.join(out_dir, f"{fam}_n500.in")
            hid_path_large = os.path.join(out_dir, f"{fam}_n500.hid")
            with open(path_large, "w", encoding="utf-8") as f:
                f.write(content_large)
            with open(hid_path_large, "w", encoding="utf-8") as f:
                f.write(hid_large)
        print(f"Generated {len(FAMILIES) * 2} suite instances (+ .hid) in {out_dir}")
    else:
        content, hid_str = generate_instance(args.family, args.seed, args.n)
        if args.out:
            os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
            with open(args.out, "w", encoding="utf-8") as f:
                f.write(content)
            hid_out = args.out[:-3] + ".hid" if args.out.endswith(".in") else args.out + ".hid"
            with open(hid_out, "w", encoding="utf-8") as f:
                f.write(hid_str)
        else:
            print(content, end="")


if __name__ == "__main__":
    main()
