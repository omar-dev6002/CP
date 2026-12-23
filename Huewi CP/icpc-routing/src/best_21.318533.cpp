#include <algorithm>
#include <cstdio>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <queue>
#include <sstream>
#include <string>
#include <vector>

namespace {

using i64 = long long;
using i128 = __int128_t;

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

    bool next_int(int& out) {
        int c = next_char();
        while (c != EOF && c <= ' ') c = next_char();
        if (c == EOF) return false;
        bool neg = false;
        if (c == '-') {
            neg = true;
            c = next_char();
        }
        i64 val = 0;
        while (c >= '0' && c <= '9') {
            val = val * 10 + (c - '0');
            c = next_char();
        }
        out = static_cast<int>(neg ? -val : val);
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

#ifdef DEBUG
std::string format_micro(i128 v) {
    bool neg = v < 0;
    if (neg) v = -v;
    i64 whole = static_cast<i64>(v / 1000000);
    i64 frac = static_cast<i64>((v % 1000000) / 1000);
    std::ostringstream oss;
    if (neg) oss << '-';
    oss << whole << '.' << std::setw(3) << std::setfill('0') << frac;
    return oss.str();
}

std::string format_milli(i64 v) {
    bool neg = v < 0;
    if (neg) v = -v;
    i64 whole = v / 1000;
    i64 frac = v % 1000;
    std::ostringstream oss;
    if (neg) oss << '-';
    oss << whole << '.' << std::setw(3) << std::setfill('0') << frac;
    return oss.str();
}
#endif

}  // namespace

int main() {
    FastScanner sc;

    int n = 0;
    i64 l0_m = 0, b_m = 0;
    if (!sc.next_int(n) || !sc.next_milli(l0_m) || !sc.next_milli(b_m)) {
        return 0;
    }

    std::vector<i64> q_m(n), o_m(n), pin_m(n), pout_m(n);
    for (int i = 0; i < n; ++i) {
        sc.next_milli(q_m[i]);
        sc.next_milli(o_m[i]);
        sc.next_milli(pin_m[i]);
        sc.next_milli(pout_m[i]);
    }

    std::vector<i64> s_m(n * n), r_m(n * n);
    for (int i = 0; i < n * n; ++i) sc.next_milli(s_m[i]);
    for (int i = 0; i < n * n; ++i) sc.next_milli(r_m[i]);

    int m = 0;
    sc.next_int(m);
    std::vector<std::vector<int>> adj(n);
    std::vector<int> indeg(n, 0);
    for (int i = 0; i < m; ++i) {
        int u = 0, v = 0;
        sc.next_int(u);
        sc.next_int(v);
        --u;
        --v;
        adj[u].push_back(v);
        ++indeg[v];
    }

    std::vector<int> l_bound(n), r_bound(n);
    for (int i = 0; i < n; ++i) {
        sc.next_int(l_bound[i]);
        sc.next_int(r_bound[i]);
    }

    // Topological order via Kahn's algorithm.
    std::vector<int> rem_indeg = indeg;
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
        for (int v : adj[u]) {
            if (--rem_indeg[v] == 0) {
                q.push(v);
            }
        }
    }

    if (static_cast<int>(topo.size()) != n) {
        std::cerr << "Error: precedence graph has a cycle\n";
        return 1;
    }

    // Window tightening along the DAG.
    for (int u : topo) {
        for (int v : adj[u]) {
            if (l_bound[v] < l_bound[u] + 1) {
                l_bound[v] = l_bound[u] + 1;
            }
        }
    }
    for (int idx = n - 1; idx >= 0; --idx) {
        int u = topo[idx];
        for (int v : adj[u]) {
            if (r_bound[u] > r_bound[v] - 1) {
                r_bound[u] = r_bound[v] - 1;
            }
        }
    }

    // Earliest Deadline First with Smith's rule tie-breaker.
    auto is_better = [&](int a, int b) {
        if (r_bound[a] != r_bound[b]) return r_bound[a] < r_bound[b];
        bool za = (o_m[a] == 0);
        bool zb = (o_m[b] == 0);
        if (za != zb) return za;
        if (za && zb) {
            if (pin_m[a] != pin_m[b]) return pin_m[a] > pin_m[b];
            return a < b;
        }
        i128 lhs = static_cast<i128>(pin_m[a]) * o_m[b];
        i128 rhs = static_cast<i128>(pin_m[b]) * o_m[a];
        if (lhs != rhs) return lhs > rhs;
        return a < b;
    };

    std::vector<int> rem_preds = indeg;
    std::vector<char> used(n, 0);
    std::vector<int> perm;
    perm.reserve(n);

    for (int k = 1; k <= n; ++k) {
        int best = -1;
        for (int i = 0; i < n; ++i) {
            if (!used[i] && rem_preds[i] == 0 && l_bound[i] <= k) {
                if (best == -1 || is_better(i, best)) {
                    best = i;
                }
            }
        }
        if (best == -1) {
            std::cerr << "Error: no available agent at position " << k << "\n";
            return 1;
        }
        used[best] = 1;
        perm.push_back(best);
        for (int v : adj[best]) {
            --rem_preds[v];
        }
    }

    // Exact Cost computation in int64/int128 (x1000 fixed point).
    i64 t_m = l0_m;
    i128 cost_micro = 0;
    for (int idx : perm) {
        cost_micro += static_cast<i128>(pin_m[idx]) * t_m +
                      static_cast<i128>(pout_m[idx]) * o_m[idx];
        t_m += o_m[idx];
    }
    i128 budget_micro = static_cast<i128>(b_m) * 1000;

#ifdef DEBUG
    std::cerr << "N=" << n
              << " Cost=" << format_micro(cost_micro)
              << " B=" << format_milli(b_m)
              << " " << (cost_micro <= budget_micro ? "OK" : "OVER BUDGET") << "\n";
#endif
    (void)budget_micro;

    for (int k = 0; k < n; ++k) {
        if (k > 0) std::cout << ' ';
        std::cout << (perm[k] + 1);
    }
    std::cout << '\n';
    return 0;
}
