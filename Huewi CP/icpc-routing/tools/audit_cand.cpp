#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <queue>
#include <sstream>
#include <string>
#include <vector>

using i64 = long long;

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Usage: audit_cand <input.in> <sol.out>\n";
        return 1;
    }
    std::ifstream fin(argv[1]);
    std::ifstream fsol(argv[2]);
    if (!fin || !fsol) return 2;

    int n;
    i64 l0, b_lim;
    if (!(fin >> n >> l0 >> b_lim)) return 3;
    std::vector<double> q(n);
    double q_sum = 0.0;
    for (int i = 0; i < n; ++i) {
        i64 o, pin, pout;
        fin >> q[i] >> o >> pin >> pout;
        q_sum += q[i];
    }
    std::vector<double> S(n * n), R(n * n);
    for (int i = 0; i < n * n; ++i) fin >> S[i];
    for (int i = 0; i < n * n; ++i) fin >> R[i];
    int m;
    fin >> m;
    std::vector<std::vector<int>> adj(n);
    std::vector<int> indeg(n, 0);
    for (int i = 0; i < m; ++i) {
        int u, v;
        fin >> u >> v;
        --u; --v;
        adj[u].push_back(v);
        ++indeg[v];
    }
    std::vector<int> l_bound(n), r_bound(n);
    for (int i = 0; i < n; ++i) {
        int l, r;
        fin >> l >> r;
        l_bound[i] = l - 1;
        r_bound[i] = r - 1;
    }

    std::vector<int> perm(n);
    for (int i = 0; i < n; ++i) {
        if (!(fsol >> perm[i])) return 4;
        --perm[i];
    }

    // Topo sort
    std::vector<int> rem = indeg, topo;
    std::queue<int> qq;
    for (int i = 0; i < n; ++i) if (rem[i] == 0) qq.push(i);
    while (!qq.empty()) {
        int u = qq.front(); qq.pop();
        topo.push_back(u);
        for (int v : adj[u]) if (--rem[v] == 0) qq.push(v);
    }

    // Window tightening along DAG (same as solver)
    for (int u : topo) {
        for (int v : adj[u]) l_bound[v] = std::max(l_bound[v], l_bound[u] + 1);
    }
    for (int idx = n - 1; idx >= 0; --idx) {
        int u = topo[idx];
        for (int v : adj[u]) r_bound[u] = std::min(r_bound[u], r_bound[v] - 1);
    }

    int W = (n + 63) >> 6;
    std::vector<std::array<uint64_t, 8>> anc(n), desc(n);
    for (int i = 0; i < n; ++i) { anc[i].fill(0); desc[i].fill(0); }
    for (int idx = n - 1; idx >= 0; --idx) {
        int u = topo[idx];
        for (int v : adj[u]) {
            desc[u][v >> 6] |= (1ULL << (v & 63));
            for (int w = 0; w < W; ++w) desc[u][w] |= desc[v][w];
        }
    }
    for (int u : topo) {
        for (int v : adj[u]) {
            anc[v][u >> 6] |= (1ULL << (u & 63));
            for (int w = 0; w < W; ++w) anc[v][w] |= anc[u][w];
        }
    }

    // Compute G_best from solution
    double g_best = 0.0;
    for (int k = 0; k + 1 < n; ++k) {
        g_best += S[perm[k] * n + perm[k + 1]];
    }

    double est_qg = q_sum + 50.0 * std::max(1, n - 1);
    double r_weight = 0.002 * est_qg;
    double kappa = 1.0 / (q_sum + g_best);

    auto has_bit = [](const std::array<uint64_t, 8>& bs, int v) -> bool {
        return ((bs[v >> 6] >> (v & 63)) & 1ULL) != 0;
    };

    auto is_impossible_adj = [&](int a, int b) -> bool {
        if (has_bit(anc[a], b)) return true; // b must precede a
        // Transitive intermediate w with a < w < b: desc[a] & anc[b] != 0
        for (int w = 0; w < W; ++w) {
            if (desc[a][w] & anc[b][w]) return true;
        }
        // Windows allow no adjacent slots: pos[a]=k, pos[b]=k+1 -> k in [l_a, r_a], k+1 in [l_b, r_b]
        // Exists k iff max(l_a, l_b - 1) <= min(r_a, r_b - 1), i.e. fail iff r_a + 1 < l_b or l_a + 1 > r_b
        if (r_bound[a] + 1 < l_bound[b] || l_bound[a] + 1 > r_bound[b]) return true;
        return false;
    };

    auto build_and_eval = [&](int mode, int K) -> double {
        std::vector<std::vector<int>> top_succ(n);
        std::vector<std::pair<double, int>> cands;
        cands.reserve(n);
        for (int u = 0; u < n; ++u) {
            cands.clear();
            for (int v = 0; v < n; ++v) {
                if (v == u) continue;
                if (mode == 0) {
                    if (has_bit(anc[u], v)) continue;
                    double val = S[u * n + v] - r_weight * R[u * n + v];
                    cands.push_back({val, v});
                } else if (mode == 1) {
                    if (has_bit(anc[u], v)) continue;
                    double val = kappa * S[u * n + v] - 0.002 * R[u * n + v];
                    cands.push_back({val, v});
                } else {
                    if (is_impossible_adj(u, v)) continue;
                    double val = kappa * S[u * n + v] - 0.002 * R[u * n + v];
                    cands.push_back({val, v});
                }
            }
            int keep = std::min(K, static_cast<int>(cands.size()));
            if (keep > 0) {
                std::partial_sort(cands.begin(), cands.begin() + keep, cands.end(),
                    [](const auto& a, const auto& b) { return a.first > b.first; });
                top_succ[u].resize(keep);
                for (int k = 0; k < keep; ++k) top_succ[u][k] = cands[k].second;
            }
        }
        int hits = 0;
        for (int k = 0; k + 1 < n; ++k) {
            int a = perm[k], b = perm[k + 1];
            const auto& lst = top_succ[a];
            if (std::find(lst.begin(), lst.end(), b) != lst.end()) ++hits;
        }
        return static_cast<double>(hits) / static_cast<double>(n - 1);
    };

    double c_i   = build_and_eval(0, 24);
    double c_ii  = build_and_eval(1, 24);
    double c_iii = build_and_eval(1, 48);
    double c_iv24 = build_and_eval(2, 24);
    double c_iv48 = build_and_eval(2, 48);

    std::cout << std::fixed << std::setprecision(4)
              << n << " " << g_best << " "
              << c_i << " " << c_ii << " " << c_iii << " " << c_iv24 << " " << c_iv48 << "\n";
    return 0;
}
