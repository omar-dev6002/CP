#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
TAG="${1:-manual}"
DATA_DIR="${2:-$ROOT_DIR/data}"
SRC_CPP="${3:-$ROOT_DIR/src/solve.cpp}"
RESULTS_CSV="$ROOT_DIR/results/log.csv"
DEBUG_FLAG="${BENCH_DEBUG:--DDEBUG}"

EXE_EXT=""
STATIC_FLAG=""
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        EXE_EXT=".exe"
        STATIC_FLAG="-static"
        ;;
esac

SOLVER_BIN="$ROOT_DIR/.bench_solver${EXE_EXT}"
LOCAL_SCORER_CPP="$ROOT_DIR/tools/local_scorer.cpp"
LOCAL_SCORER_BIN="$ROOT_DIR/tools/local_scorer${EXE_EXT}"
MY_SCORER_CPP="$ROOT_DIR/tools/my_scorer.cpp"
MY_SCORER_BIN="$ROOT_DIR/tools/my_scorer${EXE_EXT}"

g++ -O2 -std=c++17 $STATIC_FLAG $DEBUG_FLAG "$SRC_CPP" -o "$SOLVER_BIN"

SCORER_BIN=""
if [[ -f "$LOCAL_SCORER_BIN" || -f "$LOCAL_SCORER_CPP" ]]; then
    if [[ -f "$LOCAL_SCORER_CPP" && ( ! -f "$LOCAL_SCORER_BIN" || "$LOCAL_SCORER_CPP" -nt "$LOCAL_SCORER_BIN" ) ]]; then
        g++ -O2 -std=c++17 $STATIC_FLAG "$LOCAL_SCORER_CPP" -o "$LOCAL_SCORER_BIN"
    fi
    SCORER_BIN="$LOCAL_SCORER_BIN"
else
    if [[ ! -f "$MY_SCORER_BIN" || "$MY_SCORER_CPP" -nt "$MY_SCORER_BIN" ]]; then
        g++ -O2 -std=c++17 $STATIC_FLAG "$MY_SCORER_CPP" -o "$MY_SCORER_BIN"
    fi
    SCORER_BIN="$MY_SCORER_BIN"
fi

if [[ ! -f "$RESULTS_CSV" ]]; then
    echo "timestamp,tag,instance,family,valid,points" > "$RESULTS_CSV"
fi

TMP_OUT="$ROOT_DIR/.bench_tmp.out"
TMP_ERR="$ROOT_DIR/.bench_tmp.err"
trap 'rm -f "$TMP_OUT" "$TMP_ERR" "$SOLVER_BIN"' EXIT

HAS_GNU_TIMEOUT=0
if command -v timeout >/dev/null 2>&1 && timeout --version >/dev/null 2>&1; then
    HAS_GNU_TIMEOUT=1
fi

TIMESTAMP="$(date -u +"%Y-%m-%dT%H:%M:%SZ")"

declare -A fam_sum
declare -A fam_cnt
declare -A fam_valid
FAMILIES_ORDER=()
TOTAL_SUM="0"
TOTAL_CNT=0
TOTAL_VALID=0

echo "Using scorer: $(basename "$SCORER_BIN")"
echo ""

# --- HIDDEN CHECK ---
shopt -s nullglob
HIDS=("$DATA_DIR"/*.hid)
shopt -u nullglob

if [[ ${#HIDS[@]} -gt 0 ]]; then
    echo "=== HIDDEN CHECK ==="
    printf "%-26s %-8s %-10s %-14s %-14s %-10s\n" "Instance" "Valid" "Points" "Cost(hid)" "B" "B/Cost"
    printf "%-26s %-8s %-10s %-14s %-14s %-10s\n" "--------------------------" "--------" "----------" "--------------" "--------------" "----------"
    hid_fail=0
    for hid_file in "${HIDS[@]}"; do
        in_file="${hid_file%.hid}.in"
        base="$(basename "$in_file")"
        if [[ ! -f "$in_file" ]]; then
            echo "Missing .in for $hid_file"
            hid_fail=1
            continue
        fi
        sout="$("$SCORER_BIN" "$in_file" "$hid_file" 2>&1 | tr -d '\r' || true)"
        h_valid="INVALID"
        h_pts="0.000000"
        h_cost="-"
        h_b="-"
        h_ratio="-"
        if echo "$sout" | grep -q "^VALID"; then
            h_valid="VALID"
        else
            hid_fail=1
        fi
        if echo "$sout" | grep -q "points="; then
            h_pts="$(echo "$sout" | sed -n 's/.*points=\([0-9.eE+-]*\).*/\1/p' | head -n1)"
        fi
        if echo "$sout" | grep -q "cost="; then
            h_cost="$(echo "$sout" | sed -n 's/.*cost=\([0-9.eE+-]*\).*/\1/p' | head -n1)"
        fi
        if echo "$sout" | grep -q " B="; then
            h_b="$(echo "$sout" | sed -n 's/.* B=\([0-9.eE+-]*\).*/\1/p' | head -n1)"
        fi
        if [[ "$h_cost" != "-" && "$h_b" != "-" ]]; then
            h_ratio="$(awk -v b="$h_b" -v c="$h_cost" 'BEGIN { if (c > 0) printf "%.4f", b / c; else printf "inf" }')"
        fi
        printf "%-26s %-8s %-10s %-14s %-14s %-10s\n" "$base" "$h_valid" "$h_pts" "$h_cost" "$h_b" "$h_ratio"
    done
    echo ""
    if [[ $hid_fail -ne 0 ]]; then
        echo "ERROR: One or more .hid permutations were INVALID!"
        exit 1
    fi
fi

# --- SOLVER BENCHMARK ---
echo "=== SOLVER BENCHMARK ==="
printf "%-26s %-10s %-12s %-10s %-11s %-20s\n" "Instance" "Valid" "Points" "Time(ms)" "Iters/s" "Budget"
printf "%-26s %-10s %-12s %-10s %-11s %-20s\n" "--------------------------" "----------" "------------" "----------" "-----------" "--------------------"

shopt -s nullglob
INPUTS=("$DATA_DIR"/*.in)
shopt -u nullglob

if [[ ${#INPUTS[@]} -eq 0 ]]; then
    echo "No .in files found in $DATA_DIR"
    exit 1
fi

for in_file in "${INPUTS[@]}"; do
    base="$(basename "$in_file")"
    if [[ "$base" == sample*.in ]]; then
        family="sample"
    else
        family="$(echo "$base" | sed -E 's/(_small|_n[0-9]+(_s[0-9]+)?|_[0-9]+)?\.in$//')"
    fi

    if [[ -z "${fam_cnt[$family]+x}" ]]; then
        FAMILIES_ORDER+=("$family")
        fam_sum["$family"]="0"
        fam_cnt["$family"]=0
        fam_valid["$family"]=0
    fi

    run_status=0
    : > "$TMP_ERR"
    t_start="$(date +%s%N 2>/dev/null || echo 0)"
    if [[ $HAS_GNU_TIMEOUT -eq 1 ]]; then
        TIME_SCALE=1.0 timeout 7 "$SOLVER_BIN" < "$in_file" > "$TMP_OUT" 2> "$TMP_ERR" || run_status=$?
    else
        TIME_SCALE=1.0 "$SOLVER_BIN" < "$in_file" > "$TMP_OUT" 2> "$TMP_ERR" || run_status=$?
    fi
    t_end="$(date +%s%N 2>/dev/null || echo 0)"
    elapsed_ms="-"
    if [[ "$t_start" =~ ^[0-9]+$ && "$t_end" =~ ^[0-9]+$ && "$t_start" -gt 0 ]]; then
        elapsed_ms=$(( (t_end - t_start) / 1000000 ))
    fi

    valid="INVALID"
    points="0.000000"
    budget_status="-"
    ips_val="-"
    if [[ -s "$TMP_ERR" ]]; then
        err_line="$(tr -d '\r' < "$TMP_ERR" | tail -n1)"
        if echo "$err_line" | grep -q "time_ms="; then
            elapsed_ms="$(echo "$err_line" | sed -n 's/.*time_ms=\([0-9.]*\).*/\1/p' | head -n1)"
        fi
        if echo "$err_line" | grep -q "ips="; then
            ips_val="$(echo "$err_line" | sed -n 's/.*ips=\([0-9.]*\).*/\1/p' | head -n1)"
        fi
        rep_prefix=""
        if echo "$err_line" | grep -q "REPAIR=SUCCEEDED"; then
            rep_prefix="REPAIRED/"
        elif echo "$err_line" | grep -q "REPAIR=FAILED"; then
            rep_prefix="REP_FAIL/"
        fi
        if echo "$err_line" | grep -q "OVER BUDGET"; then
            budget_status="${rep_prefix}OVER BUDGET"
        elif echo "$err_line" | grep -q "OK"; then
            budget_status="${rep_prefix}OK"
        fi
    fi

    if [[ $run_status -eq 0 ]]; then
        if [[ "$elapsed_ms" != "-" ]] && awk -v t="$elapsed_ms" 'BEGIN { exit !(t > 5000.0) }'; then
            valid="TLE"
        else
            scorer_out="$("$SCORER_BIN" "$in_file" "$TMP_OUT" 2>&1 | tr -d '\r' || true)"
            if echo "$scorer_out" | grep -q "points="; then
                points="$(echo "$scorer_out" | sed -n 's/.*points=\([0-9.eE+-]*\).*/\1/p' | head -n1)"
                if echo "$scorer_out" | grep -q "^VALID"; then
                    valid="VALID"
                fi
            else
                last_num="$(echo "$scorer_out" | grep -Eo '[0-9]+(\.[0-9]+)?' | tail -n1 || true)"
                if [[ -n "$last_num" ]]; then
                    points="$last_num"
                    if awk -v p="$points" 'BEGIN { exit !(p > 0) }'; then
                        valid="VALID"
                    fi
                fi
            fi
        fi
        if [[ "$budget_status" == "-" ]]; then
            if [[ "$valid" == "VALID" ]]; then
                budget_status="OK"
            elif echo "$scorer_out" | grep -q "Cost .* > B"; then
                budget_status="OVER BUDGET"
            fi
        fi
    elif [[ $run_status -eq 124 ]]; then
        valid="TLE"
    else
        valid="RE"
    fi

    printf "%-26s %-10s %-12s %-10s %-11s %-20s\n" "$base" "$valid" "$points" "$elapsed_ms" "$ips_val" "$budget_status"
    echo "${TIMESTAMP},${TAG},${base},${family},${valid},${points}" >> "$RESULTS_CSV"

    fam_sum["$family"]="$(awk -v a="${fam_sum[$family]}" -v b="$points" 'BEGIN { printf "%.6f", a + b }')"
    fam_cnt["$family"]=$((fam_cnt[$family] + 1))
    if [[ "$valid" == "VALID" ]]; then
        fam_valid["$family"]=$((fam_valid["$family"] + 1))
        TOTAL_VALID=$((TOTAL_VALID + 1))
    fi
    TOTAL_SUM="$(awk -v a="$TOTAL_SUM" -v b="$points" 'BEGIN { printf "%.6f", a + b }')"
    TOTAL_CNT=$((TOTAL_CNT + 1))
done

echo ""
printf "%-20s %-10s %-12s\n" "Family" "Valid" "Avg Points"
printf "%-20s %-10s %-12s\n" "--------------------" "----------" "------------"
for fam in "${FAMILIES_ORDER[@]}"; do
    avg="$(awk -v s="${fam_sum[$fam]}" -v c="${fam_cnt[$fam]}" 'BEGIN { printf "%.6f", (c > 0 ? s / c : 0) }')"
    printf "%-20s %-10s %-12s\n" "$fam" "${fam_valid[$fam]}/${fam_cnt[$fam]}" "$avg"
done

overall_avg="$(awk -v s="$TOTAL_SUM" -v c="$TOTAL_CNT" 'BEGIN { printf "%.6f", (c > 0 ? s / c : 0) }')"
printf "%-20s %-10s %-12s\n" "OVERALL" "${TOTAL_VALID}/${TOTAL_CNT}" "$overall_avg"
