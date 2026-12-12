#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <queue>
#include <random>
#include <vector>

namespace {

using i64 = long long;

class FastScanner {
public:
    int next_char() {
        if (pos_ >= len_) {
            len_ = static_cast<int>(std::fread(buf_, 1, sizeof(buf_), stdin));
            pos_ = 0;
            if (len_ == 0) return EOF;
        }
        return static_cast<unsigned char>(buf_[pos_++]);
    }

    bool next_i64(i64& out) {
        int c = next_char();
        while (c != EOF && c <= ' ') c = next_char();
        if (c == EOF) return false;
        bool neg = false;
        if (c == '-') {
            neg = true;
            c = next_char();
        } else if (c == '+') {
            c = next_char();
        }
        i64 val = 0;
        while (c >= '0' && c <= '9') {
            val = val * 10 + (c - '0');
            c = next_char();
        }
        out = neg ? -val : val;
        return true;
    }

    bool next_int(int& out) {
        i64 v = 0;
        if (!next_i64(v)) return false;
        out = static_cast<int>(v);
        return true;
    }

    bool next_milli(i64& out) {
        int c = next_char();
        while (c != EOF && c <= ' ') c = next_char();
        if (c == EOF) return false;
        bool neg = false;
        if (c == '-') {
            neg = true;
            c = next_char();
        } else if (c == '+') {
            c = next_char();
        }
        i64 int_part = 0;
        while (c >= '0' && c <= '9') {
            int_part = int_part * 10 + (c - '0');
            c = next_char();
        }
        i64 frac_part = 0;
        if (c == '.') {
            c = next_char();
            int digits = 0;
            while (c >= '0' && c <= '9') {
                if (digits < 3) {
                    frac_part = frac_part * 10 + (c - '0');
                    ++digits;
                } else if (digits == 3 && c >= '5') {
                    frac_part += 1;
                    ++digits;
                }
                c = next_char();
            }
            while (digits < 3) {
                frac_part *= 10;
                ++digits;
            }
        }
        i64 val = int_part * 1000 + frac_part;
        out = neg ? -val : val;
        return true;
    }

private:
    char buf_[1 << 16];
    int pos_ = 0;
    int len_ = 0;
};

struct Instance {
    int n = 0;
    i64 l0 = 0;
    i64 b_lim = 0;
    std::vector<i64> q_m, o_val, pin_val, pout_val;
    std::vector<i64> s_m, r_m;
    std::vector<std::vector<int>> adj;
    std::vector<int> indeg;
    std::vector<int> l_orig, r_orig;
    std::vector<int> l_bound, r_bound;
};

struct State {
    const Instance& inst;
    std::vector<int> p;
    std::vector<int> pos;
    std::vector<i64> prefO;
    std::vector<i64> prefW;
    i64 cost = 0;
    i64 g_m = 0;
    i64 e_m = 0;
    i64 max_t = 0;
    i64 max_term = 0;

    explicit State(const Instance& ins, std::vector<int> init_p)
        : inst(ins),
          p(std::move(init_p)),
          pos(ins.n),
          prefO(ins.n + 1, 0),
          prefW(ins.n + 1, 0) {
        recompute_all();
    }

    void recompute_all() {
        int n = inst.n;
        prefO[0] = 0;
        prefW[0] = 0;
        i64 t = inst.l0;
        cost = 0;
        g_m = 0;
        e_m = 0;
        max_t = t;
        max_term = 0;

        for (int k = 0; k < n; ++k) {
            int u = p[k];
            pos[u] = k;
            prefO[k + 1] = prefO[k] + inst.o_val[u];
            prefW[k + 1] = prefW[k] + inst.pin_val[u];

            if (t > max_t) max_t = t;
            i64 term = inst.pin_val[u] * t + inst.pout_val[u] * inst.o_val[u];
            if (term > max_term) max_term = term;
            cost += term;
            t += inst.o_val[u];

            if (k + 1 < n) {
                int v = p[k + 1];
                g_m += inst.s_m[u * n + v];
                e_m += inst.r_m[u * n + v];
            }
        }
    }

    bool is_feasible_full() const {
        int n = inst.n;
        for (int k = 0; k < n; ++k) {
            int u = p[k];
            if (k < inst.l_orig[u] || k > inst.r_orig[u]) return false;
            for (int v : inst.adj[u]) {
                if (pos[u] >= pos[v]) return false;
            }
        }
        return true;
    }

    // Swapping adjacent blocks A=[a..b], B=[b+1..c], 0 <= a <= b < c < n.
    i64 delta_cost_swap_blocks(int a, int b, int c) const {
        i64 oA = prefO[b + 1] - prefO[a];
        i64 wA = prefW[b + 1] - prefW[a];
        i64 oB = prefO[c + 1] - prefO[b + 1];
        i64 wB = prefW[c + 1] - prefW[b + 1];
        return oB * wA - oA * wB;
    }

    void delta_ge_swap_blocks(int a, int b, int c, i64& dG, i64& dE) const {
        int n = inst.n;
        dG = 0;
        dE = 0;
        if (a > 0) {
            int u = p[a - 1], v = p[a];
            dG -= inst.s_m[u * n + v];
            dE -= inst.r_m[u * n + v];
        }
        {
            int u = p[b], v = p[b + 1];
            dG -= inst.s_m[u * n + v];
            dE -= inst.r_m[u * n + v];
        }
        if (c + 1 < n) {
            int u = p[c], v = p[c + 1];
            dG -= inst.s_m[u * n + v];
            dE -= inst.r_m[u * n + v];
        }
        if (a > 0) {
            int u = p[a - 1], v = p[b + 1];
            dG += inst.s_m[u * n + v];
            dE += inst.r_m[u * n + v];
        }
        {
            int u = p[c], v = p[a];
            dG += inst.s_m[u * n + v];
            dE += inst.r_m[u * n + v];
        }
        if (c + 1 < n) {
            int u = p[b], v = p[c + 1];
            dG += inst.s_m[u * n + v];
            dE += inst.r_m[u * n + v];
        }
    }

    bool can_swap_blocks(int a, int b, int c) const {
        int lenA = b - a + 1;
        int lenB = c - b;
        for (int idx = a; idx <= b; ++idx) {
            int u = p[idx];
            int new_pos = idx + lenB;
            if (new_pos < inst.l_bound[u] || new_pos > inst.r_bound[u]) {
                return false;
            }
        }
        for (int idx = b + 1; idx <= c; ++idx) {
            int v = p[idx];
            int new_pos = idx - lenA;
            if (new_pos < inst.l_bound[v] || new_pos > inst.r_bound[v]) {
                return false;
            }
        }
        for (int idx = a; idx <= b; ++idx) {
            int u = p[idx];
            for (int v : inst.adj[u]) {
                if (pos[v] >= b + 1 && pos[v] <= c) {
                    return false;
                }
            }
        }
        return true;
    }

    void apply_swap_blocks(int a, int b, int c, i64 dCost, i64 dG, i64 dE) {
        std::rotate(p.begin() + a, p.begin() + (b + 1), p.begin() + (c + 1));
        for (int k = a; k <= c; ++k) {
            int u = p[k];
            pos[u] = k;
            prefO[k + 1] = prefO[k] + inst.o_val[u];
            prefW[k + 1] = prefW[k] + inst.pin_val[u];
        }
        cost += dCost;
        g_m += dG;
        e_m += dE;
    }
};

#ifdef TEST_DELTAS
int run_delta_tests(State& st, int num_moves) {
    int n = st.inst.n;
    if (n < 2) {
        std::cout << "TEST_DELTAS n=" << n << " moves=0 mismatches=0\n";
        return 0;
    }
    std::mt19937_64 rng(424242);
    int mismatches = 0;
    int feas_applied = 0;

    for (int step = 0; step < num_moves; ++step) {
        int a = static_cast<int>(rng() % (n - 1));
        int c = a + 1 + static_cast<int>(rng() % (n - 1 - a));
        int b = a + static_cast<int>(rng() % (c - a));

        bool feas_fast = st.can_swap_blocks(a, b, c);
        i64 dCost = st.delta_cost_swap_blocks(a, b, c);
        i64 dG = 0, dE = 0;
        st.delta_ge_swap_blocks(a, b, c, dG, dE);

        i64 old_cost = st.cost;
        i64 old_g = st.g_m;
        i64 old_e = st.e_m;

        st.apply_swap_blocks(a, b, c, dCost, dG, dE);

        // Full from-scratch recomputation.
        i64 t = st.inst.l0;
        i64 full_cost = 0;
        i64 full_g = 0;
        i64 full_e = 0;
        for (int k = 0; k < n; ++k) {
            int u = st.p[k];
            full_cost += st.inst.pin_val[u] * t + st.inst.pout_val[u] * st.inst.o_val[u];
            t += st.inst.o_val[u];
            if (k + 1 < n) {
                int v = st.p[k + 1];
                full_g += st.inst.s_m[u * n + v];
                full_e += st.inst.r_m[u * n + v];
            }
        }
        bool feas_full = st.is_feasible_full();

        if (old_cost + dCost != full_cost ||
            old_g + dG != full_g ||
            old_e + dE != full_e ||
            feas_fast != feas_full) {
            ++mismatches;
        }

        if (!feas_fast) {
            // Revert swap: B has len (c - b), A has len (b - a + 1), new split is a + (c - b) - 1.
            int rev_b = a + (c - b) - 1;
            i64 rdCost = st.delta_cost_swap_blocks(a, rev_b, c);
            i64 rdG = 0, rdE = 0;
            st.delta_ge_swap_blocks(a, rev_b, c, rdG, rdE);
            st.apply_swap_blocks(a, rev_b, c, rdCost, rdG, rdE);
        } else {
            ++feas_applied;
        }
    }

    std::cout << "TEST_DELTAS n=" << n
              << " moves=" << num_moves
              << " feasible_applied=" << feas_applied
              << " mismatches=" << mismatches << "\n";
    return mismatches;
}
#endif

}  // namespace

int main(int argc, char** argv) {
    FastScanner sc;
    Instance inst;

    if (!sc.next_int(inst.n) || !sc.next_i64(inst.l0) || !sc.next_i64(inst.b_lim)) {
        return 0;
    }

    int n = inst.n;
    inst.q_m.resize(n);
    inst.o_val.resize(n);
    inst.pin_val.resize(n);
    inst.pout_val.resize(n);
    for (int i = 0; i < n; ++i) {
        sc.next_milli(inst.q_m[i]);
        sc.next_i64(inst.o_val[i]);
        sc.next_i64(inst.pin_val[i]);
        sc.next_i64(inst.pout_val[i]);
    }

    inst.s_m.resize(n * n);
    inst.r_m.resize(n * n);
    for (int i = 0; i < n * n; ++i) sc.next_milli(inst.s_m[i]);
    for (int i = 0; i < n * n; ++i) sc.next_milli(inst.r_m[i]);

    int m = 0;
    sc.next_int(m);
    inst.adj.assign(n, {});
    inst.indeg.assign(n, 0);
    for (int i = 0; i < m; ++i) {
        int u = 0, v = 0;
        sc.next_int(u);
        sc.next_int(v);
        --u;
        --v;
        inst.adj[u].push_back(v);
        ++inst.indeg[v];
    }

    inst.l_orig.resize(n);
    inst.r_orig.resize(n);
    for (int i = 0; i < n; ++i) {
        int l_in = 0, r_in = 0;
        sc.next_int(l_in);
        sc.next_int(r_in);
        inst.l_orig[i] = l_in - 1;
        inst.r_orig[i] = r_in - 1;
    }
    inst.l_bound = inst.l_orig;
    inst.r_bound = inst.r_orig;

    // Topological order via Kahn's algorithm.
    std::vector<int> rem_indeg = inst.indeg;
    std::queue<int> q;
    for (int i = 0; i < n; ++i) {
        if (rem_indeg[i] == 0) q.push(i);
    }
    std::vector<int> topo;
    topo.reserve(n);
    while (!q.empty()) {
        int u = q.front();
        q.pop();
        topo.push_back(u);
        for (int v : inst.adj[u]) {
            if (--rem_indeg[v] == 0) {
                q.push(v);
            }
        }
    }

    if (static_cast<int>(topo.size()) != n) {
        std::cerr << "Error: precedence graph has a cycle\n";
        return 1;
    }

    // Window tightening along the DAG (0-indexed).
    for (int u : topo) {
        for (int v : inst.adj[u]) {
            if (inst.l_bound[v] < inst.l_bound[u] + 1) {
                inst.l_bound[v] = inst.l_bound[u] + 1;
            }
        }
    }
    for (int idx = n - 1; idx >= 0; --idx) {
        int u = topo[idx];
        for (int v : inst.adj[u]) {
            if (inst.r_bound[u] > inst.r_bound[v] - 1) {
                inst.r_bound[u] = inst.r_bound[v] - 1;
            }
        }
    }

    // Earliest Deadline First with Smith's rule tie-breaker.
    auto is_better = [&](int a, int b) {
        if (inst.r_bound[a] != inst.r_bound[b]) return inst.r_bound[a] < inst.r_bound[b];
        bool za = (inst.o_val[a] == 0);
        bool zb = (inst.o_val[b] == 0);
        if (za != zb) return za;
        if (za && zb) {
            if (inst.pin_val[a] != inst.pin_val[b]) return inst.pin_val[a] > inst.pin_val[b];
            return a < b;
        }
        i64 lhs = inst.pin_val[a] * inst.o_val[b];
        i64 rhs = inst.pin_val[b] * inst.o_val[a];
        if (lhs != rhs) return lhs > rhs;
        return a < b;
    };

    std::vector<int> rem_preds = inst.indeg;
    std::vector<char> used(n, 0);
    std::vector<int> init_p;
    init_p.reserve(n);

    for (int k = 0; k < n; ++k) {
        int best = -1;
        for (int i = 0; i < n; ++i) {
            if (!used[i] && rem_preds[i] == 0 && inst.l_bound[i] <= k) {
                if (best == -1 || is_better(i, best)) {
                    best = i;
                }
            }
        }
        if (best == -1) {
            std::cerr << "Error: no available agent at position " << (k + 1) << "\n";
            return 1;
        }
        used[best] = 1;
        init_p.push_back(best);
        for (int v : inst.adj[best]) {
            --rem_preds[v];
        }
    }

    State st(inst, std::move(init_p));

#ifdef TEST_DELTAS
    int num_moves = (argc >= 2) ? std::atoi(argv[1]) : 1000000;
    int bad = run_delta_tests(st, num_moves);
    return bad > 0 ? 1 : 0;
#else
    (void)argc;
    (void)argv;
#endif

    // Budget repair: minimize Cost only (first improvement, random candidate order) if Cost > B.
    bool repaired = false;
    bool repair_needed = (st.cost > inst.b_lim);
    if (repair_needed && n >= 2) {
        auto start_tp = std::chrono::steady_clock::now();
        std::mt19937 rng(1337);
        std::vector<int> order_i(n), order_t(n);
        std::iota(order_i.begin(), order_i.end(), 0);
        std::iota(order_t.begin(), order_t.end(), 0);

        while (st.cost > inst.b_lim) {
            auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start_tp).count();
            if (elapsed_ms > 4000) break;

            bool improved = false;
            std::shuffle(order_i.begin(), order_i.end(), rng);
            std::shuffle(order_t.begin(), order_t.end(), rng);

            // First-improvement pass over single-element inserts in random order.
            for (int i : order_i) {
                for (int t : order_t) {
                    if (t == i) continue;
                    int a = (t > i) ? i : t;
                    int b = (t > i) ? i : (i - 1);
                    int c = (t > i) ? t : i;
                    i64 dCost = st.delta_cost_swap_blocks(a, b, c);
                    if (dCost < 0 && st.can_swap_blocks(a, b, c)) {
                        i64 dG = 0, dE = 0;
                        st.delta_ge_swap_blocks(a, b, c, dG, dE);
                        st.apply_swap_blocks(a, b, c, dCost, dG, dE);
                        improved = true;
                        break;
                    }
                }
                if (improved || st.cost <= inst.b_lim) break;
            }

            if (st.cost <= inst.b_lim) {
                repaired = true;
                break;
            }

            // If single inserts plateau, try random adjacent block swaps (a..b, b+1..c).
            if (!improved) {
                int block_trials = std::min(50000, n * n * 4);
                for (int tr = 0; tr < block_trials; ++tr) {
                    int a = static_cast<int>(rng() % (n - 1));
                    int c = a + 1 + static_cast<int>(rng() % (n - 1 - a));
                    int b = a + static_cast<int>(rng() % (c - a));
                    i64 dCost = st.delta_cost_swap_blocks(a, b, c);
                    if (dCost < 0 && st.can_swap_blocks(a, b, c)) {
                        i64 dG = 0, dE = 0;
                        st.delta_ge_swap_blocks(a, b, c, dG, dE);
                        st.apply_swap_blocks(a, b, c, dCost, dG, dE);
                        improved = true;
                        break;
                    }
                }
                if (st.cost <= inst.b_lim) {
                    repaired = true;
                    break;
                }
            }

            if (!improved) break;
        }
        st.recompute_all();
    }

#ifdef DEBUG
    if (repair_needed) {
        std::cerr << "REPAIR=" << (repaired ? "SUCCEEDED" : "FAILED") << " ";
    }
    std::cerr << "N=" << n
              << " Cost=" << st.cost
              << " B=" << inst.b_lim
              << " max_T=" << st.max_t
              << " max_term=" << st.max_term
              << " " << (st.cost <= inst.b_lim ? "OK" : "OVER BUDGET") << "\n";
#else
    (void)repaired;
    (void)repair_needed;
#endif

    for (int k = 0; k < n; ++k) {
        if (k > 0) std::cout << ' ';
        std::cout << (st.p[k] + 1);
    }
    std::cout << '\n';
    return 0;
}
