#!/usr/bin/env python3
"""Generate exact minimum-cost oracle instances (Oracle 1: M=0, Oracle 2: disjoint chains)."""

import argparse
from functools import cmp_to_key
import os
import random


def exact_cost(perm, l0, o, pin, pout):
    t = l0
    c = 0
    for u in perm:
        c += pin[u] * t + pout[u] * o[u]
        t += o[u]
    return c


def smith_opt(n, l0, o, pin, pout):
    def cmp_node(a, b):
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
    return perm, exact_cost(perm, l0, o, pin, pout)


def sidney_chains_opt(chains, l0, o, pin, pout):
    def smith_le(o1, w1, o2, w2):
        if o1 == 0 and o2 == 0:
            return w1 <= w2
        if o1 == 0:
            return False
        if o2 == 0:
            return True
        return w1 * o2 <= w2 * o1

    all_blocks = []
    for ch in chains:
        stk = []
        for u in ch:
            stk.append([o[u], pin[u], [u]])
            while len(stk) >= 2 and smith_le(stk[-2][0], stk[-2][1], stk[-1][0], stk[-1][1]):
                b2 = stk.pop()
                b1 = stk.pop()
                stk.append([b1[0] + b2[0], b1[1] + b2[1], b1[2] + b2[2]])
        all_blocks.extend(stk)

    def cmp_blk(a, b):
        o1, w1 = a[0], a[1]
        o2, w2 = b[0], b[1]
        if o1 == 0 and o2 == 0:
            return -1 if w1 > w2 else (1 if w1 < w2 else 0)
        if o1 == 0:
            return -1
        if o2 == 0:
            return 1
        d = w1 * o2 - w2 * o1
        return -1 if d > 0 else (1 if d < 0 else 0)

    all_blocks.sort(key=cmp_to_key(cmp_blk))
    perm = []
    for _, _, nodes in all_blocks:
        perm.extend(nodes)
    return perm, exact_cost(perm, l0, o, pin, pout)


def gen_arrays(n, rng, maxvals_like):
    l0 = rng.randint(50000, 200000) if maxvals_like else rng.randint(1, 50)
    q = [round(rng.uniform(1.0, 50.0), 3) for _ in range(n)]
    o = []
    pin = []
    pout = []
    for i in range(n):
        if maxvals_like:
            oi = 0 if rng.random() < 0.1 else rng.randint(1000, 50000)
            pi = 1 if rng.random() < 0.15 else rng.randint(500, 10000)
            po = 1 if rng.random() < 0.15 else rng.randint(500, 10000)
        else:
            oi = 0 if rng.random() < 0.12 else rng.randint(1, 100)
            pi = 1 if rng.random() < 0.15 else rng.randint(2, 100)
            po = 1 if rng.random() < 0.15 else rng.randint(2, 100)
        o.append(oi)
        pin.append(pi)
        pout.append(po)
    # Force at least two O=0 and two pin=1, pout=1 agents when n >= 10
    if n >= 10:
        o[0] = 0
        o[1] = 0
        pin[2] = 1
        pout[2] = 1
        pin[3] = 1
        pout[3] = 1

    s_mat = [[0.0] * n for _ in range(n)]
    r_mat = [[0.0] * n for _ in range(n)]
    for i in range(n):
        for j in range(n):
            if i != j:
                s_mat[i][j] = round(rng.uniform(0.0, 100.0), 3)
                r_mat[i][j] = round(rng.uniform(0.0, 1.0), 3)
    return l0, q, o, pin, pout, s_mat, r_mat


def write_instance(path, n, l0, b_lim, q, o, pin, pout, s_mat, r_mat, edges):
    lines = [f"{n} {l0} {b_lim}"]
    for i in range(n):
        lines.append(f"{q[i]:.3f} {o[i]} {pin[i]} {pout[i]}")
    for i in range(n):
        lines.append(" ".join("0" if i == j else f"{s_mat[i][j]:.3f}" for j in range(n)))
    for i in range(n):
        lines.append(" ".join("0" if i == j else f"{r_mat[i][j]:.3f}" for j in range(n)))
    lines.append(str(len(edges)))
    for u, v in edges:
        lines.append(f"{u + 1} {v + 1}")
    for _ in range(n):
        lines.append(f"1 {n}")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--out1", default="icpc-routing/data/oracle1")
    parser.add_argument("--out2", default="icpc-routing/data/oracle2")
    args = parser.parse_args()
    os.makedirs(args.out1, exist_ok=True)
    os.makedirs(args.out2, exist_ok=True)

    sizes = [50, 200, 500]
    seeds = range(20)

    cnt1 = 0
    for n in sizes:
        for s in seeds:
            rng = random.Random(100000 + n * 100 + s)
            maxvals_like = (s % 5 == 0)
            l0, q, o, pin, pout, s_mat, r_mat = gen_arrays(n, rng, maxvals_like)
            perm_opt, c_opt = smith_opt(n, l0, o, pin, pout)
            assert c_opt <= 10**15, f"B overflow {c_opt}"
            for suffix, b_val in [("b0", c_opt), ("b1", c_opt + 1)]:
                stem = f"ora1_n{n}_s{s:02d}_{suffix}"
                in_path = os.path.join(args.out1, stem + ".in")
                hid_path = os.path.join(args.out1, stem + ".hid")
                meta_path = os.path.join(args.out1, stem + ".copt")
                write_instance(in_path, n, l0, b_val, q, o, pin, pout, s_mat, r_mat, [])
                with open(hid_path, "w", encoding="utf-8", newline="\n") as f:
                    f.write(" ".join(str(x + 1) for x in perm_opt) + "\n")
                with open(meta_path, "w", encoding="utf-8", newline="\n") as f:
                    f.write(f"{c_opt}\n")
                cnt1 += 1

    cnt2 = 0
    for n in sizes:
        for s in seeds:
            rng = random.Random(200000 + n * 100 + s)
            maxvals_like = (s % 5 == 0)
            l0, q, o, pin, pout, s_mat, r_mat = gen_arrays(n, rng, maxvals_like)
            nodes = list(range(n))
            rng.shuffle(nodes)
            chains = []
            edges = []
            idx = 0
            while idx < n:
                if idx == 0 and n >= 30:
                    # Include at least one longer non-trivial chain
                    clen = min(n - idx, rng.randint(15, 35))
                else:
                    clen = min(n - idx, rng.randint(2, 12) if rng.random() < 0.8 else 1)
                ch = nodes[idx:idx + clen]
                chains.append(ch)
                for j in range(len(ch) - 1):
                    edges.append((ch[j], ch[j + 1]))
                idx += clen
            perm_opt, c_opt = sidney_chains_opt(chains, l0, o, pin, pout)
            assert c_opt <= 10**15, f"B overflow {c_opt}"
            for suffix, b_val in [("b0", c_opt), ("b1", c_opt + 1)]:
                stem = f"ora2_n{n}_s{s:02d}_{suffix}"
                in_path = os.path.join(args.out2, stem + ".in")
                hid_path = os.path.join(args.out2, stem + ".hid")
                meta_path = os.path.join(args.out2, stem + ".copt")
                write_instance(in_path, n, l0, b_val, q, o, pin, pout, s_mat, r_mat, edges)
                with open(hid_path, "w", encoding="utf-8", newline="\n") as f:
                    f.write(" ".join(str(x + 1) for x in perm_opt) + "\n")
                with open(meta_path, "w", encoding="utf-8", newline="\n") as f:
                    f.write(f"{c_opt}\n")
                cnt2 += 1

    print(f"Generated {cnt1} oracle1 instances and {cnt2} oracle2 instances.")


if __name__ == "__main__":
    main()
