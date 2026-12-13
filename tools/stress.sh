#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
NUM_CASES="${1:-500}"
SEED="${2:-12345}"
SOLVER_CPP="${3:-$ROOT_DIR/src/solve.cpp}"

EXE_EXT=""
STATIC_FLAG=""
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        EXE_EXT=".exe"
        STATIC_FLAG="-static"
        ;;
esac

SOLVER_BIN="$ROOT_DIR/src/solve${EXE_EXT}"
BRUTE_BIN="$ROOT_DIR/tools/brute${EXE_EXT}"
SCORER_BIN="$ROOT_DIR/tools/my_scorer${EXE_EXT}"
if [[ -f "$ROOT_DIR/tools/local_scorer${EXE_EXT}" || -f "$ROOT_DIR/tools/local_scorer.cpp" ]]; then
    if [[ -f "$ROOT_DIR/tools/local_scorer.cpp" && ( ! -f "$ROOT_DIR/tools/local_scorer${EXE_EXT}" || "$ROOT_DIR/tools/local_scorer.cpp" -nt "$ROOT_DIR/tools/local_scorer${EXE_EXT}" ) ]]; then
        g++ -O2 -std=c++17 $STATIC_FLAG "$ROOT_DIR/tools/local_scorer.cpp" -o "$ROOT_DIR/tools/local_scorer${EXE_EXT}"
    fi
    SCORER_BIN="$ROOT_DIR/tools/local_scorer${EXE_EXT}"
elif [[ ! -f "$SCORER_BIN" || "$ROOT_DIR/tools/my_scorer.cpp" -nt "$SCORER_BIN" ]]; then
    g++ -O2 -std=c++17 $STATIC_FLAG "$ROOT_DIR/tools/my_scorer.cpp" -o "$SCORER_BIN"
fi

g++ -O2 -std=c++17 $STATIC_FLAG -DHC_DEADLINE_MS=20.0 "$SOLVER_CPP" -o "$SOLVER_BIN"
g++ -O2 -std=c++17 $STATIC_FLAG "$ROOT_DIR/tools/brute.cpp" -o "$BRUTE_BIN"

TMP_DIR="$ROOT_DIR/.stress_tmp"
rm -rf "$TMP_DIR"
mkdir -p "$TMP_DIR"
trap 'rm -rf "$TMP_DIR"' EXIT

# Generate NUM_CASES random tiny instances (N=2..8) + 20 extra ultra-tight instances (B=min_cost, min_cost+1).
TOTAL_CASES=$((NUM_CASES + 20))
python - "$TMP_DIR" "$NUM_CASES" "$SEED" "$ROOT_DIR/tools" "$BRUTE_BIN" <<'PY'
import os
import random
import re
import subprocess
import sys

out_dir = sys.argv[1]
num_cases = int(sys.argv[2])
seed = int(sys.argv[3])
tools_dir = sys.argv[4]
brute_bin = sys.argv[5]
sys.path.insert(0, tools_dir)

import gen

rng = random.Random(seed)
fams = [f for f in gen.FAMILIES if f != "maxvals"]

for idx in range(num_cases):
    n = rng.randint(2, 8)
    fam = rng.choice(fams)
    if idx % 4 == 0:
        fam = "tight"
    s = rng.randint(1, 10**9)
    content, _ = gen.generate_instance(fam, s, n)
    if idx % 5 == 0:
        lines = content.splitlines()
        hdr = lines[0].split()
        b_val = int(hdr[2])
        b_new = max(1, (b_val * rng.randint(98, 100)) // 102)
        lines[0] = f"{hdr[0]} {hdr[1]} {b_new}"
        content = "\n".join(lines) + "\n"
    with open(os.path.join(out_dir, f"case_{idx:04d}.in"), "w", encoding="utf-8") as f:
        f.write(content)

# 20 extra tiny tight-budget instances: B = min_cost (10) and B = min_cost + 1 (10).
for k in range(20):
    n = rng.randint(4, 8)
    fam = rng.choice(["tight", "cost-heavy", "dense-dag", "narrow-intervals"])
    s = rng.randint(1, 10**9)
    content, _ = gen.generate_instance(fam, s, n)
    lines = content.splitlines()
    hdr = lines[0].split()
    lines[0] = f"{hdr[0]} {hdr[1]} 1000000000000000"
    probe_path = os.path.join(out_dir, f"case_{num_cases + k:04d}.in")
    with open(probe_path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    res = subprocess.run([brute_bin, probe_path], capture_output=True, text=True, check=True).stdout.strip()
    m_cost = re.search(r"min_cost=([0-9]+)", res)
    min_cost = int(m_cost.group(1))
    b_tight = min_cost if (k % 2 == 0) else (min_cost + 1)
    lines[0] = f"{hdr[0]} {hdr[1]} {b_tight}"
    with open(probe_path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
PY

# Run comparison loop in Python calling the compiled binaries (avoids 1500 bash subshell forks).
python - "$TMP_DIR" "$TOTAL_CASES" "$SOLVER_BIN" "$BRUTE_BIN" "$SCORER_BIN" "$ROOT_DIR/data" <<'PY'
import os
import re
import shutil
import subprocess
import sys

tmp_dir, n_cases_s, solver_bin, brute_bin, scorer_bin, data_dir = sys.argv[1:7]
n_cases = int(n_cases_s)

feasible = 0
infeasible = 0
invalid_when_feasible = 0
suboptimal = 0
ratios = []
solve_sum = 0.0
brute_sum = 0.0

for idx in range(n_cases):
    in_path = os.path.join(tmp_dir, f"case_{idx:04d}.in")
    out_path = os.path.join(tmp_dir, f"case_{idx:04d}.out")

    brute_res = subprocess.run([brute_bin, in_path], capture_output=True, text=True, check=True).stdout.strip()
    if brute_res.startswith("INFEASIBLE"):
        infeasible += 1
        continue

    feasible += 1
    m_pts = re.search(r"best_points=([0-9.eE+-]+)", brute_res)
    brute_pts = float(m_pts.group(1))

    with open(in_path, "rb") as fin, open(out_path, "wb") as fout:
        subprocess.run([solver_bin], stdin=fin, stdout=fout, check=True)

    sc_res = subprocess.run([scorer_bin, in_path, out_path], capture_output=True, text=True, check=True).stdout.strip()
    is_valid = sc_res.startswith("VALID")
    m_spts = re.search(r"points=([0-9.eE+-]+)", sc_res)
    solve_pts = float(m_spts.group(1)) if m_spts else 0.0

    if not is_valid:
        fail_path = os.path.join(data_dir, f"fail_{idx}.in")
        shutil.copyfile(in_path, fail_path)
        with open(out_path, "r", encoding="utf-8") as fout:
            solve_perm = fout.read().strip()
        print(f"[FAIL idx={idx}] saved={fail_path}")
        print(f"  brute: {brute_res}")
        print(f"  solve: perm={solve_perm} | {sc_res}")
        invalid_when_feasible += 1
    else:
        if solve_pts + 1e-6 < brute_pts:
            suboptimal += 1
        if brute_pts > 0:
            ratios.append(solve_pts / brute_pts)
    solve_sum += solve_pts
    brute_sum += brute_pts

avg_ratio = (sum(ratios) / len(ratios)) if ratios else 0.0
min_ratio = min(ratios) if ratios else 0.0
print(f"=== STRESS SUMMARY ({n_cases} tiny instances, N=2..8) ===")
print(f"Feasible (brute):              {feasible}/{n_cases} (infeasible={infeasible})")
print(f"(a) Invalid when feasible:     {invalid_when_feasible}/{feasible}")
print(f"(b) Score < brute best:        {suboptimal}/{feasible}")
print(f"Valid avg ratio (solve/brute): {avg_ratio:.6f} (min valid ratio={min_ratio:.6f})")
print(f"Overall avg solve / brute:     {solve_sum / feasible:.6f} / {brute_sum / feasible:.6f} ({(solve_sum / brute_sum) if brute_sum > 0 else 0.0:.6f})")
PY
