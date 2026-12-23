#!/usr/bin/env python3
import concurrent.futures
import glob
import os
import re
import subprocess
import sys

def run_one(args):
    exe, scorer, path = args
    with open(path[:-3] + ".copt", "r", encoding="utf-8") as f:
        c_opt = int(f.read().strip())
    with open(path, "rb") as f:
        inp = f.read()
    r = subprocess.run([exe], input=inp, capture_output=True)
    err = r.stderr.decode("utf-8", errors="replace")
    out_bytes = r.stdout
    out_tmp = path[:-3] + ".tmp.out"
    with open(out_tmp, "wb") as f:
        f.write(out_bytes)
    rs = subprocess.run([scorer, path, out_tmp], capture_output=True, text=True)
    try:
        os.remove(out_tmp)
    except OSError:
        pass
    s_out = rs.stdout.strip()
    valid = ("VALID" in s_out and "INVALID" not in s_out)
    m_cost = re.search(r"cost=(\d+)", s_out)
    cost = int(m_cost.group(1)) if m_cost else -1
    m_b = re.search(r"B=(\d+)", s_out)
    b_val = int(m_b.group(1)) if m_b else -1
    m_pts = re.search(r"points=([0-9.eE+-]+)", s_out)
    pts = float(m_pts.group(1)) if m_pts else 0.0
    m_fok = re.search(r"first_ok_ms=([0-9.eE+-]+)", err)
    first_ok_ms = float(m_fok.group(1)) if m_fok else -1.0
    m_t = re.search(r"time_ms=([0-9.eE+-]+)", err)
    time_ms = float(m_t.group(1)) if m_t else -1.0
    m_rep = re.search(r"REPAIR=(SUCCEEDED|FAILED)", err)
    repair = m_rep.group(1) if m_rep else "NOT_NEEDED"
    return {
        "name": os.path.basename(path),
        "valid": valid,
        "cost": cost,
        "b": b_val,
        "c_opt": c_opt,
        "diff": (cost - c_opt) if cost >= 0 else -1,
        "pts": pts,
        "first_ok_ms": first_ok_ms,
        "time_ms": time_ms,
        "repair": repair,
        "raw": s_out,
    }

def main():
    exe = sys.argv[1]
    folder = sys.argv[2]
    workers = int(sys.argv[3]) if len(sys.argv) > 3 else 4
    scorer = "icpc-routing/tools/my_scorer.exe"
    files = sorted(glob.glob(os.path.join(folder, "*.in")))
    tasks = [(exe, scorer, p) for p in files]
    results = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as ex:
        for res in ex.map(run_one, tasks):
            results.append(res)
    valids = sum(1 for r in results if r["valid"])
    fails = [r for r in results if not r["valid"]]
    max_fok = max((r["first_ok_ms"] for r in results if r["first_ok_ms"] >= 0), default=-1.0)
    print(f"Folder={folder} Total={len(results)} Valid={valids}/{len(results)} MaxFirstOkMs={max_fok:.2f}")
    out_csv = os.path.join(folder, "results.csv")
    with open(out_csv, "w", encoding="utf-8", newline="\n") as f:
        f.write("name,valid,cost,c_opt,diff,b,pts,first_ok_ms,time_ms,repair\n")
        for r in results:
            f.write(f"{r['name']},{r['valid']},{r['cost']},{r['c_opt']},{r['diff']},{r['b']},{r['pts']:.6f},{r['first_ok_ms']:.2f},{r['time_ms']:.2f},{r['repair']}\n")
    if fails:
        print(f"FAILURES ({len(fails)}):")
        for r in fails[:30]:
            print(f"  {r['name']} valid={r['valid']} cost={r['cost']} c_opt={r['c_opt']} diff={r['diff']} b={r['b']} first_ok={r['first_ok_ms']:.2f} repair={r['repair']}")
    else:
        diffs = [r["diff"] for r in results]
        print(f"ALL VALID! min_diff={min(diffs)} max_diff={max(diffs)}")
        for r in results[:6]:
            print(f"  sample {r['name']}: valid={r['valid']} cost={r['cost']} diff={r['diff']} first_ok={r['first_ok_ms']:.2f} repair={r['repair']}")

if __name__ == "__main__":
    main()
