#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

namespace {

using i64 = long long;

bool parse_milli(const std::string& tok, i64& out) {
    if (tok.empty()) return false;
    size_t idx = 0;
    bool neg = false;
    if (tok[idx] == '-') {
        neg = true;
        ++idx;
    } else if (tok[idx] == '+') {
        ++idx;
    }
    if (idx >= tok.size()) return false;

    i64 int_part = 0;
    bool has_digit = false;
    while (idx < tok.size() && tok[idx] != '.') {
        if (tok[idx] < '0' || tok[idx] > '9') return false;
        has_digit = true;
        int_part = int_part * 10 + (tok[idx] - '0');
        ++idx;
    }

    i64 frac_part = 0;
    if (idx < tok.size() && tok[idx] == '.') {
        ++idx;
        int digits = 0;
        while (idx < tok.size()) {
            if (tok[idx] < '0' || tok[idx] > '9') return false;
            has_digit = true;
            if (digits < 3) {
                frac_part = frac_part * 10 + (tok[idx] - '0');
                ++digits;
            } else if (digits == 3 && tok[idx] >= '5') {
                frac_part += 1;
                ++digits;
            }
            ++idx;
        }
        while (digits < 3) {
            frac_part *= 10;
            ++digits;
        }
    }
    if (!has_digit) return false;
    i64 val = int_part * 1000 + frac_part;
    out = neg ? -val : val;
    return true;
}

bool read_milli(std::istream& in, i64& out) {
    std::string tok;
    if (!(in >> tok)) return false;
    return parse_milli(tok, out);
}

}  // namespace

int main(int argc, char** argv) {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    std::ifstream fin_file;
    std::istream* in_ptr = &std::cin;
    if (argc == 2) {
        fin_file.open(argv[1]);
        if (!fin_file) {
            std::cerr << "Error: cannot open " << argv[1] << "\n";
            return 2;
        }
        in_ptr = &fin_file;
    }
    std::istream& in = *in_ptr;

    int n = 0;
    i64 l0 = 0, b_lim = 0;
    if (!(in >> n >> l0 >> b_lim) || n <= 0) return 2;
    if (n > 8) {
        std::cerr << "Error: brute supports N<=8 only (got " << n << ")\n";
        return 2;
    }

    std::vector<i64> q_m(n), o_val(n), pin_val(n), pout_val(n);
    i64 q_sum_m = 0;
    for (int i = 0; i < n; ++i) {
        if (!read_milli(in, q_m[i]) || !(in >> o_val[i] >> pin_val[i] >> pout_val[i])) return 2;
        q_sum_m += q_m[i];
    }

    std::vector<std::vector<i64>> s_m(n, std::vector<i64>(n));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            if (!read_milli(in, s_m[i][j])) return 2;
        }
    }

    std::vector<std::vector<i64>> r_m(n, std::vector<i64>(n));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            if (!read_milli(in, r_m[i][j])) return 2;
        }
    }

    int m = 0;
    if (!(in >> m)) return 2;
    std::vector<std::pair<int, int>> edges(m);
    for (int i = 0; i < m; ++i) {
        if (!(in >> edges[i].first >> edges[i].second)) return 2;
        --edges[i].first;
        --edges[i].second;
    }

    std::vector<int> l_bound(n), r_bound(n);
    for (int i = 0; i < n; ++i) {
        if (!(in >> l_bound[i] >> r_bound[i])) return 2;
    }

    std::vector<int> p(n);
    std::iota(p.begin(), p.end(), 0);
    std::vector<int> pos(n);

    bool found = false;
    long double best_points = -1.0L;
    i64 min_cost = 0;
    std::vector<int> best_perm;

    i64 u_m = q_sum_m + static_cast<i64>(100000) * (n - 1);

    do {
        for (int k = 0; k < n; ++k) pos[p[k]] = k + 1;

        bool ok = true;
        for (int i = 0; i < n; ++i) {
            if (pos[i] < l_bound[i] || pos[i] > r_bound[i]) {
                ok = false;
                break;
            }
        }
        if (!ok) continue;

        for (const auto& e : edges) {
            if (pos[e.first] >= pos[e.second]) {
                ok = false;
                break;
            }
        }
        if (!ok) continue;

        i64 t = l0;
        i64 cost = 0;
        for (int k = 0; k < n; ++k) {
            int idx = p[k];
            cost += pin_val[idx] * t + pout_val[idx] * o_val[idx];
            t += o_val[idx];
        }
        if (cost > b_lim) continue;

        i64 g_m = 0;
        i64 e_m = 0;
        for (int k = 0; k + 1 < n; ++k) {
            g_m += s_m[p[k]][p[k + 1]];
            e_m += r_m[p[k]][p[k + 1]];
        }

        long double frac = static_cast<long double>(q_sum_m + g_m) / static_cast<long double>(u_m);
        long double cost_ratio = static_cast<long double>(cost) / static_cast<long double>(b_lim);
        long double e_val = static_cast<long double>(e_m) / 1000.0L;
        long double pts = 100.0L * frac * std::expl(-cost_ratio) * std::expl(-0.002L * e_val);

        if (!found || cost < min_cost) {
            min_cost = cost;
        }
        if (!found || pts > best_points) {
            best_points = pts;
            best_perm = p;
        }
        found = true;
    } while (std::next_permutation(p.begin(), p.end()));

    if (!found) {
        std::cout << "INFEASIBLE\n";
        return 0;
    }

    std::cout << std::fixed << std::setprecision(6)
              << "FEASIBLE best_points=" << best_points
              << " min_cost=" << min_cost
              << " best_perm=";
    for (int k = 0; k < n; ++k) {
        if (k > 0) std::cout << ' ';
        std::cout << (best_perm[k] + 1);
    }
    std::cout << "\n";
    return 0;
}
