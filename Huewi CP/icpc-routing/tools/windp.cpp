#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <queue>
#include <string>
#include <vector>

namespace {

using i64 = long long;

struct SR {
    int32_t s;
    int32_t r;
};

struct Instance {
    int n = 0;
    int words = 0;
    i64 l0 = 0;
    i64 b_lim = 0;
    i64 q_sum_m = 0;
    std::vector<i64> q_m, o_val, pin_val, pout_val;
    std::vector<SR> sr;
    std::vector<std::vector<int>> adj;
    std::vector<int> indeg;
    std::vector<int> l_orig, r_orig;
    std::vector<int> l_bound, r_bound;
    std::vector<std::array<uint64_t, 8>> anc, desc;
};

struct XorShift64 {
    uint64_t state;
    explicit XorShift64(uint64_t s = 123456789ULL) : state(s ? s : 123456789ULL) {}
    inline uint64_t next_u64() {
        uint64_t x = state;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        return state = x;
    }
    inline uint32_t next_u32() { return static_cast<uint32_t>(next_u64() >> 32); }
};

bool load_instance(const std::string& path, Instance& inst) {
    std::ifstream fin(path);
    if (!fin) return false;
    if (!(fin >> inst.n >> inst.l0 >> inst.b_lim)) return false;
    int n = inst.n;
    inst.words = (n + 63) >> 6;
    inst.q_m.resize(n);
    inst.o_val.resize(n);
    inst.pin_val.resize(n);
    inst.pout_val.resize(n);
    inst.q_sum_m = 0;
    auto to_milli = [](double x) -> i64 {
        return static_cast<i64>(std::llround(x * 1000.0));
    };
    for (int i = 0; i < n; ++i) {
        double qv;
        fin >> qv >> inst.o_val[i] >> inst.pin_val[i] >> inst.pout_val[i];
        inst.q_m[i] = to_milli(qv);
        inst.q_sum_m += inst.q_m[i];
    }
    inst.sr.resize(n * n);
    for (int i = 0; i < n * n; ++i) {
        double sv;
        fin >> sv;
        inst.sr[i].s = static_cast<int32_t>(to_milli(sv));
    }
    for (int i = 0; i < n * n; ++i) {
        double rv;
        fin >> rv;
        inst.sr[i].r = static_cast<int32_t>(to_milli(rv));
    }
    int m = 0;
    fin >> m;
    inst.adj.assign(n, {});
    inst.indeg.assign(n, 0);
    for (int i = 0; i < m; ++i) {
        int u, v;
        fin >> u >> v;
        --u;
        --v;
        inst.adj[u].push_back(v);
        ++inst.indeg[v];
    }
    inst.l_orig.resize(n);
    inst.r_orig.resize(n);
    for (int i = 0; i < n; ++i) {
        int l, r;
        fin >> l >> r;
        inst.l_orig[i] = l - 1;
        inst.r_orig[i] = r - 1;
    }
    inst.l_bound = inst.l_orig;
    inst.r_bound = inst.r_orig;

    std::vector<int> rem = inst.indeg, topo;
    std::queue<int> qq;
    for (int i = 0; i < n; ++i) if (rem[i] == 0) qq.push(i);
    while (!qq.empty()) {
        int u = qq.front();
        qq.pop();
        topo.push_back(u);
        for (int v : inst.adj[u]) if (--rem[v] == 0) qq.push(v);
    }
    if (static_cast<int>(topo.size()) != n) return false;

    for (int u : topo) {
        for (int v : inst.adj[u]) {
            inst.l_bound[v] = std::max(inst.l_bound[v], inst.l_bound[u] + 1);
        }
    }
    for (int idx = n - 1; idx >= 0; --idx) {
        int u = topo[idx];
        for (int v : inst.adj[u]) {
            inst.r_bound[u] = std::min(inst.r_bound[u], inst.r_bound[v] - 1);
        }
    }

    inst.anc.assign(n, {});
    inst.desc.assign(n, {});
    int Ww = inst.words;
    for (int i = 0; i < n; ++i) {
        inst.anc[i].fill(0);
        inst.desc[i].fill(0);
    }
    for (int idx = n - 1; idx >= 0; --idx) {
        int u = topo[idx];
        for (int v : inst.adj[u]) {
            inst.desc[u][v >> 6] |= (1ULL << (v & 63));
            for (int w = 0; w < Ww; ++w) inst.desc[u][w] |= inst.desc[v][w];
        }
    }
    for (int u : topo) {
        for (int v : inst.adj[u]) {
            inst.anc[v][u >> 6] |= (1ULL << (u & 63));
            for (int w = 0; w < Ww; ++w) inst.anc[v][w] |= inst.anc[u][w];
        }
    }
    return true;
}

bool eval_full(const Instance& inst, const std::vector<int>& perm, i64& out_cost, i64& out_g_m, i64& out_e_m) {
    int n = inst.n;
    std::vector<int> p_pos(n, -1);
    for (int k = 0; k < n; ++k) {
        int u = perm[k];
        if (u < 0 || u >= n || p_pos[u] != -1) return false;
        if (k < inst.l_orig[u] || k > inst.r_orig[u]) return false;
        p_pos[u] = k;
    }
    for (int u = 0; u < n; ++u) {
        for (int v : inst.adj[u]) {
            if (p_pos[u] >= p_pos[v]) return false;
        }
    }
    i64 t = inst.l0;
    out_cost = 0;
    out_g_m = 0;
    out_e_m = 0;
    for (int k = 0; k < n; ++k) {
        int u = perm[k];
        out_cost += inst.pin_val[u] * t + inst.pout_val[u] * inst.o_val[u];
        t += inst.o_val[u];
        if (k + 1 < n) {
            const SR& cell = inst.sr[u * n + perm[k + 1]];
            out_g_m += cell.s;
            out_e_m += cell.r;
        }
    }
    return true;
}

double true_obj(const Instance& inst, i64 cost, i64 g_m, i64 e_m) {
    i64 qg_m = inst.q_sum_m + g_m;
    double log_qg = (qg_m > 0) ? std::log(static_cast<double>(qg_m) * 0.001) : -1e18;
    return log_qg - static_cast<double>(cost) / static_cast<double>(inst.b_lim) - 0.000002 * static_cast<double>(e_m);
}

double true_points(const Instance& inst, i64 cost, i64 g_m, i64 e_m) {
    if (cost > inst.b_lim) return 0.0;
    i64 u_m = inst.q_sum_m + static_cast<i64>(100000) * (inst.n - 1);
    if (u_m <= 0) return 0.0;
    long double frac = static_cast<long double>(inst.q_sum_m + g_m) / static_cast<long double>(u_m);
    long double cr = static_cast<long double>(cost) / static_cast<long double>(inst.b_lim);
    long double ev = static_cast<long double>(e_m) / 1000.0L;
    return static_cast<double>(100.0L * frac * std::expl(-cr) * std::expl(-0.002L * ev));
}

struct WinDPResult {
    bool found = false;
    double best_dp_val = -1e300;
    std::vector<int> reordered_win;
};

WinDPResult solve_window_dp(const Instance& inst, const std::vector<int>& perm, int L, int W, double kappa) {
    WinDPResult res;
    int n = inst.n;
    if (W <= 1 || L < 0 || L + W > n || W > 12) return res;

    int win[12];
    for (int i = 0; i < W; ++i) win[i] = perm[L + i];

    uint16_t pred_mask[12];
    for (int i = 0; i < W; ++i) {
        uint16_t pm = 0;
        int u = win[i];
        for (int j = 0; j < W; ++j) {
            if (i == j) continue;
            int v = win[j];
            if ((inst.anc[u][v >> 6] >> (v & 63)) & 1ULL) {
                pm |= static_cast<uint16_t>(1U << j);
            }
        }
        pred_mask[i] = pm;
    }

    int M = 1 << W;
    std::vector<double> o_sum(M, 0.0);
    for (int mask = 1; mask < M; ++mask) {
        int lsb = __builtin_ctz(static_cast<unsigned>(mask));
        o_sum[mask] = o_sum[mask ^ (1 << lsb)] + static_cast<double>(inst.o_val[win[lsb]]);
    }

    double inv_b = 1.0 / static_cast<double>(inst.b_lim);
    auto edge_val = [&](int u, int v) -> double {
        const SR& cell = inst.sr[u * n + v];
        return kappa * (static_cast<double>(cell.s) * 0.001) - 0.002 * (static_cast<double>(cell.r) * 0.001);
    };

    double adj_w[12][12];
    for (int i = 0; i < W; ++i) {
        for (int j = 0; j < W; ++j) {
            adj_w[i][j] = (i == j) ? 0.0 : edge_val(win[i], win[j]);
        }
    }
    double left_w[12], right_w[12];
    for (int i = 0; i < W; ++i) {
        left_w[i] = (L > 0) ? edge_val(perm[L - 1], win[i]) : 0.0;
        right_w[i] = (L + W < n) ? edge_val(win[i], perm[L + W]) : 0.0;
    }

    // Group masks by popcount for clean cache-friendly layer transitions.
    std::vector<int> masks_by_k[13];
    for (int mask = 0; mask < M; ++mask) {
        masks_by_k[__builtin_popcount(static_cast<unsigned>(mask))].push_back(mask);
    }

    static constexpr double NEG_INF = -1e200;
    std::vector<double> dp(M * W, NEG_INF);
    std::vector<int8_t> parent(M * W, -1);

    for (int i = 0; i < W; ++i) {
        if (pred_mask[i] != 0) continue;
        if (L < inst.l_bound[win[i]] || L > inst.r_bound[win[i]]) continue;
        dp[(1 << i) * W + i] = left_w[i];
    }

    for (int k = 1; k < W; ++k) {
        int pos = L + k;
        // Precompute valid next items at this position ignoring mask.
        int cand_next[12], nc = 0;
        for (int nxt = 0; nxt < W; ++nxt) {
            if (inst.l_bound[win[nxt]] <= pos && pos <= inst.r_bound[win[nxt]]) {
                cand_next[nc++] = nxt;
            }
        }
        if (nc == 0) continue;

        for (int mask : masks_by_k[k]) {
            double os = o_sum[mask];
            const double* dp_row = &dp[mask * W];
            // Check which next items are valid for this mask.
            int valid_nxt[12], vn = 0;
            double add_cost_term[12];
            for (int ci = 0; ci < nc; ++ci) {
                int nxt = cand_next[ci];
                if ((mask & (1 << nxt)) == 0 && (pred_mask[nxt] & mask) == pred_mask[nxt]) {
                    valid_nxt[vn] = nxt;
                    add_cost_term[vn] = -os * static_cast<double>(inst.pin_val[win[nxt]]) * inv_b;
                    ++vn;
                }
            }
            if (vn == 0) continue;

            for (int last = 0; last < W; ++last) {
                if ((mask & (1 << last)) == 0) continue;
                double cur = dp_row[last];
                if (cur <= -1e150) continue;
                for (int vi = 0; vi < vn; ++vi) {
                    int nxt = valid_nxt[vi];
                    int nmask = mask | (1 << nxt);
                    double cand_val = cur + add_cost_term[vi] + adj_w[last][nxt];
                    double& dst = dp[nmask * W + nxt];
                    if (cand_val > dst) {
                        dst = cand_val;
                        parent[nmask * W + nxt] = static_cast<int8_t>(last);
                    }
                }
            }
        }
    }

    int full = M - 1;
    int best_last = -1;
    double best_val = NEG_INF;
    for (int last = 0; last < W; ++last) {
        double v = dp[full * W + last];
        if (v <= -1e150) continue;
        v += right_w[last];
        if (v > best_val) {
            best_val = v;
            best_last = last;
        }
    }
    if (best_last == -1) return res;

    res.found = true;
    res.best_dp_val = best_val;
    res.reordered_win.resize(W);
    int mask = full;
    int cur = best_last;
    for (int k = W - 1; k >= 0; --k) {
        res.reordered_win[k] = win[cur];
        int pcur = parent[mask * W + cur];
        mask ^= (1 << cur);
        cur = pcur;
    }
    return res;
}

WinDPResult solve_window_brute(const Instance& inst, const std::vector<int>& perm, int L, int W, double kappa) {
    WinDPResult res;
    int n = inst.n;
    int win[12];
    for (int i = 0; i < W; ++i) win[i] = perm[L + i];

    uint16_t pred_mask[12];
    for (int i = 0; i < W; ++i) {
        uint16_t pm = 0;
        int u = win[i];
        for (int j = 0; j < W; ++j) {
            if (i == j) continue;
            int v = win[j];
            if ((inst.anc[u][v >> 6] >> (v & 63)) & 1ULL) {
                pm |= static_cast<uint16_t>(1U << j);
            }
        }
        pred_mask[i] = pm;
    }

    double inv_b = 1.0 / static_cast<double>(inst.b_lim);
    auto edge_val = [&](int u, int v) -> double {
        const SR& cell = inst.sr[u * n + v];
        return kappa * (static_cast<double>(cell.s) * 0.001) - 0.002 * (static_cast<double>(cell.r) * 0.001);
    };

    double adj_w[12][12];
    for (int i = 0; i < W; ++i) {
        for (int j = 0; j < W; ++j) adj_w[i][j] = (i == j) ? 0.0 : edge_val(win[i], win[j]);
    }
    double left_w[12], right_w[12];
    for (int i = 0; i < W; ++i) {
        left_w[i] = (L > 0) ? edge_val(perm[L - 1], win[i]) : 0.0;
        right_w[i] = (L + W < n) ? edge_val(win[i], perm[L + W]) : 0.0;
    }

    int cur_seq[12];
    int best_seq[12];
    double best_val = -1e200;
    bool found = false;

    auto dfs = [&](auto& self, int k, uint16_t mask, double o_sum, double cur_val) -> void {
        if (k == W) {
            double total = cur_val + right_w[cur_seq[W - 1]];
            if (!found || total > best_val) {
                found = true;
                best_val = total;
                for (int i = 0; i < W; ++i) best_seq[i] = cur_seq[i];
            }
            return;
        }
        int pos = L + k;
        for (int nxt = 0; nxt < W; ++nxt) {
            if (mask & (1U << nxt)) continue;
            if ((pred_mask[nxt] & mask) != pred_mask[nxt]) continue;
            if (pos < inst.l_bound[win[nxt]] || pos > inst.r_bound[win[nxt]]) continue;
            cur_seq[k] = nxt;
            double add = (k == 0) ? left_w[nxt] : (-o_sum * static_cast<double>(inst.pin_val[win[nxt]]) * inv_b + adj_w[cur_seq[k - 1]][nxt]);
            self(self, k + 1, static_cast<uint16_t>(mask | (1U << nxt)), o_sum + static_cast<double>(inst.o_val[win[nxt]]), cur_val + add);
        }
    };
    dfs(dfs, 0, 0, 0.0, 0.0);

    if (found) {
        res.found = true;
        res.best_dp_val = best_val;
        res.reordered_win.resize(W);
        for (int i = 0; i < W; ++i) res.reordered_win[i] = win[best_seq[i]];
    }
    return res;
}

Instance make_random_instance(int n, XorShift64& rng, std::vector<int>& out_perm) {
    Instance inst;
    inst.n = n;
    inst.words = (n + 63) >> 6;
    inst.l0 = 100 + (rng.next_u32() % 5000);
    inst.q_m.resize(n);
    inst.o_val.resize(n);
    inst.pin_val.resize(n);
    inst.pout_val.resize(n);
    inst.q_sum_m = 0;
    for (int i = 0; i < n; ++i) {
        inst.q_m[i] = (1 + (rng.next_u32() % 500)) * 100;
        inst.o_val[i] = (rng.next_u32() % 1000);
        inst.pin_val[i] = (rng.next_u32() % 1000);
        inst.pout_val[i] = (rng.next_u32() % 1000);
        inst.q_sum_m += inst.q_m[i];
    }
    inst.sr.resize(n * n);
    for (int i = 0; i < n * n; ++i) {
        inst.sr[i].s = static_cast<int32_t>(rng.next_u32() % 100001);
        inst.sr[i].r = static_cast<int32_t>(rng.next_u32() % 1001);
    }

    // Build a random permutation first so it's guaranteed feasible.
    out_perm.resize(n);
    std::iota(out_perm.begin(), out_perm.end(), 0);
    for (int i = n - 1; i > 0; --i) {
        int j = static_cast<int>(rng.next_u32() % (i + 1));
        std::swap(out_perm[i], out_perm[j]);
    }
    std::vector<int> pos(n);
    for (int k = 0; k < n; ++k) pos[out_perm[k]] = k;

    inst.adj.assign(n, {});
    inst.indeg.assign(n, 0);
    for (int i = 0; i < n; ++i) {
        for (int j = i + 1; j < n; ++j) {
            if ((rng.next_u32() % 100) < 12) {
                int u = out_perm[i], v = out_perm[j];
                inst.adj[u].push_back(v);
                ++inst.indeg[v];
            }
        }
    }
    inst.l_orig.resize(n);
    inst.r_orig.resize(n);
    for (int i = 0; i < n; ++i) {
        int slL = static_cast<int>(rng.next_u32() % (pos[i] + 1));
        int slR = static_cast<int>(rng.next_u32() % (n - pos[i]));
        inst.l_orig[i] = pos[i] - slL;
        inst.r_orig[i] = pos[i] + slR;
    }
    inst.l_bound = inst.l_orig;
    inst.r_bound = inst.r_orig;

    std::vector<int> rem = inst.indeg, topo;
    std::queue<int> qq;
    for (int i = 0; i < n; ++i) if (rem[i] == 0) qq.push(i);
    while (!qq.empty()) {
        int u = qq.front(); qq.pop();
        topo.push_back(u);
        for (int v : inst.adj[u]) if (--rem[v] == 0) qq.push(v);
    }
    for (int u : topo) {
        for (int v : inst.adj[u]) inst.l_bound[v] = std::max(inst.l_bound[v], inst.l_bound[u] + 1);
    }
    for (int idx = n - 1; idx >= 0; --idx) {
        int u = topo[idx];
        for (int v : inst.adj[u]) inst.r_bound[u] = std::min(inst.r_bound[u], inst.r_bound[v] - 1);
    }
    inst.anc.assign(n, {});
    inst.desc.assign(n, {});
    int Ww = inst.words;
    for (int i = 0; i < n; ++i) { inst.anc[i].fill(0); inst.desc[i].fill(0); }
    for (int idx = n - 1; idx >= 0; --idx) {
        int u = topo[idx];
        for (int v : inst.adj[u]) {
            inst.desc[u][v >> 6] |= (1ULL << (v & 63));
            for (int w = 0; w < Ww; ++w) inst.desc[u][w] |= inst.desc[v][w];
        }
    }
    for (int u : topo) {
        for (int v : inst.adj[u]) {
            inst.anc[v][u >> 6] |= (1ULL << (u & 63));
            for (int w = 0; w < Ww; ++w) inst.anc[v][w] |= inst.anc[u][w];
        }
    }
    i64 c, g, e;
    eval_full(inst, out_perm, c, g, e);
    inst.b_lim = std::max(1LL, c + 10000);
    return inst;
}

int run_validate(const std::vector<std::string>& val_pairs) {
    XorShift64 rng(20261213ULL);
    int mismatches = 0;

    auto check_batch = [&](const std::string& label, int W, int count, bool use_val) {
        int mm = 0;
        std::vector<std::pair<Instance, std::vector<int>>> loaded;
        if (use_val) {
            for (size_t i = 0; i + 1 < val_pairs.size(); i += 2) {
                Instance ins;
                if (!load_instance(val_pairs[i], ins)) continue;
                std::ifstream fs(val_pairs[i + 1]);
                std::vector<int> perm(ins.n);
                for (int k = 0; k < ins.n; ++k) { fs >> perm[k]; --perm[k]; }
                loaded.push_back({std::move(ins), std::move(perm)});
            }
        }
        for (int t = 0; t < count; ++t) {
            Instance rand_ins;
            std::vector<int> rand_perm;
            const Instance* ins_ptr = nullptr;
            const std::vector<int>* perm_ptr = nullptr;
            if (use_val && !loaded.empty()) {
                int idx = t % static_cast<int>(loaded.size());
                ins_ptr = &loaded[idx].first;
                perm_ptr = &loaded[idx].second;
            } else {
                int n = W + 2 + static_cast<int>(rng.next_u32() % 25);
                rand_ins = make_random_instance(n, rng, rand_perm);
                ins_ptr = &rand_ins;
                perm_ptr = &rand_perm;
            }
            int L = static_cast<int>(rng.next_u32() % (ins_ptr->n - W + 1));
            i64 c, g, e;
            eval_full(*ins_ptr, *perm_ptr, c, g, e);
            double kappa = 1.0 / (static_cast<double>(ins_ptr->q_sum_m + g) * 0.001);

            WinDPResult r_dp = solve_window_dp(*ins_ptr, *perm_ptr, L, W, kappa);
            WinDPResult r_bf = solve_window_brute(*ins_ptr, *perm_ptr, L, W, kappa);
            if (r_dp.found != r_bf.found || !r_dp.found) {
                ++mm;
            } else {
                double diff = std::abs(r_dp.best_dp_val - r_bf.best_dp_val);
                if (diff > 1e-11) ++mm;
                // Also verify returned window keeps full permutation feasible.
                std::vector<int> np = *perm_ptr;
                for (int i = 0; i < W; ++i) np[L + i] = r_dp.reordered_win[i];
                i64 nc, ng, ne;
                if (!eval_full(*ins_ptr, np, nc, ng, ne)) ++mm;
            }
        }
        std::cout << label << " W=" << W << " tests=" << count << " mismatches=" << mm << "\n";
        mismatches += mm;
    };

    check_batch("RANDOM", 8, 1000, false);
    check_batch("RANDOM", 10, 200, false);
    if (!val_pairs.empty()) {
        check_batch("VAL", 8, 1000, true);
        check_batch("VAL", 10, 200, true);
    }
    return mismatches == 0 ? 0 : 1;
}

int run_diag(int W, const std::string& in_path, const std::string& sol_path) {
    Instance inst;
    if (!load_instance(in_path, inst)) return 2;
    std::ifstream fs(sol_path);
    if (!fs) return 3;
    std::vector<int> perm(inst.n);
    for (int k = 0; k < inst.n; ++k) {
        if (!(fs >> perm[k])) return 4;
        --perm[k];
    }

    i64 cur_c, cur_g, cur_e;
    if (!eval_full(inst, perm, cur_c, cur_g, cur_e)) return 5;
    double init_pts = true_points(inst, cur_c, cur_g, cur_e);
    double cur_obj = true_obj(inst, cur_c, cur_g, cur_e);
    bool init_feas = (cur_c <= inst.b_lim);

    int stride = std::max(1, W / 2);
    int sweeps = 0;
    int wins_imp = 0;
    auto t0 = std::chrono::steady_clock::now();
    if (init_feas && inst.n >= W) {
        while (true) {
            auto now = std::chrono::steady_clock::now();
            double el_ms = std::chrono::duration<double, std::milli>(now - t0).count();
            if (el_ms >= 300.0) break;
            bool any_imp = false;
            ++sweeps;
            std::vector<int> starts;
            for (int L = 0; L + W <= inst.n; L += stride) starts.push_back(L);
            if (!starts.empty() && starts.back() + W < inst.n) starts.push_back(inst.n - W);

            for (int L : starts) {
                now = std::chrono::steady_clock::now();
                if (std::chrono::duration<double, std::milli>(now - t0).count() >= 300.0) break;
                double kappa = 1.0 / (static_cast<double>(inst.q_sum_m + cur_g) * 0.001);
                WinDPResult r = solve_window_dp(inst, perm, L, W, kappa);
                if (!r.found) continue;
                bool changed = false;
                for (int i = 0; i < W; ++i) {
                    if (r.reordered_win[i] != perm[L + i]) { changed = true; break; }
                }
                if (!changed) continue;
                std::vector<int> cand_p = perm;
                for (int i = 0; i < W; ++i) cand_p[L + i] = r.reordered_win[i];
                i64 nc, ng, ne;
                if (!eval_full(inst, cand_p, nc, ng, ne) || nc > inst.b_lim) continue;
                double nobj = true_obj(inst, nc, ng, ne);
                if (nobj > cur_obj + 1e-14) {
                    perm = std::move(cand_p);
                    cur_c = nc; cur_g = ng; cur_e = ne;
                    cur_obj = nobj;
                    any_imp = true;
                    ++wins_imp;
                }
            }
            if (!any_imp) break;
        }
    }
    double total_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    double final_pts = true_points(inst, cur_c, cur_g, cur_e);
    double ms_per_sweep = (sweeps > 0) ? (total_ms / sweeps) : 0.0;
    std::cout << std::fixed << std::setprecision(6)
              << inst.n << " " << init_pts << " " << final_pts << " " << (final_pts - init_pts)
              << " sweeps=" << sweeps << " wins_imp=" << wins_imp
              << std::setprecision(2) << " total_ms=" << total_ms << " ms_per_sweep=" << ms_per_sweep << "\n";
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return 1;
    std::string mode = argv[1];
    if (mode == "--validate") {
        std::vector<std::string> pairs;
        for (int i = 2; i < argc; ++i) pairs.push_back(argv[i]);
        return run_validate(pairs);
    }
    if (mode == "--diag" && argc >= 5) {
        int W = std::atoi(argv[2]);
        return run_diag(W, argv[3], argv[4]);
    }
    return 1;
}
