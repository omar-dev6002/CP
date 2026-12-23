#!/usr/bin/env python3
"""Validate .in instance files against statement constraints."""

import glob
import os
import re
import sys
from collections import deque

INT_RE = re.compile(r"^[0-9]+$")
REAL_RE = re.compile(r"^[0-9]{1,3}(?:\.[0-9]{1,3})?$")


def parse_int(tok: str, name: str, lo: int, hi: int) -> int:
    if not INT_RE.match(tok):
        raise ValueError(f"{name}: expected non-negative integer, got '{tok}'")
    val = int(tok)
    if val < lo or val > hi:
        raise ValueError(f"{name}: {val} out of range [{lo}, {hi}]")
    return val


def parse_real(tok: str, name: str, lo: float, hi: float) -> float:
    if not REAL_RE.match(tok):
        raise ValueError(f"{name}: '{tok}' does not match ^[0-9]{{1,3}}(\\.[0-9]{{1,3}})?$")
    val = float(tok)
    if val < lo or val > hi:
        raise ValueError(f"{name}: {val} out of range [{lo}, {hi}]")
    return val


def validate_file(path: str) -> None:
    with open(path, "r", encoding="utf-8") as f:
        tokens = f.read().split()

    idx = 0

    def next_tok(label: str) -> str:
        nonlocal idx
        if idx >= len(tokens):
            raise ValueError(f"Unexpected EOF reading {label}")
        t = tokens[idx]
        idx += 1
        return t

    n = parse_int(next_tok("N"), "N", 1, 500)
    parse_int(next_tok("L0"), "L0", 0, 10**12)
    parse_int(next_tok("B"), "B", 1, 10**15)

    for i in range(1, n + 1):
        parse_real(next_tok(f"Q[{i}]"), f"Q[{i}]", 0.0, 999.999)
        parse_int(next_tok(f"O[{i}]"), f"O[{i}]", 0, 10**9)
        parse_int(next_tok(f"pin[{i}]"), f"pin[{i}]", 0, 10**9)
        parse_int(next_tok(f"pout[{i}]"), f"pout[{i}]", 0, 10**9)

    for i in range(1, n + 1):
        for j in range(1, n + 1):
            parse_real(next_tok(f"S[{i}][{j}]"), f"S[{i}][{j}]", 0.0, 100.0)

    for i in range(1, n + 1):
        for j in range(1, n + 1):
            parse_real(next_tok(f"R[{i}][{j}]"), f"R[{i}][{j}]", 0.0, 1.0)

    m = parse_int(next_tok("M"), "M", 0, n * (n - 1) // 2)
    adj = [[] for _ in range(n + 1)]
    indeg = [0] * (n + 1)
    seen_edges = set()

    for e in range(1, m + 1):
        u = parse_int(next_tok(f"u[{e}]"), f"u[{e}]", 1, n)
        v = parse_int(next_tok(f"v[{e}]"), f"v[{e}]", 1, n)
        if u == v:
            raise ValueError(f"Self-loop ({u}, {v})")
        if (u, v) in seen_edges:
            raise ValueError(f"Duplicate edge ({u}, {v})")
        seen_edges.add((u, v))
        adj[u].append(v)
        indeg[v] += 1

    # Acyclic DAG check via Kahn's algorithm.
    q = deque(i for i in range(1, n + 1) if indeg[i] == 0)
    visited = 0
    while q:
        u = q.popleft()
        visited += 1
        for v in adj[u]:
            indeg[v] -= 1
            if indeg[v] == 0:
                q.append(v)
    if visited != n:
        raise ValueError("Precedence graph contains a cycle")

    for i in range(1, n + 1):
        l_val = parse_int(next_tok(f"l[{i}]"), f"l[{i}]", 1, n)
        r_val = parse_int(next_tok(f"r[{i}]"), f"r[{i}]", 1, n)
        if l_val > r_val:
            raise ValueError(f"Invalid interval for agent {i}: [{l_val}, {r_val}]")

    if idx != len(tokens):
        raise ValueError(f"Trailing tokens found ({len(tokens) - idx} extra)")


def main() -> int:
    if len(sys.argv) > 1:
        paths = sys.argv[1:]
    else:
        data_dir = os.path.join(os.path.dirname(__file__), "..", "data")
        paths = sorted(glob.glob(os.path.join(data_dir, "*.in")))

    if not paths:
        print("No .in files found.")
        return 1

    failed = 0
    for p in paths:
        name = os.path.basename(p)
        try:
            validate_file(p)
            print(f"OK   {name}")
        except ValueError as exc:
            print(f"FAIL {name}: {exc}")
            failed += 1

    print(f"Validated {len(paths)} files: {len(paths) - failed} OK, {failed} FAIL")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
