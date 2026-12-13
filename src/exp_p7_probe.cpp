#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <numeric>
#include <queue>
#include <random>
#include <string>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif

#ifndef HC_DEADLINE_MS
#define HC_DEADLINE_MS 4150.0
#endif

#ifndef SA_TARGET_ACC
#define SA_TARGET_ACC 0.4
#endif

#ifndef SA_T1_RATIO
#define SA_T1_RATIO 1e-2
#endif

#ifndef SA_RHO_START
#define SA_RHO_START 2.0
#endif

#ifndef SA_RHO_END
#define SA_RHO_END 200.0
#endif

// MOVE_MIX: 0=(70/15/15), 1=(60/20/20), 2=(80/10/10)
#ifndef SA_MOVE_MIX
#define SA_MOVE_MIX 0
#endif

namespace {

using i64 = long long;

struct Deadline {
    std::chrono::steady_clock::time_point t_start;
    static constexpr double REPAIR_SOFT_MS = 1500.0;
    static constexpr double REPAIR_HARD_MS = 3500.0;
    double search_ms = HC_DEADLINE_MS;
    double safety_ms = 4350.0;

    Deadline() : t_start(std::chrono::steady_clock::now()) {}

    double elapsed_ms() const {
        return std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - t_start).count();
    }

    bool past(double limit_ms) const {
        return elapsed_ms() >= limit_ms;
    }

    bool safety_hit() const {
        return elapsed_ms() > safety_ms;
    }
};

inline double get_cpu_ms() {
#ifdef _WIN32
    FILETIME ft_create, ft_exit, ft_kern, ft_user;
    if (GetProcessTimes(GetCurrentProcess(), &ft_create, &ft_exit, &ft_kern, &ft_user)) {
        ULARGE_INTEGER uk, uu;
        uk.LowPart = ft_kern.dwLowDateTime; uk.HighPart = ft_kern.dwHighDateTime;
        uu.LowPart = ft_user.dwLowDateTime; uu.HighPart = ft_user.dwHighDateTime;
        return static_cast<double>(uk.QuadPart + uu.QuadPart) / 10000.0;
    }
    return 0.0;
#else
    struct timespec ts;
    if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts) == 0) {
        return static_cast<double>(ts.tv_sec) * 1000.0 + static_cast<double>(ts.tv_nsec) * 1e-6;
    }
    return 0.0;
#endif
}

struct XorShift64 {
    uint64_t state;
    explicit XorShift64(uint64_t s = 88172645463325252ULL) : state(s ? s : 88172645463325252ULL) {}
    inline uint64_t next_u64() {
        uint64_t x = state;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        return state = x;
    }
    inline uint32_t next_u32() { return static_cast<uint32_t>(next_u64() >> 32); }
};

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

    bool next_token(std::string& out) {
        out.clear();
        int c = next_char();
        while (c != EOF && c <= ' ') c = next_char();
        if (c == EOF) return false;
        while (c != EOF && c > ' ') {
            out.push_back(static_cast<char>(c));
            c = next_char();
        }
        return true;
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
    std::vector<std::vector<int>> top_succ;
};

struct State {
    const Instance* inst = nullptr;
    std::vector<int> p;
    std::vector<int> pos;
    std::vector<i64> prefO;
    std::vector<i64> prefW;
    std::vector<int> zeroL;
    std::vector<int> zeroR;
    std::vector<std::vector<int>> stL;
    std::vector<std::vector<int>> stR;
    std::vector<std::array<uint64_t, 8>> prefMask;
    i64 cost = 0;
    i64 g_m = 0;
    i64 e_m = 0;

    State() = default;
    State(const Instance& ins, std::vector<int> init_p)
        : inst(&ins),
          p(std::move(init_p)),
          pos(ins.n),
          prefO(ins.n + 1, 0),
          prefW(ins.n + 1, 0),
          zeroL(ins.n + 1, 0),
          zeroR(ins.n + 1, 0),
          stL(5, std::vector<int>(ins.n, 0)),
          stR(5, std::vector<int>(ins.n, 0)),
          prefMask(ins.n + 1) {
        recompute_all();
    }

    void recompute_all() {
        int n = inst->n;
        prefO[0] = 0;
        prefW[0] = 0;
        zeroL[0] = 0;
        zeroR[0] = 0;
        prefMask[0].fill(0ULL);
        i64 t = inst->l0;
        cost = 0;
        g_m = 0;
        e_m = 0;

        for (int k = 0; k < n; ++k) {
            int u = p[k];
            pos[u] = k;
            prefO[k + 1] = prefO[k] + inst->o_val[u];
            prefW[k + 1] = prefW[k] + inst->pin_val[u];
            int ls = k - inst->l_bound[u];
            int rs = inst->r_bound[u] - k;
            zeroL[k + 1] = zeroL[k] + (ls == 0);
            zeroR[k + 1] = zeroR[k] + (rs == 0);
            stL[0][k] = ls;
            stR[0][k] = rs;
            prefMask[k + 1] = prefMask[k];
            prefMask[k + 1][u >> 6] |= (1ULL << (u & 63));

            cost += inst->pin_val[u] * t + inst->pout_val[u] * inst->o_val[u];
            t += inst->o_val[u];

            if (k + 1 < n) {
                int v = p[k + 1];
                const SR& cell = inst->sr[u * n + v];
                g_m += cell.s;
                e_m += cell.r;
            }
        }
        for (int j = 1; j < 5; ++j) {
            int span = 1 << j;
            int half = span >> 1;
            for (int i = 0; i + span <= n; ++i) {
                stL[j][i] = std::min(stL[j - 1][i], stL[j - 1][i + half]);
                stR[j][i] = std::min(stR[j - 1][i], stR[j - 1][i + half]);
            }
        }
    }

    static bool validate_perm_from_scratch(const Instance& ins, const std::vector<int>& perm) {
        int n = ins.n;
        std::vector<int> p_pos(n, -1);
        for (int k = 0; k < n; ++k) {
            int u = perm[k];
            if (u < 0 || u >= n || p_pos[u] != -1) return false;
            if (k < ins.l_orig[u] || k > ins.r_orig[u]) return false;
            p_pos[u] = k;
        }
        for (int u = 0; u < n; ++u) {
            for (int v : ins.adj[u]) {
                if (p_pos[u] >= p_pos[v]) return false;
            }
        }
        return true;
    }

    inline i64 delta_cost_swap_blocks(int a, int b, int c) const {
        i64 oA = prefO[b + 1] - prefO[a];
        i64 wA = prefW[b + 1] - prefW[a];
        i64 oB = prefO[c + 1] - prefO[b + 1];
        i64 wB = prefW[c + 1] - prefW[b + 1];
        return oB * wA - oA * wB;
    }

    inline void delta_ge_swap_blocks(int a, int b, int c, i64& dG, i64& dE) const {
        int n = inst->n;
        const SR* sr = inst->sr.data();
        dG = 0;
        dE = 0;
        int pa = p[a], pb = p[b], pb1 = p[b + 1], pc = p[c];
        if (a > 0) {
            int pm = p[a - 1];
            const SR& old1 = sr[pm * n + pa];
            const SR& new1 = sr[pm * n + pb1];
            dG += new1.s - old1.s;
            dE += new1.r - old1.r;
        }
        {
            const SR& old2 = sr[pb * n + pb1];
            const SR& new2 = sr[pc * n + pa];
            dG += new2.s - old2.s;
            dE += new2.r - old2.r;
        }
        if (c + 1 < n) {
            int pn = p[c + 1];
            const SR& old3 = sr[pc * n + pn];
            const SR& new3 = sr[pb * n + pn];
            dG += new3.s - old3.s;
            dE += new3.r - old3.r;
        }
    }

    inline bool can_swap_blocks_window(int a, int b, int c) const {
        if (zeroR[b + 1] - zeroR[a] > 0) return false;
        if (zeroL[c + 1] - zeroL[b + 1] > 0) return false;
        int lenA = b - a + 1;
        int lenB = c - b;
        if (lenB > 1) {
            if (lenA <= 31) {
                int j = 31 - __builtin_clz(static_cast<unsigned>(lenA));
                int minR = std::min(stR[j][a], stR[j][b - (1 << j) + 1]);
                if (minR < lenB) return false;
            } else {
                for (int idx = a; idx <= b; ++idx) {
                    if (stR[0][idx] < lenB) return false;
                }
            }
        }
        if (lenA > 1) {
            if (lenB <= 31) {
                int j = 31 - __builtin_clz(static_cast<unsigned>(lenB));
                int minL = std::min(stL[j][b + 1], stL[j][c - (1 << j) + 1]);
                if (minL < lenA) return false;
            } else {
                for (int idx = b + 1; idx <= c; ++idx) {
                    if (stL[0][idx] < lenA) return false;
                }
            }
        }
        return true;
    }

    inline bool can_swap_blocks_dag(int a, int b, int c) const {
        int lenA = b - a + 1;
        int lenB = c - b;
        if (lenA == 1 && lenB == 1) {
            int u = p[a], v = p[c];
            return ((inst->desc[u][v >> 6] >> (v & 63)) & 1ULL) == 0;
        }
        if (lenA * lenB <= 12) {
            for (int i = a; i <= b; ++i) {
                const auto& du = inst->desc[p[i]];
                for (int j = b + 1; j <= c; ++j) {
                    int v = p[j];
                    if ((du[v >> 6] >> (v & 63)) & 1ULL) return false;
                }
            }
            return true;
        }
        int W = inst->words;
        if (lenA <= lenB) {
            uint64_t bmask[8];
            const auto& pm_c = prefMask[c + 1];
            const auto& pm_b = prefMask[b + 1];
            for (int w = 0; w < W; ++w) bmask[w] = pm_c[w] ^ pm_b[w];
            for (int i = a; i <= b; ++i) {
                const auto& du = inst->desc[p[i]];
                for (int w = 0; w < W; ++w) {
                    if (du[w] & bmask[w]) return false;
                }
            }
        } else {
            uint64_t amask[8];
            const auto& pm_b = prefMask[b + 1];
            const auto& pm_a = prefMask[a];
            for (int w = 0; w < W; ++w) amask[w] = pm_b[w] ^ pm_a[w];
            for (int j = b + 1; j <= c; ++j) {
                const auto& av = inst->anc[p[j]];
                for (int w = 0; w < W; ++w) {
                    if (av[w] & amask[w]) return false;
                }
            }
        }
        return true;
    }

    inline bool can_swap_blocks(int a, int b, int c) const {
        return can_swap_blocks_window(a, b, c) && can_swap_blocks_dag(a, b, c);
    }

    void update_range(int a, int c) {
        int n = inst->n;
        int old_zl_c1 = zeroL[c + 1];
        int old_zr_c1 = zeroR[c + 1];
        for (int k = a; k <= c; ++k) {
            int u = p[k];
            pos[u] = k;
            prefO[k + 1] = prefO[k] + inst->o_val[u];
            prefW[k + 1] = prefW[k] + inst->pin_val[u];
            int ls = k - inst->l_bound[u];
            int rs = inst->r_bound[u] - k;
            zeroL[k + 1] = zeroL[k] + (ls == 0);
            zeroR[k + 1] = zeroR[k] + (rs == 0);
            stL[0][k] = ls;
            stR[0][k] = rs;
            prefMask[k + 1] = prefMask[k];
            prefMask[k + 1][u >> 6] |= (1ULL << (u & 63));
        }
        int dzl = zeroL[c + 1] - old_zl_c1;
        int dzr = zeroR[c + 1] - old_zr_c1;
        if (dzl != 0) for (int k = c + 2; k <= n; ++k) zeroL[k] += dzl;
        if (dzr != 0) for (int k = c + 2; k <= n; ++k) zeroR[k] += dzr;
        for (int j = 1; j < 5; ++j) {
            int span = 1 << j;
            int half = span >> 1;
            int lo = std::max(0, a - span + 1);
            int hi = std::min(n - span, c);
            for (int i = lo; i <= hi; ++i) {
                stL[j][i] = std::min(stL[j - 1][i], stL[j - 1][i + half]);
                stR[j][i] = std::min(stR[j - 1][i], stR[j - 1][i + half]);
            }
        }
    }

    void apply_swap_blocks(int a, int b, int c, i64 dCost, i64 dG, i64 dE) {
        std::rotate(p.begin() + a, p.begin() + (b + 1), p.begin() + (c + 1));
        update_range(a, c);
        cost += dCost;
        g_m += dG;
        e_m += dE;
    }

    // Swap two agents at positions 0 <= i < j < n.
    inline bool can_swap_two(int i, int j) const {
        if (j == i + 1) return can_swap_blocks(i, i, j);
        int u = p[i], v = p[j];
        if (j > inst->r_bound[u] || i < inst->l_bound[v]) return false;
        if ((inst->desc[u][v >> 6] >> (v & 63)) & 1ULL) return false;
        if (j - i <= 6) {
            const auto& du = inst->desc[u];
            const auto& av = inst->anc[v];
            for (int k = i + 1; k < j; ++k) {
                int m = p[k];
                if (((du[m >> 6] >> (m & 63)) | (av[m >> 6] >> (m & 63))) & 1ULL) return false;
            }
            return true;
        }
        int W = inst->words;
        const auto& du = inst->desc[u];
        const auto& av = inst->anc[v];
        const auto& pm_j = prefMask[j];
        const auto& pm_i1 = prefMask[i + 1];
        for (int w = 0; w < W; ++w) {
            uint64_t mid = pm_j[w] ^ pm_i1[w];
            if ((du[w] | av[w]) & mid) return false;
        }
        return true;
    }

    inline i64 delta_cost_swap_two(int i, int j) const {
        if (j == i + 1) return delta_cost_swap_blocks(i, i, j);
        int u = p[i], v = p[j];
        i64 oM = prefO[j] - prefO[i + 1];
        i64 wM = prefW[j] - prefW[i + 1];
        i64 ou = inst->o_val[u], pu = inst->pin_val[u];
        i64 ov = inst->o_val[v], pv = inst->pin_val[v];
        return oM * (pu - pv) + wM * (ov - ou) + ov * pu - ou * pv;
    }

    inline void delta_ge_swap_two(int i, int j, i64& dG, i64& dE) const {
        if (j == i + 1) {
            delta_ge_swap_blocks(i, i, j, dG, dE);
            return;
        }
        int n = inst->n;
        const SR* sr = inst->sr.data();
        int u = p[i], v = p[j];
        dG = 0;
        dE = 0;
        if (i > 0) {
            int pm = p[i - 1];
            const SR& old1 = sr[pm * n + u];
            const SR& new1 = sr[pm * n + v];
            dG += new1.s - old1.s;
            dE += new1.r - old1.r;
        }
        {
            int pi1 = p[i + 1];
            const SR& old2 = sr[u * n + pi1];
            const SR& new2 = sr[v * n + pi1];
            dG += new2.s - old2.s;
            dE += new2.r - old2.r;
        }
        {
            int pj1 = p[j - 1];
            const SR& old3 = sr[pj1 * n + v];
            const SR& new3 = sr[pj1 * n + u];
            dG += new3.s - old3.s;
            dE += new3.r - old3.r;
        }
        if (j + 1 < n) {
            int pn = p[j + 1];
            const SR& old4 = sr[v * n + pn];
            const SR& new4 = sr[u * n + pn];
            dG += new4.s - old4.s;
            dE += new4.r - old4.r;
        }
    }

    void apply_swap_two(int i, int j, i64 dCost, i64 dG, i64 dE) {
        std::swap(p[i], p[j]);
        update_range(i, j);
        cost += dCost;
        g_m += dG;
        e_m += dE;
    }
};

inline void sample_block_move(int n, XorShift64& rng, int& a, int& b, int& c) {
    int max_len = n - 1;
    int limA = (rng.next_u32() % 10 < 7) ? std::min(3, max_len) : std::min(20, max_len);
    int lenA = 1 + static_cast<int>(rng.next_u32() % limA);
    int remB = n - lenA;
    int limB = (rng.next_u32() % 10 < 7) ? std::min(3, remB) : std::min(20, remB);
    int lenB = 1 + static_cast<int>(rng.next_u32() % limB);
    int max_a = n - lenA - lenB;
    a = (max_a > 0) ? static_cast<int>(rng.next_u32() % (max_a + 1)) : 0;
    b = a + lenA - 1;
    c = b + lenB;
}

inline void sample_swap_two_move(int n, XorShift64& rng, int& i, int& j) {
    int max_d = std::min(15, n - 1);
    int d = 1 + static_cast<int>(rng.next_u32() % max_d);
    int max_i = n - 1 - d;
    i = (max_i > 0) ? static_cast<int>(rng.next_u32() % (max_i + 1)) : 0;
    j = i + d;
}

inline bool sample_cand_move(const State& st, XorShift64& rng, int& a, int& b, int& c) {
    int n = st.inst->n;
    int u = static_cast<int>(rng.next_u32() % n);
    const auto& cands = st.inst->top_succ[u];
    if (cands.empty()) return false;
    int v = cands[rng.next_u32() % cands.size()];
    int iu = st.pos[u];
    int iv = st.pos[v];
    if (iu == iv - 1) return false;
    if (iu < iv - 1) {
        a = iu;
        b = iu;
        c = iv - 1;
    } else {
        a = iv;
        b = iu - 1;
        c = iu;
    }
    return true;
}

inline double eval_true_obj(const Instance& inst, i64 cost, i64 g_m, i64 e_m, double inv_b) {
    i64 qg_m = inst.q_sum_m + g_m;
    double log_qg = (qg_m > 0) ? std::log(static_cast<double>(qg_m) * 0.001) : -1e18;
    return log_qg - static_cast<double>(cost) * inv_b - 0.000002 * static_cast<double>(e_m);
}

inline double eval_phi(const Instance& inst, i64 cost, i64 g_m, i64 e_m, double inv_b, double rho) {
    double base = eval_true_obj(inst, cost, g_m, e_m, inv_b);
    if (cost > inst.b_lim) {
        base -= rho * (static_cast<double>(cost - inst.b_lim) * inv_b);
    }
    return base;
}

struct Move {
    int a, b, c;
};

bool repair_cost_descent(State& st, XorShift64& rng, const std::vector<Move>& all_moves,
                         const Deadline& dl, double limit_ms) {
    int n = st.inst->n;
    std::vector<int> order_i(n), order_t(n);
    std::iota(order_i.begin(), order_i.end(), 0);
    std::iota(order_t.begin(), order_t.end(), 0);
    std::vector<int> move_idx(all_moves.size());
    std::iota(move_idx.begin(), move_idx.end(), 0);

    auto shuffle_vec = [&](std::vector<int>& v) {
        for (int i = static_cast<int>(v.size()) - 1; i > 0; --i) {
            int j = static_cast<int>(rng.next_u32() % (i + 1));
            std::swap(v[i], v[j]);
        }
    };

    uint64_t checks = 0;
    auto timed_out = [&]() -> bool {
        if ((++checks & 255ULL) == 0) {
            return dl.past(limit_ms) || dl.safety_hit();
        }
        return false;
    };

    while (st.cost > st.inst->b_lim) {
        if (dl.past(limit_ms) || dl.safety_hit()) return false;
        bool improved = false;
        shuffle_vec(order_i);

        // Pass 1: best single-agent relocation per agent in a full sweep.
        for (int u : order_i) {
            if (dl.past(limit_ms) || dl.safety_hit()) return false;
            int cur_pos = st.pos[u];
            i64 best_dc = 0;
            int best_a = -1, best_b = -1, best_c = -1;
            int lo_t = st.inst->l_bound[u];
            int hi_t = st.inst->r_bound[u];
            for (int t = lo_t; t <= hi_t; ++t) {
                if (timed_out()) return false;
                if (t == cur_pos) continue;
                int a = (t > cur_pos) ? cur_pos : t;
                int b = (t > cur_pos) ? cur_pos : (cur_pos - 1);
                int c = (t > cur_pos) ? t : cur_pos;
                i64 dCost = st.delta_cost_swap_blocks(a, b, c);
                if (dCost < best_dc && st.can_swap_blocks(a, b, c)) {
                    best_dc = dCost;
                    best_a = a;
                    best_b = b;
                    best_c = c;
                }
            }
            if (best_a != -1) {
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_blocks(best_a, best_b, best_c, dG, dE);
                st.apply_swap_blocks(best_a, best_b, best_c, best_dc, dG, dE);
                improved = true;
                if (st.cost <= st.inst->b_lim) break;
            }
        }
        if (st.cost <= st.inst->b_lim) break;

        if (!improved) {
            if (!all_moves.empty()) {
                shuffle_vec(move_idx);
                for (int id : move_idx) {
                    if (timed_out()) return false;
                    const Move& mv = all_moves[id];
                    i64 dCost = st.delta_cost_swap_blocks(mv.a, mv.b, mv.c);
                    if (dCost < 0 && st.can_swap_blocks(mv.a, mv.b, mv.c)) {
                        i64 dG = 0, dE = 0;
                        st.delta_ge_swap_blocks(mv.a, mv.b, mv.c, dG, dE);
                        st.apply_swap_blocks(mv.a, mv.b, mv.c, dCost, dG, dE);
                        improved = true;
                        break;
                    }
                }
            } else {
                // Bounded split-point block sweep (up to span 64 per side).
                std::vector<int> splits(n - 1);
                std::iota(splits.begin(), splits.end(), 0);
                shuffle_vec(splits);
                for (int b : splits) {
                    if (dl.past(limit_ms) || dl.safety_hit()) return false;
                    if (st.stR[0][b] <= 0 || st.stL[0][b + 1] <= 0) continue;
                    int maxA = std::min(64, b + 1);
                    int maxB = std::min(64, n - 1 - b);
                    int min_r_A = st.stR[0][b];
                    i64 best_dc = 0;
                    int best_a = -1, best_c = -1;
                    for (int lenA = 1; lenA <= maxA; ++lenA) {
                        int a = b - lenA + 1;
                        if (st.stR[0][a] < min_r_A) min_r_A = st.stR[0][a];
                        if (min_r_A == 0) break;
                        int limB = std::min(maxB, min_r_A);
                        int min_l_B = st.stL[0][b + 1];
                        for (int lenB = 1; lenB <= limB; ++lenB) {
                            if (timed_out()) return false;
                            int c = b + lenB;
                            if (st.stL[0][c] < min_l_B) min_l_B = st.stL[0][c];
                            if (min_l_B < lenA) break;
                            i64 dCost = st.delta_cost_swap_blocks(a, b, c);
                            if (dCost < best_dc && st.can_swap_blocks_dag(a, b, c)) {
                                best_dc = dCost;
                                best_a = a;
                                best_c = c;
                            }
                        }
                    }
                    if (best_a != -1) {
                        i64 dG = 0, dE = 0;
                        st.delta_ge_swap_blocks(best_a, b, best_c, dG, dE);
                        st.apply_swap_blocks(best_a, b, best_c, best_dc, dG, dE);
                        improved = true;
                        if (st.cost <= st.inst->b_lim) break;
                    }
                }
            }
        }
        if (!improved) break;
    }
    return true;
}

bool generate_instance_in_memory(Instance& inst, int n, uint64_t seed, const std::string& fam) {
    if (n < 1 || n > 500) return false;
    std::mt19937_64 rng(seed);
    auto rand_int = [&](int lo, int hi) -> int {
        return lo + static_cast<int>(rng() % static_cast<uint64_t>(hi - lo + 1));
    };

    std::vector<int> perm(n);
    std::iota(perm.begin(), perm.end(), 0);
    for (int i = n - 1; i > 0; --i) {
        int j = rand_int(0, i);
        std::swap(perm[i], perm[j]);
    }
    std::vector<int> pos(n, 0);
    for (int idx = 0; idx < n; ++idx) pos[perm[idx]] = idx;

    i64 slack_num = 150, slack_den = 100;
    if (fam == "loose") slack_num = 300;
    else if (fam == "tight") slack_num = 102;
    else if (fam == "cost-heavy") slack_num = 115;

    inst.n = n;
    inst.words = (n + 63) >> 6;
    inst.l0 = (fam == "cost-heavy") ? rand_int(10, 50) : rand_int(1, 20);
    inst.q_m.resize(n);
    inst.o_val.resize(n);
    inst.pin_val.resize(n);
    inst.pout_val.resize(n);
    inst.q_sum_m = 0;

    for (int i = 0; i < n; ++i) {
        inst.q_m[i] = (fam == "gain-heavy") ? rand_int(1000, 20000) : rand_int(5000, 50000);
        inst.q_sum_m += inst.q_m[i];
        if (fam == "cost-heavy") {
            inst.o_val[i] = rand_int(20, 100);
            inst.pin_val[i] = rand_int(10, 50);
            inst.pout_val[i] = rand_int(5, 30);
        } else {
            inst.o_val[i] = rand_int(1, 10);
            inst.pin_val[i] = rand_int(1, 5);
            inst.pout_val[i] = rand_int(1, 5);
        }
    }

    inst.sr.assign(n * n, {0, 0});
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            if (i == j) continue;
            if (fam == "gain-heavy") {
                inst.sr[i * n + j].s = rand_int(40000, 100000);
                inst.sr[i * n + j].r = rand_int(0, 200);
            } else {
                inst.sr[i * n + j].s = rand_int(0, 100000);
                inst.sr[i * n + j].r = rand_int(0, 1000);
            }
        }
    }

    int max_possible = n * (n - 1) / 2;
    int target_m = 0;
    if (fam == "dense-dag") {
        target_m = (n <= 60) ? std::min(max_possible, std::max(n, (35 * max_possible) / 100))
                             : std::min(max_possible, 12 * n);
    } else {
        int lo_m = std::max(0, n / 3);
        int hi_m = std::max(1, (3 * n) / 2);
        target_m = std::min(max_possible, rand_int(lo_m, hi_m));
    }

    inst.adj.assign(n, {});
    inst.indeg.assign(n, 0);
    if (n >= 2 && target_m > 0) {
        if (max_possible <= 20000) {
            std::vector<std::pair<int, int>> all_pairs;
            all_pairs.reserve(max_possible);
            for (int i = 0; i < n; ++i) {
                for (int j = i + 1; j < n; ++j) all_pairs.push_back({perm[i], perm[j]});
            }
            for (int i = max_possible - 1; i > 0; --i) {
                int j = rand_int(0, i);
                std::swap(all_pairs[i], all_pairs[j]);
            }
            for (int e = 0; e < target_m; ++e) {
                int u = all_pairs[e].first, v = all_pairs[e].second;
                inst.adj[u].push_back(v);
                ++inst.indeg[v];
            }
        } else {
            std::unordered_set<uint64_t> seen;
            seen.reserve(target_m * 2);
            int attempts = 0, max_attempts = target_m * 10 + 100;
            while (static_cast<int>(seen.size()) < target_m && attempts < max_attempts) {
                ++attempts;
                int i = rand_int(0, n - 2);
                int j = rand_int(i + 1, n - 1);
                int u = perm[i], v = perm[j];
                uint64_t key = (static_cast<uint64_t>(u) << 16) | static_cast<uint64_t>(v);
                if (seen.insert(key).second) {
                    inst.adj[u].push_back(v);
                    ++inst.indeg[v];
                }
            }
        }
    }

    inst.l_orig.resize(n);
    inst.r_orig.resize(n);
    for (int i = 0; i < n; ++i) {
        int p = pos[i];
        int max_pad = (fam == "narrow-intervals") ? std::max(1, std::min(3, n / 5)) : std::max(1, n / 2);
        int left_pad = rand_int(0, max_pad);
        int right_pad = rand_int(0, max_pad);
        inst.l_orig[i] = std::max(0, p - left_pad);
        inst.r_orig[i] = std::min(n - 1, p + right_pad);
    }
    inst.l_bound = inst.l_orig;
    inst.r_bound = inst.r_orig;

    i64 t = inst.l0;
    i64 hidden_cost = 0;
    for (int agent : perm) {
        hidden_cost += inst.pin_val[agent] * t + inst.pout_val[agent] * inst.o_val[agent];
        t += inst.o_val[agent];
    }
    i64 b_val = (hidden_cost * slack_num + slack_den - 1) / slack_den;
    if (b_val < hidden_cost) b_val = hidden_cost;
    if (b_val > 1000000000000000LL) b_val = std::min<i64>(1000000000000000LL, std::max(hidden_cost, b_val));
    if (b_val < 1) b_val = 1;
    inst.b_lim = b_val;
    return true;
}

}  // namespace

int main() {
    double cpu_start = get_cpu_ms();
    Deadline dl;
    FastScanner sc;
    Instance inst;

    std::string first_tok;
    if (!sc.next_token(first_tok)) {
        return 0;
    }

    if (first_tok == "GEN") {
        int gen_n = 0;
        i64 gen_seed = 0;
        std::string gen_fam;
        if (!sc.next_int(gen_n) || !sc.next_i64(gen_seed) || !sc.next_token(gen_fam)) {
            return 1;
        }
        if (!generate_instance_in_memory(inst, gen_n, static_cast<uint64_t>(gen_seed), gen_fam)) {
            return 1;
        }
    } else {
        inst.n = std::atoi(first_tok.c_str());
        if (!sc.next_i64(inst.l0) || !sc.next_i64(inst.b_lim)) {
            return 0;
        }
        int n = inst.n;
        inst.words = (n + 63) >> 6;
        inst.q_m.resize(n);
        inst.o_val.resize(n);
        inst.pin_val.resize(n);
        inst.pout_val.resize(n);
        inst.q_sum_m = 0;
        for (int i = 0; i < n; ++i) {
            sc.next_milli(inst.q_m[i]);
            sc.next_i64(inst.o_val[i]);
            sc.next_i64(inst.pin_val[i]);
            sc.next_i64(inst.pout_val[i]);
            inst.q_sum_m += inst.q_m[i];
        }

        inst.sr.resize(n * n);
        for (int i = 0; i < n * n; ++i) {
            i64 v = 0;
            sc.next_milli(v);
            inst.sr[i].s = static_cast<int32_t>(v);
        }
        for (int i = 0; i < n * n; ++i) {
            i64 v = 0;
            sc.next_milli(v);
            inst.sr[i].r = static_cast<int32_t>(v);
        }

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
    }

    int n = inst.n;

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
            if (--rem_indeg[v] == 0) q.push(v);
        }
    }

    if (static_cast<int>(topo.size()) != n) {
        return 1;
    }

    // Window tightening along the DAG.
    for (int u : topo) {
        for (int v : inst.adj[u]) {
            if (inst.l_bound[v] < inst.l_bound[u] + 1) inst.l_bound[v] = inst.l_bound[u] + 1;
        }
    }
    for (int idx = n - 1; idx >= 0; --idx) {
        int u = topo[idx];
        for (int v : inst.adj[u]) {
            if (inst.r_bound[u] > inst.r_bound[v] - 1) inst.r_bound[u] = inst.r_bound[v] - 1;
        }
    }

    // Transitive closure bitsets anc[N][8], desc[N][8].
    inst.anc.assign(n, {});
    inst.desc.assign(n, {});
    int W = inst.words;
    for (int idx = n - 1; idx >= 0; --idx) {
        int u = topo[idx];
        for (int v : inst.adj[u]) {
            inst.desc[u][v >> 6] |= (1ULL << (v & 63));
            for (int w = 0; w < W; ++w) inst.desc[u][w] |= inst.desc[v][w];
        }
    }
    for (int u : topo) {
        for (int v : inst.adj[u]) {
            inst.anc[v][u >> 6] |= (1ULL << (u & 63));
            for (int w = 0; w < W; ++w) inst.anc[v][w] |= inst.anc[u][w];
        }
    }

    // Precompute top-24 successor candidates per agent by S - wR * R.
    double est_qg = static_cast<double>(inst.q_sum_m) * 0.001 + 50.0 * std::max(1, n - 1);
    double r_weight = 0.002 * est_qg;
    inst.top_succ.assign(n, {});
    std::vector<std::pair<double, int>> cands;
    cands.reserve(n);
    for (int u = 0; u < n; ++u) {
        cands.clear();
        for (int v = 0; v < n; ++v) {
            if (v == u) continue;
            if ((inst.anc[u][v >> 6] >> (v & 63)) & 1ULL) continue;  // v ->+ u impossible to insert u before v
            const SR& cell = inst.sr[u * n + v];
            double val = static_cast<double>(cell.s) * 0.001 - r_weight * (static_cast<double>(cell.r) * 0.001);
            cands.push_back({val, v});
        }
        int keep = std::min(24, static_cast<int>(cands.size()));
        if (keep > 0) {
            std::partial_sort(cands.begin(), cands.begin() + keep, cands.end(),
                              [](const auto& a, const auto& b) { return a.first > b.first; });
            inst.top_succ[u].resize(keep);
            for (int k = 0; k < keep; ++k) inst.top_succ[u][k] = cands[k].second;
        }
    }

    // EDF construction with Smith's rule tie-breaker.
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
                if (best == -1 || is_better(i, best)) best = i;
            }
        }
        if (best == -1) {
            return 1;
        }
        used[best] = 1;
        init_p.push_back(best);
        for (int v : inst.adj[best]) --rem_preds[v];
    }

    State st(inst, std::move(init_p));

    XorShift64 rng(88172645463325252ULL);

    auto full_verify = [&](const std::vector<int>& perm, i64& out_cost, i64& out_g_m, i64& out_e_m) -> bool {
        if (!State::validate_perm_from_scratch(inst, perm)) return false;
        i64 t = inst.l0;
        out_cost = 0;
        out_g_m = 0;
        out_e_m = 0;
        for (int k = 0; k < n; ++k) {
            int u = perm[k];
            out_cost += inst.pin_val[u] * t + inst.pout_val[u] * inst.o_val[u];
            t += inst.o_val[u];
            if (k + 1 < n) {
                int v = perm[k + 1];
                const SR& cell = inst.sr[u * n + v];
                out_g_m += cell.s;
                out_e_m += cell.r;
            }
        }
        return out_cost <= inst.b_lim;
    };

    std::vector<int> best_valid_p;
    bool has_best_valid = false;
    {
        i64 c0 = 0, g0 = 0, e0 = 0;
        if (full_verify(st.p, c0, g0, e0)) {
            best_valid_p = st.p;
            has_best_valid = true;
        }
    }

    if (st.cost > inst.b_lim && n >= 2 && !dl.safety_hit()) {
        std::vector<Move> all_moves;
        if (n <= 60) {
            for (int a = 0; a < n - 1; ++a) {
                for (int b = a; b < n - 1; ++b) {
                    for (int c = b + 1; c < n; ++c) all_moves.push_back({a, b, c});
                }
            }
        }
        State best_rep = st;
        repair_cost_descent(st, rng, all_moves, dl, Deadline::REPAIR_SOFT_MS);
        if (st.cost < best_rep.cost) best_rep = st;

        auto run_restarts = [&](double limit_ms) {
            while (best_rep.cost > inst.b_lim && !dl.past(limit_ms) && !dl.safety_hit()) {
                st = best_rep;
                int pert_moves = 2 + static_cast<int>(rng.next_u32() % std::max(1, std::min(12, n)));
                int applied = 0;
                for (int tr = 0; tr < pert_moves * 8 && applied < pert_moves; ++tr) {
                    if (dl.past(limit_ms) || dl.safety_hit()) break;
                    int a = static_cast<int>(rng.next_u32() % (n - 1));
                    int c = a + 1 + static_cast<int>(rng.next_u32() % (n - 1 - a));
                    int b = a + static_cast<int>(rng.next_u32() % (c - a));
                    if (st.can_swap_blocks(a, b, c)) {
                        i64 dCost = st.delta_cost_swap_blocks(a, b, c);
                        i64 dG = 0, dE = 0;
                        st.delta_ge_swap_blocks(a, b, c, dG, dE);
                        st.apply_swap_blocks(a, b, c, dCost, dG, dE);
                        ++applied;
                    }
                }
                repair_cost_descent(st, rng, all_moves, dl, limit_ms);
                if (st.cost < best_rep.cost) best_rep = st;
            }
        };

        run_restarts(Deadline::REPAIR_SOFT_MS);
        if (best_rep.cost > inst.b_lim && !dl.safety_hit()) {
            run_restarts(Deadline::REPAIR_HARD_MS);
        }

        st = std::move(best_rep);
        st.recompute_all();
        if (st.cost <= inst.b_lim) {
            i64 cr = 0, gr = 0, er = 0;
            if (full_verify(st.p, cr, gr, er)) {
                best_valid_p = st.p;
                has_best_valid = true;
            }
        }
    }

    std::vector<int> edf_fallback_p = has_best_valid ? best_valid_p : st.p;
    double inv_b = 1.0 / static_cast<double>(inst.b_lim);

    // Precompute log table of 65536 entries for fast SA acceptance.
    std::vector<double> log_table(65536);
    for (int i = 0; i < 65536; ++i) {
        log_table[i] = std::log((static_cast<double>(i) + 0.5) / 65536.0);
    }

    // Track best_feasible separately (Cost <= B and true objective best).
    std::vector<int> best_feas_p;
    double best_feas_obj = -1e30;
    bool has_best_feas = false;
    if (st.cost <= inst.b_lim) {
        has_best_feas = true;
        best_feas_p = st.p;
        best_feas_obj = eval_true_obj(inst, st.cost, st.g_m, st.e_m, inv_b);
    }

    // Move mix thresholds out of 100.
    constexpr int PCT_BLK = (SA_MOVE_MIX == 1) ? 60 : ((SA_MOVE_MIX == 2) ? 80 : 70);
    constexpr int PCT_SWP = (SA_MOVE_MIX == 1) ? 20 : ((SA_MOVE_MIX == 2) ? 10 : 15);

    // Calibrate T0 by sampling up to 2000 random feasible moves from start state.
    double t0 = 0.01;
    if (n >= 2) {
        std::vector<double> worsening;
        worsening.reserve(2000);
        double base_phi = eval_phi(inst, st.cost, st.g_m, st.e_m, inv_b, SA_RHO_START);
        int tries = 0;
        while (static_cast<int>(worsening.size()) < 2000 && tries < 12000) {
            ++tries;
            int roll = static_cast<int>(rng.next_u32() % 100);
            if (roll < PCT_BLK) {
                int a = 0, b = 0, c = 0;
                sample_block_move(n, rng, a, b, c);
                if (!st.can_swap_blocks(a, b, c)) continue;
                i64 dCost = st.delta_cost_swap_blocks(a, b, c);
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_blocks(a, b, c, dG, dE);
                double dphi = eval_phi(inst, st.cost + dCost, st.g_m + dG, st.e_m + dE, inv_b, SA_RHO_START) - base_phi;
                if (dphi < -1e-12) worsening.push_back(dphi);
            } else if (roll < PCT_BLK + PCT_SWP) {
                int i = 0, j = 0;
                sample_swap_two_move(n, rng, i, j);
                if (!st.can_swap_two(i, j)) continue;
                i64 dCost = st.delta_cost_swap_two(i, j);
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_two(i, j, dG, dE);
                double dphi = eval_phi(inst, st.cost + dCost, st.g_m + dG, st.e_m + dE, inv_b, SA_RHO_START) - base_phi;
                if (dphi < -1e-12) worsening.push_back(dphi);
            } else {
                int a = 0, b = 0, c = 0;
                if (!sample_cand_move(st, rng, a, b, c)) continue;
                if (!st.can_swap_blocks(a, b, c)) continue;
                i64 dCost = st.delta_cost_swap_blocks(a, b, c);
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_blocks(a, b, c, dG, dE);
                double dphi = eval_phi(inst, st.cost + dCost, st.g_m + dG, st.e_m + dE, inv_b, SA_RHO_START) - base_phi;
                if (dphi < -1e-12) worsening.push_back(dphi);
            }
        }
        if (!worsening.empty()) {
            double lo = 1e-7, hi = 10.0;
            for (int bs = 0; bs < 30; ++bs) {
                double mid = 0.5 * (lo + hi);
                double sum_p = 0.0;
                for (double dp : worsening) sum_p += std::exp(dp / mid);
                double mean_p = sum_p / static_cast<double>(worsening.size());
                if (mean_p < SA_TARGET_ACC) lo = mid;
                else hi = mid;
            }
            t0 = std::max(1e-6, std::min(10.0, 0.5 * (lo + hi)));
        }
    }

    double polish_ms = (dl.search_ms >= 2000.0) ? 150.0 : (0.1 * dl.search_ms);
    double sa_deadline_ms = std::max(dl.elapsed_ms(), dl.search_ms - polish_ms);
    double sa_start_ms = dl.elapsed_ms();
    double sa_span_ms = std::max(1.0, sa_deadline_ms - sa_start_ms);

    double cur_rho = SA_RHO_START;
    double cur_temp = t0;
    double cur_phi = eval_phi(inst, st.cost, st.g_m, st.e_m, inv_b, cur_rho);
    double log_rho_ratio = std::log(SA_RHO_END / SA_RHO_START);
    double log_t_ratio = std::log(SA_T1_RATIO);

    uint64_t sa_iters = 0;

    const char* end_reason = "UNKNOWN";
    if (n < 2) {
        end_reason = "N_LT_2";
    } else if (dl.safety_hit()) {
        end_reason = "SAFETY_PRE_SA";
    } else if (dl.past(sa_deadline_ms)) {
        end_reason = "PAST_SA_PRE";
    }
    if (n >= 2 && !dl.past(sa_deadline_ms) && !dl.safety_hit()) {
        while (true) {
            if ((sa_iters & 255ULL) == 0) {
                double now_ms = dl.elapsed_ms();
                if (now_ms > dl.safety_ms) { end_reason = "SAFETY_SA"; break; }
                if (now_ms >= sa_deadline_ms) { end_reason = "SA_4000"; break; }
                double t_norm = (now_ms - sa_start_ms) / sa_span_ms;
                if (t_norm < 0.0) t_norm = 0.0;
                if (t_norm > 1.0) t_norm = 1.0;
                cur_temp = t0 * std::exp(log_t_ratio * t_norm);
                cur_rho = SA_RHO_START * std::exp(log_rho_ratio * t_norm);
                cur_phi = eval_phi(inst, st.cost, st.g_m, st.e_m, inv_b, cur_rho);
            }
            ++sa_iters;

            int roll = static_cast<int>(rng.next_u32() % 100);
            if (roll < PCT_BLK) {
                int a = 0, b = 0, c = 0;
                sample_block_move(n, rng, a, b, c);
                if (!st.can_swap_blocks(a, b, c)) continue;
                i64 dCost = st.delta_cost_swap_blocks(a, b, c);
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_blocks(a, b, c, dG, dE);
                double cand_phi = eval_phi(inst, st.cost + dCost, st.g_m + dG, st.e_m + dE, inv_b, cur_rho);
                double dphi = cand_phi - cur_phi;
                if (dphi >= 0.0 || dphi >= cur_temp * log_table[rng.next_u32() >> 16]) {
                    st.apply_swap_blocks(a, b, c, dCost, dG, dE);
                    cur_phi = cand_phi;
                    if (st.cost <= inst.b_lim) {
                        double true_obj = cand_phi;
                        if (!has_best_feas || true_obj > best_feas_obj) {
                            has_best_feas = true;
                            best_feas_p = st.p;
                            best_feas_obj = true_obj;
                        }
                    }
                }
            } else if (roll < PCT_BLK + PCT_SWP) {
                int i = 0, j = 0;
                sample_swap_two_move(n, rng, i, j);
                if (!st.can_swap_two(i, j)) continue;
                i64 dCost = st.delta_cost_swap_two(i, j);
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_two(i, j, dG, dE);
                double cand_phi = eval_phi(inst, st.cost + dCost, st.g_m + dG, st.e_m + dE, inv_b, cur_rho);
                double dphi = cand_phi - cur_phi;
                if (dphi >= 0.0 || dphi >= cur_temp * log_table[rng.next_u32() >> 16]) {
                    st.apply_swap_two(i, j, dCost, dG, dE);
                    cur_phi = cand_phi;
                    if (st.cost <= inst.b_lim) {
                        double true_obj = cand_phi;
                        if (!has_best_feas || true_obj > best_feas_obj) {
                            has_best_feas = true;
                            best_feas_p = st.p;
                            best_feas_obj = true_obj;
                        }
                    }
                }
            } else {
                int a = 0, b = 0, c = 0;
                if (!sample_cand_move(st, rng, a, b, c)) continue;
                if (!st.can_swap_blocks(a, b, c)) continue;
                i64 dCost = st.delta_cost_swap_blocks(a, b, c);
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_blocks(a, b, c, dG, dE);
                double cand_phi = eval_phi(inst, st.cost + dCost, st.g_m + dG, st.e_m + dE, inv_b, cur_rho);
                double dphi = cand_phi - cur_phi;
                if (dphi >= 0.0 || dphi >= cur_temp * log_table[rng.next_u32() >> 16]) {
                    st.apply_swap_blocks(a, b, c, dCost, dG, dE);
                    cur_phi = cand_phi;
                    if (st.cost <= inst.b_lim) {
                        double true_obj = cand_phi;
                        if (!has_best_feas || true_obj > best_feas_obj) {
                            has_best_feas = true;
                            best_feas_p = st.p;
                            best_feas_obj = true_obj;
                        }
                    }
                }
            }
        }
    }

    // Strict hill-climbing polish for remaining ~150 ms from best_feasible.
    if (has_best_feas) {
        st = State(inst, best_feas_p);
    }
    std::vector<int> hc_fallback_p = has_best_feas ? best_feas_p : edf_fallback_p;
    double polish_obj = eval_true_obj(inst, st.cost, st.g_m, st.e_m, inv_b);
    uint64_t hc_iters = 0;
    if (n >= 2 && st.cost > inst.b_lim && end_reason[0] == 'S' && end_reason[1] == 'A') {
        end_reason = "OVER_BUDGET";
    }
    if (st.cost <= inst.b_lim && n >= 2 && !dl.past(dl.search_ms) && !dl.safety_hit()) {
        while (true) {
            if ((hc_iters & 63ULL) == 0) {
                if (dl.safety_hit()) { end_reason = "SAFETY_HC"; break; }
                if (dl.past(dl.search_ms)) { end_reason = "POLISH_4150"; break; }
            }
            ++hc_iters;
            int roll = static_cast<int>(rng.next_u32() % 100);
            if (roll < PCT_BLK) {
                int a = 0, b = 0, c = 0;
                sample_block_move(n, rng, a, b, c);
                if (!st.can_swap_blocks_window(a, b, c)) continue;
                i64 dCost = st.delta_cost_swap_blocks(a, b, c);
                if (st.cost + dCost > inst.b_lim || !st.can_swap_blocks_dag(a, b, c)) continue;
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_blocks(a, b, c, dG, dE);
                double cand = eval_true_obj(inst, st.cost + dCost, st.g_m + dG, st.e_m + dE, inv_b);
                if (cand > polish_obj + 1e-14) {
                    st.apply_swap_blocks(a, b, c, dCost, dG, dE);
                    polish_obj = cand;
                }
            } else if (roll < PCT_BLK + PCT_SWP) {
                int i = 0, j = 0;
                sample_swap_two_move(n, rng, i, j);
                i64 dCost = st.delta_cost_swap_two(i, j);
                if (st.cost + dCost > inst.b_lim || !st.can_swap_two(i, j)) continue;
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_two(i, j, dG, dE);
                double cand = eval_true_obj(inst, st.cost + dCost, st.g_m + dG, st.e_m + dE, inv_b);
                if (cand > polish_obj + 1e-14) {
                    st.apply_swap_two(i, j, dCost, dG, dE);
                    polish_obj = cand;
                }
            } else {
                int a = 0, b = 0, c = 0;
                if (!sample_cand_move(st, rng, a, b, c)) continue;
                if (!st.can_swap_blocks_window(a, b, c)) continue;
                i64 dCost = st.delta_cost_swap_blocks(a, b, c);
                if (st.cost + dCost > inst.b_lim || !st.can_swap_blocks_dag(a, b, c)) continue;
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_blocks(a, b, c, dG, dE);
                double cand = eval_true_obj(inst, st.cost + dCost, st.g_m + dG, st.e_m + dE, inv_b);
                if (cand > polish_obj + 1e-14) {
                    st.apply_swap_blocks(a, b, c, dCost, dG, dE);
                    polish_obj = cand;
                }
            }
        }
    }

    // Fallback chain: SA+polish -> best_feasible -> HC fallback -> repaired EDF.
    i64 final_cost = 0, final_g_m = 0, final_e_m = 0;
    if (!full_verify(st.p, final_cost, final_g_m, final_e_m)) {
        if (has_best_feas && full_verify(best_feas_p, final_cost, final_g_m, final_e_m)) {
            st.p = best_feas_p;
        } else if (full_verify(hc_fallback_p, final_cost, final_g_m, final_e_m)) {
            st.p = hc_fallback_p;
        } else {
            full_verify(edf_fallback_p, final_cost, final_g_m, final_e_m);
            st.p = edf_fallback_p;
        }
    }

    double wall_ms = dl.elapsed_ms();
    double cpu_ms = std::max(0.0, get_cpu_ms() - cpu_start);
    double ips = (wall_ms > 1e-6) ? (static_cast<double>(sa_iters) * 1000.0 / wall_ms) : 0.0;
    std::cout << "P w=" << static_cast<long long>(wall_ms + 0.5)
              << " c=" << static_cast<long long>(cpu_ms + 0.5)
              << " it=" << sa_iters
              << " ips=" << static_cast<long long>(ips + 0.5)
              << " r=" << end_reason << '\n';

    for (int k = 0; k < n; ++k) {
        if (k > 0) std::cout << ' ';
        std::cout << (st.p[k] + 1);
    }
    std::cout << '\n';
    return 0;
}
