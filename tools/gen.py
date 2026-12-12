#!/usr/bin/env python3
"""Random feasible instance generator for icpc-routing."""

import argparse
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
    "maxvals",
]


def rand_3dec(rng: random.Random, lo: float, hi: float) -> float:
    return round(rng.uniform(lo, hi), 3)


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
    # N, L0, B, O, pin, pout are all integers; Q, S, R are reals (up to 3 decimals).
    slack_num = 150
    slack_den = 100
    if family == "loose":
        slack_num = 300
    elif family == "tight":
        slack_num = 102
    elif family == "cost-heavy":
        slack_num = 115
    elif family == "maxvals":
        slack_num = 200

    if family == "maxvals":
        l0 = 200000
    elif family == "cost-heavy":
        l0 = rng.randint(10, 50)
    else:
        l0 = rng.randint(1, 20)

    q_vals: List[float] = []
    o_vals: List[int] = []
    pin_vals: List[int] = []
    pout_vals: List[int] = []

    for _ in range(n):
        if family == "gain-heavy":
            q_vals.append(rand_3dec(rng, 1.0, 20.0))
        else:
            q_vals.append(rand_3dec(rng, 5.0, 50.0))

        if family == "maxvals":
            o_vals.append(50000)
            pin_vals.append(10000)
            pout_vals.append(10000)
        elif family == "cost-heavy":
            o_vals.append(rng.randint(20, 100))
            pin_vals.append(rng.randint(10, 50))
            pout_vals.append(rng.randint(5, 30))
        else:
            o_vals.append(rng.randint(1, 10))
            pin_vals.append(rng.randint(1, 5))
            pout_vals.append(rng.randint(1, 5))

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

    # 6. Exact integer hidden cost and integer budget B <= 1e15.
    t = l0
    hidden_cost = 0
    for agent in perm:
        hidden_cost += pin_vals[agent] * t + pout_vals[agent] * o_vals[agent]
        t += o_vals[agent]

    b_val = (hidden_cost * slack_num + slack_den - 1) // slack_den
    if b_val < hidden_cost:
        b_val = hidden_cost
    if b_val > 10**15:
        b_val = min(10**15, max(hidden_cost, b_val))
    if b_val < 1:
        b_val = 1

    # 7. Format output.
    lines: List[str] = []
    lines.append(f"{n} {l0} {b_val}")
    for i in range(n):
        lines.append(f"{q_vals[i]:.3f} {o_vals[i]} {pin_vals[i]} {pout_vals[i]}")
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
    parser.add_argument("--family", choices=FAMILIES + ["suite", "grid"], required=True, help="Instance family, 'suite', or 'grid'.")
    parser.add_argument("--seed", type=int, default=42, help="Random seed.")
    parser.add_argument("--n", type=int, default=50, help="Number of agents (ignored for 'suite'/'grid').")
    parser.add_argument("--out", type=str, default="", help="Output file path (or directory when --family suite/grid).")
    args = parser.parse_args()

    if args.family == "grid":
        out_dir = args.out or os.path.join(os.path.dirname(__file__), "..", "data", "suite")
        os.makedirs(out_dir, exist_ok=True)
        count = 0
        for fam_idx, fam in enumerate(FAMILIES):
            for n_val in (30, 150, 500):
                for seed_id in range(6):
                    inst_seed = args.seed * 10000 + fam_idx * 100 + n_val + seed_id * 17
                    content, hid_str = generate_instance(fam, inst_seed, n_val)
                    stem = f"{fam}_n{n_val}_s{seed_id}"
                    with open(os.path.join(out_dir, f"{stem}.in"), "w", encoding="utf-8") as f:
                        f.write(content)
                    with open(os.path.join(out_dir, f"{stem}.hid"), "w", encoding="utf-8") as f:
                        f.write(hid_str)
                    count += 1
        print(f"Generated {count} grid instances (+ .hid) in {out_dir}")
    elif args.family == "suite":
        out_dir = args.out or os.path.join(os.path.dirname(__file__), "..", "data")
        os.makedirs(out_dir, exist_ok=True)
        rng = random.Random(args.seed)
        count = 0
        for fam in FAMILIES:
            if fam == "maxvals":
                s_max = rng.randint(1, 10**6)
                content_max, hid_max = generate_instance(fam, s_max, 500)
                with open(os.path.join(out_dir, "maxvals_n500.in"), "w", encoding="utf-8") as f:
                    f.write(content_max)
                with open(os.path.join(out_dir, "maxvals_n500.hid"), "w", encoding="utf-8") as f:
                    f.write(hid_max)
                count += 1
                continue

            n_small = rng.randint(5, 20)
            s_small = rng.randint(1, 10**6)
            content_small, hid_small = generate_instance(fam, s_small, n_small)
            with open(os.path.join(out_dir, f"{fam}_small.in"), "w", encoding="utf-8") as f:
                f.write(content_small)
            with open(os.path.join(out_dir, f"{fam}_small.hid"), "w", encoding="utf-8") as f:
                f.write(hid_small)

            s_large = rng.randint(1, 10**6)
            content_large, hid_large = generate_instance(fam, s_large, 500)
            with open(os.path.join(out_dir, f"{fam}_n500.in"), "w", encoding="utf-8") as f:
                f.write(content_large)
            with open(os.path.join(out_dir, f"{fam}_n500.hid"), "w", encoding="utf-8") as f:
                f.write(hid_large)
            count += 2
        print(f"Generated {count} suite instances (+ .hid) in {out_dir}")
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
