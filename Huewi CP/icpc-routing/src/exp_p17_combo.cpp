#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <queue>
#include <type_traits>
#include <vector>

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

#ifndef SA_SEED
#define SA_SEED 88172645463325252ULL
#endif

namespace {

using i64 = long long;

struct Deadline {
    std::chrono::steady_clock::time_point t_start;
    static constexpr double REPAIR_SOFT_MS = 1500.0;
    static constexpr double REPAIR_HARD_MS = 3500.0;
    double search_ms = HC_DEADLINE_MS;
    double safety_ms = 4350.0;

    Deadline() : t_start(std::chrono::steady_clock::now()) {
        const char* ts_env = std::getenv("TIME_SCALE");
        if (ts_env && ts_env[0] != '\0') {
            double ts = std::strtod(ts_env, nullptr);
            if (ts > 0.0 && ts <= 20.0) {
                search_ms = HC_DEADLINE_MS * ts;
                if (ts > 1.0) {
                    safety_ms = search_ms + 200.0;
                }
            }
        }
    }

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

inline int32_t sr_s(uint32_t v) { return static_cast<int32_t>(v >> 12); }
inline int32_t sr_r(uint32_t v) { return static_cast<int32_t>(v & 4095U); }
inline uint32_t pack_sr(i64 s_m, i64 r_m) {
    return (static_cast<uint32_t>(s_m) << 12) | static_cast<uint32_t>(r_m);
}

struct Instance {
    int n = 0;
    int words = 0;
    i64 l0 = 0;
    i64 b_lim = 0;
    i64 q_sum_m = 0;
    std::vector<i64> q_m, o_val, pin_val, pout_val;
    std::vector<uint32_t> sr;
    std::vector<std::vector<int>> adj;
    std::vector<int> indeg;
    std::vector<int> l_orig, r_orig;
    std::vector<int> l_bound, r_bound;
    std::vector<std::array<uint64_t, 8>> anc, desc;
    std::vector<uint8_t> adj_ok;
    std::vector<std::vector<int>> top_succ, top_pred;
};

struct State {
    const Instance* inst = nullptr;
    std::vector<int> p;
    std::vector<int> pos;
    std::vector<i64> prefO;
    std::vector<i64> prefW;
    std::vector<int> slackL;
    std::vector<int> slackR;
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
          slackL(ins.n, 0),
          slackR(ins.n, 0),
          prefMask(ins.n + 1) {
        recompute_all();
    }

    void recompute_all() {
        int n = inst->n;
        prefO[0] = 0;
        prefW[0] = 0;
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
            slackL[k] = k - inst->l_bound[u];
            slackR[k] = inst->r_bound[u] - k;
            prefMask[k + 1] = prefMask[k];
            prefMask[k + 1][u >> 6] |= (1ULL << (u & 63));

            cost += inst->pin_val[u] * t + inst->pout_val[u] * inst->o_val[u];
            t += inst->o_val[u];

            if (k + 1 < n) {
                int v = p[k + 1];
                uint32_t cell = inst->sr[u * n + v];
                g_m += sr_s(cell);
                e_m += sr_r(cell);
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
        const uint32_t* sr = inst->sr.data();
        dG = 0;
        dE = 0;
        int pa = p[a], pb = p[b], pb1 = p[b + 1], pc = p[c];
        if (a > 0) {
            int pm = p[a - 1];
            uint32_t old1 = sr[pm * n + pa];
            uint32_t new1 = sr[pm * n + pb1];
            dG += sr_s(new1) - sr_s(old1);
            dE += sr_r(new1) - sr_r(old1);
        }
        {
            uint32_t old2 = sr[pb * n + pb1];
            uint32_t new2 = sr[pc * n + pa];
            dG += sr_s(new2) - sr_s(old2);
            dE += sr_r(new2) - sr_r(old2);
        }
        if (c + 1 < n) {
            int pn = p[c + 1];
            uint32_t old3 = sr[pc * n + pn];
            uint32_t new3 = sr[pb * n + pn];
            dG += sr_s(new3) - sr_s(old3);
            dE += sr_r(new3) - sr_r(old3);
        }
    }

    inline bool can_swap_blocks_window(int a, int b, int c) const {
        int lenA = b - a + 1;
        int lenB = c - b;
        const int* __restrict sr = slackR.data();
        const int* __restrict sl = slackL.data();
        if (lenA <= lenB) {
            for (int idx = a; idx <= b; ++idx) {
                if (sr[idx] < lenB) return false;
            }
            for (int idx = b + 1; idx <= c; ++idx) {
                if (sl[idx] < lenA) return false;
            }
        } else {
            for (int idx = b + 1; idx <= c; ++idx) {
                if (sl[idx] < lenA) return false;
            }
            for (int idx = a; idx <= b; ++idx) {
                if (sr[idx] < lenB) return false;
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
        for (int k = a; k <= c; ++k) {
            int u = p[k];
            pos[u] = k;
            prefO[k + 1] = prefO[k] + inst->o_val[u];
            prefW[k + 1] = prefW[k] + inst->pin_val[u];
            slackL[k] = k - inst->l_bound[u];
            slackR[k] = inst->r_bound[u] - k;
            prefMask[k + 1] = prefMask[k];
            prefMask[k + 1][u >> 6] |= (1ULL << (u & 63));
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
        const uint32_t* sr = inst->sr.data();
        int u = p[i], v = p[j];
        dG = 0;
        dE = 0;
        if (i > 0) {
            int pm = p[i - 1];
            uint32_t old1 = sr[pm * n + u];
            uint32_t new1 = sr[pm * n + v];
            dG += sr_s(new1) - sr_s(old1);
            dE += sr_r(new1) - sr_r(old1);
        }
        {
            int pi1 = p[i + 1];
            uint32_t old2 = sr[u * n + pi1];
            uint32_t new2 = sr[v * n + pi1];
            dG += sr_s(new2) - sr_s(old2);
            dE += sr_r(new2) - sr_r(old2);
        }
        {
            int pj1 = p[j - 1];
            uint32_t old3 = sr[pj1 * n + v];
            uint32_t new3 = sr[pj1 * n + u];
            dG += sr_s(new3) - sr_s(old3);
            dE += sr_r(new3) - sr_r(old3);
        }
        if (j + 1 < n) {
            int pn = p[j + 1];
            uint32_t old4 = sr[v * n + pn];
            uint32_t new4 = sr[u * n + pn];
            dG += sr_s(new4) - sr_s(old4);
            dE += sr_r(new4) - sr_r(old4);
        }
    }

    void apply_swap_two(int i, int j, i64 dCost, i64 dG, i64 dE) {
        std::swap(p[i], p[j]);
        update_range(i, j);
        cost += dCost;
        g_m += dG;
        e_m += dE;
    }

    static inline bool check_min_slack_flat(const std::vector<int>& slack, int lo, int hi, int req) {
        const int* __restrict sl = slack.data();
        for (int idx = lo; idx <= hi; ++idx) {
            if (sl[idx] < req) return false;
        }
        return true;
    }

    // Non-adjacent block exchange: A=[a1..b1], M=[b1+1..a2-1], B=[a2..b2] -> B M A.
    inline i64 delta_cost_swap_nab(int a1, int b1, int a2, int b2) const {
        if (a2 == b1 + 1) return delta_cost_swap_blocks(a1, b1, b2);
        i64 oA = prefO[b1 + 1] - prefO[a1];
        i64 wA = prefW[b1 + 1] - prefW[a1];
        i64 oM = prefO[a2] - prefO[b1 + 1];
        i64 wM = prefW[a2] - prefW[b1 + 1];
        i64 oB = prefO[b2 + 1] - prefO[a2];
        i64 wB = prefW[b2 + 1] - prefW[a2];
        return (oB - oA) * wM + oM * (wA - wB) + (oB * wA - oA * wB);
    }

    inline void delta_ge_swap_nab(int a1, int b1, int a2, int b2, i64& dG, i64& dE) const {
        if (a2 == b1 + 1) {
            delta_ge_swap_blocks(a1, b1, b2, dG, dE);
            return;
        }
        int n = inst->n;
        const uint32_t* sr = inst->sr.data();
        dG = 0;
        dE = 0;
        int pa1 = p[a1], pb1 = p[b1], pmh = p[b1 + 1], pmt = p[a2 - 1], pa2 = p[a2], pb2 = p[b2];
        if (a1 > 0) {
            int pl = p[a1 - 1];
            uint32_t old1 = sr[pl * n + pa1];
            uint32_t new1 = sr[pl * n + pa2];
            dG += sr_s(new1) - sr_s(old1);
            dE += sr_r(new1) - sr_r(old1);
        }
        {
            uint32_t old2 = sr[pb1 * n + pmh];
            uint32_t new2 = sr[pb2 * n + pmh];
            dG += sr_s(new2) - sr_s(old2);
            dE += sr_r(new2) - sr_r(old2);
        }
        {
            uint32_t old3 = sr[pmt * n + pa2];
            uint32_t new3 = sr[pmt * n + pa1];
            dG += sr_s(new3) - sr_s(old3);
            dE += sr_r(new3) - sr_r(old3);
        }
        if (b2 + 1 < n) {
            int pr = p[b2 + 1];
            uint32_t old4 = sr[pb2 * n + pr];
            uint32_t new4 = sr[pb1 * n + pr];
            dG += sr_s(new4) - sr_s(old4);
            dE += sr_r(new4) - sr_r(old4);
        }
    }

    inline bool can_swap_nab_window(int a1, int b1, int a2, int b2) const {
        if (a2 == b1 + 1) return can_swap_blocks_window(a1, b1, b2);
        int lenA = b1 - a1 + 1;
        int lenB = b2 - a2 + 1;
        if (!check_min_slack_flat(slackR, a1, b1, b2 - b1)) return false;
        if (!check_min_slack_flat(slackL, a2, b2, a2 - a1)) return false;
        if (lenB > lenA) {
            if (!check_min_slack_flat(slackR, b1 + 1, a2 - 1, lenB - lenA)) return false;
        } else if (lenA > lenB) {
            if (!check_min_slack_flat(slackL, b1 + 1, a2 - 1, lenA - lenB)) return false;
        }
        return true;
    }

    inline bool can_swap_nab_dag(int a1, int b1, int a2, int b2) const {
        if (a2 == b1 + 1) return can_swap_blocks_dag(a1, b1, b2);
        int W = inst->words;
        uint64_t mb_mask[8];
        const auto& pm_b21 = prefMask[b2 + 1];
        const auto& pm_b11 = prefMask[b1 + 1];
        for (int w = 0; w < W; ++w) mb_mask[w] = pm_b21[w] ^ pm_b11[w];
        for (int i = a1; i <= b1; ++i) {
            const auto& du = inst->desc[p[i]];
            for (int w = 0; w < W; ++w) {
                if (du[w] & mb_mask[w]) return false;
            }
        }
        uint64_t am_mask[8];
        const auto& pm_a2 = prefMask[a2];
        const auto& pm_a1 = prefMask[a1];
        for (int w = 0; w < W; ++w) am_mask[w] = pm_a2[w] ^ pm_a1[w];
        for (int j = a2; j <= b2; ++j) {
            const auto& av = inst->anc[p[j]];
            for (int w = 0; w < W; ++w) {
                if (av[w] & am_mask[w]) return false;
            }
        }
        return true;
    }

    inline bool can_swap_nab(int a1, int b1, int a2, int b2) const {
        return can_swap_nab_window(a1, b1, a2, b2) && can_swap_nab_dag(a1, b1, a2, b2);
    }

    void apply_swap_nab(int a1, int b1, int a2, int b2, i64 dCost, i64 dG, i64 dE) {
        if (a2 == b1 + 1) {
            apply_swap_blocks(a1, b1, b2, dCost, dG, dE);
            return;
        }
        int lenA = b1 - a1 + 1;
        int lenB = b2 - a2 + 1;
        if (lenA == lenB) {
            std::swap_ranges(p.begin() + a1, p.begin() + (b1 + 1), p.begin() + a2);
        } else {
            std::reverse(p.begin() + a1, p.begin() + (b1 + 1));
            std::reverse(p.begin() + (b1 + 1), p.begin() + a2);
            std::reverse(p.begin() + a2, p.begin() + (b2 + 1));
            std::reverse(p.begin() + a1, p.begin() + (b2 + 1));
        }
        update_range(a1, b2);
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
    const auto& succs = st.inst->top_succ[u];
    const auto& preds = st.inst->top_pred[u];
    if (succs.empty() && preds.empty()) return false;
    bool use_succ = !succs.empty() && (preds.empty() || (rng.next_u32() & 1U) == 0);
    int iu = st.pos[u];
    if (use_succ) {
        int v = succs[rng.next_u32() % succs.size()];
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
    } else {
        int v = preds[rng.next_u32() % preds.size()];
        int iv = st.pos[v];
        if (iu == iv + 1) return false;
        if (iu < iv) {
            a = iu;
            b = iu;
            c = iv;
        } else {
            a = iv + 1;
            b = iu - 1;
            c = iu;
        }
    }
    return true;
}

inline double edge_weff(const Instance& inst, int u, int v, double kappa) {
    uint32_t cell = inst.sr[u * inst.n + v];
    return kappa * static_cast<double>(sr_s(cell)) - 0.002 * static_cast<double>(sr_r(cell));
}

inline int choose_weak_block_start(const State& st, XorShift64& rng, double kappa, int len) {
    int n = st.inst->n;
    if ((rng.next_u32() & 1U) == 0) {
        return static_cast<int>(rng.next_u32() % (n - len + 1));
    }
    int best_k = static_cast<int>(rng.next_u32() % (n - 1));
    double best_w = edge_weff(*st.inst, st.p[best_k], st.p[best_k + 1], kappa);
    for (int t = 1; t < 3; ++t) {
        int k = static_cast<int>(rng.next_u32() % (n - 1));
        double w = edge_weff(*st.inst, st.p[k], st.p[k + 1], kappa);
        if (w < best_w) {
            best_w = w;
            best_k = k;
        }
    }
    double w_left = (best_k > 0) ? edge_weff(*st.inst, st.p[best_k - 1], st.p[best_k], kappa) : 1e18;
    double w_right = (best_k + 2 < n) ? edge_weff(*st.inst, st.p[best_k + 1], st.p[best_k + 2], kappa) : 1e18;
    if (w_left < w_right) {
        if (best_k - len + 1 >= 0) return best_k - len + 1;
        if (best_k + 1 + len <= n) return best_k + 1;
        return 0;
    }
    if (best_k + 1 + len <= n) return best_k + 1;
    if (best_k - len + 1 >= 0) return best_k - len + 1;
    return n - len;
}

inline bool sample_chain_move(const State& st, XorShift64& rng, double kappa, int& a, int& b, int& c) {
    int n = st.inst->n;
    if (n < 3) return false;
    int max_L = std::min(6, n - 1);
    int L = 2 + static_cast<int>(rng.next_u32() % (max_L - 1));
    int a0 = choose_weak_block_start(st, rng, kappa, L);
    int a1 = a0 + L - 1;
    int head = st.p[a0];
    int tail = st.p[a1];
    const auto& succs = st.inst->top_succ[tail];
    const auto& preds = st.inst->top_pred[head];
    if (succs.empty() && preds.empty()) return false;
    bool use_succ = !succs.empty() && (preds.empty() || (rng.next_u32() & 1U) == 0);
    if (use_succ) {
        int v = succs[rng.next_u32() % succs.size()];
        int iv = st.pos[v];
        if ((iv >= a0 && iv <= a1) || iv == a1 + 1) return false;
        if (iv > a1 + 1) {
            a = a0;
            b = a1;
            c = iv - 1;
        } else {
            a = iv;
            b = a0 - 1;
            c = a1;
        }
    } else {
        int v = preds[rng.next_u32() % preds.size()];
        int iv = st.pos[v];
        if ((iv >= a0 && iv <= a1) || iv == a0 - 1) return false;
        if (iv < a0 - 1) {
            a = iv + 1;
            b = a0 - 1;
            c = a1;
        } else {
            a = a0;
            b = a1;
            c = iv;
        }
    }
    return true;
}

inline bool sample_nab_move(const State& st, XorShift64& rng, double kappa, int& a1, int& b1, int& a2, int& b2) {
    int n = st.inst->n;
    if (n < 3) return false;
    int max_L = std::min(4, n - 1);
    int lenX = 1 + static_cast<int>(rng.next_u32() % max_L);
    int lenY = (max_L == 1 || (rng.next_u32() & 1U) == 0)
                   ? lenX
                   : (1 + static_cast<int>((lenX + (rng.next_u32() % (max_L - 1))) % max_L));
    int x0 = choose_weak_block_start(st, rng, kappa, lenX);
    int x1 = x0 + lenX - 1;
    int head = st.p[x0];
    int tail = st.p[x1];
    const auto& succs = st.inst->top_succ[tail];
    const auto& preds = st.inst->top_pred[head];
    if (succs.empty() && preds.empty()) return false;
    bool use_succ = !succs.empty() && (preds.empty() || (rng.next_u32() & 1U) == 0);
    if (use_succ) {
        int v = succs[rng.next_u32() % succs.size()];
        int iv = st.pos[v];
        if (iv >= x0 && iv <= x1) return false;
        if (iv > x1) {
            a1 = x0;
            b1 = x1;
            b2 = iv - 1;
            a2 = iv - lenY;
        } else {
            a1 = iv - lenY;
            b1 = iv - 1;
            a2 = x0;
            b2 = x1;
        }
    } else {
        int v = preds[rng.next_u32() % preds.size()];
        int iv = st.pos[v];
        if (iv >= x0 && iv <= x1) return false;
        if (iv < x0) {
            a1 = iv + 1;
            b1 = iv + lenY;
            a2 = x0;
            b2 = x1;
        } else {
            a1 = x0;
            b1 = x1;
            a2 = iv + 1;
            b2 = iv + lenY;
        }
    }
    return (a1 >= 0 && b2 < n && a1 <= b1 && b1 < a2 && a2 <= b2);
}

inline bool hungarian_max_24(int K, const double W[24][24], int col_for_row[24]) {
    constexpr double NEG_INF = -1e16;
    double C[25][25];
    for (int i = 1; i <= K; ++i) {
        double rmax = -1e30;
        for (int j = 1; j <= K; ++j) {
            if (W[i - 1][j - 1] > rmax) rmax = W[i - 1][j - 1];
        }
        if (rmax <= NEG_INF * 0.5) return false;
        for (int j = 1; j <= K; ++j) {
            double v = W[i - 1][j - 1];
            C[i][j] = (v <= NEG_INF * 0.5) ? 1e12 : (rmax - v);
        }
    }
    double u[25] = {}, v[25] = {}, minv[25];
    int p[25] = {}, way[25] = {};
    bool used[25];
    for (int i = 1; i <= K; ++i) {
        p[0] = i;
        int j0 = 0;
        for (int j = 0; j <= K; ++j) {
            minv[j] = 1e30;
            used[j] = false;
        }
        do {
            used[j0] = true;
            int i0 = p[j0], j1 = 0;
            double delta = 1e30;
            for (int j = 1; j <= K; ++j) {
                if (!used[j]) {
                    double cur = C[i0][j] - u[i0] - v[j];
                    if (cur < minv[j]) {
                        minv[j] = cur;
                        way[j] = j0;
                    }
                    if (minv[j] < delta) {
                        delta = minv[j];
                        j1 = j;
                    }
                }
            }
            for (int j = 0; j <= K; ++j) {
                if (used[j]) {
                    u[p[j]] += delta;
                    v[j] -= delta;
                } else {
                    minv[j] -= delta;
                }
            }
            j0 = j1;
        } while (p[j0] != 0);
        do {
            int j1 = way[j0];
            p[j0] = p[j1];
            j0 = j1;
        } while (j0 != 0);
    }
    for (int j = 1; j <= K; ++j) {
        if (p[j] <= 0 || W[p[j] - 1][j - 1] <= NEG_INF * 0.5) return false;
        col_for_row[p[j] - 1] = j - 1;
    }
    return true;
}

bool try_antichain_lapjv(State& st, XorShift64& rng, double cur_kappa, double inv_b,
                         double cost_mult, double noise_amp, double tau_accept,
                         bool weak_bias, bool enforce_b_lim, uint64_t& out_cycles) {
    const Instance& inst = *st.inst;
    int n = inst.n;
    if (n < 12) return false;
    constexpr int KMAX = 24;
    int slots[KMAX], agents[KMAX], K = 0;
    std::array<uint64_t, 8> forbid{};
    int W_words = inst.words;
    const uint32_t* sr = inst.sr.data();

    auto inc_score = [&](int idx) -> double {
        int a = st.p[idx - 1], u = st.p[idx], b = st.p[idx + 1];
        uint32_t c1 = sr[a * n + u], c2 = sr[u * n + b];
        return cur_kappa * (static_cast<double>(sr_s(c1) + sr_s(c2)) * 0.001)
             - 0.002 * (static_cast<double>(sr_r(c1) + sr_r(c2)) * 0.001);
    };

    for (int tries = 0; K < KMAX && tries < 140; ++tries) {
        int idx = 1 + static_cast<int>(rng.next_u32() % (n - 2));
        if (weak_bias) {
            int idx2 = 1 + static_cast<int>(rng.next_u32() % (n - 2));
            if (inc_score(idx2) < inc_score(idx)) idx = idx2;
        }
        bool near = false;
        for (int r = 0; r < K; ++r) {
            int d = slots[r] - idx;
            if (d >= -1 && d <= 1) {
                near = true;
                break;
            }
        }
        if (near) continue;
        int u = st.p[idx];
        if ((forbid[u >> 6] >> (u & 63)) & 1ULL) continue;
        slots[K++] = idx;
        for (int w = 0; w < W_words; ++w) {
            forbid[w] |= inst.anc[u][w] | inst.desc[u][w];
        }
        forbid[u >> 6] |= (1ULL << (u & 63));
    }
    if (K < 4) return false;
    std::sort(slots, slots + K);

    std::array<uint64_t, 8> selMask{};
    for (int b = 0; b < K; ++b) {
        agents[b] = st.p[slots[b]];
        selMask[agents[b] >> 6] |= (1ULL << (agents[b] & 63));
    }

    std::array<uint64_t, 8> fixed_before[KMAX], fixed_after[KMAX];
    i64 base_locG[KMAX], base_locE[KMAX];
    for (int b = 0; b < K; ++b) {
        int s = slots[b];
        int u = agents[b];
        int prev = st.p[s - 1], next = st.p[s + 1];
        uint32_t c1 = sr[prev * n + u], c2 = sr[u * n + next];
        base_locG[b] = static_cast<i64>(sr_s(c1) + sr_s(c2));
        base_locE[b] = static_cast<i64>(sr_r(c1) + sr_r(c2));
        for (int w = 0; w < W_words; ++w) {
            fixed_before[b][w] = st.prefMask[s][w] & ~selMask[w];
            fixed_after[b][w] = (st.prefMask[n][w] ^ st.prefMask[s + 1][w]) & ~selMask[w];
        }
    }

    double W[KMAX][KMAX];
    constexpr double NEG_INF = -1e18;
    for (int a = 0; a < K; ++a) {
        int u = agents[a];
        i64 sa_prefO = st.prefO[slots[a]];
        i64 sa_prefW1 = st.prefW[slots[a] + 1];
        i64 ou = inst.o_val[u], pu = inst.pin_val[u];
        const auto& du = inst.desc[u];
        const auto& au = inst.anc[u];
        for (int b = 0; b < K; ++b) {
            int s = slots[b];
            if (s < inst.l_bound[u] || s > inst.r_bound[u]) {
                W[a][b] = NEG_INF;
                continue;
            }
            uint64_t hit = 0;
            for (int w = 0; w < W_words; ++w) {
                hit |= (du[w] & fixed_before[b][w]) | (au[w] & fixed_after[b][w]);
            }
            if (hit) {
                W[a][b] = NEG_INF;
                continue;
            }
            int prev = st.p[s - 1], next = st.p[s + 1];
            uint32_t c1 = sr[prev * n + u], c2 = sr[u * n + next];
            i64 dG_ab = static_cast<i64>(sr_s(c1) + sr_s(c2)) - base_locG[b];
            i64 dE_ab = static_cast<i64>(sr_r(c1) + sr_r(c2)) - base_locE[b];
            i64 lin_dc = pu * (st.prefO[s] - sa_prefO) + ou * (sa_prefW1 - st.prefW[s + 1]);
            double val = cur_kappa * (static_cast<double>(dG_ab) * 0.001)
                       - 0.000002 * static_cast<double>(dE_ab)
                       - cost_mult * (static_cast<double>(lin_dc) * inv_b);
            if (noise_amp > 0.0 && a != b) {
                double u_rand = (static_cast<int>(rng.next_u32() & 2047U) - 1024) * (1.0 / 1024.0);
                val += noise_amp * u_rand;
            }
            W[a][b] = val;
        }
    }

    int col_for_row[KMAX];
    if (!hungarian_max_24(K, W, col_for_row)) return false;

    int row_for_col[KMAX];
    bool has_move = false;
    for (int a = 0; a < K; ++a) {
        row_for_col[col_for_row[a]] = a;
        if (col_for_row[a] != a) has_move = true;
    }
    if (!has_move) return false;

    bool visited[KMAX] = {};
    bool any_applied = false;
    for (int start = 0; start < K; ++start) {
        if (visited[start] || col_for_row[start] == start) continue;
        int b_list[KMAX], L = 0;
        int cur = start;
        while (!visited[cur]) {
            visited[cur] = true;
            b_list[L++] = cur;
            cur = col_for_row[cur];
        }
        std::sort(b_list, b_list + L);

        int old_u[KMAX], new_u[KMAX];
        i64 dG = 0, dE = 0;
        i64 c_prefO[KMAX], c_suffW[KMAX];
        i64 acc_o = 0;
        for (int r = 0; r < L; ++r) {
            int b = b_list[r];
            int s = slots[b];
            old_u[r] = st.p[s];
            new_u[r] = agents[row_for_col[b]];
            c_prefO[r] = acc_o;
            acc_o += inst.o_val[old_u[r]];

            int prev = st.p[s - 1], next = st.p[s + 1];
            uint32_t old1 = sr[prev * n + old_u[r]], old2 = sr[old_u[r] * n + next];
            uint32_t new1 = sr[prev * n + new_u[r]], new2 = sr[new_u[r] * n + next];
            dG += static_cast<i64>(sr_s(new1) + sr_s(new2)) - static_cast<i64>(sr_s(old1) + sr_s(old2));
            dE += static_cast<i64>(sr_r(new1) + sr_r(new2)) - static_cast<i64>(sr_r(old1) + sr_r(old2));
        }
        i64 acc_w = 0;
        for (int r = L - 1; r >= 0; --r) {
            c_suffW[r] = acc_w;
            acc_w += inst.pin_val[old_u[r]];
        }

        i64 dCost = 0;
        for (int r = 0; r < L; ++r) {
            int s = slots[b_list[r]];
            i64 fixedO_before = st.prefO[s] - c_prefO[r];
            i64 fixedW_after = (st.prefW[n] - st.prefW[s + 1]) - c_suffW[r];
            dCost += (inst.pin_val[new_u[r]] - inst.pin_val[old_u[r]]) * fixedO_before
                   + (inst.o_val[new_u[r]] - inst.o_val[old_u[r]]) * fixedW_after;
        }
        for (int q = 0; q < L; ++q) {
            for (int r = q + 1; r < L; ++r) {
                dCost += inst.o_val[new_u[q]] * inst.pin_val[new_u[r]]
                       - inst.o_val[old_u[q]] * inst.pin_val[old_u[r]];
            }
        }

        if (enforce_b_lim && st.cost + dCost > inst.b_lim) continue;

        i64 qg0 = inst.q_sum_m + st.g_m;
        i64 qg1 = qg0 + dG;
        double l0 = (qg0 > 0) ? std::log(static_cast<double>(qg0) * 0.001) : -1e18;
        double l1 = (qg1 > 0) ? std::log(static_cast<double>(qg1) * 0.001) : -1e18;
        double d_true = (l1 - l0) - static_cast<double>(dCost) * inv_b - 0.000002 * static_cast<double>(dE);
        if (d_true <= -tau_accept + 1e-13) continue;

        for (int r = 0; r < L; ++r) {
            st.p[slots[b_list[r]]] = new_u[r];
        }
        st.cost += dCost;
        st.g_m += dG;
        st.e_m += dE;
        st.update_range(slots[b_list[0]], slots[b_list[L - 1]]);
        ++out_cycles;
        any_applied = true;
    }
    return any_applied;
}

inline double fast_log1p_small(double x) {
    return x * (60.0 + x * (60.0 + 11.0 * x)) / (60.0 + x * (90.0 + x * (36.0 + 3.0 * x)));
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

inline void eval_sa_delta(const Instance& inst, i64 cur_cost, i64 cur_qg_m, double inv_cur_qg,
                          double cur_log_qg, i64 dCost, i64 dG, i64 dE,
                          double inv_b, double cur_rho,
                          double& out_d_log_qg, double& out_d_true, double& out_dphi) {
    double d_log_qg = 0.0;
    if (dG != 0) {
        i64 cand_qg_m = cur_qg_m + dG;
        if (cur_qg_m > 0 && cand_qg_m > 0) {
            double x = static_cast<double>(dG) * inv_cur_qg;
            if (x > -0.05 && x < 0.05) {
                d_log_qg = fast_log1p_small(x);
            } else {
                d_log_qg = std::log(static_cast<double>(cand_qg_m) * 0.001) - cur_log_qg;
            }
        } else {
            double new_lq = (cand_qg_m > 0) ? std::log(static_cast<double>(cand_qg_m) * 0.001) : -1e18;
            d_log_qg = new_lq - cur_log_qg;
        }
    }
    double d_true = d_log_qg - static_cast<double>(dCost) * inv_b - 0.000002 * static_cast<double>(dE);
    double dphi = d_true;
    i64 cand_cost = cur_cost + dCost;
    if (cur_cost > inst.b_lim || cand_cost > inst.b_lim) {
        i64 cur_over = (cur_cost > inst.b_lim) ? (cur_cost - inst.b_lim) : 0;
        i64 cand_over = (cand_cost > inst.b_lim) ? (cand_cost - inst.b_lim) : 0;
        dphi -= cur_rho * (static_cast<double>(cand_over - cur_over) * inv_b);
    }
    out_d_log_qg = d_log_qg;
    out_d_true = d_true;
    out_dphi = dphi;
}

#ifdef TEST_DELTAS
int run_delta_tests(State& st, int num_moves) {
    int n = st.inst->n;
    if (n < 2) {
        std::cout << "TEST_DELTAS n=" << n << " moves=0 mismatches=0\n";
        return 0;
    }
    XorShift64 rng(424242);
    int mismatches = 0;
    int feas_applied = 0;

    for (int step = 0; step < num_moves; ++step) {
        int kind = step % 5;
        if (kind == 0 || kind == 2) {
            int a = 0, b = 0, c = 0;
            if (kind == 0) {
                a = static_cast<int>(rng.next_u32() % (n - 1));
                c = a + 1 + static_cast<int>(rng.next_u32() % (n - 1 - a));
                b = a + static_cast<int>(rng.next_u32() % (c - a));
            } else {
                if (!sample_chain_move(st, rng, 1e-4, a, b, c)) continue;
            }

            bool feas_fast = st.can_swap_blocks(a, b, c);
            i64 dCost = st.delta_cost_swap_blocks(a, b, c);
            i64 dG = 0, dE = 0;
            st.delta_ge_swap_blocks(a, b, c, dG, dE);

            i64 old_cost = st.cost, old_g = st.g_m, old_e = st.e_m;
            st.apply_swap_blocks(a, b, c, dCost, dG, dE);

            i64 t = st.inst->l0, full_cost = 0, full_g = 0, full_e = 0;
            for (int k = 0; k < n; ++k) {
                int u = st.p[k];
                full_cost += st.inst->pin_val[u] * t + st.inst->pout_val[u] * st.inst->o_val[u];
                t += st.inst->o_val[u];
                if (k + 1 < n) {
                    uint32_t cell = st.inst->sr[u * n + st.p[k + 1]];
                    full_g += sr_s(cell);
                    full_e += sr_r(cell);
                }
            }
            bool feas_full = State::validate_perm_from_scratch(*st.inst, st.p);
            if (old_cost + dCost != full_cost || old_g + dG != full_g ||
                old_e + dE != full_e || feas_fast != feas_full) {
                ++mismatches;
            }
            if (!feas_fast) {
                int rev_b = a + (c - b) - 1;
                i64 rdCost = st.delta_cost_swap_blocks(a, rev_b, c);
                i64 rdG = 0, rdE = 0;
                st.delta_ge_swap_blocks(a, rev_b, c, rdG, rdE);
                st.apply_swap_blocks(a, rev_b, c, rdCost, rdG, rdE);
            } else {
                ++feas_applied;
            }
        } else if (kind == 1) {
            int i = 0, j = 0;
            sample_swap_two_move(n, rng, i, j);

            bool feas_fast = st.can_swap_two(i, j);
            i64 dCost = st.delta_cost_swap_two(i, j);
            i64 dG = 0, dE = 0;
            st.delta_ge_swap_two(i, j, dG, dE);

            i64 old_cost = st.cost, old_g = st.g_m, old_e = st.e_m;
            st.apply_swap_two(i, j, dCost, dG, dE);

            i64 t = st.inst->l0, full_cost = 0, full_g = 0, full_e = 0;
            for (int k = 0; k < n; ++k) {
                int u = st.p[k];
                full_cost += st.inst->pin_val[u] * t + st.inst->pout_val[u] * st.inst->o_val[u];
                t += st.inst->o_val[u];
                if (k + 1 < n) {
                    uint32_t cell = st.inst->sr[u * n + st.p[k + 1]];
                    full_g += sr_s(cell);
                    full_e += sr_r(cell);
                }
            }
            bool feas_full = State::validate_perm_from_scratch(*st.inst, st.p);
            if (old_cost + dCost != full_cost || old_g + dG != full_g ||
                old_e + dE != full_e || feas_fast != feas_full) {
                ++mismatches;
            }
            if (!feas_fast) {
                st.apply_swap_two(i, j, -dCost, -dG, -dE);
            } else {
                ++feas_applied;
            }
        } else {
            int a1 = 0, b1 = 0, a2 = 0, b2 = 0;
            if (kind == 3) {
                if (n < 3) continue;
                int p0 = static_cast<int>(rng.next_u32() % (n - 1));
                int p1 = p0 + 1 + static_cast<int>(rng.next_u32() % (n - 1 - p0));
                int lenA = 1 + static_cast<int>(rng.next_u32() % std::min(6, p1 - p0));
                b1 = p0 + lenA - 1;
                a1 = p0;
                int maxB = p1 - b1;
                int lenB = 1 + static_cast<int>(rng.next_u32() % std::min(6, maxB));
                b2 = p1;
                a2 = b2 - lenB + 1;
            } else {
                if (!sample_nab_move(st, rng, 1e-4, a1, b1, a2, b2)) continue;
            }

            bool feas_fast = st.can_swap_nab(a1, b1, a2, b2);
            i64 dCost = st.delta_cost_swap_nab(a1, b1, a2, b2);
            i64 dG = 0, dE = 0;
            st.delta_ge_swap_nab(a1, b1, a2, b2, dG, dE);

            i64 old_cost = st.cost, old_g = st.g_m, old_e = st.e_m;
            st.apply_swap_nab(a1, b1, a2, b2, dCost, dG, dE);

            i64 t = st.inst->l0, full_cost = 0, full_g = 0, full_e = 0;
            for (int k = 0; k < n; ++k) {
                int u = st.p[k];
                full_cost += st.inst->pin_val[u] * t + st.inst->pout_val[u] * st.inst->o_val[u];
                t += st.inst->o_val[u];
                if (k + 1 < n) {
                    uint32_t cell = st.inst->sr[u * n + st.p[k + 1]];
                    full_g += sr_s(cell);
                    full_e += sr_r(cell);
                }
            }
            bool feas_full = State::validate_perm_from_scratch(*st.inst, st.p);
            if (old_cost + dCost != full_cost || old_g + dG != full_g ||
                old_e + dE != full_e || feas_fast != feas_full) {
                ++mismatches;
            }
            if (!feas_fast) {
                int lenA = b1 - a1 + 1;
                int lenB = b2 - a2 + 1;
                int ra1 = a1, rb1 = a1 + lenB - 1, ra2 = b2 - lenA + 1, rb2 = b2;
                i64 rdCost = st.delta_cost_swap_nab(ra1, rb1, ra2, rb2);
                i64 rdG = 0, rdE = 0;
                st.delta_ge_swap_nab(ra1, rb1, ra2, rb2, rdG, rdE);
                st.apply_swap_nab(ra1, rb1, ra2, rb2, rdCost, rdG, rdE);
            } else {
                ++feas_applied;
            }
        }
    }

    std::cout << "TEST_DELTAS n=" << n
              << " moves=" << num_moves
              << " feasible_applied=" << feas_applied
              << " mismatches=" << mismatches << "\n";
    return mismatches;
}
#endif

#ifdef TEST_FEAS
int run_feas_tests(State& st, int num_moves) {
    int n = st.inst->n;
    if (n < 2) {
        std::cout << "TEST_FEAS n=" << n << " moves=0 mismatches=0\n";
        return 0;
    }
    XorShift64 rng(777777);
    int mismatches = 0;
    int feas_applied = 0;

    for (int step = 0; step < num_moves; ++step) {
        int kind = step % 5;
        if (kind == 0 || kind == 2) {
            int a = 0, b = 0, c = 0;
            if (kind == 0) {
                sample_block_move(n, rng, a, b, c);
            } else {
                if (!sample_chain_move(st, rng, 1e-4, a, b, c)) continue;
            }
            bool feas_fast = st.can_swap_blocks(a, b, c);
            std::vector<int> p_copy = st.p;
            std::rotate(p_copy.begin() + a, p_copy.begin() + (b + 1), p_copy.begin() + (c + 1));
            bool feas_full = State::validate_perm_from_scratch(*st.inst, p_copy);
            if (feas_fast != feas_full) ++mismatches;
            if (feas_fast) {
                i64 dCost = st.delta_cost_swap_blocks(a, b, c);
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_blocks(a, b, c, dG, dE);
                st.apply_swap_blocks(a, b, c, dCost, dG, dE);
                ++feas_applied;
            }
        } else if (kind == 1) {
            int i = 0, j = 0;
            sample_swap_two_move(n, rng, i, j);
            bool feas_fast = st.can_swap_two(i, j);
            std::vector<int> p_copy = st.p;
            std::swap(p_copy[i], p_copy[j]);
            bool feas_full = State::validate_perm_from_scratch(*st.inst, p_copy);
            if (feas_fast != feas_full) ++mismatches;
            if (feas_fast) {
                i64 dCost = st.delta_cost_swap_two(i, j);
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_two(i, j, dG, dE);
                st.apply_swap_two(i, j, dCost, dG, dE);
                ++feas_applied;
            }
        } else {
            int a1 = 0, b1 = 0, a2 = 0, b2 = 0;
            if (kind == 3) {
                if (n < 3) continue;
                int p0 = static_cast<int>(rng.next_u32() % (n - 1));
                int p1 = p0 + 1 + static_cast<int>(rng.next_u32() % (n - 1 - p0));
                int lenA = 1 + static_cast<int>(rng.next_u32() % std::min(6, p1 - p0));
                b1 = p0 + lenA - 1;
                a1 = p0;
                int maxB = p1 - b1;
                int lenB = 1 + static_cast<int>(rng.next_u32() % std::min(6, maxB));
                b2 = p1;
                a2 = b2 - lenB + 1;
            } else {
                if (!sample_nab_move(st, rng, 1e-4, a1, b1, a2, b2)) continue;
            }
            bool feas_fast = st.can_swap_nab(a1, b1, a2, b2);
            std::vector<int> p_copy = st.p;
            int out_idx = a1;
            for (int idx = a2; idx <= b2; ++idx) p_copy[out_idx++] = st.p[idx];
            for (int idx = b1 + 1; idx < a2; ++idx) p_copy[out_idx++] = st.p[idx];
            for (int idx = a1; idx <= b1; ++idx) p_copy[out_idx++] = st.p[idx];
            bool feas_full = State::validate_perm_from_scratch(*st.inst, p_copy);
            if (feas_fast != feas_full) ++mismatches;
            if (feas_fast) {
                i64 dCost = st.delta_cost_swap_nab(a1, b1, a2, b2);
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_nab(a1, b1, a2, b2, dG, dE);
                st.apply_swap_nab(a1, b1, a2, b2, dCost, dG, dE);
                ++feas_applied;
            }
        }
    }

    std::cout << "TEST_FEAS n=" << n
              << " moves=" << num_moves
              << " feasible_applied=" << feas_applied
              << " mismatches=" << mismatches << "\n";
    return mismatches;
}
#endif

struct Move {
    int a, b, c;
};

bool repair_cost_descent(State& st, XorShift64& rng, const std::vector<Move>& all_moves,
                         const Deadline& dl, double limit_ms) {
    int n = st.inst->n;
    std::vector<int> order_i(n);
    std::iota(order_i.begin(), order_i.end(), 0);
    std::vector<int> splits;
    if (all_moves.empty() && n >= 2) {
        splits.resize(n - 1);
        std::iota(splits.begin(), splits.end(), 0);
    }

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
                if (st.cost <= st.inst->b_lim) return true;
            }
        }
        if (st.cost <= st.inst->b_lim) return true;

        if (!improved) {
            if (!all_moves.empty()) {
                // Exhaustive best-improvement over all block swaps + 2-agent swaps for N<=60.
                i64 best_dc = 0;
                bool best_is_swp = false;
                int best_a = -1, best_b = -1, best_c = -1;
                for (const Move& mv : all_moves) {
                    if (timed_out()) return false;
                    i64 dCost = st.delta_cost_swap_blocks(mv.a, mv.b, mv.c);
                    if (dCost < best_dc && st.can_swap_blocks(mv.a, mv.b, mv.c)) {
                        best_dc = dCost;
                        best_is_swp = false;
                        best_a = mv.a;
                        best_b = mv.b;
                        best_c = mv.c;
                    }
                }
                for (int i = 0; i < n - 1; ++i) {
                    for (int j = i + 2; j < n; ++j) {
                        if (timed_out()) return false;
                        i64 dCost = st.delta_cost_swap_two(i, j);
                        if (dCost < best_dc && st.can_swap_two(i, j)) {
                            best_dc = dCost;
                            best_is_swp = true;
                            best_a = i;
                            best_b = j;
                        }
                    }
                }
                if (best_a != -1) {
                    i64 dG = 0, dE = 0;
                    if (!best_is_swp) {
                        st.delta_ge_swap_blocks(best_a, best_b, best_c, dG, dE);
                        st.apply_swap_blocks(best_a, best_b, best_c, best_dc, dG, dE);
                    } else {
                        st.delta_ge_swap_two(best_a, best_b, dG, dE);
                        st.apply_swap_two(best_a, best_b, best_dc, dG, dE);
                    }
                    improved = true;
                    if (st.cost <= st.inst->b_lim) return true;
                }
            } else {
                // Bounded split-point block sweep (up to span 64 per side).
                shuffle_vec(splits);
                for (int b : splits) {
                    if (dl.past(limit_ms) || dl.safety_hit()) return false;
                    if (st.slackR[b] <= 0 || st.slackL[b + 1] <= 0) continue;
                    int maxA = std::min(64, b + 1);
                    int maxB = std::min(64, n - 1 - b);
                    int min_r_A = st.slackR[b];
                    i64 best_dc = 0;
                    int best_a = -1, best_c = -1;
                    for (int lenA = 1; lenA <= maxA; ++lenA) {
                        int a = b - lenA + 1;
                        if (st.slackR[a] < min_r_A) min_r_A = st.slackR[a];
                        if (min_r_A == 0) break;
                        int limB = std::min(maxB, min_r_A);
                        int min_l_B = st.slackL[b + 1];
                        for (int lenB = 1; lenB <= limB; ++lenB) {
                            if (timed_out()) return false;
                            int c = b + lenB;
                            if (st.slackL[c] < min_l_B) min_l_B = st.slackL[c];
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
                        if (st.cost <= st.inst->b_lim) return true;
                    }
                }
                if (!improved) {
                    // Quick 2-agent swap sweep to escape block-swap local minima.
                    for (int i = 0; i < n - 1; ++i) {
                        if (dl.past(limit_ms) || dl.safety_hit()) return false;
                        int hi_j = std::min(n, i + 33);
                        i64 best_dc = 0;
                        int best_j = -1;
                        for (int j = i + 2; j < hi_j; ++j) {
                            if (timed_out()) return false;
                            i64 dCost = st.delta_cost_swap_two(i, j);
                            if (dCost < best_dc && st.can_swap_two(i, j)) {
                                best_dc = dCost;
                                best_j = j;
                            }
                        }
                        if (best_j != -1) {
                            i64 dG = 0, dE = 0;
                            st.delta_ge_swap_two(i, best_j, dG, dE);
                            st.apply_swap_two(i, best_j, best_dc, dG, dE);
                            improved = true;
                            if (st.cost <= st.inst->b_lim) return true;
                        }
                    }
                }
            }
        }
        if (!improved) break;
    }
    return true;
}

[[gnu::noinline]] int pol_full_1agent_sweep(State& st, double inv_b, const Deadline& dl) {
    const Instance& inst = *st.inst;
    int n = inst.n;
    if (n < 2) return 0;
    const uint32_t* sr = inst.sr.data();
    int total_acc = 0;
    double cur_obj = eval_true_obj(inst, st.cost, st.g_m, st.e_m, inv_b);

    for (int pass = 0; pass < 3; ++pass) {
        if (dl.search_ms - dl.elapsed_ms() < 25.0 || dl.safety_hit()) break;
        bool pass_imp = false;
        uint64_t checks = 0;
        for (int u = 0; u < n; ++u) {
            if ((u & 15) == 0 && (dl.search_ms - dl.elapsed_ms() < 25.0 || dl.safety_hit())) return total_acc;
            int i = st.pos[u];
            i64 ou = inst.o_val[u];
            i64 pu = inst.pin_val[u];
            const auto& du = inst.desc[u];
            const auto& au = inst.anc[u];

            int best_j = -1;
            bool best_right = true;
            i64 best_dc = 0, best_dG = 0, best_dE = 0;
            double best_obj = cur_obj + 1e-13;

            // Rightward scan
            if (i + 1 < n && st.slackR[i] > 0) {
                int j_max = std::min(n - 1, i + st.slackR[i]);
                int prev_i = (i > 0) ? st.p[i - 1] : -1;
                int next_i = st.p[i + 1];
                i64 base_dG = -static_cast<i64>(sr_s(sr[u * n + next_i]));
                i64 base_dE = -static_cast<i64>(sr_r(sr[u * n + next_i]));
                if (i > 0) {
                    uint32_t o1 = sr[prev_i * n + u], n1 = sr[prev_i * n + next_i];
                    base_dG += static_cast<i64>(sr_s(n1)) - static_cast<i64>(sr_s(o1));
                    base_dE += static_cast<i64>(sr_r(n1)) - static_cast<i64>(sr_r(o1));
                }
                i64 dc = 0;
                for (int j = i + 1; j <= j_max; ++j) {
                    if ((++checks & 1023ULL) == 0 && (dl.search_ms - dl.elapsed_ms() < 25.0 || dl.safety_hit())) return total_acc;
                    int x = st.p[j];
                    if (st.slackL[j] == 0 || ((du[x >> 6] >> (x & 63)) & 1ULL)) break;
                    dc += pu * inst.o_val[x] - ou * inst.pin_val[x];
                    if (st.cost + dc > inst.b_lim) continue;
                    i64 dG = base_dG + static_cast<i64>(sr_s(sr[x * n + u]));
                    i64 dE = base_dE + static_cast<i64>(sr_r(sr[x * n + u]));
                    if (j + 1 < n) {
                        int pn = st.p[j + 1];
                        uint32_t o2 = sr[x * n + pn], n2 = sr[u * n + pn];
                        dG += static_cast<i64>(sr_s(n2)) - static_cast<i64>(sr_s(o2));
                        dE += static_cast<i64>(sr_r(n2)) - static_cast<i64>(sr_r(o2));
                    }
                    double cand = eval_true_obj(inst, st.cost + dc, st.g_m + dG, st.e_m + dE, inv_b);
                    if (cand > best_obj) {
                        best_obj = cand;
                        best_j = j;
                        best_right = true;
                        best_dc = dc;
                        best_dG = dG;
                        best_dE = dE;
                    }
                }
            }

            // Leftward scan
            if (i > 0 && st.slackL[i] > 0) {
                int j_min = std::max(0, i - st.slackL[i]);
                int prev_i = st.p[i - 1];
                int next_i = (i + 1 < n) ? st.p[i + 1] : -1;
                i64 base_dG = -static_cast<i64>(sr_s(sr[prev_i * n + u]));
                i64 base_dE = -static_cast<i64>(sr_r(sr[prev_i * n + u]));
                if (i + 1 < n) {
                    uint32_t o1 = sr[u * n + next_i], n1 = sr[prev_i * n + next_i];
                    base_dG += static_cast<i64>(sr_s(n1)) - static_cast<i64>(sr_s(o1));
                    base_dE += static_cast<i64>(sr_r(n1)) - static_cast<i64>(sr_r(o1));
                }
                i64 dc = 0;
                for (int j = i - 1; j >= j_min; --j) {
                    if ((++checks & 1023ULL) == 0 && (dl.search_ms - dl.elapsed_ms() < 25.0 || dl.safety_hit())) return total_acc;
                    int x = st.p[j];
                    if (st.slackR[j] == 0 || ((au[x >> 6] >> (x & 63)) & 1ULL)) break;
                    dc += ou * inst.pin_val[x] - pu * inst.o_val[x];
                    if (st.cost + dc > inst.b_lim) continue;
                    i64 dG = base_dG + static_cast<i64>(sr_s(sr[u * n + x]));
                    i64 dE = base_dE + static_cast<i64>(sr_r(sr[u * n + x]));
                    if (j > 0) {
                        int pl = st.p[j - 1];
                        uint32_t o2 = sr[pl * n + x], n2 = sr[pl * n + u];
                        dG += static_cast<i64>(sr_s(n2)) - static_cast<i64>(sr_s(o2));
                        dE += static_cast<i64>(sr_r(n2)) - static_cast<i64>(sr_r(o2));
                    }
                    double cand = eval_true_obj(inst, st.cost + dc, st.g_m + dG, st.e_m + dE, inv_b);
                    if (cand > best_obj) {
                        best_obj = cand;
                        best_j = j;
                        best_right = false;
                        best_dc = dc;
                        best_dG = dG;
                        best_dE = dE;
                    }
                }
            }

            if (best_j != -1) {
                if (best_right) {
                    st.apply_swap_blocks(i, i, best_j, best_dc, best_dG, best_dE);
                } else {
                    st.apply_swap_blocks(best_j, i - 1, i, best_dc, best_dG, best_dE);
                }
                cur_obj = best_obj;
                ++total_acc;
                pass_imp = true;
            }
        }
        if (!pass_imp) break;
    }
    return total_acc;
}

[[gnu::noinline]] bool eval_order_ideal_gather(const State& st, int u, int v,
                                               std::vector<int>& buf,
                                               int& out_a, int& out_c,
                                               i64& out_dCost, i64& out_dG, i64& out_dE) {
    const Instance& inst = *st.inst;
    int n = inst.n;
    if (u == v || !inst.adj_ok[u * n + v]) return false;
    int a = st.pos[u];
    int c = st.pos[v];
    if (c <= a + 1) return false;
    int len = c - a + 1;
    buf.resize(len);
    const auto& du = inst.desc[u];
    int l_cnt = 0;
    for (int k = a + 1; k < c; ++k) {
        int x = st.p[k];
        if (!((du[x >> 6] >> (x & 63)) & 1ULL)) {
            if (a + l_cnt < inst.l_bound[x] || a + l_cnt > inst.r_bound[x]) return false;
            buf[l_cnt++] = x;
        }
    }
    if (a + l_cnt < inst.l_bound[u] || a + l_cnt > inst.r_bound[u]) return false;
    if (a + l_cnt + 1 < inst.l_bound[v] || a + l_cnt + 1 > inst.r_bound[v]) return false;
    buf[l_cnt] = u;
    buf[l_cnt + 1] = v;
    int r_pos = l_cnt + 2;
    for (int k = a + 1; k < c; ++k) {
        int x = st.p[k];
        if ((du[x >> 6] >> (x & 63)) & 1ULL) {
            if (a + r_pos < inst.l_bound[x] || a + r_pos > inst.r_bound[x]) return false;
            buf[r_pos++] = x;
        }
    }
    // Check if permutation actually changed
    bool changed = false;
    for (int idx = 0; idx < len; ++idx) {
        if (buf[idx] != st.p[a + idx]) {
            changed = true;
            break;
        }
    }
    if (!changed) return false;

    const uint32_t* sr = inst.sr.data();
    i64 t_old = inst.l0 + st.prefO[a];
    i64 t_new = t_old;
    i64 old_c = 0, new_c = 0;
    i64 old_g = 0, new_g = 0;
    i64 old_e = 0, new_e = 0;
    if (a > 0) {
        int pl = st.p[a - 1];
        uint32_t co = sr[pl * n + u];
        uint32_t cn = sr[pl * n + buf[0]];
        old_g += sr_s(co);
        old_e += sr_r(co);
        new_g += sr_s(cn);
        new_e += sr_r(cn);
    }
    for (int idx = 0; idx < len; ++idx) {
        int xo = st.p[a + idx];
        int xn = buf[idx];
        old_c += inst.pin_val[xo] * t_old + inst.pout_val[xo] * inst.o_val[xo];
        t_old += inst.o_val[xo];
        new_c += inst.pin_val[xn] * t_new + inst.pout_val[xn] * inst.o_val[xn];
        t_new += inst.o_val[xn];
        if (idx + 1 < len) {
            uint32_t co = sr[xo * n + st.p[a + idx + 1]];
            uint32_t cn = sr[xn * n + buf[idx + 1]];
            old_g += sr_s(co);
            old_e += sr_r(co);
            new_g += sr_s(cn);
            new_e += sr_r(cn);
        }
    }
    if (c + 1 < n) {
        int pr = st.p[c + 1];
        uint32_t co = sr[v * n + pr];
        uint32_t cn = sr[buf[len - 1] * n + pr];
        old_g += sr_s(co);
        old_e += sr_r(co);
        new_g += sr_s(cn);
        new_e += sr_r(cn);
    }
    out_a = a;
    out_c = c;
    out_dCost = new_c - old_c;
    out_dG = new_g - old_g;
    out_dE = new_e - old_e;
    return true;
}

[[gnu::noinline]] int pol_order_ideal_gather(State& st, double inv_b, const Deadline& dl) {
    const Instance& inst = *st.inst;
    int n = inst.n;
    if (n < 3) return 0;
    std::vector<int> buf;
    buf.reserve(n);
    int total_acc = 0;
    double cur_obj = eval_true_obj(inst, st.cost, st.g_m, st.e_m, inv_b);

    auto try_pair = [&](int u, int v) -> bool {
        int a = 0, c = 0;
        i64 dc = 0, dG = 0, dE = 0;
        if (!eval_order_ideal_gather(st, u, v, buf, a, c, dc, dG, dE)) return false;
        if (st.cost + dc > inst.b_lim) return false;
        double cand = eval_true_obj(inst, st.cost + dc, st.g_m + dG, st.e_m + dE, inv_b);
        if (cand <= cur_obj + 1e-13) return false;
        int len = c - a + 1;
        for (int idx = 0; idx < len; ++idx) st.p[a + idx] = buf[idx];
        st.cost += dc;
        st.g_m += dG;
        st.e_m += dE;
        st.update_range(a, c);
        cur_obj = cand;
        ++total_acc;
        return true;
    };

    for (int pass = 0; pass < 2; ++pass) {
        if (dl.search_ms - dl.elapsed_ms() < 25.0 || dl.safety_hit()) break;
        bool pass_imp = false;
        for (int u = 0; u < n; ++u) {
            if ((u & 15) == 0 && (dl.search_ms - dl.elapsed_ms() < 25.0 || dl.safety_hit())) return total_acc;
            for (int v : inst.top_succ[u]) {
                if (try_pair(u, v)) pass_imp = true;
            }
            for (int p_node : inst.top_pred[u]) {
                if (try_pair(p_node, u)) pass_imp = true;
            }
        }
        if (!pass_imp) break;
    }
    return total_acc;
}

[[gnu::noinline]] bool run_e3_polish(const Instance& inst, const std::vector<int>& base_p,
                                     double inv_b, const Deadline& dl,
                                     std::vector<int>& out_p, double& out_obj, i64& out_g_m,
                                     int& acc_1a, int& acc_oi) {
    if (dl.search_ms - dl.elapsed_ms() < 25.0 || dl.safety_hit()) return false;
    State tmp(inst, base_p);
    if (tmp.cost > inst.b_lim) return false;
    double orig_obj = eval_true_obj(inst, tmp.cost, tmp.g_m, tmp.e_m, inv_b);
    int a1 = pol_full_1agent_sweep(tmp, inv_b, dl);
    int oi = 0;
    if (dl.search_ms - dl.elapsed_ms() >= 25.0 && !dl.safety_hit()) {
        oi = pol_order_ideal_gather(tmp, inv_b, dl);
    }
    acc_1a += a1;
    acc_oi += oi;
    if (a1 == 0 && oi == 0) return false;
    if (!State::validate_perm_from_scratch(inst, tmp.p)) return false;
    State rebuilt(inst, tmp.p);
    if (rebuilt.cost > inst.b_lim) return false;
    double new_obj = eval_true_obj(inst, rebuilt.cost, rebuilt.g_m, rebuilt.e_m, inv_b);
    if (new_obj <= orig_obj + 1e-13) return false;
    out_p = std::move(rebuilt.p);
    out_obj = new_obj;
    out_g_m = rebuilt.g_m;
    return true;
}

#ifdef TEST_E3
[[gnu::noinline]] int run_e3_tests(State& st, int num_cases) {
    const Instance& inst = *st.inst;
    int n = inst.n;
    if (n < 3) {
        std::cout << "TEST_E3 n=" << n << " cases=0 mismatches=0\n";
        return 0;
    }
    XorShift64 rng(737373);
    int mismatches = 0;
    int ok_1a = 0, ok_oi = 0;
    std::vector<int> buf;
    buf.reserve(n);
    const uint32_t* sr = inst.sr.data();

    auto full_eval = [&](const std::vector<int>& perm, i64& fc, i64& fg, i64& fe) -> bool {
        i64 t = inst.l0;
        fc = 0;
        fg = 0;
        fe = 0;
        for (int k = 0; k < n; ++k) {
            int u = perm[k];
            fc += inst.pin_val[u] * t + inst.pout_val[u] * inst.o_val[u];
            t += inst.o_val[u];
            if (k + 1 < n) {
                uint32_t cell = sr[u * n + perm[k + 1]];
                fg += sr_s(cell);
                fe += sr_r(cell);
            }
        }
        return State::validate_perm_from_scratch(inst, perm);
    };

    for (int step = 0; step < num_cases; ++step) {
        if ((step & 1) == 0) {
            // Fuzz E3(a) full-range 1-agent incremental sweep
            int u = static_cast<int>(rng.next_u32() % n);
            int i = st.pos[u];
            i64 ou = inst.o_val[u], pu = inst.pin_val[u];
            bool go_right = (i + 1 < n) && (i == 0 || (rng.next_u32() & 1U) == 0);
            if (go_right) {
                int j_max = std::min(n - 1, i + st.slackR[i]);
                int prev_i = (i > 0) ? st.p[i - 1] : -1;
                int next_i = st.p[i + 1];
                i64 base_dG = -static_cast<i64>(sr_s(sr[u * n + next_i]));
                i64 base_dE = -static_cast<i64>(sr_r(sr[u * n + next_i]));
                if (i > 0) {
                    uint32_t o1 = sr[prev_i * n + u], n1 = sr[prev_i * n + next_i];
                    base_dG += static_cast<i64>(sr_s(n1)) - static_cast<i64>(sr_s(o1));
                    base_dE += static_cast<i64>(sr_r(n1)) - static_cast<i64>(sr_r(o1));
                }
                i64 dc = 0;
                int target_j = (j_max > i) ? (i + 1 + static_cast<int>(rng.next_u32() % (j_max - i))) : i;
                for (int j = i + 1; j <= target_j; ++j) {
                    int x = st.p[j];
                    if (st.slackL[j] == 0 || ((inst.desc[u][x >> 6] >> (x & 63)) & 1ULL)) break;
                    dc += pu * inst.o_val[x] - ou * inst.pin_val[x];
                    if (j == target_j) {
                        i64 dG = base_dG + static_cast<i64>(sr_s(sr[x * n + u]));
                        i64 dE = base_dE + static_cast<i64>(sr_r(sr[x * n + u]));
                        if (j + 1 < n) {
                            int pn = st.p[j + 1];
                            uint32_t o2 = sr[x * n + pn], n2 = sr[u * n + pn];
                            dG += static_cast<i64>(sr_s(n2)) - static_cast<i64>(sr_s(o2));
                            dE += static_cast<i64>(sr_r(n2)) - static_cast<i64>(sr_r(o2));
                        }
                        std::vector<int> p2 = st.p;
                        std::rotate(p2.begin() + i, p2.begin() + i + 1, p2.begin() + j + 1);
                        i64 fc = 0, fg = 0, fe = 0;
                        bool ok = full_eval(p2, fc, fg, fe);
                        if (!ok || st.cost + dc != fc || st.g_m + dG != fg || st.e_m + dE != fe) {
                            ++mismatches;
                        } else {
                            ++ok_1a;
                            if ((step & 7) == 0) st.apply_swap_blocks(i, i, j, dc, dG, dE);
                        }
                    }
                }
            } else {
                int j_min = std::max(0, i - st.slackL[i]);
                int prev_i = st.p[i - 1];
                int next_i = (i + 1 < n) ? st.p[i + 1] : -1;
                i64 base_dG = -static_cast<i64>(sr_s(sr[prev_i * n + u]));
                i64 base_dE = -static_cast<i64>(sr_r(sr[prev_i * n + u]));
                if (i + 1 < n) {
                    uint32_t o1 = sr[u * n + next_i], n1 = sr[prev_i * n + next_i];
                    base_dG += static_cast<i64>(sr_s(n1)) - static_cast<i64>(sr_s(o1));
                    base_dE += static_cast<i64>(sr_r(n1)) - static_cast<i64>(sr_r(o1));
                }
                i64 dc = 0;
                int target_j = (j_min < i) ? (i - 1 - static_cast<int>(rng.next_u32() % (i - j_min))) : i;
                for (int j = i - 1; j >= target_j; --j) {
                    int x = st.p[j];
                    if (st.slackR[j] == 0 || ((inst.anc[u][x >> 6] >> (x & 63)) & 1ULL)) break;
                    dc += ou * inst.pin_val[x] - pu * inst.o_val[x];
                    if (j == target_j) {
                        i64 dG = base_dG + static_cast<i64>(sr_s(sr[u * n + x]));
                        i64 dE = base_dE + static_cast<i64>(sr_r(sr[u * n + x]));
                        if (j > 0) {
                            int pl = st.p[j - 1];
                            uint32_t o2 = sr[pl * n + x], n2 = sr[pl * n + u];
                            dG += static_cast<i64>(sr_s(n2)) - static_cast<i64>(sr_s(o2));
                            dE += static_cast<i64>(sr_r(n2)) - static_cast<i64>(sr_r(o2));
                        }
                        std::vector<int> p2 = st.p;
                        std::rotate(p2.begin() + j, p2.begin() + i, p2.begin() + i + 1);
                        i64 fc = 0, fg = 0, fe = 0;
                        bool ok = full_eval(p2, fc, fg, fe);
                        if (!ok || st.cost + dc != fc || st.g_m + dG != fg || st.e_m + dE != fe) {
                            ++mismatches;
                        } else {
                            ++ok_1a;
                            if ((step & 7) == 0) st.apply_swap_blocks(j, i - 1, i, dc, dG, dE);
                        }
                    }
                }
            }
        } else {
            // Fuzz E3(b) order-ideal gather
            int u = static_cast<int>(rng.next_u32() % n);
            int v = -1;
            if (!inst.top_succ[u].empty()) {
                v = inst.top_succ[u][rng.next_u32() % inst.top_succ[u].size()];
            } else {
                v = static_cast<int>(rng.next_u32() % n);
            }
            int a = 0, c = 0;
            i64 dc = 0, dG = 0, dE = 0;
            if (eval_order_ideal_gather(st, u, v, buf, a, c, dc, dG, dE)) {
                std::vector<int> p2 = st.p;
                for (int idx = 0; idx <= c - a; ++idx) p2[a + idx] = buf[idx];
                i64 fc = 0, fg = 0, fe = 0;
                bool ok = full_eval(p2, fc, fg, fe);
                if (!ok || st.cost + dc != fc || st.g_m + dG != fg || st.e_m + dE != fe) {
                    ++mismatches;
                } else {
                    ++ok_oi;
                    if ((step & 7) == 1) {
                        for (int idx = 0; idx <= c - a; ++idx) st.p[a + idx] = buf[idx];
                        st.cost += dc;
                        st.g_m += dG;
                        st.e_m += dE;
                        st.update_range(a, c);
                    }
                }
            }
        }
    }
    std::cout << "TEST_E3 n=" << n << " cases=" << num_cases
              << " ok_1a=" << ok_1a << " ok_oi=" << ok_oi
              << " mismatches=" << mismatches << "\n";
    return mismatches;
}
#endif

}  // namespace

int main(int argc, char** argv) {
    Deadline dl;
    FastScanner sc;
    Instance inst;

    if (!sc.next_int(inst.n) || !sc.next_i64(inst.l0) || !sc.next_i64(inst.b_lim)) {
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

    inst.sr.assign(n * n, 0U);
    for (int i = 0; i < n * n; ++i) {
        i64 v = 0;
        sc.next_milli(v);
        inst.sr[i] = static_cast<uint32_t>(v) << 12;
    }
    for (int i = 0; i < n * n; ++i) {
        i64 v = 0;
        sc.next_milli(v);
        inst.sr[i] |= static_cast<uint32_t>(v);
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
        std::cerr << "Error: precedence graph has a cycle\n";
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

    // Precompute adj_ok[u*n + v] pruning impossible adjacent pairs (DAG reverse, transitive intermediate, incompatible windows).
    inst.adj_ok.assign(n * n, 0);
    for (int u = 0; u < n; ++u) {
        for (int v = 0; v < n; ++v) {
            if (u == v) continue;
            if ((inst.anc[u][v >> 6] >> (v & 63)) & 1ULL) continue;
            if (inst.r_bound[u] + 1 < inst.l_bound[v] || inst.l_bound[u] + 1 > inst.r_bound[v]) continue;
            bool has_mid = false;
            for (int w = 0; w < W; ++w) {
                if (inst.desc[u][w] & inst.anc[v][w]) {
                    has_mid = true;
                    break;
                }
            }
            if (!has_mid) inst.adj_ok[u * n + v] = 1;
        }
    }

    double init_est_qg = static_cast<double>(inst.q_sum_m) * 0.001 + 50.0 * std::max(1, n - 1);
    double old_r_weight = 0.002 * init_est_qg;
    std::vector<std::vector<int>> old_succ12(n), old_pred12(n);
    {
        std::vector<std::pair<double, int>> oc;
        oc.reserve(n);
        for (int u = 0; u < n; ++u) {
            oc.clear();
            for (int v = 0; v < n; ++v) {
                if (v == u) continue;
                if ((inst.anc[u][v >> 6] >> (v & 63)) & 1ULL) continue;
                uint32_t cell = inst.sr[u * n + v];
                double val = static_cast<double>(sr_s(cell)) * 0.001 - old_r_weight * (static_cast<double>(sr_r(cell)) * 0.001);
                oc.push_back({val, v});
            }
            int k_old = std::min(12, static_cast<int>(oc.size()));
            if (k_old > 0) {
                std::partial_sort(oc.begin(), oc.begin() + k_old, oc.end(),
                                  [](const auto& a, const auto& b) { return a.first > b.first; });
                old_succ12[u].resize(k_old);
                for (int k = 0; k < k_old; ++k) old_succ12[u][k] = oc[k].second;
            }

            oc.clear();
            for (int v = 0; v < n; ++v) {
                if (v == u) continue;
                if ((inst.desc[u][v >> 6] >> (v & 63)) & 1ULL) continue;
                uint32_t cell = inst.sr[v * n + u];
                double val = static_cast<double>(sr_s(cell)) * 0.001 - old_r_weight * (static_cast<double>(sr_r(cell)) * 0.001);
                oc.push_back({val, v});
            }
            int kp_old = std::min(12, static_cast<int>(oc.size()));
            if (kp_old > 0) {
                std::partial_sort(oc.begin(), oc.begin() + kp_old, oc.end(),
                                  [](const auto& a, const auto& b) { return a.first > b.first; });
                old_pred12[u].resize(kp_old);
                for (int k = 0; k < kp_old; ++k) old_pred12[u][k] = oc[k].second;
            }
        }
    }

    double inv_b = 1.0 / static_cast<double>(inst.b_lim);
    std::vector<int> seen_s_stamp(n, 0), seen_p_stamp(n, 0);
    int stamp_id = 0;

    auto rebuild_cand_lists = [&](double kappa, const State* st_ptr = nullptr, double cost_w = 0.0) {
        inst.top_succ.assign(n, {});
        inst.top_pred.assign(n, {});
        std::vector<std::pair<double, int>> cands;
        std::vector<std::pair<double, int>> dcands;
        cands.reserve(n);
        if (st_ptr) dcands.reserve(n);
        for (int u = 0; u < n; ++u) {
            if (!st_ptr) {
                inst.top_succ[u] = old_succ12[u];
                cands.clear();
                for (int v = 0; v < n; ++v) {
                    if (!inst.adj_ok[u * n + v]) continue;
                    uint32_t cell = inst.sr[u * n + v];
                    double val = kappa * (static_cast<double>(sr_s(cell)) * 0.001) - 0.002 * (static_cast<double>(sr_r(cell)) * 0.001);
                    cands.push_back({val, v});
                }
                int keep = std::min(12, static_cast<int>(cands.size()));
                if (keep > 0) {
                    std::partial_sort(cands.begin(), cands.begin() + keep, cands.end(),
                                      [](const auto& a, const auto& b) { return a.first > b.first; });
                    for (int k = 0; k < keep; ++k) inst.top_succ[u].push_back(cands[k].second);
                }

                inst.top_pred[u] = old_pred12[u];
                cands.clear();
                for (int v = 0; v < n; ++v) {
                    if (!inst.adj_ok[v * n + u]) continue;
                    uint32_t cell = inst.sr[v * n + u];
                    double val = kappa * (static_cast<double>(sr_s(cell)) * 0.001) - 0.002 * (static_cast<double>(sr_r(cell)) * 0.001);
                    cands.push_back({val, v});
                }
                int keep_p = std::min(12, static_cast<int>(cands.size()));
                if (keep_p > 0) {
                    std::partial_sort(cands.begin(), cands.begin() + keep_p, cands.end(),
                                      [](const auto& a, const auto& b) { return a.first > b.first; });
                    for (int k = 0; k < keep_p; ++k) inst.top_pred[u].push_back(cands[k].second);
                }
                continue;
            }

            ++stamp_id;
            int iu = st_ptr->pos[u];
            i64 ou = inst.o_val[u], pu = inst.pin_val[u];

            int k_o = std::min(12, static_cast<int>(old_succ12[u].size()));
            for (int k = 0; k < k_o; ++k) {
                int v = old_succ12[u][k];
                inst.top_succ[u].push_back(v);
                seen_s_stamp[v] = stamp_id;
            }
            cands.clear();
            dcands.clear();
            for (int v = 0; v < n; ++v) {
                if (!inst.adj_ok[u * n + v]) continue;
                uint32_t cell = inst.sr[u * n + v];
                double sr_sc = kappa * (static_cast<double>(sr_s(cell)) * 0.001) - 0.002 * (static_cast<double>(sr_r(cell)) * 0.001);
                if (seen_s_stamp[v] != stamp_id) cands.push_back({sr_sc, v});
                int iv = st_ptr->pos[v];
                if (iv != iu - 1 && iv != iu) {
                    i64 dc = 0;
                    bool ok_w = false;
                    if (iu < iv) {
                        ok_w = (iv - 1 <= inst.r_bound[u]);
                        dc = pu * (st_ptr->prefO[iv] - st_ptr->prefO[iu + 1]) - ou * (st_ptr->prefW[iv] - st_ptr->prefW[iu + 1]);
                    } else {
                        ok_w = (iv >= inst.l_bound[u]);
                        dc = ou * (st_ptr->prefW[iu] - st_ptr->prefW[iv]) - pu * (st_ptr->prefO[iu] - st_ptr->prefO[iv]);
                    }
                    if (ok_w) dcands.push_back({sr_sc - cost_w * (static_cast<double>(dc) * inv_b), v});
                }
            }
            int keep_sr = std::min(6, static_cast<int>(cands.size()));
            if (keep_sr > 0) {
                std::partial_sort(cands.begin(), cands.begin() + keep_sr, cands.end(),
                                  [](const auto& a, const auto& b) { return a.first > b.first; });
                for (int k = 0; k < keep_sr; ++k) {
                    int v = cands[k].second;
                    inst.top_succ[u].push_back(v);
                    seen_s_stamp[v] = stamp_id;
                }
            }
            if (!dcands.empty()) {
                int take_dc = std::min(static_cast<int>(dcands.size()), 12);
                std::partial_sort(dcands.begin(), dcands.begin() + take_dc, dcands.end(),
                                  [](const auto& a, const auto& b) { return a.first > b.first; });
                int added = 0;
                for (int k = 0; k < take_dc && added < 6 && static_cast<int>(inst.top_succ[u].size()) < 24; ++k) {
                    int v = dcands[k].second;
                    if (seen_s_stamp[v] == stamp_id) continue;
                    inst.top_succ[u].push_back(v);
                    seen_s_stamp[v] = stamp_id;
                    ++added;
                }
            }

            int kp_o = std::min(12, static_cast<int>(old_pred12[u].size()));
            for (int k = 0; k < kp_o; ++k) {
                int v = old_pred12[u][k];
                inst.top_pred[u].push_back(v);
                seen_p_stamp[v] = stamp_id;
            }
            cands.clear();
            dcands.clear();
            for (int v = 0; v < n; ++v) {
                if (!inst.adj_ok[v * n + u]) continue;
                uint32_t cell = inst.sr[v * n + u];
                double sr_sc = kappa * (static_cast<double>(sr_s(cell)) * 0.001) - 0.002 * (static_cast<double>(sr_r(cell)) * 0.001);
                if (seen_p_stamp[v] != stamp_id) cands.push_back({sr_sc, v});
                int iv = st_ptr->pos[v];
                if (iv != iu + 1 && iv != iu) {
                    i64 dc = 0;
                    bool ok_w = false;
                    if (iu < iv) {
                        ok_w = (iv <= inst.r_bound[u]);
                        dc = pu * (st_ptr->prefO[iv + 1] - st_ptr->prefO[iu + 1]) - ou * (st_ptr->prefW[iv + 1] - st_ptr->prefW[iu + 1]);
                    } else {
                        ok_w = (iv + 1 >= inst.l_bound[u]);
                        dc = ou * (st_ptr->prefW[iu] - st_ptr->prefW[iv + 1]) - pu * (st_ptr->prefO[iu] - st_ptr->prefO[iv + 1]);
                    }
                    if (ok_w) dcands.push_back({sr_sc - cost_w * (static_cast<double>(dc) * inv_b), v});
                }
            }
            int keep_psr = std::min(6, static_cast<int>(cands.size()));
            if (keep_psr > 0) {
                std::partial_sort(cands.begin(), cands.begin() + keep_psr, cands.end(),
                                  [](const auto& a, const auto& b) { return a.first > b.first; });
                for (int k = 0; k < keep_psr; ++k) {
                    int v = cands[k].second;
                    inst.top_pred[u].push_back(v);
                    seen_p_stamp[v] = stamp_id;
                }
            }
            if (!dcands.empty()) {
                int take_pdc = std::min(static_cast<int>(dcands.size()), 12);
                std::partial_sort(dcands.begin(), dcands.begin() + take_pdc, dcands.end(),
                                  [](const auto& a, const auto& b) { return a.first > b.first; });
                int added = 0;
                for (int k = 0; k < take_pdc && added < 6 && static_cast<int>(inst.top_pred[u].size()) < 24; ++k) {
                    int v = dcands[k].second;
                    if (seen_p_stamp[v] == stamp_id) continue;
                    inst.top_pred[u].push_back(v);
                    seen_p_stamp[v] = stamp_id;
                    ++added;
                }
            }
        }
    };

    rebuild_cand_lists(1.0 / std::max(1.0, init_est_qg));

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
            std::cerr << "Error: no available agent at position " << (k + 1) << "\n";
            return 1;
        }
        used[best] = 1;
        init_p.push_back(best);
        for (int v : inst.adj[best]) --rem_preds[v];
    }

    State st(inst, std::move(init_p));

#ifdef TEST_E3
    int num_cases_e3 = (argc >= 2) ? std::atoi(argv[1]) : 1000000;
    return run_e3_tests(st, num_cases_e3) > 0 ? 1 : 0;
#elif defined(TEST_DELTAS)
    int num_moves_d = (argc >= 2) ? std::atoi(argv[1]) : 1000000;
    return run_delta_tests(st, num_moves_d) > 0 ? 1 : 0;
#elif defined(TEST_FEAS)
    int num_moves_f = (argc >= 2) ? std::atoi(argv[1]) : 1000000;
    return run_feas_tests(st, num_moves_f) > 0 ? 1 : 0;
#else
    (void)argc;
    (void)argv;
#endif

    uint64_t sa_seed = SA_SEED;
    if (argc >= 3 && argv[1][0] == '-' && argv[1][1] == '-' && argv[1][2] == 's') {
        sa_seed = std::strtoull(argv[2], nullptr, 10);
    }
    XorShift64 rng(sa_seed);
    double first_ok_ms = (st.cost <= inst.b_lim) ? dl.elapsed_ms() : -1.0;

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
                uint32_t cell = inst.sr[u * n + v];
                out_g_m += sr_s(cell);
                out_e_m += sr_r(cell);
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

    bool repair_needed = (st.cost > inst.b_lim);
    bool repaired = false;
    if (repair_needed && n >= 2 && !dl.safety_hit()) {
        std::vector<Move> all_moves;
        if (n <= 60) {
            for (int a = 0; a < n - 1; ++a) {
                for (int b = a; b < n - 1; ++b) {
                    for (int c = b + 1; c < n; ++c) all_moves.push_back({a, b, c});
                }
            }
        }
        State best_rep = st;
        State init_rep = st;
        repair_cost_descent(st, rng, all_moves, dl, Deadline::REPAIR_SOFT_MS);
        if (st.cost < best_rep.cost) best_rep = st;

        auto run_restarts = [&](double limit_ms) {
            int r_iter = 0;
            while (best_rep.cost > inst.b_lim && !dl.past(limit_ms) && !dl.safety_hit()) {
                ++r_iter;
                st = ((r_iter & 3) == 0) ? init_rep : best_rep;
                if ((r_iter & 3) == 0) {
                    int pert_moves = std::max(4, std::min(24, n));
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
                } else {
                    // Short Cost-SA burst to cross local Cost barriers without getting trapped in best_rep's basin.
                    i64 gap = std::max<i64>(1, best_rep.cost - inst.b_lim);
                    double t_hi = std::max(1.0, static_cast<double>(gap) * 0.6 + static_cast<double>(best_rep.cost) / std::max(2, n * 4));
                    int sa_steps = (n <= 60) ? 1200 : 2500;
                    for (int s = 0; s < sa_steps; ++s) {
                        if ((s & 127) == 0 && (dl.past(limit_ms) || dl.safety_hit())) break;
                        double frac = static_cast<double>(s) / static_cast<double>(sa_steps);
                        double t_c = t_hi * (1.0 - frac);
                        if ((rng.next_u32() & 3U) != 0) {
                            int a = 0, b = 0, c = 0;
                            sample_block_move(n, rng, a, b, c);
                            if (!st.can_swap_blocks(a, b, c)) continue;
                            i64 dCost = st.delta_cost_swap_blocks(a, b, c);
                            bool acc = (dCost <= 0);
                            if (!acc && t_c > 1e-9) {
                                double u01 = (static_cast<double>(rng.next_u32()) + 0.5) / 4294967296.0;
                                acc = (static_cast<double>(dCost) <= -t_c * std::log(u01));
                            }
                            if (acc) {
                                i64 dG = 0, dE = 0;
                                st.delta_ge_swap_blocks(a, b, c, dG, dE);
                                st.apply_swap_blocks(a, b, c, dCost, dG, dE);
                                if (st.cost < best_rep.cost) {
                                    best_rep = st;
                                    if (best_rep.cost <= inst.b_lim) break;
                                }
                            }
                        } else {
                            int i = 0, j = 0;
                            sample_swap_two_move(n, rng, i, j);
                            if (!st.can_swap_two(i, j)) continue;
                            i64 dCost = st.delta_cost_swap_two(i, j);
                            bool acc = (dCost <= 0);
                            if (!acc && t_c > 1e-9) {
                                double u01 = (static_cast<double>(rng.next_u32()) + 0.5) / 4294967296.0;
                                acc = (static_cast<double>(dCost) <= -t_c * std::log(u01));
                            }
                            if (acc) {
                                i64 dG = 0, dE = 0;
                                st.delta_ge_swap_two(i, j, dG, dE);
                                st.apply_swap_two(i, j, dCost, dG, dE);
                                if (st.cost < best_rep.cost) {
                                    best_rep = st;
                                    if (best_rep.cost <= inst.b_lim) break;
                                }
                            }
                        }
                    }
                    if (best_rep.cost <= inst.b_lim) break;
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
        repaired = (st.cost <= inst.b_lim);
        if (repaired) {
            if (first_ok_ms < 0.0) first_ok_ms = dl.elapsed_ms();
            i64 cr = 0, gr = 0, er = 0;
            if (full_verify(st.p, cr, gr, er)) {
                best_valid_p = st.p;
                has_best_valid = true;
            }
        }
    }

    std::vector<int> edf_fallback_p = has_best_valid ? best_valid_p : st.p;
    double init_obj = eval_true_obj(inst, st.cost, st.g_m, st.e_m, inv_b);

    // Precompute -log(u) and sqrt(-log(u)) tables of 65536 entries for fast SA acceptance.
    std::vector<double> neg_log_table(65536);
    std::vector<double> sqrt_neg_log_table(65536);
    for (int i = 0; i < 65536; ++i) {
        double v = -std::log((static_cast<double>(i) + 0.5) / 65536.0);
        neg_log_table[i] = v;
        sqrt_neg_log_table[i] = std::sqrt(v);
    }
    const double* active_table = neg_log_table.data();

    // Track best_feasible separately (Cost <= B and true objective best).
    std::vector<int> best_feas_p;
    double best_feas_obj = -1e30;
    i64 best_feas_g_m = st.g_m;
    bool has_best_feas = false;
    if (st.cost <= inst.b_lim) {
        has_best_feas = true;
        best_feas_p = st.p;
        best_feas_obj = init_obj;
        best_feas_g_m = st.g_m;
    }
    bool tight_budget_mode = (repair_needed || static_cast<double>(st.cost) >= 0.97 * static_cast<double>(inst.b_lim));
    double cur_kappa = 1.0 / std::max(1.0, init_est_qg);
    if (st.g_m > 0) {
        cur_kappa = 1.0 / std::max(1.0, static_cast<double>(inst.q_sum_m + st.g_m) * 0.001);
        if (tight_budget_mode) {
            rebuild_cand_lists(cur_kappa, &st, 2.0);
        } else {
            rebuild_cand_lists(cur_kappa);
        }
    }

    // Move mix thresholds out of 100: 55% blk, 5% swp2, 25% cand, 10% chain, 5% nab.
    constexpr int PCT_BLK = 55;
    constexpr int PCT_SWP = 5;
    constexpr int PCT_CAND = 25;
    constexpr int PCT_CHAIN = 10;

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
            } else if (roll < PCT_BLK + PCT_SWP + PCT_CAND) {
                int a = 0, b = 0, c = 0;
                if (!sample_cand_move(st, rng, a, b, c)) continue;
                if (!st.can_swap_blocks(a, b, c)) continue;
                i64 dCost = st.delta_cost_swap_blocks(a, b, c);
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_blocks(a, b, c, dG, dE);
                double dphi = eval_phi(inst, st.cost + dCost, st.g_m + dG, st.e_m + dE, inv_b, SA_RHO_START) - base_phi;
                if (dphi < -1e-12) worsening.push_back(dphi);
            } else if (roll < PCT_BLK + PCT_SWP + PCT_CAND + PCT_CHAIN) {
                int a = 0, b = 0, c = 0;
                if (!sample_chain_move(st, rng, cur_kappa, a, b, c)) continue;
                if (!st.can_swap_blocks(a, b, c)) continue;
                i64 dCost = st.delta_cost_swap_blocks(a, b, c);
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_blocks(a, b, c, dG, dE);
                double dphi = eval_phi(inst, st.cost + dCost, st.g_m + dG, st.e_m + dE, inv_b, SA_RHO_START) - base_phi;
                if (dphi < -1e-12) worsening.push_back(dphi);
            } else {
                int a1 = 0, b1 = 0, a2 = 0, b2 = 0;
                if (!sample_nab_move(st, rng, cur_kappa, a1, b1, a2, b2)) continue;
                if (!st.can_swap_nab(a1, b1, a2, b2)) continue;
                i64 dCost = st.delta_cost_swap_nab(a1, b1, a2, b2);
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_nab(a1, b1, a2, b2, dG, dE);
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

    double polish_ms = (dl.search_ms >= 2000.0) ? 10.0 : (0.006 * dl.search_ms);
    double sa_deadline_ms = std::max(dl.elapsed_ms(), dl.search_ms - polish_ms);
    double sa_start_ms = dl.elapsed_ms();
    double sa_span_ms = std::max(1.0, sa_deadline_ms - sa_start_ms);

    double cur_rho = SA_RHO_START;
    double cur_temp = t0;
    double neg_temp = -cur_temp;
    i64 cur_qg_m = inst.q_sum_m + st.g_m;
    double inv_cur_qg = (cur_qg_m > 0) ? (1.0 / static_cast<double>(cur_qg_m)) : 0.0;
    double cur_log_qg = (cur_qg_m > 0) ? std::log(static_cast<double>(cur_qg_m) * 0.001) : -1e18;
    double cur_true_obj = cur_log_qg - static_cast<double>(st.cost) * inv_b - 0.000002 * static_cast<double>(st.e_m);
    double log_rho_ratio = std::log(SA_RHO_END / SA_RHO_START);
    double log_t_ratio = std::log(SA_T1_RATIO);

    uint64_t sa_iters = 0;
    uint64_t last_best_iter = 0;
    int ils_kicks = 0;
    int e3_calls = 0, e3_1a_acc = 0, e3_oi_acc = 0;
    uint64_t mv_prop[5] = {0, 0, 0, 0, 0};
    uint64_t mv_met[5] = {0, 0, 0, 0, 0};
    uint64_t mv_acc[5] = {0, 0, 0, 0, 0};
    uint64_t mv_newbest[5] = {0, 0, 0, 0, 0};
    uint64_t q_prop[4] = {0, 0, 0, 0};
    uint64_t q_acc[4] = {0, 0, 0, 0};
    int cur_q = 0;
    bool refreshed_25 = false;
    bool refreshed_50 = false;

    auto on_accept = [&](int mv_idx, i64 dG, double d_log_qg, double d_true) {
        cur_qg_m += dG;
        if (dG != 0) inv_cur_qg = (cur_qg_m > 0) ? (1.0 / static_cast<double>(cur_qg_m)) : 0.0;
        cur_log_qg += d_log_qg;
        cur_true_obj += d_true;
        if (st.cost <= inst.b_lim) {
            if (first_ok_ms < 0.0) first_ok_ms = dl.elapsed_ms();
            if (!has_best_feas || cur_true_obj > best_feas_obj - 1e-7) {
                double exact_log = (cur_qg_m > 0) ? std::log(static_cast<double>(cur_qg_m) * 0.001) : -1e18;
                double exact_obj = exact_log - static_cast<double>(st.cost) * inv_b - 0.000002 * static_cast<double>(st.e_m);
                cur_log_qg = exact_log;
                cur_true_obj = exact_obj;
                if (!has_best_feas || exact_obj > best_feas_obj) {
                    has_best_feas = true;
                    best_feas_p = st.p;
                    best_feas_obj = exact_obj;
                    best_feas_g_m = st.g_m;
                    last_best_iter = sa_iters;
                    ++mv_newbest[mv_idx];
                }
            }
        }
    };

    double lambda_base = 0.0;
    double cur_lambda = 0.0;
    uint64_t al_tot = 0, al_feas = 0;

    auto run_sa_loop = [&](auto tight_tag) {
        constexpr bool TIGHT_AL = decltype(tight_tag)::value;
        while (true) {
            if ((sa_iters & 255ULL) == 0) {
                double now_ms = dl.elapsed_ms();
                if (now_ms >= sa_deadline_ms || now_ms > dl.safety_ms) break;
                double t_norm = (now_ms - sa_start_ms) / sa_span_ms;
                if (t_norm < 0.0) t_norm = 0.0;
                if (t_norm > 1.0) t_norm = 1.0;
                if constexpr (!TIGHT_AL) {
                    if (static_cast<double>(st.cost) >= 0.98 * static_cast<double>(inst.b_lim)) {
                        tight_budget_mode = true;
                        break;
                    }
                    if (!refreshed_25 && t_norm >= 0.25) {
                        refreshed_25 = true;
                        i64 gref = has_best_feas ? best_feas_g_m : st.g_m;
                        cur_kappa = 1.0 / std::max(1.0, static_cast<double>(inst.q_sum_m + gref) * 0.001);
                        rebuild_cand_lists(cur_kappa);
                    }
                    if (!refreshed_50 && t_norm >= 0.50) {
                        refreshed_50 = true;
                        i64 gref = has_best_feas ? best_feas_g_m : st.g_m;
                        cur_kappa = 1.0 / std::max(1.0, static_cast<double>(inst.q_sum_m + gref) * 0.001);
                        rebuild_cand_lists(cur_kappa);
                    }
                } else {
                    if (!refreshed_25 && t_norm >= 0.25) {
                        refreshed_25 = true;
                        i64 gref = has_best_feas ? best_feas_g_m : st.g_m;
                        cur_kappa = 1.0 / std::max(1.0, static_cast<double>(inst.q_sum_m + gref) * 0.001);
                        rebuild_cand_lists(cur_kappa, &st, 1.0 + cur_lambda + std::min(15.0, cur_rho * 0.25));
                    }
                    if (!refreshed_50 && t_norm >= 0.50) {
                        refreshed_50 = true;
                        i64 gref = has_best_feas ? best_feas_g_m : st.g_m;
                        cur_kappa = 1.0 / std::max(1.0, static_cast<double>(inst.q_sum_m + gref) * 0.001);
                        rebuild_cand_lists(cur_kappa, &st, 1.0 + cur_lambda + std::min(15.0, cur_rho * 0.25));
                    }
                    if (al_tot >= 16384ULL) {
                        double frac_feas = static_cast<double>(al_feas) / static_cast<double>(al_tot);
                        if (t_norm < 0.85) {
                            if (frac_feas < 0.40) {
                                lambda_base = std::min(40.0, std::max(lambda_base * 1.15, lambda_base + 0.25));
                            } else if (frac_feas > 0.70) {
                                lambda_base *= 0.85;
                                if (lambda_base < 1e-4) lambda_base = 0.0;
                            }
                        }
                        al_tot = 0;
                        al_feas = 0;
                    }
                    cur_lambda = (t_norm < 0.85) ? lambda_base : (lambda_base * std::max(0.0, (1.0 - t_norm) / 0.15));
                }
                if (n >= 24 && ils_kicks < 4 && t_norm >= 0.48 && t_norm <= 0.88 &&
                    has_best_feas && (sa_iters - last_best_iter >= 3500000ULL)) {
                    ++ils_kicks;
                    last_best_iter = sa_iters;
                    State tmp_st(inst, best_feas_p);
                    double cm = TIGHT_AL ? (1.0 + cur_lambda) : 1.0;
                    uint64_t dummy_cyc = 0;
                    for (int k = 0; k < 10; ++k) {
                        try_antichain_lapjv(tmp_st, rng, cur_kappa, inv_b, cm, 0.0, 0.0, (k & 1) == 0, true, dummy_cyc);
                    }
                    double kicked_obj = eval_true_obj(inst, tmp_st.cost, tmp_st.g_m, tmp_st.e_m, inv_b);
                    if (dl.search_ms - dl.elapsed_ms() >= 25.0) {
                        ++e3_calls;
                        std::vector<int> e3_p;
                        double e3_obj = kicked_obj;
                        i64 e3_g = tmp_st.g_m;
                        if (run_e3_polish(inst, tmp_st.p, inv_b, dl, e3_p, e3_obj, e3_g, e3_1a_acc, e3_oi_acc) &&
                            e3_obj > kicked_obj) {
                            tmp_st = State(inst, std::move(e3_p));
                            kicked_obj = e3_obj;
                        }
                    }
                    if (tmp_st.cost <= inst.b_lim && kicked_obj > best_feas_obj) {
                        best_feas_p = tmp_st.p;
                        best_feas_obj = kicked_obj;
                        best_feas_g_m = tmp_st.g_m;
                        st = std::move(tmp_st);
                    }
                }
                if (t_norm < 0.35) {
                    cur_temp = t0 * std::pow(0.18, t_norm * (1.0 / 0.35));
                    active_table = neg_log_table.data();
                    neg_temp = -cur_temp;
                } else if (t_norm < 0.90) {
                    cur_temp = (0.18 * t0) * std::pow(0.25, (t_norm - 0.35) * (1.0 / 0.55));
                    active_table = sqrt_neg_log_table.data();
                    neg_temp = -2.5 * cur_temp;
                } else {
                    cur_temp = (0.045 * t0) * std::pow(1.0 / 9.0, (t_norm - 0.90) * (1.0 / 0.10));
                    active_table = sqrt_neg_log_table.data();
                    neg_temp = -2.5 * cur_temp;
                }
                (void)log_t_ratio;
                cur_rho = SA_RHO_START * std::exp(log_rho_ratio * t_norm);
                cur_qg_m = inst.q_sum_m + st.g_m;
                inv_cur_qg = (cur_qg_m > 0) ? (1.0 / static_cast<double>(cur_qg_m)) : 0.0;
                cur_log_qg = (cur_qg_m > 0) ? std::log(static_cast<double>(cur_qg_m) * 0.001) : -1e18;
                cur_true_obj = cur_log_qg - static_cast<double>(st.cost) * inv_b - 0.000002 * static_cast<double>(st.e_m);
                cur_q = std::min(3, static_cast<int>(t_norm * 4.0));
            }
            ++sa_iters;
            ++q_prop[cur_q];
            if constexpr (TIGHT_AL) {
                ++al_tot;
                if (st.cost <= inst.b_lim) ++al_feas;
            }

            int roll = static_cast<int>(rng.next_u32() % 100);
            if (roll < PCT_BLK || (roll >= PCT_BLK + PCT_SWP && roll < PCT_BLK + PCT_SWP + PCT_CAND + PCT_CHAIN)) {
                int mv_idx = 0;
                int a = 0, b = 0, c = 0;
                if (roll < PCT_BLK) {
                    mv_idx = 0;
                    ++mv_prop[0];
                    sample_block_move(n, rng, a, b, c);
                } else if (roll < PCT_BLK + PCT_SWP + PCT_CAND) {
                    mv_idx = 2;
                    ++mv_prop[2];
                    if (!sample_cand_move(st, rng, a, b, c)) continue;
                } else {
                    mv_idx = 3;
                    ++mv_prop[3];
                    if (!sample_chain_move(st, rng, cur_kappa, a, b, c)) continue;
                }
                int lenA = b - a + 1;
                int lenB = c - b;
                if (st.slackR[a] < lenB || st.slackR[b] < lenB || st.slackL[b + 1] < lenA || st.slackL[c] < lenA) continue;
                double thresh = neg_temp * active_table[rng.next_u32() >> 16];
                i64 dCost = st.delta_cost_swap_blocks(a, b, c);
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_blocks(a, b, c, dG, dE);
                double d_log_qg = 0.0, d_true = 0.0, dphi = 0.0;
                eval_sa_delta(inst, st.cost, cur_qg_m, inv_cur_qg, cur_log_qg, dCost, dG, dE, inv_b, cur_rho, d_log_qg, d_true, dphi);
                if constexpr (TIGHT_AL) {
                    dphi -= cur_lambda * (static_cast<double>(dCost) * inv_b);
                }
                if (dphi < thresh) continue;
                ++mv_met[mv_idx];
                if (!st.can_swap_blocks(a, b, c)) continue;
                st.apply_swap_blocks(a, b, c, dCost, dG, dE);
                ++mv_acc[mv_idx];
                ++q_acc[cur_q];
                on_accept(mv_idx, dG, d_log_qg, d_true);
            } else if (roll < PCT_BLK + PCT_SWP) {
                ++mv_prop[1];
                int i = 0, j = 0;
                sample_swap_two_move(n, rng, i, j);
                if (j > inst.r_bound[st.p[i]] || i < inst.l_bound[st.p[j]]) continue;
                double thresh = neg_temp * active_table[rng.next_u32() >> 16];
                i64 dCost = st.delta_cost_swap_two(i, j);
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_two(i, j, dG, dE);
                double d_log_qg = 0.0, d_true = 0.0, dphi = 0.0;
                eval_sa_delta(inst, st.cost, cur_qg_m, inv_cur_qg, cur_log_qg, dCost, dG, dE, inv_b, cur_rho, d_log_qg, d_true, dphi);
                if constexpr (TIGHT_AL) {
                    dphi -= cur_lambda * (static_cast<double>(dCost) * inv_b);
                }
                if (dphi < thresh) continue;
                ++mv_met[1];
                if (!st.can_swap_two(i, j)) continue;
                st.apply_swap_two(i, j, dCost, dG, dE);
                ++mv_acc[1];
                ++q_acc[cur_q];
                on_accept(1, dG, d_log_qg, d_true);
            } else {
                ++mv_prop[4];
                int a1 = 0, b1 = 0, a2 = 0, b2 = 0;
                if (!sample_nab_move(st, rng, cur_kappa, a1, b1, a2, b2)) continue;
                int shiftA = b2 - b1;
                int shiftB = a2 - a1;
                if (st.slackR[a1] < shiftA || st.slackR[b1] < shiftA || st.slackL[a2] < shiftB || st.slackL[b2] < shiftB) continue;
                double thresh = neg_temp * active_table[rng.next_u32() >> 16];
                i64 dCost = st.delta_cost_swap_nab(a1, b1, a2, b2);
                i64 dG = 0, dE = 0;
                st.delta_ge_swap_nab(a1, b1, a2, b2, dG, dE);
                double d_log_qg = 0.0, d_true = 0.0, dphi = 0.0;
                eval_sa_delta(inst, st.cost, cur_qg_m, inv_cur_qg, cur_log_qg, dCost, dG, dE, inv_b, cur_rho, d_log_qg, d_true, dphi);
                if constexpr (TIGHT_AL) {
                    dphi -= cur_lambda * (static_cast<double>(dCost) * inv_b);
                }
                if (dphi < thresh) continue;
                ++mv_met[4];
                if (!st.can_swap_nab(a1, b1, a2, b2)) continue;
                st.apply_swap_nab(a1, b1, a2, b2, dCost, dG, dE);
                ++mv_acc[4];
                ++q_acc[cur_q];
                on_accept(4, dG, d_log_qg, d_true);
            }
        }
    };

    if (n >= 2 && !dl.past(sa_deadline_ms) && !dl.safety_hit()) {
        if (!tight_budget_mode) {
            run_sa_loop(std::false_type{});
        }
        if (tight_budget_mode && !dl.past(sa_deadline_ms) && !dl.safety_hit()) {
            rebuild_cand_lists(cur_kappa, &st, 2.0);
            run_sa_loop(std::true_type{});
        }
    }

    // Deterministic multi-tier SOP-3-exchange polish from best_feasible.
    if (has_best_feas) {
        st = State(inst, best_feas_p);
    }
    std::vector<int> hc_fallback_p = has_best_feas ? best_feas_p : edf_fallback_p;
    double polish_obj = eval_true_obj(inst, st.cost, st.g_m, st.e_m, inv_b);
    uint64_t hc_iters = 0, hc_acc = 0;
    if (st.cost <= inst.b_lim && n >= 2 && !dl.past(dl.search_ms) && !dl.safety_hit()) {
        const uint32_t* sr = inst.sr.data();
        int W = inst.words;
        i64 cur_qg_m_pol = inst.q_sum_m + st.g_m;
        double pol_kappa = (cur_qg_m_pol > 0) ? (1.0 / (static_cast<double>(cur_qg_m_pol) * 0.001)) : 0.0;

        std::vector<uint8_t> is_cand_cut(n * n, 0);
        for (int u = 0; u < n; ++u) {
            for (int v : inst.top_succ[u]) is_cand_cut[u * n + v] = 1;
            for (int v : inst.top_pred[u]) is_cand_cut[v * n + u] = 1;
        }

        auto try_accept_sop3 = [&](int a, int b, int c, i64 dCost, i64 dG, i64 dE) -> bool {
            if (st.cost + dCost > inst.b_lim) return false;
            if (cur_qg_m_pol > 0) {
                double est_d = static_cast<double>(dG) * (pol_kappa * 0.001)
                             - 0.000002 * static_cast<double>(dE)
                             - static_cast<double>(dCost) * inv_b;
                if (est_d <= 1e-14) return false;
            }
            double cand = eval_true_obj(inst, st.cost + dCost, st.g_m + dG, st.e_m + dE, inv_b);
            if (cand > polish_obj + 1e-13) {
                st.apply_swap_blocks(a, b, c, dCost, dG, dE);
                polish_obj = cand;
                cur_qg_m_pol = inst.q_sum_m + st.g_m;
                pol_kappa = (cur_qg_m_pol > 0) ? (1.0 / (static_cast<double>(cur_qg_m_pol) * 0.001)) : 0.0;
                ++hc_acc;
                return true;
            }
            return false;
        };

        auto sweep_sop3_fwd = [&](int max_lenL, bool cand_only, std::vector<uint8_t>* dl_arr) -> bool {
            bool any_imp = false;
            uint64_t checks = 0;
            std::array<uint64_t, 8> L_succ{};
            for (int a = 0; a < n - 1; ++a) {
                if (dl_arr && (*dl_arr)[a]) continue;
                if (dl.past(dl.search_ms) || dl.safety_hit()) break;
                bool imp_a = false;
                L_succ.fill(0ULL);
                int slackR_L = n;
                int b_lim_idx = std::min(n - 2, a + max_lenL - 1);
                int pm = (a > 0) ? st.p[a - 1] : -1;
                int pa = st.p[a];
                for (int b = a; b <= b_lim_idx; ++b) {
                    int pb = st.p[b];
                    for (int w = 0; w < W; ++w) L_succ[w] |= inst.desc[pb][w];
                    if (st.slackR[b] < slackR_L) slackR_L = st.slackR[b];
                    if (slackR_L < 1) break;

                    int pb1 = st.p[b + 1];
                    if (cand_only && a > 0 && !is_cand_cut[pm * n + pb1]) continue;

                    int lenL = b - a + 1;
                    int c_max = std::min(n - 1, b + slackR_L);
                    i64 oA = st.prefO[b + 1] - st.prefO[a];
                    i64 wA = st.prefW[b + 1] - st.prefW[a];
                    i64 base_dG = 0, base_dE = 0;
                    if (a > 0) {
                        uint32_t old1 = sr[pm * n + pa];
                        uint32_t new1 = sr[pm * n + pb1];
                        base_dG += sr_s(new1) - sr_s(old1);
                        base_dE += sr_r(new1) - sr_r(old1);
                    }
                    {
                        uint32_t old2 = sr[pb * n + pb1];
                        base_dG -= sr_s(old2);
                        base_dE -= sr_r(old2);
                    }

                    i64 oB = 0, wB = 0;
                    for (int c = b + 1; c <= c_max; ++c) {
                        if ((++checks & 255ULL) == 0 && (dl.past(dl.search_ms) || dl.safety_hit())) return any_imp;
                        ++hc_iters;
                        int x = st.p[c];
                        if (st.slackL[c] < lenL || ((L_succ[x >> 6] >> (x & 63)) & 1ULL)) break;
                        oB += inst.o_val[x];
                        wB += inst.pin_val[x];
                        i64 dCost = oB * wA - oA * wB;
                        if (st.cost + dCost > inst.b_lim) continue;

                        i64 dG = base_dG + sr_s(sr[x * n + pa]);
                        i64 dE = base_dE + sr_r(sr[x * n + pa]);
                        if (c + 1 < n) {
                            int pn = st.p[c + 1];
                            uint32_t old3 = sr[x * n + pn];
                            uint32_t new3 = sr[pb * n + pn];
                            dG += sr_s(new3) - sr_s(old3);
                            dE += sr_r(new3) - sr_r(old3);
                        }
                        if (try_accept_sop3(a, b, c, dCost, dG, dE)) {
                            imp_a = true;
                            any_imp = true;
                            if (dl_arr) {
                                int lo_d = std::max(0, a - 16);
                                int hi_d = std::min(n - 2, c + 16);
                                for (int d = lo_d; d <= hi_d; ++d) (*dl_arr)[d] = 0;
                            }
                            break;
                        }
                    }
                    if (imp_a) break;
                }
                if (imp_a) {
                    --a;
                } else if (dl_arr) {
                    (*dl_arr)[a] = 1;
                }
            }
            return any_imp;
        };

        auto sweep_sop3_bwd_short = [&](int max_lenR) -> bool {
            bool any_imp = false;
            uint64_t checks = 0;
            std::array<uint64_t, 8> R_anc{};
            for (int b = 0; b < n - 1; ++b) {
                if (dl.past(dl.search_ms) || dl.safety_hit()) break;
                bool imp_b = false;
                R_anc.fill(0ULL);
                int slackL_R = n;
                int c_lim = std::min(n - 1, b + max_lenR);
                int pb = st.p[b];
                int pb1 = st.p[b + 1];
                for (int c = b + 1; c <= c_lim; ++c) {
                    int pc = st.p[c];
                    for (int w = 0; w < W; ++w) R_anc[w] |= inst.anc[pc][w];
                    if (st.slackL[c] < slackL_R) slackL_R = st.slackL[c];
                    if (slackL_R < 1) break;

                    int lenR = c - b;
                    int a_min = std::max(0, b + 1 - slackL_R);
                    i64 oB = st.prefO[c + 1] - st.prefO[b + 1];
                    i64 wB = st.prefW[c + 1] - st.prefW[b + 1];
                    i64 base_dG = 0, base_dE = 0;
                    {
                        uint32_t old2 = sr[pb * n + pb1];
                        base_dG -= sr_s(old2);
                        base_dE -= sr_r(old2);
                    }
                    if (c + 1 < n) {
                        int pn = st.p[c + 1];
                        uint32_t old3 = sr[pc * n + pn];
                        uint32_t new3 = sr[pb * n + pn];
                        base_dG += sr_s(new3) - sr_s(old3);
                        base_dE += sr_r(new3) - sr_r(old3);
                    }

                    i64 oA = 0, wA = 0;
                    for (int a = b; a >= a_min; --a) {
                        if ((++checks & 255ULL) == 0 && (dl.past(dl.search_ms) || dl.safety_hit())) return any_imp;
                        ++hc_iters;
                        int y = st.p[a];
                        if (st.slackR[a] < lenR || ((R_anc[y >> 6] >> (y & 63)) & 1ULL)) break;
                        oA += inst.o_val[y];
                        wA += inst.pin_val[y];
                        i64 dCost = oB * wA - oA * wB;
                        if (st.cost + dCost > inst.b_lim) continue;

                        i64 dG = base_dG + sr_s(sr[pc * n + y]);
                        i64 dE = base_dE + sr_r(sr[pc * n + y]);
                        if (a > 0) {
                            int pm = st.p[a - 1];
                            uint32_t old1 = sr[pm * n + y];
                            uint32_t new1 = sr[pm * n + pb1];
                            dG += sr_s(new1) - sr_s(old1);
                            dE += sr_r(new1) - sr_r(old1);
                        }
                        if (try_accept_sop3(a, b, c, dCost, dG, dE)) {
                            imp_b = true;
                            any_imp = true;
                            break;
                        }
                    }
                    if (imp_b) break;
                }
                if (imp_b) --b;
            }
            return any_imp;
        };

        // Tier 1 & 2: fast exhaustive short-block Or-opt-(1..6) in both directions + cand-cut macro SOP-3.
        for (int round = 0; round < 6; ++round) {
            if (dl.past(dl.search_ms) || dl.safety_hit()) break;
            bool imp = sweep_sop3_fwd(6, false, nullptr);
            if (!dl.past(dl.search_ms) && !dl.safety_hit()) {
                imp |= sweep_sop3_bwd_short(6);
            }
            if (!dl.past(dl.search_ms) && !dl.safety_hit()) {
                imp |= sweep_sop3_fwd(n - 1, true, nullptr);
            }
            if (!imp) break;
        }
        // Antichain K=24 LAPJV polish alternating with SOP-3 when improvements occur.
        for (int draw = 0; draw < 40; ++draw) {
            if (dl.past(dl.search_ms) || dl.safety_hit()) break;
            uint64_t lap_cyc = 0;
            double cm = (static_cast<double>(st.cost) >= 0.90 * static_cast<double>(inst.b_lim)) ? 2.0 : 1.0;
            if (try_antichain_lapjv(st, rng, pol_kappa, inv_b, cm, 0.0, 0.0, (draw & 1) == 0, true, lap_cyc)) {
                hc_acc += lap_cyc;
                polish_obj = eval_true_obj(inst, st.cost, st.g_m, st.e_m, inv_b);
                cur_qg_m_pol = inst.q_sum_m + st.g_m;
                pol_kappa = (cur_qg_m_pol > 0) ? (1.0 / (static_cast<double>(cur_qg_m_pol) * 0.001)) : 0.0;
                if (!dl.past(dl.search_ms) && !dl.safety_hit()) {
                    sweep_sop3_fwd(6, false, nullptr);
                    sweep_sop3_bwd_short(6);
                }
            }
            ++hc_iters;
        }
        // Tier 3: unfiltered unrestricted SOP-3-exchange with dont_look bits in remaining polish time.
        if (!dl.past(dl.search_ms) && !dl.safety_hit()) {
            std::vector<uint8_t> dont_look(n, 0);
            for (int round = 0; round < 4; ++round) {
                if (dl.past(dl.search_ms) || dl.safety_hit()) break;
                if (!sweep_sop3_fwd(n - 1, false, &dont_look)) break;
            }
        }
        // E3 end-polish (runs only when >= 25 ms remain).
        if (dl.search_ms - dl.elapsed_ms() >= 25.0 && !dl.safety_hit()) {
            ++e3_calls;
            std::vector<int> e3_p;
            double e3_obj = polish_obj;
            i64 e3_g = st.g_m;
            if (run_e3_polish(inst, st.p, inv_b, dl, e3_p, e3_obj, e3_g, e3_1a_acc, e3_oi_acc) &&
                e3_obj > polish_obj) {
                st = State(inst, std::move(e3_p));
                polish_obj = e3_obj;
                hc_acc += 1;
            }
        }
    }

    // Fallback chain: SA+polish -> best_feasible -> HC fallback -> repaired EDF.
    i64 final_cost = 0, final_g_m = 0, final_e_m = 0;
    const char* fallback_used = "NONE";
    if (!full_verify(st.p, final_cost, final_g_m, final_e_m)) {
        if (has_best_feas && full_verify(best_feas_p, final_cost, final_g_m, final_e_m)) {
            st.p = best_feas_p;
            fallback_used = "BEST_FEAS";
        } else if (full_verify(hc_fallback_p, final_cost, final_g_m, final_e_m)) {
            st.p = hc_fallback_p;
            fallback_used = "HC_FALLBACK";
        } else {
            full_verify(edf_fallback_p, final_cost, final_g_m, final_e_m);
            st.p = edf_fallback_p;
            fallback_used = (final_cost <= inst.b_lim) ? "EDF_REPAIRED" : "EDF_REPAIRED_OVER_B";
        }
    }

#ifdef DEBUG
    double final_obj = eval_true_obj(inst, final_cost, final_g_m, final_e_m, inv_b);
    long double scratch_pts = 0.0L;
    if (final_cost <= inst.b_lim && State::validate_perm_from_scratch(inst, st.p)) {
        i64 u_m = inst.q_sum_m + static_cast<i64>(100000) * (n - 1);
        if (u_m > 0) {
            long double frac = static_cast<long double>(inst.q_sum_m + final_g_m) / static_cast<long double>(u_m);
            long double cr = static_cast<long double>(final_cost) / static_cast<long double>(inst.b_lim);
            long double ev = static_cast<long double>(final_e_m) / 1000.0L;
            scratch_pts = 100.0L * frac * std::expl(-cr) * std::expl(-0.002L * ev);
        }
    }
    double time_ms = dl.elapsed_ms();
    double total_sec = time_ms / 1000.0;
    uint64_t total_iters = sa_iters + hc_iters;
    double ips = (total_sec > 1e-9) ? (static_cast<double>(total_iters) / total_sec) : 0.0;

    if (repair_needed) {
        std::cerr << "REPAIR=" << (repaired ? "SUCCEEDED" : "FAILED") << " ";
    }
    std::cerr << std::fixed << std::setprecision(6)
              << "N=" << n
              << " Cost=" << final_cost
              << " B=" << inst.b_lim
              << " time_ms=" << std::setprecision(2) << time_ms
              << " first_ok_ms=" << first_ok_ms
              << " T0=" << std::setprecision(5) << t0
              << " iters=" << total_iters
              << " ips=" << std::setprecision(0) << ips
              << " hc_acc=" << hc_acc
              << " p17=[c=" << e3_calls << ";1a=" << e3_1a_acc << ";oi=" << e3_oi_acc << "]"
              << " stats[blk:" << mv_prop[0] << "/" << mv_met[0] << "/" << mv_acc[0] << "/" << mv_newbest[0]
              << " swp2:" << mv_prop[1] << "/" << mv_met[1] << "/" << mv_acc[1] << "/" << mv_newbest[1]
              << " cand:" << mv_prop[2] << "/" << mv_met[2] << "/" << mv_acc[2] << "/" << mv_newbest[2]
              << " chain:" << mv_prop[3] << "/" << mv_met[3] << "/" << mv_acc[3] << "/" << mv_newbest[3]
              << " nab:" << mv_prop[4] << "/" << mv_met[4] << "/" << mv_acc[4] << "/" << mv_newbest[4] << "]"
              << std::setprecision(4)
              << " qacc=[" << (q_prop[0] ? 1.0 * q_acc[0] / q_prop[0] : 0.0)
              << "," << (q_prop[1] ? 1.0 * q_acc[1] / q_prop[1] : 0.0)
              << "," << (q_prop[2] ? 1.0 * q_acc[2] / q_prop[2] : 0.0)
              << "," << (q_prop[3] ? 1.0 * q_acc[3] / q_prop[3] : 0.0) << "]"
              << " fallback=" << fallback_used
              << std::setprecision(6)
              << " init_obj=" << init_obj
              << " final_obj=" << final_obj
              << " score=" << scratch_pts
              << " " << (final_cost <= inst.b_lim ? "OK" : "OVER BUDGET") << "\n";
#else
    (void)repaired;
    (void)repair_needed;
    (void)init_obj;
    (void)best_feas_obj;
    (void)sa_iters;
    (void)hc_iters;
    (void)hc_acc;
    (void)mv_prop;
    (void)mv_met;
    (void)mv_acc;
    (void)mv_newbest;
    (void)q_prop;
    (void)q_acc;
    (void)fallback_used;
    (void)first_ok_ms;
    (void)cur_kappa;
    (void)e3_calls;
    (void)e3_1a_acc;
    (void)e3_oi_acc;
#endif

    for (int k = 0; k < n; ++k) {
        if (k > 0) std::cout << ' ';
        std::cout << (st.p[k] + 1);
    }
    std::cout << '\n';
    return 0;
}
