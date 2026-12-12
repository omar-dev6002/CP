#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

using i64 = long long;
using i128 = __int128_t;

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

}  // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <instance_file> <output_file>\n";
        return 2;
    }

    std::ifstream fin(argv[1]);
    if (!fin) {
        std::cerr << "Error: cannot open instance file: " << argv[1] << "\n";
        return 2;
    }
    std::ifstream fout(argv[2]);
    if (!fout) {
        std::cerr << "Error: cannot open output file: " << argv[2] << "\n";
        return 2;
    }

    int n = 0;
    i64 l0_m = 0, b_m = 0;
    if (!(fin >> n) || !read_milli(fin, l0_m) || !read_milli(fin, b_m) || n <= 0) {
        std::cerr << "Error: invalid instance header\n";
        return 2;
    }

    std::vector<i64> q_m(n), o_m(n), pin_m(n), pout_m(n);
    i64 q_sum_m = 0;
    for (int i = 0; i < n; ++i) {
        if (!read_milli(fin, q_m[i]) || !read_milli(fin, o_m[i]) ||
            !read_milli(fin, pin_m[i]) || !read_milli(fin, pout_m[i])) {
            std::cerr << "Error: invalid agent line " << (i + 1) << "\n";
            return 2;
        }
        q_sum_m += q_m[i];
    }

    std::vector<std::vector<i64>> s_m(n, std::vector<i64>(n));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            if (!read_milli(fin, s_m[i][j])) {
                std::cerr << "Error: invalid S matrix\n";
                return 2;
            }
        }
    }

    std::vector<std::vector<i64>> r_m(n, std::vector<i64>(n));
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            if (!read_milli(fin, r_m[i][j])) {
                std::cerr << "Error: invalid R matrix\n";
                return 2;
            }
        }
    }

    int m = 0;
    if (!(fin >> m) || m < 0) {
        std::cerr << "Error: invalid M\n";
        return 2;
    }
    std::vector<std::pair<int, int>> edges(m);
    for (int i = 0; i < m; ++i) {
        if (!(fin >> edges[i].first >> edges[i].second)) {
            std::cerr << "Error: invalid precedence edge\n";
            return 2;
        }
    }

    std::vector<int> l_bound(n), r_bound(n);
    for (int i = 0; i < n; ++i) {
        if (!(fin >> l_bound[i] >> r_bound[i])) {
            std::cerr << "Error: invalid interval\n";
            return 2;
        }
    }

    std::vector<int> perm;
    int x = 0;
    while (fout >> x) {
        perm.push_back(x);
    }

    auto fail = [&](const std::string& reason) {
        std::cout << "INVALID points=0.000000 reason=\"" << reason << "\"\n";
        return 0;
    };

    if (static_cast<int>(perm.size()) != n) {
        return fail("expected " + std::to_string(n) + " integers, got " + std::to_string(perm.size()));
    }

    std::vector<int> pos(n + 1, 0);
    for (int k = 0; k < n; ++k) {
        int a = perm[k];
        if (a < 1 || a > n) {
            return fail("agent out of range: " + std::to_string(a));
        }
        if (pos[a] != 0) {
            return fail("duplicate agent: " + std::to_string(a));
        }
        pos[a] = k + 1;  // 1-indexed position
    }

    for (int i = 1; i <= n; ++i) {
        if (pos[i] < l_bound[i - 1] || pos[i] > r_bound[i - 1]) {
            return fail("interval violation for agent " + std::to_string(i) +
                        " at pos " + std::to_string(pos[i]) +
                        " not in [" + std::to_string(l_bound[i - 1]) + "," +
                        std::to_string(r_bound[i - 1]) + "]");
        }
    }

    for (const auto& e : edges) {
        if (e.first < 1 || e.first > n || e.second < 1 || e.second > n) {
            return fail("invalid edge in instance");
        }
        if (pos[e.first] >= pos[e.second]) {
            return fail("precedence violation: " + std::to_string(e.first) +
                        " before " + std::to_string(e.second));
        }
    }

    i64 t_m = l0_m;
    i128 cost_micro = 0;
    for (int k = 0; k < n; ++k) {
        int idx = perm[k] - 1;
        cost_micro += static_cast<i128>(pin_m[idx]) * t_m +
                      static_cast<i128>(pout_m[idx]) * o_m[idx];
        t_m += o_m[idx];
    }

    i128 budget_micro = static_cast<i128>(b_m) * 1000;
    if (cost_micro > budget_micro) {
        return fail("Cost " + format_micro(cost_micro) + " > B " + format_milli(b_m));
    }

    i64 g_m = 0;
    i64 e_m = 0;
    for (int k = 0; k + 1 < n; ++k) {
        int a = perm[k] - 1;
        int b = perm[k + 1] - 1;
        g_m += s_m[a][b];
        e_m += r_m[a][b];
    }

    i64 u_m = q_sum_m + static_cast<i64>(100000) * (n - 1);
    long double points = 0.0L;
    if (u_m > 0) {
        long double frac = static_cast<long double>(q_sum_m + g_m) / static_cast<long double>(u_m);
        long double cost_ratio = (b_m > 0)
            ? static_cast<long double>(cost_micro) / static_cast<long double>(budget_micro)
            : 0.0L;
        long double e_val = static_cast<long double>(e_m) / 1000.0L;
        points = 100.0L * frac * std::expl(-cost_ratio) * std::expl(-0.002L * e_val);
    }

    std::cout << std::fixed << std::setprecision(6)
              << "VALID points=" << points
              << " cost=" << format_micro(cost_micro)
              << " B=" << format_milli(b_m)
              << " G=" << format_milli(g_m)
              << " E=" << format_milli(e_m) << "\n";
    return 0;
}
