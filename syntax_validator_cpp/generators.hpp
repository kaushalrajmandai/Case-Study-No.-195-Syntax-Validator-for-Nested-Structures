// Reproducible test-input generators (own RNG so results match on every platform).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace sv {
namespace gen {

struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed) {}
    uint64_t next() {                       // splitmix64
        uint64_t z = (s += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    uint64_t below(uint64_t n) { return next() % n; }
    double real() { return (double)(next() >> 11) * (1.0 / 9007199254740992.0); }
};

inline const char* const STRING_LITERALS[] = {"\"(\"", "')'", "\"]{[\"", "\"a\\\"b)\"",
                                              "'\\\\'", "\"\\\"\"", "\"{[(\"", "')]}'"};
inline const char* const FILLER[] = {"key", " ", ", ", ": ", "1", "x", "\n  "};

// Random balanced text of about n characters. Strings may contain delimiters.
inline std::string balanced_random(size_t n, uint64_t seed, size_t max_depth = 50, double string_p = 0.1) {
    Rng r(seed);
    static const char OPEN[] = "([{";
    std::string out, closers;
    out.reserve(n + 16);
    while (out.size() + closers.size() < n) {
        const double x = r.real();
        if (closers.size() < max_depth && x < 0.30) {
            const char o = OPEN[r.below(3)];
            out += o;
            closers += (o == '(' ? ')' : o == '[' ? ']' : '}');
        } else if (!closers.empty() && x < 0.65) {
            out += closers.back();
            closers.pop_back();
        } else if (r.real() < string_p) {
            out += STRING_LITERALS[r.below(8)];
        } else {
            out += FILLER[r.below(7)];
        }
    }
    while (!closers.empty()) { out += closers.back(); closers.pop_back(); }
    return out;
}

inline std::string deep(size_t n) { return std::string(n / 2, '(') + std::string(n / 2, ')'); }

inline std::string flat(size_t n) {
    std::string s;
    s.reserve(n + 6);
    while (s.size() + 6 <= n) s += "()[]{}";
    return s;
}

inline std::string string_heavy(size_t n, uint64_t seed) { return balanced_random(n, seed, 8, 0.4); }

struct ErrorCase { std::string label; std::string text; int64_t index; };

// A flat balanced text with one stray ')' at the start, middle or end (index known), or none.
inline std::vector<ErrorCase> error_positions(size_t n) {
    const std::string base = flat(n);
    const size_t mid = (base.size() / 2 / 6) * 6;
    std::vector<ErrorCase> v;
    v.push_back({"start", ")" + base, 0});
    v.push_back({"middle", base.substr(0, mid) + ")" + base.substr(mid), (int64_t)mid});
    v.push_back({"end", base + ")", (int64_t)base.size()});
    v.push_back({"none", base, -1});
    return v;
}

inline std::vector<std::string> random_strings(const std::string& alphabet, size_t count, size_t max_len, uint64_t seed) {
    Rng r(seed);
    std::vector<std::string> v;
    v.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        std::string s;
        const size_t len = r.below(max_len + 1);
        for (size_t k = 0; k < len; ++k) s += alphabet[r.below(alphabet.size())];
        v.push_back(std::move(s));
    }
    return v;
}

// Config-like texts, 4 out of 5 with one mutation (so most are invalid in a realistic way).
inline std::vector<std::string> mutated_configs(size_t count, uint64_t seed) {
    Rng r(seed);
    std::vector<std::string> v;
    for (size_t k = 0; k < count; ++k) {
        std::string s = balanced_random(40 + r.below(261), r.next(), 6, 0.25);
        if (k % 5 != 0 && !s.empty()) {
            const size_t p = r.below(s.size());
            switch (r.below(4)) {
                case 0: s.erase(p, 1); break;
                case 1: {
                    const char c = s[p];
                    static const char all[] = "()[]{}";
                    if (std::string(all).find(c) != std::string::npos) s[p] = all[r.below(6)];
                    else s.insert(p, 1, all[r.below(6)]);
                    break;
                }
                case 2: s.insert(p, 1, ")]}"[r.below(3)]); break;
                default: s.insert(p, 1, r.below(2) ? '"' : '\''); break;
            }
        }
        v.push_back(std::move(s));
    }
    return v;
}

}  // namespace gen
}  // namespace sv
