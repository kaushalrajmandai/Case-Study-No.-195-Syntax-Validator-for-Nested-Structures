// Benchmark + accuracy harness. Writes results/raw.jsonl (one JSON object per line).
// Memory is measured by replacing global operator new/delete and tracking the peak
// number of live bytes during one call (the input text itself is allocated before).
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <new>
#include <string>
#include <vector>

#include "generators.hpp"
#include "oracle.hpp"
#include "stack_variants.hpp"
#include "validator.hpp"

// ---- allocation tracking ----------------------------------------------------
static size_t g_cur = 0, g_peak = 0;
void* operator new(size_t n) {
    void* p = std::malloc(n + 16);
    if (!p) throw std::bad_alloc();
    *static_cast<size_t*>(p) = n;
    g_cur += n;
    if (g_cur > g_peak) g_peak = g_cur;
    return static_cast<char*>(p) + 16;
}
void operator delete(void* p) noexcept {
    if (!p) return;
    char* b = static_cast<char*>(p) - 16;
    g_cur -= *reinterpret_cast<size_t*>(b);
    std::free(b);
}
void operator delete(void* p, size_t) noexcept { operator delete(p); }
void* operator new[](size_t n) { return operator new(n); }
void operator delete[](void* p) noexcept { operator delete(p); }
void operator delete[](void* p, size_t) noexcept { operator delete(p); }

using namespace sv;
using Clock = std::chrono::steady_clock;

static FILE* out;
static volatile int64_t g_sink = 0;

static int reps_for(size_t n) { return n <= 100000 ? 31 : n <= 1000000 ? 15 : 7; }

struct Timing { double median_ms, min_ms; int reps; };

template <class F>
static Timing time_it(F f, int reps) {
    for (int i = 0; i < 2; ++i) g_sink = g_sink + f();   // warm-up
    std::vector<double> t;
    for (int i = 0; i < reps; ++i) {
        const auto a = Clock::now();
        g_sink = g_sink + f();
        const auto b = Clock::now();
        t.push_back(std::chrono::duration<double, std::milli>(b - a).count());
    }
    std::sort(t.begin(), t.end());
    return {t[t.size() / 2], t.front(), reps};
}

template <class F>
static size_t peak_bytes(F f) {
    const size_t base = g_cur;
    g_peak = g_cur;
    g_sink = g_sink + f();
    return g_peak - base;
}

typedef std::function<Result(const std::string&, Stats*)> Fn;

static const char* APPROACHES[3] = {"counter", "simple_stack", "parser"};
static Fn approach_fn(int k) {
    if (k == 0) return [](const std::string& s, Stats* st) { return counter_validate(s, st); };
    if (k == 1) return [](const std::string& s, Stats* st) { return simple_stack_validate(s, st); };
    return [](const std::string& s, Stats* st) { return parse_validate(s, Options{}, st); };
}

static void run_workload(const char* name, const std::string& text) {
    const size_t n = text.size();
    for (int k = 0; k < 3; ++k) {
        Fn fn = approach_fn(k);
        const Timing tm = time_it([&] { return (int64_t)fn(text, nullptr).ok; }, reps_for(n));
        const size_t mem = peak_bytes([&] { return (int64_t)fn(text, nullptr).ok; });
        Stats st;
        const Result r = fn(text, &st);
        std::fprintf(out,
            "{\"type\":\"run\",\"workload\":\"%s\",\"n\":%zu,\"approach\":\"%s\",\"median_ms\":%.6f,\"min_ms\":%.6f,"
            "\"reps\":%d,\"peak_bytes\":%zu,\"ok\":%s,\"error\":\"%s\",\"chars\":%zu,\"pushes\":%zu,\"pops\":%zu,"
            "\"comparisons\":%zu,\"max_depth\":%zu}\n",
            name, n, APPROACHES[k], tm.median_ms, tm.min_ms, tm.reps, mem, r.ok ? "true" : "false",
            to_string(r.error), st.chars, st.pushes, st.pops, st.comparisons, st.max_depth);
        std::fflush(out);
    }
}

static void early_exit() {
    const size_t N = 10000000;
    for (const auto& c : gen::error_positions(N)) {
        const Timing tm = time_it([&] { return (int64_t)parse_validate(c.text).ok; }, 7);
        Stats st;
        parse_validate(c.text, Options{}, &st);
        std::fprintf(out, "{\"type\":\"early\",\"label\":\"%s\",\"n\":%zu,\"error_index\":%lld,\"median_ms\":%.6f,\"chars\":%zu}\n",
                     c.label.c_str(), c.text.size(), (long long)c.index, tm.median_ms, st.chars);
    }
}

static void accuracy_one(const char* corpus, const std::vector<std::string>& v) {
    size_t valid = 0, verdict[3] = {0, 0, 0}, exact[3] = {0, 0, 0};
    for (const auto& s : v) {
        const Verdict o = oracle_check(s, false);
        if (o.ok) ++valid;
        for (int k = 0; k < 3; ++k) {
            const Result r = approach_fn(k)(s, nullptr);
            if (r.ok == o.ok) {
                ++verdict[k];
                if (o.ok || (r.error == o.error && r.index == o.index)) ++exact[k];
            }
        }
    }
    for (int k = 0; k < 3; ++k)
        std::fprintf(out, "{\"type\":\"accuracy\",\"corpus\":\"%s\",\"approach\":\"%s\",\"total\":%zu,\"valid\":%zu,\"verdict_correct\":%zu,\"exact_correct\":%zu}\n",
                     corpus, APPROACHES[k], v.size(), valid, verdict[k], exact[k]);
}

static void accuracy() {
    accuracy_one("A", gen::random_strings("()[]{}ab \n", 10000, 20, 11));
    accuracy_one("B", gen::random_strings("()[]{}\"'\\ab\n", 10000, 20, 12));
    accuracy_one("C", gen::mutated_configs(5000, 13));
}

static void stack_variants(const char* name, const std::string& text) {
    typedef std::pair<bool, int64_t> (*F)(std::string_view);
    const struct { const char* n; F f; } vs[3] = {{"vector", check_vector}, {"deque", check_deque}, {"list", check_list}};
    for (const auto& v : vs) {
        const Timing tm = time_it([&] { return (int64_t)v.f(text).first; }, 7);
        const size_t mem = peak_bytes([&] { return (int64_t)v.f(text).first; });
        std::fprintf(out, "{\"type\":\"stackvar\",\"workload\":\"%s\",\"n\":%zu,\"variant\":\"%s\",\"median_ms\":%.6f,\"peak_bytes\":%zu,\"ok\":%s}\n",
                     name, text.size(), v.n, tm.median_ms, mem, v.f(text).first ? "true" : "false");
    }
}

int main() {
    out = std::fopen("results/raw.jsonl", "w");
    if (!out) { std::perror("results/raw.jsonl"); return 1; }
    std::fprintf(out, "{\"type\":\"env\",\"compiler\":\"%s\",\"flags\":\"-std=c++17 -O2\",\"simple_frame\":%zu,\"parser_frame\":%zu}\n",
                 __VERSION__, simple_frame_bytes(), parser_frame_bytes());
    const size_t sizes[] = {1000, 10000, 100000, 1000000, 10000000};
    for (size_t n : sizes) {
        std::fprintf(stderr, "size %zu\n", n);
        run_workload("random", gen::balanced_random(n, 1, 50, 0.0));
        run_workload("deep", gen::deep(n));
        run_workload("flat", gen::flat(n));
        run_workload("string_heavy", gen::string_heavy(n, 2));
    }
    std::fprintf(stderr, "early exit\n");
    early_exit();
    std::fprintf(stderr, "stack variants\n");
    stack_variants("random", gen::balanced_random(1000000, 1, 50, 0.0));
    stack_variants("deep", gen::deep(1000000));
    std::fprintf(stderr, "accuracy\n");
    accuracy();
    std::fclose(out);
    std::fprintf(stderr, "done\n");
    return 0;
}
