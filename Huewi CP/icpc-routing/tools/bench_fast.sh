#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
TAG="${1:-fast}"
DATA_DIR="${2:-$ROOT_DIR/data/train}"
SRC_CPP="${3:-$ROOT_DIR/src/solve.cpp}"
TIME_SCALE_VAL="${TIME_SCALE:-0.25}"
WORKERS="${WORKERS:-4}"

EXE_EXT=""
STATIC_FLAG=""
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        EXE_EXT=".exe"
        STATIC_FLAG="-static"
        ;;
esac

SOLVER_BIN="$ROOT_DIR/.bench_fast_solver${EXE_EXT}"
SCORER_BIN="$ROOT_DIR/tools/my_scorer${EXE_EXT}"
if [[ -f "$ROOT_DIR/tools/local_scorer${EXE_EXT}" || -f "$ROOT_DIR/tools/local_scorer.cpp" ]]; then
    if [[ -f "$ROOT_DIR/tools/local_scorer.cpp" && ( ! -f "$ROOT_DIR/tools/local_scorer${EXE_EXT}" || "$ROOT_DIR/tools/local_scorer.cpp" -nt "$ROOT_DIR/tools/local_scorer${EXE_EXT}" ) ]]; then
        g++ -O2 -std=c++17 $STATIC_FLAG "$ROOT_DIR/tools/local_scorer.cpp" -o "$ROOT_DIR/tools/local_scorer${EXE_EXT}"
    fi
    SCORER_BIN="$ROOT_DIR/tools/local_scorer${EXE_EXT}"
elif [[ ! -f "$SCORER_BIN" || "$ROOT_DIR/tools/my_scorer.cpp" -nt "$SCORER_BIN" ]]; then
    g++ -O2 -std=c++17 $STATIC_FLAG "$ROOT_DIR/tools/my_scorer.cpp" -o "$SCORER_BIN"
fi

g++ -O2 -std=c++17 $STATIC_FLAG -DDEBUG "$SRC_CPP" -o "$SOLVER_BIN"
trap 'rm -f "$SOLVER_BIN"' EXIT

python - "$TAG" "$DATA_DIR" "$SOLVER_BIN" "$SCORER_BIN" "$TIME_SCALE_VAL" "$WORKERS" <<'PY'
import concurrent.futures
import glob
import os
import re
import subprocess
import sys
import tempfile
import time
from collections import defaultdict

tag, data_dir, solver_bin, scorer_bin, ts_val, workers_s = sys.argv[1:7]
workers = int(workers_s)

inputs = sorted(glob.glob(os.path.join(data_dir, "*.in")))
if not inputs:
    print(f"No .in files in {data_dir}")
    sys.exit(1)

def get_family(base: str) -> str:
    if base.startswith("sample"):
        return "sample"
    return re.sub(r"(_small|_n[0-9]+(_s[0-9]+)?|_[0-9]+)?\.in$", "", base)

def run_one(in_path: str):
    base = os.path.basename(in_path)
    fam = get_family(base)
    env = dict(os.environ)
    env["TIME_SCALE"] = ts_val
    data = open(in_path, "rb").read()
    r = subprocess.run([solver_bin], input=data, capture_output=True, env=env, timeout=10)
    err = r.stderr.decode(errors="replace")
    m_t = re.search(r"time_ms=([0-9.]+)", err)
    int_ms = float(m_t.group(1)) if m_t else 0.0
    m_ips = re.search(r"ips=([0-9.]+)", err)
    ips = float(m_ips.group(1)) if m_ips else 0.0

    with tempfile.NamedTemporaryFile(delete=False, suffix=".out") as tf:
        tf.write(r.stdout)
        tmp_out = tf.name
    try:
        sc = subprocess.run([scorer_bin, in_path, tmp_out], capture_output=True, text=True).stdout.strip()
    finally:
        if os.path.exists(tmp_out):
            os.remove(tmp_out)

    valid = sc.startswith("VALID") and r.returncode == 0
    m_p = re.search(r"points=([0-9.eE+-]+)", sc)
    pts = float(m_p.group(1)) if m_p else 0.0
    return base, fam, valid, pts, int_ms, ips

t0 = time.perf_counter()
with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as ex:
    results = list(ex.map(run_one, inputs))
wall_s = time.perf_counter() - t0

fam_pts = defaultdict(list)
fam_val = defaultdict(int)
tot_pts = []
tot_val = 0
ips_list = []

for base, fam, valid, pts, int_ms, ips in results:
    fam_pts[fam].append(pts)
    if valid:
        fam_val[fam] += 1
        tot_val += 1
    tot_pts.append(pts)
    ips_list.append(ips)

print(f"=== BENCH_FAST tag={tag} dir={os.path.basename(data_dir)} TIME_SCALE={ts_val} workers={workers} wall={wall_s:.2f}s ===")
print(f"{'Family':<20} {'Valid':<10} {'Avg Points':<12}")
print("-" * 44)
for fam in sorted(fam_pts.keys()):
    arr = fam_pts[fam]
    print(f"{fam:<20} {fam_val[fam]}/{len(arr):<8} {sum(arr)/len(arr):<12.6f}")
print("-" * 44)
avg_all = sum(tot_pts) / len(tot_pts)
avg_ips = sum(ips_list) / len(ips_list)
print(f"{'OVERALL':<20} {tot_val}/{len(tot_pts):<8} {avg_all:<12.6f} (avg_ips={avg_ips:.0f})")
PY
