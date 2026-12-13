#!/usr/bin/env python3
"""Generate planted-optimum benchmark instances with known true optimal order H."""

import argparse
from functools import cmp_to_key
import math
import os
import random
from typing import List, Tuple


def smith_order(n: int, o: List[int], pin: List[int]) -> List[int]:
    def cmp_node(a: int, b: int) -> int:
        oa, wa = o[a], pin[a]
        ob, wb = o[b], pin[b]
        if oa == 0 and ob == 0:
            return -1 if wa > wb else (1 if wa < wb else (a - b))
        if oa == 0:
            return -1
        if ob == 0:
            return 1
        d = wa * ob - wb * oa
        if d != 0:
            return -1 if d > 0 else 1
        return a - b

    perm = list(range(n))
    perm.sort(key=cmp_to_key(cmp_node))
    return perm


def exact_cost(perm: List[int], l0: int, o: List[int], pin: List[int], pout: List[int]) -> int:
    t = l0
    c = 0
    for u in perm:
        c += pin[u] * t + pout[u] * o[u]
        t += o[u]
    return c


def generate_planted(
    n: int,
    density: str,
    width_mode: str,
    b_factor: str,
    seed: int,
) -> Tuple[str, str, str]:
    rng = random.Random(seed)
    l0 = rng.randint(5, 40)
    q_m = [rng.randint(5000, 50000) for _ in range(n)]
    o_vals = [0 if rng.random() < 0.1 else rng.randint(1, 50) for _ in range(n)]
    pin_vals = [rng.randint(1, 30) for _ in range(n)]
    pout_vals = [rng.randint(1, 20) for _ in range(n)]

    H = smith_order(n, o_vals, pin_vals)
    pos_h = [0] * n
    for idx, agent in enumerate(H):
        pos_h[agent] = idx + 1  # 1..N

    # Matrices S and R: background S in [0, 40], R in [0.3, 1.0]; planted adj H[k]->H[k+1] S=100, R=0.
    s_m = [[0] * n for _ in range(n)]
    r_m = [[0] * n for _ in range(n)]
    for i in range(n):
        for j in range(n):
            if i == j:
                continue
            s_m[i][j] = rng.randint(0, 40000)
            r_m[i][j] = rng.randint(300, 1000)
    for k in range(n - 1):
        u, v = H[k], H[k + 1]
        s_m[u][v] = 100000
        r_m[u][v] = 0

    # Precedence edges along H.
    max_possible = n * (n - 1) // 2
    if density == "low":
        target_m = min(max_possible, max(1, n // 2))
    elif density == "med":
        target_m = min(max_possible, 3 * n)
    elif density == "high":
        target_m = min(max_possible, max(n, int(0.35 * max_possible)) if n <= 60 else 12 * n)
    else:
        raise ValueError(f"Unknown density: {density}")

    edges_set = set()
    if max_possible <= 20000:
        all_pairs = [(H[i], H[j]) for i in range(n) for j in range(i + 1, n)]
        edges = rng.sample(all_pairs, target_m)
    else:
        edges = []
        attempts = 0
        max_attempts = target_m * 10 + 200
        while len(edges) < target_m and attempts < max_attempts:
            attempts += 1
            i = rng.randrange(n - 1)
            j = rng.randrange(i + 1, n)
            pair = (H[i], H[j])
            if pair not in edges_set:
                edges_set.add(pair)
                edges.append(pair)
    rng.shuffle(edges)

    # Windows [l, r] around H position.
    intervals: List[Tuple[int, int]] = []
    if width_mode == "w5":
        w_span = max(1, round(0.05 * n))
    elif width_mode == "w20":
        w_span = max(2, round(0.20 * n))
    elif width_mode == "w100":
        w_span = n
    else:
        raise ValueError(f"Unknown width_mode: {width_mode}")

    for i in range(n):
        if width_mode == "w100":
            intervals.append((1, n))
        else:
            p = pos_h[i]
            lp = rng.randint(0, w_span)
            rp = w_span - lp
            intervals.append((max(1, p - lp), min(n, p + rp)))

    cost_h = exact_cost(H, l0, o_vals, pin_vals, pout_vals)
    if b_factor == "B100":
        b_val = cost_h
    elif b_factor == "B105":
        b_val = (cost_h * 105 + 99) // 100
    elif b_factor == "B150":
        b_val = (cost_h * 3 + 1) // 2
    else:
        raise ValueError(f"Unknown b_factor: {b_factor}")
    b_val = max(1, cost_h, b_val)

    # True optimum metrics for H.
    q_sum_m = sum(q_m)
    g_h_m = 100000 * (n - 1)
    u_m = q_sum_m + g_h_m
    qg_frac = (q_sum_m + g_h_m) / float(u_m)  # 1.0
    cost_fac = math.exp(-cost_h / float(b_val))
    risk_fac = 1.0  # E(H) = 0
    opt_pts = 100.0 * qg_frac * cost_fac * risk_fac

    lines: List[str] = [f"{n} {l0} {b_val}"]
    for i in range(n):
        lines.append(f"{q_m[i] / 1000.0:.3f} {o_vals[i]} {pin_vals[i]} {pout_vals[i]}")
    for i in range(n):
        lines.append(" ".join(f"{s_m[i][j] / 1000.0:.3f}" for j in range(n)))
    for i in range(n):
        lines.append(" ".join(f"{r_m[i][j] / 1000.0:.3f}" for j in range(n)))
    lines.append(str(len(edges)))
    for u, v in edges:
        lines.append(f"{u + 1} {v + 1}")
    for lb, rb in intervals:
        lines.append(f"{lb} {rb}")

    hid_str = " ".join(str(a + 1) for a in H) + "\n"
    opt_str = (
        f"opt_points={opt_pts:.9f}\n"
        f"qg_frac={qg_frac:.9f}\n"
        f"cost_factor={cost_fac:.9f}\n"
        f"risk_factor={risk_fac:.9f}\n"
        f"cost_h={cost_h}\n"
        f"b_val={b_val}\n"
        f"g_h={g_h_m / 1000.0:.3f}\n"
        f"e_h=0.000\n"
    )
    return "\n".join(lines) + "\n", hid_str, opt_str


def main() -> None:
    parser = argparse.ArgumentParser(description="Generate planted-optimum benchmark suite.")
    parser.add_argument("--out", type=str, default="data/planted", help="Output directory.")
    parser.add_argument("--base-seed", type=int, default=20261213, help="Base RNG seed.")
    args = parser.parse_args()

    os.makedirs(args.out, exist_ok=True)
    count = 0
    for n in (30, 150, 500):
        for d_idx, density in enumerate(("low", "med", "high")):
            for w_idx, width_mode in enumerate(("w5", "w20", "w100")):
                for b_idx, b_factor in enumerate(("B100", "B105", "B150")):
                    for s_id in range(3):
                        seed = args.base_seed + n * 10000 + d_idx * 1000 + w_idx * 100 + b_idx * 10 + s_id
                        in_txt, hid_txt, opt_txt = generate_planted(n, density, width_mode, b_factor, seed)
                        stem = f"planted_n{n}_{density}_{width_mode}_{b_factor}_s{s_id}"
                        with open(os.path.join(args.out, f"{stem}.in"), "w", encoding="utf-8") as f:
                            f.write(in_txt)
                        with open(os.path.join(args.out, f"{stem}.hid"), "w", encoding="utf-8") as f:
                            f.write(hid_txt)
                        with open(os.path.join(args.out, f"{stem}.opt"), "w", encoding="utf-8") as f:
                            f.write(opt_txt)
                        count += 1
    print(f"Generated {count} planted instances in {args.out}")


if __name__ == "__main__":
    main()
