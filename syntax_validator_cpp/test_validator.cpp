// Tests for the syntax validator. Build: make test. Exit code = number of failed checks.
#include <cstdio>
#include <string>
#include <vector>

#include "generators.hpp"
#include "oracle.hpp"
#include "stack_variants.hpp"
#include "validator.hpp"

using namespace sv;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond, ...)                                                  \
    do {                                                                  \
        ++g_checks;                                                       \
        if (!(cond)) {                                                    \
            ++g_fail;                                                     \
            if (g_fail <= 30) {                                           \
                std::printf("FAIL %s:%d: %s -- ", __FILE__, __LINE__, #cond); \
                std::printf(__VA_ARGS__);                                 \
                std::printf("\n");                                        \
            }                                                             \
        }                                                                 \
    } while (0)

static std::string show(const std::string& s) {
    std::string o;
    for (char c : s) o += c == '\n' ? std::string("\\n") : std::string(1, c);
    return o.size() > 60 ? o.substr(0, 60) + "..." : o;
}

struct Case { const char* text; bool multi; Error err; int64_t idx; int64_t opener; };

static void hand_cases() {
    const Error N = Error::None, U = Error::UnexpectedCloser, M = Error::Mismatch,
                C = Error::UnclosedOpener, S = Error::UnterminatedString;
    const std::vector<Case> cases = {
        {"", false, N, -1, -1},
        {"()", false, N, -1, -1},
        {"([{}])", false, N, -1, -1},
        {"{[()]}", false, N, -1, -1},
        {")", false, U, 0, -1},
        {"}", false, U, 0, -1},
        {"()]", false, U, 2, -1},
        {"())", false, U, 2, -1},
        {"(", false, C, 0, -1},
        {"(()", false, C, 0, -1},
        {"((((", false, C, 3, -1},
        {"(]", false, M, 1, 0},
        {"[)", false, M, 1, 0},
        {"([)]", false, M, 2, 1},
        {"\"(\"", false, N, -1, -1},
        {"')'", false, N, -1, -1},
        {"\"]{[\"", false, N, -1, -1},
        {"\"a\\\"b)\"", false, N, -1, -1},
        {"'\\\\'", false, N, -1, -1},
        {"'a\"b'", false, N, -1, -1},
        {"(\"\\\\\")", false, N, -1, -1},
        {"{\"k\": [1, 2, 3]}", false, N, -1, -1},
        {"\"\\\"", false, S, 0, -1},
        {"\"abc", false, S, 0, -1},
        {"(\"abc", false, S, 1, -1},
        {"'", false, S, 0, -1},
        {"\"abc\n\"", false, S, 0, -1},
        {"\"abc\\\ndef\"", false, S, 0, -1},
        {"\"abc\\\ndef\"", true, N, -1, -1},
        {"\"abc\ndef\"", true, N, -1, -1},
        {"\"abc\ndef\"", false, S, 0, -1},
        {"a\\)", false, U, 2, -1},
        {"\\", false, N, -1, -1},
        {"(\")\"", false, C, 0, -1},
        {"(\n)", false, N, -1, -1},
        {"(\n]", false, M, 2, 0},
        {"key: value, other: 12", false, N, -1, -1},
        {"\xC3\xA9)", false, U, 2, -1},       // UTF-8 e-acute is 2 bytes: index counts bytes
        {"\"\xC3\xA9)\"", false, N, -1, -1},
    };
    for (const Case& c : cases) {
        Options o;
        o.multiline_strings = c.multi;
        const Result r = parse_validate(c.text, o);
        const std::string t = show(c.text);
        CHECK(r.error == c.err, "'%s' got %s want %s", t.c_str(), to_string(r.error), to_string(c.err));
        CHECK(r.ok == (c.err == N), "'%s' ok flag", t.c_str());
        if (c.err != N) {
            CHECK(r.index == c.idx, "'%s' index %lld want %lld", t.c_str(), (long long)r.index, (long long)c.idx);
            CHECK(r.opener_index == c.opener, "'%s' opener %lld want %lld", t.c_str(), (long long)r.opener_index, (long long)c.opener);
        }
        const Verdict v = oracle_check(c.text, c.multi);
        CHECK(v.error == c.err && v.index == c.idx, "oracle on '%s': %s %lld", t.c_str(), to_string(v.error), (long long)v.index);
    }
}

static void positions() {
    {   // mismatch with opener position
        const Result r = parse_validate("{\n  \"k\": [1, 2,\n  3\n}");
        CHECK(r.error == Error::Mismatch, "mismatch");
        CHECK(r.index == 20 && r.line == 4 && r.col == 1, "closer at %lld/%lld/%lld", (long long)r.index, (long long)r.line, (long long)r.col);
        CHECK(r.opener_index == 9 && r.opener_line == 2 && r.opener_col == 8, "opener");
        CHECK(r.found == '}' && r.expected == ']', "found/expected");
    }
    {
        const Result r = parse_validate("ab\n  )");
        CHECK(r.index == 5 && r.line == 2 && r.col == 3, "line/col of stray closer");
    }
    {
        const Result r = parse_validate("x\n  (");
        CHECK(r.error == Error::UnclosedOpener && r.index == 4 && r.line == 2 && r.col == 3, "unclosed pos");
    }
    {
        const Result r = parse_validate("((\n(\n]");
        CHECK(r.error == Error::Mismatch && r.opener_line == 2 && r.opener_col == 1, "innermost opener reported");
    }
    {   // newlines inside a multiline string still count
        Options o; o.multiline_strings = true;
        const Result r = parse_validate("\"a\nb\"\n)", o);
        CHECK(r.error == Error::UnexpectedCloser && r.line == 3 && r.col == 1, "line count through string");
    }
    {   // CRLF: only \n counts as a line break
        const Result r = parse_validate("(\r\n)\r\n]");
        CHECK(r.error == Error::UnexpectedCloser && r.line == 3 && r.col == 1, "crlf");
    }
    {
        Options o; o.max_depth = 3;
        CHECK(parse_validate("((()))", o).ok, "depth 3 allowed");
        const Result r = parse_validate("((((", o);
        CHECK(r.error == Error::DepthExceeded && r.index == 3, "depth exceeded");
    }
    CHECK(!parse_validate("(]").message().empty(), "message");
    CHECK(parse_validate("").message().rfind("OK", 0) == 0, "ok message");
}

static void baselines() {
    CHECK(counter_validate("([)]").ok, "counter accepts ([)] (known weakness)");
    CHECK(!parse_validate("([)]").ok, "parser rejects ([)]");
    CHECK(counter_validate(")(").error == Error::UnexpectedCloser, "counter sees ) first");
    CHECK(counter_validate("((").error == Error::UnclosedOpener && counter_validate("((").unclosed == 2, "counter unclosed");
    {
        const Result r = simple_stack_validate("\")\"");
        CHECK(r.error == Error::UnexpectedCloser && r.index == 1, "simple stack misreads delimiter in string");
        const Result r2 = simple_stack_validate("'\"(\"'");
        CHECK(r2.error == Error::UnclosedOpener && r2.index == 2, "simple stack: ( inside a string seen as unclosed");
    }
    CHECK(simple_stack_validate("\"abc").ok, "simple stack accepts unterminated string");
    CHECK(!parse_validate("\"abc").ok, "parser rejects it");
}

static void differential() {
    const std::string alpha = "()[]{}\"'\\ab\n";
    for (int multi = 0; multi < 2; ++multi) {
        const auto strs = gen::random_strings(alpha, 30000, 14, 1000 + multi);
        Options o; o.multiline_strings = multi;
        size_t bad = 0;
        for (const auto& s : strs) {
            const Result r = parse_validate(s, o);
            const Verdict v = oracle_check(s, multi);
            const bool same = r.ok == v.ok && r.error == v.error && r.index == v.index &&
                              (r.error != Error::Mismatch || r.opener_index == v.opener_index);
            if (!same && ++bad <= 5) std::printf("  diff on '%s': parser %s@%lld oracle %s@%lld\n", show(s).c_str(),
                to_string(r.error), (long long)r.index, to_string(v.error), (long long)v.index);
        }
        CHECK(bad == 0, "parser vs oracle disagreed on %zu inputs (multiline=%d)", bad, multi);
    }
}

static void quote_free_equivalence() {
    const auto strs = gen::random_strings("()[]{}ab \n", 20000, 20, 7);
    size_t bad = 0, badv = 0;
    for (const auto& s : strs) {
        const Result p = parse_validate(s);
        const Result q = simple_stack_validate(s);
        if (p.ok != q.ok || p.error != q.error || p.index != q.index) ++bad;
        const auto a = check_vector(s), b = check_deque(s), c = check_list(s);
        if (a.first != q.ok || a.second != (q.ok ? -1 : q.index) || a != b || a != c) ++badv;
    }
    CHECK(bad == 0, "simple stack differs from parser on %zu quote-free inputs", bad);
    CHECK(badv == 0, "stack variants differ from simple stack on %zu inputs", badv);
}

static void generated() {
    for (uint64_t seed = 0; seed < 40; ++seed) {
        const std::string s = gen::balanced_random(200 + seed * 25, seed);
        CHECK(parse_validate(s).ok, "balanced_random seed %llu should be valid", (unsigned long long)seed);
        CHECK(oracle_check(s, false).ok, "oracle: balanced_random seed %llu", (unsigned long long)seed);
        CHECK(parse_validate(gen::string_heavy(300, seed)).ok, "string_heavy seed %llu", (unsigned long long)seed);
    }
    // delete one bracket from a valid text: must always be reported
    gen::Rng r(5);
    for (int k = 0; k < 300; ++k) {
        std::string s = gen::balanced_random(120, 100 + k, 10, 0.0);
        std::vector<size_t> pos;
        for (size_t i = 0; i < s.size(); ++i) if (std::string("()[]{}").find(s[i]) != std::string::npos) pos.push_back(i);
        if (pos.empty()) continue;
        s.erase(pos[r.below(pos.size())], 1);
        CHECK(!parse_validate(s).ok, "deleting a bracket must be detected");
        const Verdict v = oracle_check(s, false);
        const Result p = parse_validate(s);
        CHECK(p.error == v.error && p.index == v.index, "deleted-bracket case agrees with oracle");
    }
    // mutated configs: parser == oracle
    const auto cfgs = gen::mutated_configs(500, 77);
    size_t invalid = 0;
    for (const auto& s : cfgs) {
        const Result p = parse_validate(s);
        const Verdict v = oracle_check(s, false);
        CHECK(p.ok == v.ok && p.error == v.error && p.index == v.index, "mutated config disagrees");
        if (!p.ok) ++invalid;
    }
    CHECK(invalid > 100 && invalid < 500, "mutation mix looks wrong (%zu invalid)", invalid);
}

static void stress() {
    {
        const std::string s = gen::deep(400000);
        CHECK(parse_validate(s).ok, "deep 400000");
        const Result r = parse_validate(std::string_view(s).substr(0, s.size() - 1));
        CHECK(r.error == Error::UnclosedOpener && r.index == 0 && r.unclosed == 1, "deep minus last");
    }
    CHECK(parse_validate(gen::flat(600000)).ok, "flat 600000");
    CHECK(parse_validate("\"" + std::string(200000, 'a') + "\"").ok, "long string");
    {
        std::string s = "\"";
        for (int i = 0; i < 100000; ++i) s += "\\\\";
        s += "\"";
        CHECK(parse_validate(s).ok, "escaped backslashes");
    }
    for (const auto& c : gen::error_positions(60000)) {
        Stats st;
        const Result r = parse_validate(c.text, Options{}, &st);
        if (c.index < 0) CHECK(r.ok, "error_positions none");
        else {
            CHECK(r.error == Error::UnexpectedCloser && r.index == c.index, "error_positions %s", c.label.c_str());
            CHECK(st.chars == (size_t)c.index + 1, "early exit examines %zu chars for %s", st.chars, c.label.c_str());
        }
    }
}

static void stats_tests() {
    Stats st;
    CHECK(parse_validate("(([]))", Options{}, &st).ok, "stats input");
    CHECK(st.pushes == 3 && st.pops == 3 && st.comparisons == 3 && st.max_depth == 3 && st.chars == 6, "stats values");
    Stats s2;
    simple_stack_validate("(([]))", &s2);
    CHECK(s2.pushes == 3 && s2.pops == 3 && s2.max_depth == 3, "simple stats");
    CHECK(simple_frame_bytes() == 16 && parser_frame_bytes() == 24, "frame sizes");
}

int main() {
    hand_cases();
    positions();
    baselines();
    differential();
    quote_free_equivalence();
    generated();
    stress();
    stats_tests();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
